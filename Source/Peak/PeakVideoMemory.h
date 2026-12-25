#pragma once

#include "CoreMinimal.h"

namespace Peak
{
/** Megabytes on the graphics card. Both are 0 when Windows does not say. */
struct FVideoMemory
{
	double Used = 0.0;    // what the game holds now
	double Allowed = 0.0; // what Windows lets it have. Beyond that things move to the memory of the PC, and frames stutter
};

FVideoMemory VideoMemory();
}
