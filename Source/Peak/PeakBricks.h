#pragma once

#include "CoreMinimal.h"
#include "Core/BrickQueue.h"
#include "HAL/CriticalSection.h"
#include "HAL/Runnable.h"
#include <atomic>

class FEvent;
class FRunnableThread;
class INNERuntimeCPU;
class INNERuntimeGPU;
class UNNEModelData;
namespace UE::NNE
{
class IModelInstanceRunSync;
}

/**
 * Runs NVIDIA's motion model MotionBricks for the invaders, see Core/Bricks.h, on its own thread, on the processor.
 * The model is a file beside the game and not in the repository, see Content/Motion/README.md. Without it, or on a
 * computer that can't run it, nobody asks and the invaders move by their takes.
 */
class FPeakBricks final : public PeakCore::BrickEngine, public FRunnable
{
public:
	/** Starts it at the first call, which has to come from the game thread. Null until it is ready. */
	static FPeakBricks* Get();
	virtual ~FPeakBricks() override;

	virtual int Ask(const PeakCore::BrickAsk& Question) override;
	virtual std::shared_ptr<const PeakCore::BrickAnswer> Answered(int Number) override;
	virtual void Forget(int Number) override;

	/** One frame of one man: whether the model moves him. Every half minute the log says how it went. */
	void Note(bool bMoved, double DeltaSeconds);

	virtual uint32 Run() override;
	virtual void Stop() override;

private:
	FPeakBricks();
	/** Which file there is, and whether the graphics card shall do it. */
	bool Choose();
	void Read();
	bool Build();
	bool Solve(PeakCore::BrickAsk& Question, PeakCore::BrickAnswer& Answer);

	FString File;
	bool bCard = false;
	UNNEModelData* Data = nullptr; // rooted while the model is built
	TWeakInterfacePtr<INNERuntimeGPU> Card;
	TWeakInterfacePtr<INNERuntimeCPU> Processor;
	TSharedPtr<UE::NNE::IModelInstanceRunSync> Model;

	FCriticalSection Lock; // for the lists and what is counted
	PeakCore::BrickQueue Waiting;
	TMap<int, std::shared_ptr<const PeakCore::BrickAnswer>> Done;
	int Last = 0, Now = 0; // the number given last and the one being solved
	bool bForgetsNow = false;

	struct FCounted
	{
		int Made = 0, Late = 0, Refused = 0, Unseen = 0; // answers, those after his last movement had ended, no room, sent away for others
		double Longest = 0.0;                            // seconds from the question to the answer
		double Moved = 0.0, Alone = 0.0;                 // seconds of all men together
	};
	FCounted Counted;
	double CountedFrom = 0.0;

	FEvent* Wake = nullptr;
	FRunnableThread* Thread = nullptr;
	std::atomic<bool> bReady{false};
	std::atomic<bool> bStopping{false};
};
