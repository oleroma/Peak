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
constexpr double ReportsEvery = 30.0;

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
	// -PeakBricks=cpu, large (the processor too, with the large file), gpu or off. DirectML refused the model on both cards that were tried, so the processor does it.
	FString Wish = TEXT("cpu");
	FParse::Value(FCommandLine::Get(), TEXT("PeakBricks="), Wish);
	if (Wish == TEXT("off"))
	{
		return false;
	}
	const FString Folder = FPaths::ProjectContentDir() / TEXT("Motion/MotionBricks");
	const FString Small = Folder / TEXT("mmm_v6_soma_fp16.onnx"), Large = Folder / TEXT("mmm_v6_soma_fp32.onnx");
	// The same with most matrices in 8 bits (Tools/motionbricks/make_small.py), which takes a processor less than half as long.
	const FString Quick = Folder / TEXT("mmm_v6_soma_int8.onnx");
	const bool bQuick = Wish != TEXT("large") && FPaths::FileExists(Quick);
	const bool bSmall = FPaths::FileExists(Small), bLarge = FPaths::FileExists(Large);
	Card = UE::NNE::GetRuntime<INNERuntimeGPU>(TEXT("NNERuntimeORTDml"));
	Processor = UE::NNE::GetRuntime<INNERuntimeCPU>(TEXT("NNERuntimeORTCpu"));
	bCard = Wish == TEXT("gpu") && Card.IsValid() && (bSmall || bLarge);
	// On a processor the small one is slow or wrong.
	if (!bCard && !(Processor.IsValid() && (bQuick || bLarge)))
	{
		UE_LOG(LogTemp, Warning, TEXT("Peak: MotionBricks is off. In %s: quick model %d, small model %d, large model %d. Runtimes: card %d, processor %d."), *Folder, bQuick, bSmall, bLarge,
			Card.IsValid(), Processor.IsValid());
		return false;
	}
	File = bCard ? (bSmall ? Small : Large) : bQuick ? Quick : Large;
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
			Self->Thread = FRunnableThread::Create(Self, TEXT("PeakBricks"), 0, TPri_BelowNormal); // a movement may come a little later, a frame may not
		});
	});
}

bool FPeakBricks::Build()
{
	if (bCard)
	{
		INNERuntimeGPU* const Runtime = Card.Get();
		const TSharedPtr<UE::NNE::IModelGPU> Made = Runtime ? Runtime->CreateModelGPU(Data) : nullptr;
		Model = Made ? Made->CreateModelInstanceGPU() : nullptr;
	}
	else
	{
		INNERuntimeCPU* const Runtime = Processor.Get();
		const TSharedPtr<UE::NNE::IModelCPU> Made = Runtime ? Runtime->CreateModelCPU(Data) : nullptr;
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
	UE_LOG(LogTemp, Display, TEXT("Peak: MotionBricks is ready on the %s after %.1f s with %s."), bCard ? TEXT("graphics card") : TEXT("processor"),
		FPlatformTime::Seconds() - Began, *FPaths::GetCleanFilename(File));
	bReady = true;
	int Solved = 0;
	double Took = 0.0, Longest = 0.0;
	while (!bStopping)
	{
		BrickQueue::Asked Next;
		bool bNext = false;
		{
			FScopeLock Guard(&Lock);
			bNext = Waiting.Take(Next);
			if (bNext)
			{
				Now = Next.Number;
				bForgetsNow = false;
			}
		}
		if (!bNext)
		{
			Wake->Wait(200);
			continue;
		}
		const std::shared_ptr<BrickAnswer> Answer = std::make_shared<BrickAnswer>();
		const double Starts = FPlatformTime::Seconds();
		const bool bGood = Solve(*Next.Question, *Answer);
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
			const double Ready = FPlatformTime::Seconds();
			++Counted.Made;
			Counted.Late += Next.Question->Within > 0.0 && Ready > Next.Ends;
			Counted.Longest = FMath::Max(Counted.Longest, Ready - Next.Ends + Next.Question->Within);
			if (!bGood)
			{
				Answer->Tokens = 0; // which nobody takes for a movement
			}
			Done.Add(Next.Number, Answer);
			// Whoever asked may be gone.
			for (auto Old = Done.CreateIterator(); Old; ++Old)
			{
				if (Old->Key < Next.Number - 100)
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
	int Number = 0;
	{
		FScopeLock Guard(&Lock);
		int Out = 0;
		if (!Waiting.Put(Last + 1, Question, FPlatformTime::Seconds(), Out))
		{
			++Counted.Refused;
			return -1;
		}
		Number = ++Last;
		if (Out > 0)
		{
			++Counted.Unseen;
			Done.Add(Out, std::make_shared<BrickAnswer>());
		}
	}
	Wake->Trigger();
	return Number;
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
	Waiting.Forget(Number);
	Done.Remove(Number);
	bForgetsNow |= Now == Number;
}

void FPeakBricks::Note(bool bMoved, double DeltaSeconds)
{
	const double Time = FPlatformTime::Seconds();
	FCounted Was;
	double Lasted = 0.0;
	{
		FScopeLock Guard(&Lock);
		(bMoved ? Counted.Moved : Counted.Alone) += DeltaSeconds;
		CountedFrom = CountedFrom > 0.0 ? CountedFrom : Time;
		Lasted = Time - CountedFrom;
		if (Lasted < PeakBricks::ReportsEvery)
		{
			return;
		}
		Was = Counted;
		Counted = FCounted();
		CountedFrom = Time;
	}
	const double Men = Was.Moved + Was.Alone;
	UE_LOG(LogTemp, Display, TEXT("Peak: MotionBricks in %.0f s: %.1f men, %.1f %% of their time moved by it, %d movements, %d late, longest wait %.0f ms, %d refused, %d unseen sent away."),
		Lasted, Men / Lasted, 100.0 * Was.Moved / FMath::Max(Men, 0.001), Was.Made, Was.Late, Was.Longest * 1000.0, Was.Refused, Was.Unseen);
}
