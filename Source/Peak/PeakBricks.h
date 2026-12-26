#pragma once

#include "CoreMinimal.h"
#include "Core/Bricks.h"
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
 * Runs NVIDIA's motion model MotionBricks for the invaders, see Core/Bricks.h, on its own thread and on the graphics card.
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

	virtual uint32 Run() override;
	virtual void Stop() override;

private:
	struct FAsked
	{
		int Number = 0;
		PeakCore::BrickAsk Question;
	};

	FPeakBricks();
	/** Which file there is, and whether the graphics card shall do it. */
	bool Choose();
	void Read();
	bool Build();
	bool Solve(PeakCore::BrickAsk& Question, PeakCore::BrickAnswer& Answer);

	FString File;
	bool bCard = true;
	UNNEModelData* Data = nullptr; // rooted while the model is built
	TWeakInterfacePtr<INNERuntimeGPU> Card;
	TWeakInterfacePtr<INNERuntimeCPU> Processor;
	TSharedPtr<UE::NNE::IModelInstanceRunSync> Model;

	FCriticalSection Lock; // for the two lists
	TArray<TSharedPtr<FAsked>> Waiting;
	TMap<int, std::shared_ptr<const PeakCore::BrickAnswer>> Done;
	int Last = 0, Now = 0; // the number given last and the one being solved
	bool bForgetsNow = false;

	FEvent* Wake = nullptr;
	FRunnableThread* Thread = nullptr;
	std::atomic<bool> bReady{false};
	std::atomic<bool> bStopping{false};
};
