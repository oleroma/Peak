#pragma once
#include "StandIn.h"
#include "Core/CityLayout.h"
#include "Core/LowWalls.h"

namespace Peak
{
inline FVector ToUnreal(const PeakCore::Vec3& V) { return FVector(V.x, V.y, V.z); }
inline PeakCore::Vec3 ToCore(const FVector& V) { return PeakCore::Vec3(V.X, V.Y, V.Z); }
}
