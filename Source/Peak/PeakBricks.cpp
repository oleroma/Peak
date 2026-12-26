#include "PeakBricks.h"

#include "Async/Async.h"
#include "HAL/Event.h"
#include "HAL/PlatformProcess.h"
#include "HAL/PlatformTime.h"
#include "HAL/RunnableThread.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreDelegates.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "NNE.h"
#include "NNEModelData.h"
#include "NNERuntimeCPU.h"
#include "NNERuntimeGPU.h"
#include "NNEStatus.h"
#include "UObject/Package.h"

using namespace PeakCore;

namespace PeakBricks
{
constexpr int MostWaiting = 4; // at some 60 ms each; more than that, and the answers would come too late

static TUniquePtr<FPeakBricks>& Only()
{
	static TUniquePtr<FPeakBricks> One;
	return One;
}
}

FPeakBricks* FPeakBricks::Get()
{
	static bool bTried = false;
	TUniquePtr<FPeakBricks>& One = PeakBricks::Only();
	if (!bTried)
	{
		bTried = true;
		One.Reset(new FPeakBricks());
		if (One->Choose())
		{
			FCoreDelegates::OnEnginePreExit.AddLambda([] { PeakBricks::Only().Reset(); });
			One->Read();
		}
		else
		{
			One.Reset();
		}
	}
	return One && One->bReady ? One.Get() : nullptr;
}

FPeakBricks::FPeakBricks()
{
	Wake = FPlatformProcess::GetSynchEventFromPool(false);
}

FPeakBricks::~FPeakBricks()
{
	Stop();
	if (Thread)
	{
		Thread->Kill(true);
		delete Thread;
	}
	FPlatformProcess::ReturnSynchEventToPool(Wake);
}

void FPeakBricks::Stop()
{
	bStopping = true;
	Wake->Trigger();
}

bool FPeakBricks::Choose()
{
	// -PeakBricks=cpu, gpu or off. DirectML refused the model on both cards that were tried, so the processor does it.
	FString Wish = TEXT("cpu");
	FParse::Value(FCommandLine::Get(), TEXT("PeakBricks="), Wish);
	if (Wish == TEXT("off"))
	{
		return false;
	}
	const FString Folder = FPaths::ProjectContentDir() / TEXT("Motion/MotionBricks");
	const FString Small = Folder / TEXT("mmm_v6_soma_fp16.onnx"), Large = Folder / TEXT("mmm_v6_soma_fp32.onnx");
	const bool bSmall = FPaths::FileExists(Small), bLarge = FPaths::FileExists(Large);
	Card = UE::NNE::GetRuntime<INNERuntimeGPU>(TEXT("NNERuntimeORTDml"));
	Processor = UE::NNE::GetRuntime<INNERuntimeCPU>(TEXT("NNERuntimeORTCpu"));
	bCard = Wish == TEXT("gpu") && Card.IsValid() && (bSmall || bLarge);
	// On a processor the small one is slow or wrong.
	if (!bCard && !(Processor.IsValid() && bLarge))
	{
		UE_LOG(LogTemp, Warning, TEXT("Peak: MotionBricks is off. In %s: small model %d, large model %d. Runtimes: card %d, processor %d."), *Folder, bSmall, bLarge,
			Card.IsValid(), Processor.IsValid());
		return false;
	}
	File = bCard && bSmall ? Small : Large;
	return true;
}

void FPeakBricks::Read()
{
	// The file is read on a thread, the object made on the game thread, and the model built on its own thread.
	Async(EAsyncExecution::Thread, [Path = File]
	{
		const TSharedRef<TArray64<uint8>> Bytes = MakeShared<TArray64<uint8>>();
		const bool bRead = FFileHelper::LoadFileToArray(*Bytes, *Path);
		AsyncTask(ENamedThreads::GameThread, [Bytes, bRead, Path]
		{
			FPeakBricks* Self = PeakBricks::Only().Get();
			if (!Self || Self->bStopping)
			{
				return;
			}
			if (!bRead || Bytes->IsEmpty())
			{
				UE_LOG(LogTemp, Warning, TEXT("Peak: MotionBricks is off, can't read %s."), *Path);
				return;
			}
			Self->Data = NewObject<UNNEModelData>(GetTransientPackage());
			Self->Data->AddToRoot();
			Self->Data->Init(TEXT("onnx"), TConstArrayView64<uint8>(Bytes->GetData(), Bytes->Num()), TMap<FString, TConstArrayView64<uint8>>());
			Self->Thread = FRunnableThread::Create(Self, TEXT("PeakBricks"), 0, TPri_Normal);
		});
	});
}

bool FPeakBricks::Build()
{
	if (bCard)
	{
		const TStrongInterfacePtr<INNERuntimeGPU> Runtime = Card.Pin();
		const TSharedPtr<UE::NNE::IModelGPU> Made = Runtime.IsValid() ? Runtime->CreateModelGPU(Data) : nullptr;
		Model = Made ? Made->CreateModelInstanceGPU() : nullptr;
	}
	else
	{
		const TStrongInterfacePtr<INNERuntimeCPU> Runtime = Processor.Pin();
		const TSharedPtr<UE::NNE::IModelCPU> Made = Runtime.IsValid() ? Runtime->CreateModelCPU(Data) : nullptr;
		Model = Made ? Made->CreateModelInstanceCPU() : nullptr;
	}
	if (!Model)
	{
		return false;
	}
	using UE::NNE::FTensorShape;
	const TArray<FTensorShape> Shapes = {FTensorShape::Make({1, 8, 5}), FTensorShape::Make({1, 8}), FTensorShape::Make({1, 8, 4}), FTensorShape::Make({1, 8}),
		FTensorShape::Make({1, 8, 267}), FTensorShape::Make({1, 8}), FTensorShape::Make({1, 11})};
	return Model->GetInputTensorDescs().Num() == Shapes.Num() && Model->SetInputTensorShapes(Shapes) == UE::NNE::EResultStatus::Ok;
}

bool FPeakBricks::Solve(BrickAsk& Question, BrickAnswer& Answer)
{
	using UE::NNE::FTensorBindingCPU;
	const FTensorBindingCPU In[] = {{Question.Root, sizeof(Question.Root)}, {Question.HasRoot, sizeof(Question.HasRoot)}, {Question.Going, sizeof(Question.Going)},
		{Question.HasGoing, sizeof(Question.HasGoing)}, {Question.Pose, sizeof(Question.Pose)}, {Question.HasPose, sizeof(Question.HasPose)},
		{Question.MayLast, sizeof(Question.MayLast)}};
	const FTensorBindingCPU Out[] = {{Answer.Motion, sizeof(Answer.Motion)}, {&Answer.Tokens, sizeof(Answer.Tokens)}};
	return Model->RunSync(In, Out) == UE::NNE::EResultStatus::Ok;
}

uint32 FPeakBricks::Run()
{
	const double Began = FPlatformTime::Seconds();
	const bool bBuilt = Build();
	AsyncTask(ENamedThreads::GameThread, [Old = Data]
	{
		Old->RemoveFromRoot();
	});
	Data = nullptr;
	// The first time takes long, so nobody waits for it.
	const TUniquePtr<BrickAsk> Empty = MakeUnique<BrickAsk>();
	Empty->MayLast[2] = 1;
	for (int Index = 0; Index < BrickAsk::Poses; ++Index)
	{
		Empty->Root[Index][3] = 1.0f;
		Empty->HasRoot[Index] = Empty->HasPose[Index] = 1;
	}
	const TUniquePtr<BrickAnswer> Unused = MakeUnique<BrickAnswer>();
	if (!bBuilt || !Solve(*Empty, *Unused))
	{
		UE_LOG(LogTemp, Warning, TEXT("Peak: MotionBricks is off, the %s can't run %s."), bCard ? TEXT("graphics card") : TEXT("processor"), *File);
		return 1;
	}
	UE_LOG(LogTemp, Display, TEXT("Peak: MotionBricks is ready on the %s after %.1f s."), bCard ? TEXT("graphics card") : TEXT("processor"),
		FPlatformTime::Seconds() - Began);
	bReady = true;
	int Solved = 0;
	double Took = 0.0, Longest = 0.0;
	while (!bStopping)
	{
		TSharedPtr<FAsked> Next;
		{
			FScopeLock Guard(&Lock);
			if (!Waiting.IsEmpty())
			{
				Next = Waiting[0];
				Waiting.RemoveAt(0);
				Now = Next->Number;
				bForgetsNow = false;
			}
		}
		if (!Next)
		{
			Wake->Wait(200);
			continue;
		}
		const std::shared_ptr<BrickAnswer> Answer = std::make_shared<BrickAnswer>();
		const double Starts = FPlatformTime::Seconds();
		const bool bGood = Solve(Next->Question, *Answer);
		const double Seconds = FPlatformTime::Seconds() - Starts;
		Took += Seconds;
		Longest = FMath::Max(Longest, Seconds);
		if (++Solved % 200 == 0)
		{
			UE_LOG(LogTemp, Display, TEXT("Peak: MotionBricks took %.1f ms for each of 200 movements, %.1f ms at most."), Took * 5.0, Longest * 1000.0);
			Took = Longest = 0.0;
		}
		FScopeLock Guard(&Lock);
		Now = 0;
		if (!bForgetsNow)
		{
			if (!bGood)
			{
				Answer->Tokens = 0; // which nobody takes for a movement
			}
			Done.Add(Next->Number, Answer);
			// Whoever asked may be gone.
			for (auto Old = Done.CreateIterator(); Old; ++Old)
			{
				if (Old->Key < Next->Number - 100)
				{
					Old.RemoveCurrent();
				}
			}
		}
	}
	return 0;
}

int FPeakBricks::Ask(const BrickAsk& Question)
{
	const TSharedPtr<FAsked> Asked = MakeShared<FAsked>();
	Asked->Question = Question;
	{
		FScopeLock Guard(&Lock);
		if (Waiting.Num() >= PeakBricks::MostWaiting)
		{
			return -1;
		}
		Asked->Number = ++Last;
		Waiting.Add(Asked);
	}
	Wake->Trigger();
	return Asked->Number;
}

std::shared_ptr<const BrickAnswer> FPeakBricks::Answered(int Number)
{
	FScopeLock Guard(&Lock);
	std::shared_ptr<const BrickAnswer> Answer;
	Done.RemoveAndCopyValue(Number, Answer);
	return Answer;
}

void FPeakBricks::Forget(int Number)
{
	FScopeLock Guard(&Lock);
	Waiting.RemoveAll([Number](const TSharedPtr<FAsked>& Asked) { return Asked->Number == Number; });
	Done.Remove(Number);
	bForgetsNow |= Now == Number;
}
