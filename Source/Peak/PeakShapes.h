// Turns the generated guns and people of Core into static meshes. Each kind is built once and then shared by everyone.
#pragma once

#include "CoreMinimal.h"
#include "Core/BodyModels.h"
#include "Core/WeaponModels.h"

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

// With bOneSlot a mesh has a single material slot, so it is one draw call. The material has to be M_Gun: it finds the
// place on the gun in the texture coordinates (0: x and z, 1: y and the finish) and knows every finish itself.
// Without it there is a slot for each finish, in the order of Finishes and within the five of PeakCore::WeaponShapes.

const FPeakShape* WholeWeapon(PeakCore::WeaponId Id, bool bOneSlot);
/** What moves on its own, in the gun's frame. Ask PeakCore::GunHasPart first. */
const FPeakShape* WeaponPart(PeakCore::WeaponId Id, PeakCore::GunPart Part, bool bOneSlot);
/** A cartridge or its empty case, along x with the base at 0. */
const FPeakShape* Cartridge(PeakCore::WeaponId Id, bool bFired, bool bOneSlot);
/** The left hand around this gun's magazine, for PeakCore::LeftGrip::Magazine. Its finishes are body slots. */
const FPeakShape* MagazineHand(PeakCore::WeaponId Id, PeakCore::Attire Dress);
/** Look is the number of a PeakCore::LookOf. */
const FPeakShape* Body(PeakCore::BodyPiece Piece, PeakCore::Attire Dress, PeakCore::HandShape Hand, int32 Look = 0);

/** A square of 100 cm on x and z that looks along y. Its picture runs once along x and down along z. */
const FPeakShape* Card();

/** How many looks people in these clothes have. Behind the crew's masks only their build differs. */
int32 LooksOf(PeakCore::Attire Dress);

/** Builds everything at once, so that nothing has to be built in the middle of a fight. False if any of it failed. */
bool BuildAll();
}
