// The body shapes of Core/BodyShape.h as engine meshes: made when first asked for, then shared by everybody.
#pragma once

#include "Core/BodyShape.h"
#include "CoreMinimal.h"

class UStaticMesh;

namespace Peak
{
UStaticMesh* BodyMesh(PeakCore::BodyPiece Piece);
/** What a material slot of that mesh is made of, as a number of PeakCore::BodyFabric. */
int32 FabricOf(PeakCore::BodyPiece Piece, int32 Slot);
}
