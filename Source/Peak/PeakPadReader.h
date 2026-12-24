#pragma once

#include "CoreMinimal.h"
#include "Core/PadReports.h"
#include "HAL/CriticalSection.h"
#include "HAL/Runnable.h"
#include <atomic>

class FRunnableThread;

struct FPadSample
{
	PeakCore::PadState State;
	double DeltaSeconds = 0.0;
};

/**
 * Reads a DualSense or DualShock 4 on its own thread, straight from the Windows HID driver.
 * Unreal does not deliver these motion sensors on Windows, and at the pad's full rate of 250 reports
 * a second no motion is lost between frames.
 */
class FPeakPadReader : public FRunnable
{
public:
	FPeakPadReader();
	virtual ~FPeakPadReader() override;

	bool IsConnected() const { return bConnected; }
	FString GetDeviceName() const;

	/** Moves out every sample since the last call, oldest first. */
	void Drain(TArray<FPadSample>& Out);

	virtual uint32 Run() override;
	virtual void Stop() override { bStopping = true; }

private:
	void ReadDevice(void* Device, PeakCore::PadModel Model, uint16 ProductId);
	void Push(const FPadSample& Sample);

	FRunnableThread* Thread = nullptr;
	std::atomic<bool> bStopping{false};
	std::atomic<bool> bConnected{false};
	mutable FCriticalSection Lock;
	TArray<FPadSample> Samples;
	FString DeviceName;
};
