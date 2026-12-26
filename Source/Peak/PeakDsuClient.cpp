#include "PeakDsuClient.h"

#include "HAL/PlatformProcess.h"
#include "HAL/PlatformTime.h"
#include "HAL/RunnableThread.h"
#include "IPAddress.h"
#include "Misc/ScopeLock.h"
#include "SocketSubsystem.h"
#include "Sockets.h"

using namespace PeakCore;

FPeakDsuClient::FPeakDsuClient(const FString& InHost, int32 InPort)
	: Host(InHost)
	, Port(InPort)
{
	Sockets = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
	bool bValid = false;
	if (Sockets && Port > 0 && Port <= 65535)
	{
		const TSharedRef<FInternetAddr> Server = Sockets->CreateInternetAddr();
		Server->SetIp(*Host, bValid);
		if (bValid)
		{
			// Left unbound: the first request gives it a port, and Windows asks no firewall question.
			Socket = Sockets->CreateSocket(NAME_DGram, TEXT("PeakDsu"), Server->GetProtocolType());
		}
	}
	if (!Socket)
	{
		UE_LOG(LogTemp, Warning, TEXT("Phone motion is off: cannot use %s port %d"), *Host, Port);
		return;
	}
	Socket->SetNonBlocking(true);
	Thread = FRunnableThread::Create(this, TEXT("PeakDsuClient"), 0, TPri_Highest); // it sleeps nearly always, and must not wait for those who work
}

FPeakDsuClient::~FPeakDsuClient()
{
	if (Thread)
	{
		Thread->Kill(true);
		delete Thread;
	}
	if (Socket)
	{
		Socket->Close();
		Sockets->DestroySocket(Socket);
	}
}

bool FPeakDsuClient::IsStreaming() const
{
	return FPlatformTime::Seconds() - LastPacket.load() < DsuFreshSeconds;
}

bool FPeakDsuClient::IsServerFound() const
{
	return FPlatformTime::Seconds() - LastReply.load() < 3.0;
}

void FPeakDsuClient::Drain(TArray<FPeakPhoneSample>& Out)
{
	Out.Reset();
	FScopeLock Guard(&Lock);
	Swap(Out, Samples);
}

void FPeakDsuClient::Push(const FPeakPhoneSample& Sample)
{
	constexpr int32 MaxQueued = 2048; // two seconds, in case the game stalls
	FScopeLock Guard(&Lock);
	if (Samples.Num() >= MaxQueued)
	{
		Samples.RemoveAt(0, MaxQueued / 4);
	}
	Samples.Add(Sample);
}

void FPeakDsuClient::DrainPad(TArray<PadState>& Out)
{
	Out.Reset();
	FScopeLock Guard(&Lock);
	Swap(Out, Pads);
}

void FPeakDsuClient::PushPad(const PadState& State)
{
	constexpr int32 MaxQueued = 2048;
	FScopeLock Guard(&Lock);
	if (Pads.Num() >= MaxQueued)
	{
		Pads.RemoveAt(0, MaxQueued / 4);
	}
	Pads.Add(State);
}

uint32 FPeakDsuClient::Run()
{
	const TSharedRef<FInternetAddr> Server = Sockets->CreateInternetAddr();
	const TSharedRef<FInternetAddr> Sender = Sockets->CreateInternetAddr();
	bool bValid = false;
	Server->SetIp(*Host, bValid);
	Server->SetPort(Port);

	const uint32 ClientId = FPlatformTime::Cycles(); // any number that differs between runs
	const auto Ask = [&](DsuMessage Type)
	{
		const DsuRequest Request = MakeDsuRequest(Type, ClientId);
		int32 Sent = 0;
		Socket->SendTo(Request.Bytes.data(), static_cast<int32>(Request.Size), Sent, *Server);
	};

	DsuMotion Motion;
	PadState LastPad;
	uint8 Buffer[1024];
	double NextRequest = 0.0;
	while (!bStopping)
	{
		const double Now = FPlatformTime::Seconds();
		if (Now - LastPacket.load() > DsuReleaseSeconds && !SamePadInput(LastPad, PadState()))
		{
			LastPad = PadState(); // the phone is gone: nobody holds these buttons any more
			PushPad(LastPad);
		}
		if (Now >= NextRequest)
		{
			NextRequest = Now + 1.0;
			if (!IsStreaming())
			{
				// Answered even while no phone is connected, which tells the player what is missing.
				Ask(DsuMessage::Version);
				Ask(DsuMessage::Ports);
			}
			Ask(DsuMessage::Data);
		}
		if (!Socket->Wait(ESocketWaitConditions::WaitForRead, FTimespan::FromMilliseconds(100.0)))
		{
			continue;
		}
		int32 Received = 0;
		if (!Socket->RecvFrom(Buffer, static_cast<int32>(sizeof(Buffer)), Received, *Sender) || Received <= 0)
		{
			// With no server, Windows reports each request that bounced as a failed read.
			FPlatformProcess::Sleep(0.005f);
			continue;
		}
		if (!(*Sender == *Server))
		{
			continue;
		}
		const size_t Size = static_cast<size_t>(Received);
		if (CheckDsuReply(Buffer, Size) == DsuMessage::None)
		{
			continue;
		}
		const double Arrived = FPlatformTime::Seconds();
		LastReply = Arrived;
		DsuPacket Packet;
		MotionSample Sample;
		if (!ParseDsuData(Buffer, Size, Packet))
		{
			continue;
		}
		if (Motion.Feed(Packet, Arrived, Sample))
		{
			Push({Sample, Arrived});
		}
		if (Motion.Follows(Packet))
		{
			// A phone lying still repeats its last motion, which adds no sample but shows that it is there.
			LastPacket = Arrived;
			if (!SamePadInput(Packet.Pad, LastPad))
			{
				LastPad = Packet.Pad;
				PushPad(LastPad);
			}
		}
	}
	return 0;
}
