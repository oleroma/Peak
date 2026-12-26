#pragma once

#include "CoreMinimal.h"
#include "Core/DsuMotion.h"
#include "HAL/CriticalSection.h"
#include "HAL/Runnable.h"
#include <atomic>

class FRunnableThread;
class FSocket;
class ISocketSubsystem;

/** What the hand did, and when this computer heard of it, in seconds of FPlatformTime. */
struct FPeakPhoneSample
{
	PeakCore::MotionSample Motion;
	double Arrived = 0.0;
};

/**
 * Receives motion and buttons from a DSU server, such as the GyroPhone companion, on its own thread. The phone sends
 * up to 950 samples a second, and every one of them reaches the aim. Without a server it costs three
 * small packets a second.
 */
class FPeakDsuClient : public FRunnable
{
public:
	/** Create it on the game thread, which has to load the socket module. Host is a numeric IP address. */
	FPeakDsuClient(const FString& InHost, int32 InPort);
	virtual ~FPeakDsuClient() override;

	/** The followed phone sent something within the last half second. */
	bool IsStreaming() const;
	/** A server answers, whether or not a phone is connected to it. */
	bool IsServerFound() const;

	/** Moves out every sample since the last call, oldest first. */
	void Drain(TArray<FPeakPhoneSample>& Out);
	/** Moves out every change of the phone's buttons, sticks and triggers since the last call, oldest first. */
	void DrainPad(TArray<PeakCore::PadState>& Out);

	virtual uint32 Run() override;
	virtual void Stop() override { bStopping = true; }

private:
	void Push(const FPeakPhoneSample& Sample);
	void PushPad(const PeakCore::PadState& State);

	const FString Host;
	const int32 Port;
	ISocketSubsystem* Sockets = nullptr;
	FSocket* Socket = nullptr;
	FRunnableThread* Thread = nullptr;
	std::atomic<bool> bStopping{false};
	std::atomic<double> LastPacket{-1.0e9};
	std::atomic<double> LastReply{-1.0e9};
	FCriticalSection Lock;
	TArray<FPeakPhoneSample> Samples;
	TArray<PeakCore::PadState> Pads;
};
