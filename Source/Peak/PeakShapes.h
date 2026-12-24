// Turns the generated guns and people of Core into static meshes. Each kind is built once and then shared by everyone.
#pragma once

#include "CoreMinimal.h"
#include "Core/BodyModels.h"

class UStaticMesh;

struct FPeakShape
{
	UStaticMesh* Model = nullptr; // rooted, so it stays until the game ends
	TArray<int32> Finishes;       // which finish each material slot of the model takes
};

namespace PeakShapes
{
/** Null when the engine could not build it. Then the caller draws boxes. */
const FPeakShape* Weapon(PeakCore::WeaponId Id);
const FPeakShape* Body(PeakCore::BodyPiece Piece, PeakCore::Attire Dress, PeakCore::HandShape Hand);

/** Builds everything at once, so that nothing has to be built in the middle of a fight. False if any of it failed. */
bool BuildAll();
}
