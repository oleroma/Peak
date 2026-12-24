#include "PeakPadReader.h"

#include "HAL/PlatformProcess.h"
#include "HAL/RunnableThread.h"
#include "Misc/ScopeLock.h"

#if PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
#include "Windows/AllowWindowsPlatformTypes.h"
THIRD_PARTY_INCLUDES_START
#include <hidsdi.h>
#include <SetupAPI.h>
THIRD_PARTY_INCLUDES_END
#endif

using namespace PeakCore;

FPeakPadReader::FPeakPadReader()
{
#if PLATFORM_WINDOWS
	Thread = FRunnableThread::Create(this, TEXT("PeakPadReader"), 0, TPri_AboveNormal);
#endif
}

FPeakPadReader::~FPeakPadReader()
{
	if (Thread)
	{
		Thread->Kill(true);
		delete Thread;
	}
}

FString FPeakPadReader::GetDeviceName() const
{
	FScopeLock Guard(&Lock);
	return DeviceName;
}

void FPeakPadReader::Drain(TArray<FPadSample>& Out)
{
	Out.Reset();
	FScopeLock Guard(&Lock);
	Swap(Out, Samples);
}

void FPeakPadReader::Push(const FPadSample& Sample)
{
	constexpr int32 MaxQueued = 512; // two seconds, in case the game stalls
	FScopeLock Guard(&Lock);
	if (Samples.Num() >= MaxQueued)
	{
		Samples.RemoveAt(0, MaxQueued / 4);
	}
	Samples.Add(Sample);
}

#if PLATFORM_WINDOWS

namespace PeakPad
{
constexpr uint16 Sony = 0x054C;
constexpr uint16 DualSense = 0x0CE6;
constexpr uint16 DualSenseEdge = 0x0DF2;
constexpr uint16 DualShock4First = 0x05C4;
constexpr uint16 DualShock4Second = 0x09CC;
constexpr uint16 DualShock4Dongle = 0x0BA0;

/** Opens the first supported pad. Returns INVALID_HANDLE_VALUE when there is none. */
static HANDLE OpenFirst(PadModel& OutModel, uint16& OutProduct)
{
	GUID HidGuid;
	HidD_GetHidGuid(&HidGuid);
	const HDEVINFO Devices = SetupDiGetClassDevsW(&HidGuid, nullptr, nullptr, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
	if (Devices == INVALID_HANDLE_VALUE)
	{
		return INVALID_HANDLE_VALUE;
	}
	HANDLE Result = INVALID_HANDLE_VALUE;
	SP_DEVICE_INTERFACE_DATA Interface;
	Interface.cbSize = sizeof(Interface);
	for (DWORD Index = 0; Result == INVALID_HANDLE_VALUE
		&& SetupDiEnumDeviceInterfaces(Devices, nullptr, &HidGuid, Index, &Interface); ++Index)
	{
		DWORD Size = 0;
		SetupDiGetDeviceInterfaceDetailW(Devices, &Interface, nullptr, 0, &Size, nullptr);
		if (Size < sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W))
		{
			continue;
		}
		TArray<uint8> Storage;
		Storage.SetNumZeroed(static_cast<int32>(Size));
		SP_DEVICE_INTERFACE_DETAIL_DATA_W* Detail = reinterpret_cast<SP_DEVICE_INTERFACE_DETAIL_DATA_W*>(Storage.GetData());
		Detail->cbSize = sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W);
		if (!SetupDiGetDeviceInterfaceDetailW(Devices, &Interface, Detail, Size, nullptr, nullptr))
		{
			continue;
		}
		HANDLE Device = CreateFileW(Detail->DevicePath, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
			nullptr, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, nullptr);
		if (Device == INVALID_HANDLE_VALUE)
		{
			continue;
		}
		HIDD_ATTRIBUTES Attributes;
		Attributes.Size = sizeof(Attributes);
		if (HidD_GetAttributes(Device, &Attributes) && Attributes.VendorID == Sony)
		{
			OutProduct = Attributes.ProductID;
			if (OutProduct == DualSense || OutProduct == DualSenseEdge)
			{
				OutModel = PadModel::DualSense;
				Result = Device;
			}
			else if (OutProduct == DualShock4First || OutProduct == DualShock4Second || OutProduct == DualShock4Dongle)
			{
				OutModel = PadModel::DualShock4;
				Result = Device;
			}
		}
		if (Result != Device)
		{
			CloseHandle(Device);
		}
	}
	SetupDiDestroyDeviceInfoList(Devices);
	return Result;
}
}

uint32 FPeakPadReader::Run()
{
	while (!bStopping)
	{
		PadModel Model = PadModel::DualSense;
		uint16 ProductId = 0;
		const HANDLE Device = PeakPad::OpenFirst(Model, ProductId);
		if (Device != INVALID_HANDLE_VALUE)
		{
			ReadDevice(Device, Model, ProductId);
			CloseHandle(Device);
			bConnected = false;
			FScopeLock Guard(&Lock);
			DeviceName.Reset();
		}
		for (int32 Wait = 0; Wait < 10 && !bStopping; ++Wait)
		{
			FPlatformProcess::Sleep(0.1f);
		}
	}
	return 0;
}

void FPeakPadReader::ReadDevice(void* Device, PadModel Model, uint16 ProductId)
{
	HIDP_CAPS Caps;
	FMemory::Memzero(Caps);
	PHIDP_PREPARSED_DATA Parsed = nullptr;
	if (!HidD_GetPreparsedData(Device, &Parsed))
	{
		return;
	}
	const bool bCapsRead = HidP_GetCaps(Parsed, &Caps) == HIDP_STATUS_SUCCESS;
	HidD_FreePreparsedData(Parsed);
	constexpr USAGE GenericDesktop = 1, GamePad = 5;
	if (!bCapsRead || Caps.UsagePage != GenericDesktop || Caps.Usage != GamePad || Caps.InputReportByteLength == 0)
	{
		return;
	}
	const bool bBluetooth = Caps.InputReportByteLength >= 78;

	// Asking for the calibration also makes a Bluetooth pad start sending its motion sensors.
	const bool bFourBluetooth = Model == PadModel::DualShock4 && bBluetooth;
	PadCalibration Calibration;
	TArray<uint8> Feature;
	Feature.SetNumZeroed(FMath::Max<int32>(Caps.FeatureReportByteLength, 64));
	const uint8 CalibrationReport = Model == PadModel::DualShock4 && !bBluetooth ? 0x02 : 0x05;
	for (int32 Attempt = 0; Attempt < 3; ++Attempt)
	{
		Feature[0] = CalibrationReport;
		if (HidD_GetFeature(Device, Feature.GetData(), static_cast<ULONG>(Feature.Num())) && Feature[0] == CalibrationReport)
		{
			Calibration = PadCalibration::FromReport(Feature.GetData(), static_cast<size_t>(Feature.Num()), bFourBluetooth);
			break;
		}
	}

	const HANDLE Event = CreateEventW(nullptr, 1, 0, nullptr);
	if (!Event)
	{
		return;
	}
	TArray<uint8> Report;
	Report.SetNumZeroed(Caps.InputReportByteLength);
	bool bHasTicks = false;
	uint32 LastTicks = 0;
	double LastReport = FPlatformTime::Seconds();
	while (!bStopping)
	{
		OVERLAPPED Pending;
		FMemory::Memzero(Pending);
		Pending.hEvent = Event;
		ResetEvent(Event);
		DWORD Received = 0;
		if (!ReadFile(Device, Report.GetData(), static_cast<DWORD>(Report.Num()), nullptr, &Pending)
			&& GetLastError() != ERROR_IO_PENDING)
		{
			break; // unplugged
		}
		if (WaitForSingleObject(Event, 200) != WAIT_OBJECT_0)
		{
			// The driver may still write into Report until the cancelled read has completed.
			CancelIoEx(Device, &Pending);
		}
		const bool bRead = GetOverlappedResult(Device, &Pending, &Received, 1) != 0;
		if (!bRead && GetLastError() != ERROR_OPERATION_ABORTED)
		{
			break;
		}

		FPadSample Sample;
		const double Now = FPlatformTime::Seconds();
		if (bRead && ParsePadReport(Model, Calibration, Report.GetData(), static_cast<size_t>(Received), Sample.State))
		{
			LastReport = Now;
			if (bHasTicks)
			{
				Sample.DeltaSeconds = FMath::Min(SensorSeconds(Model, LastTicks, Sample.State.SensorTicks), 0.1);
			}
			bHasTicks = true;
			LastTicks = Sample.State.SensorTicks;
			if (!bConnected)
			{
				FScopeLock Guard(&Lock);
				DeviceName = ProductId == PeakPad::DualSenseEdge ? TEXT("DualSense Edge")
					: Model == PadModel::DualSense ? TEXT("DualSense") : TEXT("DualShock 4");
				DeviceName += bBluetooth ? TEXT(" (Bluetooth)") : TEXT(" (USB)");
				bConnected = true;
			}
			Push(Sample);
		}
		else if (Now - LastReport > 2.0)
		{
			break;
		}
	}
	CloseHandle(Event);
}

#include "Windows/HideWindowsPlatformTypes.h"

#else

uint32 FPeakPadReader::Run() { return 0; }
void FPeakPadReader::ReadDevice(void*, PadModel, uint16) {}

#endif
