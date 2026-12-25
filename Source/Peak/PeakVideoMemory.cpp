// A file of its own, because the headers of Windows turn words like "near" and "far" into nothing.
#include "PeakVideoMemory.h"

#if PLATFORM_WINDOWS
#include "Windows/AllowWindowsPlatformTypes.h"
THIRD_PARTY_INCLUDES_START
#include <dxgi1_4.h>
THIRD_PARTY_INCLUDES_END
#include "Windows/HideWindowsPlatformTypes.h"
#endif

Peak::FVideoMemory Peak::VideoMemory()
{
	FVideoMemory Found;
#if PLATFORM_WINDOWS
	IDXGIFactory1* Factory = nullptr;
	if (FAILED(CreateDXGIFactory1(__uuidof(IDXGIFactory1), reinterpret_cast<void**>(&Factory))))
	{
		return Found;
	}
	IDXGIAdapter1* Adapter = nullptr;
	for (uint32 Index = 0; SUCCEEDED(Factory->EnumAdapters1(Index, &Adapter)); ++Index)
	{
		IDXGIAdapter3* Card = nullptr;
		if (SUCCEEDED(Adapter->QueryInterface(__uuidof(IDXGIAdapter3), reinterpret_cast<void**>(&Card))))
		{
			constexpr double Megabyte = 1024.0 * 1024.0;
			DXGI_QUERY_VIDEO_MEMORY_INFO Info = {};
			// With two cards in the PC, the game draws with the one where it holds more.
			if (SUCCEEDED(Card->QueryVideoMemoryInfo(0, DXGI_MEMORY_SEGMENT_GROUP_LOCAL, &Info)) && static_cast<double>(Info.CurrentUsage) / Megabyte > Found.Used)
			{
				Found.Used = static_cast<double>(Info.CurrentUsage) / Megabyte;
				Found.Allowed = static_cast<double>(Info.Budget) / Megabyte;
			}
			Card->Release();
		}
		Adapter->Release();
	}
	Factory->Release();
#endif
	return Found;
}
