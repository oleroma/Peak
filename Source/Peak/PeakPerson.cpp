#include "PeakPerson.h"

#include "Components/StaticMeshComponent.h"
#include "Core/Outline.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/Actor.h"
#include "PeakAssets.h"
#include "PeakTypes.h"
#include "ReferenceSkeleton.h"

using namespace PeakCore;

DEFINE_LOG_CATEGORY_STATIC(LogPeakPerson, Log, All);

namespace PeakPersonDetail
{
FMatrix ToMatrix(const PersonBone& Bone)
{
	// Only limbs are stretched, and only along themselves.
	return FMatrix(Peak::ToUnreal(Bone.At.X), Peak::ToUnreal(Bone.At.Y), Peak::ToUnreal(Bone.At.Z) * Bone.Stretch, Peak::ToUnreal(Bone.At.Origin));
}

// In the order of OutlineData::Guard.
constexpr const TCHAR* Guards[] = {TEXT("People/SoldierOlive"), TEXT("People/SoldierBlack"), TEXT("People/SoldierTan"), TEXT("People/SoldierGrey"), TEXT("People/SoldierBrown"),
	// the men before them
	TEXT("People/ManTan"), TEXT("People/ManBlack"), TEXT("People/ManGreen"), TEXT("People/ManGrey"), TEXT("People/ManCap"),
	// the older ones
	TEXT("People/Crew"), TEXT("People/CrewDark"), TEXT("People/CrewCamo"), TEXT("People/CrewHeavy"), TEXT("People/CrewBrown")};
static_assert(UE_ARRAY_COUNT(Guards) == 3 * OutlineData::GuardLooks, "every guard needs an outline");

const TCHAR* IdOf(Attire Outfit, int32 Look)
{
	switch (Outfit)
	{
	case Attire::Player: return TEXT("People/PlayerArms");
	case Attire::Crew: return Guards[Look];
	case Attire::GuestLongHair: return TEXT("People/GuestWoman");
	default: return TEXT("People/GuestMan");
	}
}
}

UPeakPerson* UPeakPerson::Wear(AActor& Owner, Attire Outfit, int32& Look, const TArray<TObjectPtr<UStaticMeshComponent>>& Pieces)
{
	USkeletalMesh* Mesh = PeakAssets::Person(PeakPersonDetail::IdOf(Outfit, Look));
	while (!Mesh && Outfit == Attire::Crew && Look < 2 * OutlineData::GuardLooks)
	{
		Look += OutlineData::GuardLooks; // these are not imported yet, but the ones before them may be
		Mesh = PeakAssets::Person(PeakPersonDetail::IdOf(Outfit, Look));
	}
	if (!Mesh && Look != 0)
	{
		Look = 0; // not imported yet
		Mesh = PeakAssets::Person(PeakPersonDetail::IdOf(Outfit, Look));
	}
	if (!Mesh)
	{
		return nullptr;
	}
	UPeakPerson* Person = NewObject<UPeakPerson>(&Owner);
	Person->SetupAttachment(Owner.GetRootComponent());
	Person->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Person->SetGenerateOverlapEvents(false);
	Person->SetCanEverAffectNavigation(false);
	Person->SetSkinnedAssetAndUpdate(Mesh);
	if (!Person->FindBones(RestOf(Outfit, Look)))
	{
		UE_LOG(LogPeakPerson, Warning, TEXT("%s does not have the bones of PersonRig.h, the generated shapes are drawn instead"), *Mesh->GetName());
		Person->DestroyComponent();
		return nullptr;
	}
	Person->RegisterComponent();
	for (int32 Index = 0; Index < Pieces.Num(); ++Index)
	{
		// The player's model has no head and trunk, because the camera is in there. Their shadow still needs them.
		const BodyPiece Piece = static_cast<BodyPiece>(Index);
		if (Outfit != Attire::Player || (Piece != BodyPiece::Head && Piece != BodyPiece::Torso))
		{
			Pieces[Index]->SetCastHiddenShadow(false);
			Pieces[Index]->SetVisibility(false);
			Pieces[Index]->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform); // or every step of the capsule would move them too
		}
	}
	return Person;
}

bool UPeakPerson::FindBones(const std::array<ShapeFrame, PersonBones::Count>& Bind)
{
	const FReferenceSkeleton& Skeleton = GetSkinnedAsset()->GetRefSkeleton();
	const TArray<FTransform>& Rest = Skeleton.GetRefBonePose();
	TArray<FTransform> InMesh;
	int32 Found = 0;
	for (int32 Index = 0; Index < Skeleton.GetNum(); ++Index)
	{
		FBone Bone;
		Bone.Parent = Skeleton.GetParentIndex(Index);
		Bone.Local = Rest[Index];
		InMesh.Add(Bone.Parent == INDEX_NONE ? Rest[Index] : Rest[Index] * InMesh[Bone.Parent]);
		for (int32 Ours = 0; Ours < PersonBones::Count; ++Ours)
		{
			if (Skeleton.GetBoneName(Index) == FName(PersonBones::Name(Ours)))
			{
				Bone.Ours = Ours;
				Bone.FromBind = InMesh[Index].ToMatrixWithScale() * PeakPersonDetail::ToMatrix({Bind[Ours], 1.0}).Inverse();
				Found += Ours < PersonBones::Belly ? 1 : 0; // a mesh may do without the late ones
			}
		}
		Bones.Add(Bone);
	}
	Placed.SetNum(Bones.Num());
	Wanted.SetNum(Bones.Num());
	return Found == PersonBones::Belly;
}

void UPeakPerson::RefreshBoneTransforms(FActorComponentTickFunction* TickFunction)
{
	if (!TickFunction)
	{
		Super::RefreshBoneTransforms(TickFunction);
	}
}

FBoxSphereBounds UPeakPerson::CalcBounds(const FTransform& LocalToWorld) const
{
	if (SentLevel == INDEX_NONE)
	{
		return Super::CalcBounds(LocalToWorld);
	}
	FBox Round(ForceInit);
	for (const FTransform& Bone : Placed)
	{
		Round += Bone.GetLocation();
	}
	constexpr double Flesh = 40.0; // cm from a bone to the furthest cloth, bag or finger
	return FBoxSphereBounds(Round.ExpandBy(Flesh)).TransformBy(LocalToWorld);
}

void UPeakPerson::Follow(const FTransform& Frame, const HeldBody& Body, LeftGrip Grip, double DeltaSeconds, bool bArms, const FVector& Eye, double Nearer)
{
	LeftHand.Step(Grip, DeltaSeconds);
	SetWorldTransform(Frame);
	Drawn = PosePerson(Body, LeftHand);
	bPlaced = true;
	if (BoneSpaceTransforms.Num() != Bones.Num())
	{
		return; // not registered yet
	}
	const int32 Level = GetPredictedLODLevel(); // each works out only the bones it needs
	bool bMoved = Level != SentLevel;
	const auto Set = [this, &bMoved](int32 Index, const FTransform& Local)
	{
		Wanted[Index] = Local;
		bMoved = bMoved || !Local.Equals(BoneSpaceTransforms[Index], 1.0e-5);
	};
	for (int32 Index = 0; Index < Bones.Num(); ++Index)
	{
		const FBone& Bone = Bones[Index];
		const FTransform Parent = Bone.Parent == INDEX_NONE ? FTransform::Identity : Placed[Bone.Parent];
		if (Bone.Ours == INDEX_NONE)
		{
			Placed[Index] = Bone.Local * Parent;
			Set(Index, Bone.Local);
			continue;
		}
		Placed[Index] = FTransform(Bone.FromBind * PeakPersonDetail::ToMatrix(Drawn[Bone.Ours]));
		if (!bArms && PersonBones::OfArm(Bone.Ours))
		{
			Placed[Index].SetScale3D(FVector(0.001));
		}
		else if (Nearer < 1.0 && PersonBones::OfArm(Bone.Ours))
		{
			// Skin that belongs half to the body still stays on its line of sight.
			Placed[Index].SetLocation(FMath::Lerp(Eye, Placed[Index].GetLocation(), Nearer));
			Placed[Index].SetScale3D(Placed[Index].GetScale3D() * Nearer);
		}
		Set(Index, Placed[Index].GetRelativeTransform(Parent));
	}
	if (!bMoved)
	{
		return; // the dead lie still
	}
	for (int32 Index = 0; Index < Bones.Num(); ++Index)
	{
		BoneSpaceTransforms[Index] = Wanted[Index];
	}
	SentLevel = Level;
	RefreshBoneTransforms();
	UpdateBounds();
	MarkRenderTransformDirty();
}
