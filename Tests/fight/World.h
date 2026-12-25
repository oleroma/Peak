#pragma once
#include "PeakCharacter.h"
#include "PeakGameMode.h"

namespace Fight
{
/** Every stretch of every bullet, as PeakBallistics.cpp steps them. */
void OnBulletFlies(APeakCharacter& Shooter, const FVector& From, const FVector& To);
}
