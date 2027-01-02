#pragma once

#include "Components/PoseableMeshComponent.h"
#include "Core/HandSwap.h"
#include "CoreMinimal.h"
#include "PeakPerson.generated.h"

class UStaticMeshComponent;

/** A real, skinned person. It has no animation of its own: every bone goes where PosePerson puts it, which follows the same
	placements as the generated pieces, so what is drawn stays what can be hit. */
UCLASS()
class UPeakPerson : public UPoseableMeshComponent
{
	GENERATED_BODY()

public:
	/** Puts the imported person on a character in place of its generated pieces. Null, and nothing changes, when there is none.
		Look says which of the guards it is, and comes back as the one that was found. */
	static UPeakPerson* Wear(AActor& Owner, PeakCore::Attire Outfit, int32& Look, const TArray<TObjectPtr<UStaticMeshComponent>>& Pieces);

	/** Frame is the body's in the world, Grip what the hand in front does at the gun: the left one, or the right one of somebody left-handed. Without arms the player does not see their own empty hands.
		Nearer is PeakCore::NearDrawing::Share for the arms, about the eye in the same frame. */
	void Follow(const FTransform& Frame, const PeakCore::HeldBody& Body, PeakCore::LeftGrip Grip, double DeltaSeconds, bool bArms, const FVector& Eye, double Nearer);

	/** The bones as they are drawn now, or null before the first frame. */
	const PeakCore::PersonPose* DrawnBones() const { return bPlaced ? &Drawn : nullptr; }

	/** The engine's own tick asks for this a second time every frame. It still chooses the level of detail, but the bones only change in Follow. */
	virtual void RefreshBoneTransforms(FActorComponentTickFunction* TickFunction = nullptr) override;

	/** Round the bones as they are drawn: whoever is shot while running slides metres away from where the actor stops. */
	virtual FBoxSphereBounds CalcBounds(const FTransform& LocalToWorld) const override;

private:
	bool FindBones(const std::array<PeakCore::ShapeFrame, PeakCore::PersonBones::Count>& Bind); // where the bones of the mesh are at rest

	struct FBone
	{
		int32 Parent = INDEX_NONE;
		int32 Ours = INDEX_NONE;            // in PeakCore::PersonBones, or none for what an importer adds
		FTransform Local;                   // in the reference pose, for bones that are not ours
		FMatrix FromBind = FMatrix::Identity; // the reference pose seen from our bind pose
	};
	TArray<FBone> Bones; // in the order of the mesh
	TArray<FTransform> Placed;
	TArray<FTransform> Wanted;    // like BoneSpaceTransforms, before it is known whether anything moved
	int32 SentLevel = INDEX_NONE; // level of detail that the bones were last worked out for
	PeakCore::LeftHandWork LeftHand;
	PeakCore::PersonPose Drawn;
	bool bPlaced = false;
};
