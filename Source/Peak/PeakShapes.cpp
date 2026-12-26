#include "PeakShapes.h"

#include "Core/WeaponMotion.h"
#include "Engine/StaticMesh.h"
#include "MeshDescription.h"
#include "StaticMeshAttributes.h"
#include "StaticMeshResources.h"
#include "Templates/UniquePtr.h"
#include "UObject/Package.h"

DEFINE_LOG_CATEGORY_STATIC(LogPeakShapes, Log, All);

namespace PeakShapesDetail
{
FVector3f ToFloat(const PeakCore::Vec3& V)
{
	return FVector3f(static_cast<float>(V.x), static_cast<float>(V.y), static_cast<float>(V.z));
}

/** Null when any step fails. With one slot all sections share it, and the texture coordinates tell the finish. */
UStaticMesh* Build(const PeakCore::ShapeMesh& Source, bool bOneSlot)
{
	const int32 SectionCount = static_cast<int32>(Source.Sections.size());
	const int32 SlotCount = bOneSlot ? FMath::Min(SectionCount, 1) : SectionCount;
	if (SectionCount == 0)
	{
		return nullptr;
	}
	FMeshDescription Description;
	FStaticMeshAttributes Attributes(Description);
	Attributes.Register();
	const int32 VertexCount = static_cast<int32>(Source.Vertices.size());
	Description.ReserveNewVertices(VertexCount);
	Description.ReserveNewVertexInstances(VertexCount);
	Description.ReserveNewTriangles(Source.Triangles());

	TVertexAttributesRef<FVector3f> Positions = Attributes.GetVertexPositions();
	TVertexInstanceAttributesRef<FVector3f> Normals = Attributes.GetVertexInstanceNormals();
	TVertexInstanceAttributesRef<FVector3f> Tangents = Attributes.GetVertexInstanceTangents();
	TVertexInstanceAttributesRef<float> BinormalSigns = Attributes.GetVertexInstanceBinormalSigns();
	TVertexInstanceAttributesRef<FVector2f> Places = Attributes.GetVertexInstanceUVs();
	if (bOneSlot)
	{
		Places.SetNumChannels(2);
	}
	TPolygonGroupAttributesRef<FName> SlotNames = Attributes.GetPolygonGroupMaterialSlotNames();

	TArray<FVertexInstanceID> Instances;
	Instances.Reserve(VertexCount);
	for (const PeakCore::ShapeVertex& Point : Source.Vertices)
	{
		const FVertexID Vertex = Description.CreateVertex();
		Positions[Vertex] = ToFloat(Point.At);
		const FVertexInstanceID Instance = Description.CreateVertexInstance(Vertex);
		// The fast build computes no tangents. The materials have no texture that needs a certain one, so any will do.
		const PeakCore::Vec3 Across = std::fabs(Point.Normal.z) < 0.9 ? PeakCore::Vec3(0, 0, 1) : PeakCore::Vec3(1, 0, 0);
		Normals[Instance] = ToFloat(Point.Normal);
		Tangents[Instance] = ToFloat(PeakCore::Normalized(PeakCore::Cross(Across, Point.Normal)));
		BinormalSigns[Instance] = 1.0f;
		Places.Set(Instance, 0, FVector2f(static_cast<float>(Point.Nail), static_cast<float>(Point.Fold)));
		Instances.Add(Instance);
	}

	if (bOneSlot)
	{
		for (const PeakCore::ShapeSection& Section : Source.Sections)
		{
			for (const int Index : Section.Indices)
			{
				// No vertex belongs to two finishes, ShapeBuilder makes new ones for every solid.
				const PeakCore::Vec3& At = Source.Vertices[static_cast<size_t>(Index)].At;
				Places.Set(Instances[Index], 0, FVector2f(static_cast<float>(At.x), static_cast<float>(At.z)));
				Places.Set(Instances[Index], 1, FVector2f(static_cast<float>(At.y), static_cast<float>(Section.Slot)));
			}
		}
	}

	UStaticMesh* Model = NewObject<UStaticMesh>(GetTransientPackage(), NAME_None, RF_Transient);
	FPolygonGroupID Group;
	for (int32 Index = 0; Index < SectionCount; ++Index)
	{
		const PeakCore::ShapeSection& Section = Source.Sections[static_cast<size_t>(Index)];
		if (Index < SlotCount)
		{
			const FName SlotName(*FString::Printf(TEXT("Finish%d"), Section.Slot));
			Model->GetStaticMaterials().Add_GetRef(FStaticMaterial(nullptr, SlotName)).UVChannelData = FMeshUVChannelInfo(100.0f);
			Group = Description.CreatePolygonGroup();
			SlotNames[Group] = SlotName;
		}
		for (size_t Corner = 0; Corner + 2 < Section.Indices.size(); Corner += 3)
		{
			// Unreal's front faces run the other way around than Core's.
			const FVertexInstanceID Triangle[3] = {Instances[Section.Indices[Corner]], Instances[Section.Indices[Corner + 2]], Instances[Section.Indices[Corner + 1]]};
			Description.CreateTriangle(Group, MakeArrayView(Triangle, 3));
		}
	}

	Model->bGenerateMeshDistanceField = false;
	UStaticMesh::FBuildMeshDescriptionsParams Params;
	Params.bFastBuild = true; // the only way outside the editor, and it keeps the normals as they are
	Params.bMarkPackageDirty = false;
	Params.bBuildSimpleCollision = false;
	Params.bCommitMeshDescription = false;
	const TArray<const FMeshDescription*> Levels = {&Description};
	if (!Model->BuildFromMeshDescriptions(Levels, Params))
	{
		return nullptr;
	}
	FStaticMeshRenderData* Data = Model->GetRenderData();
	if (!Data || Data->LODResources.Num() == 0 || Data->LODResources[0].Sections.Num() != SlotCount)
	{
		return nullptr;
	}
	for (int32 Index = 0; Index < SlotCount; ++Index)
	{
		// Sections come out in the order of their groups. Outside the editor nothing else ties them to the slots.
		Data->LODResources[0].Sections[Index].MaterialIndex = Index;
	}
	return Model;
}

/** Remembers failures too, so that they are tried and reported once. */
template <typename MakeSource>
const FPeakShape* Find(int32 Key, const TCHAR* Kind, const MakeSource& Make, bool bOneSlot = false)
{
	static TMap<int32, TUniquePtr<FPeakShape>> Built;
	const TUniquePtr<FPeakShape>* Known = Built.Find(Key);
	if (!Known)
	{
		const PeakCore::ShapeMesh Source = Make();
		TUniquePtr<FPeakShape> Shape = MakeUnique<FPeakShape>();
		Shape->Model = Build(Source, bOneSlot);
		if (Shape->Model)
		{
			Shape->Model->AddToRoot();
			for (const PeakCore::ShapeSection& Section : Source.Sections)
			{
				Shape->Finishes.Add(Section.Slot);
			}
			if (bOneSlot)
			{
				Shape->Finishes.SetNum(1); // whatever it says, the material is M_Gun
			}
		}
		else
		{
			UE_LOG(LogPeakShapes, Warning, TEXT("Could not build %s %d, boxes are drawn instead"), Kind, Key);
		}
		Known = &Built.Add(Key, MoveTemp(Shape));
	}
	const FPeakShape* Result = Known->Get();
	return Result->Model ? Result : nullptr;
}

/** Every part and every finish comes from the same five models, so they are made once. */
const PeakCore::WeaponModels::GunModel& GunOf(PeakCore::WeaponId Id)
{
	using namespace PeakCore;
	static const WeaponModels::GunModel Guns[] = {MakeGunModel(WeaponId::M4A1), MakeGunModel(WeaponId::AKM), MakeGunModel(WeaponId::MP5A3), MakeGunModel(WeaponId::Glock17), MakeGunModel(WeaponId::M870)};
	return Guns[static_cast<int32>(Id)];
}

/** Sections of finishes that only M_Gun knows join those of the nearest of the usual five. */
PeakCore::ShapeMesh WithPlainFinishes(PeakCore::ShapeMesh Source)
{
	std::vector<PeakCore::ShapeSection> Merged;
	for (PeakCore::ShapeSection& Section : Source.Sections)
	{
		Section.Slot = PeakCore::PlainFinish(Section.Slot);
		PeakCore::ShapeSection* Same = nullptr;
		for (PeakCore::ShapeSection& Other : Merged)
		{
			if (Other.Slot == Section.Slot)
			{
				Same = &Other;
			}
		}
		if (Same)
		{
			Same->Indices.insert(Same->Indices.end(), Section.Indices.begin(), Section.Indices.end());
		}
		else
		{
			Merged.push_back(Section);
		}
	}
	Source.Sections = Merged;
	return Source;
}
}

const FPeakShape* PeakShapes::Card()
{
	const auto Make = []
	{
		const PeakCore::Vec3 Out(0, 1, 0);
		return PeakCore::ShapeMesh{{{{-50, 0, -50}, Out, 0, 1}, {{50, 0, -50}, Out, 1, 1}, {{50, 0, 50}, Out, 1, 0}, {{-50, 0, 50}, Out, 0, 0}}, {{0, {0, 2, 1, 0, 3, 2}}}};
	};
	return PeakShapesDetail::Find(900, TEXT("card"), Make);
}

const FPeakShape* PeakShapes::Weapon(PeakCore::WeaponId Id)
{
	return PeakShapesDetail::Find(static_cast<int32>(Id), TEXT("weapon"), [Id] { return PeakShapesDetail::GunOf(Id).Whole; });
}

const FPeakShape* PeakShapes::WholeWeapon(PeakCore::WeaponId Id, bool bOneSlot)
{
	return bOneSlot ? PeakShapesDetail::Find(100 + static_cast<int32>(Id), TEXT("whole weapon"), [Id] { return PeakShapesDetail::GunOf(Id).Whole; }, true) : Weapon(Id);
}

const FPeakShape* PeakShapes::WeaponPart(PeakCore::WeaponId Id, PeakCore::GunPart Part, bool bOneSlot)
{
	const int32 Key = 200 + static_cast<int32>(Id) * PeakCore::GunPartCount + static_cast<int32>(Part) + (bOneSlot ? 50 : 0);
	return PeakShapesDetail::Find(Key, TEXT("weapon part"), [Id, Part, bOneSlot]
	{
		const PeakCore::ShapeMesh& Source = PeakShapesDetail::GunOf(Id).Parts[static_cast<int32>(Part)];
		return bOneSlot ? Source : PeakShapesDetail::WithPlainFinishes(Source);
	}, bOneSlot);
}

const FPeakShape* PeakShapes::Cartridge(PeakCore::WeaponId Id, bool bFired, bool bOneSlot)
{
	const int32 Key = 300 + static_cast<int32>(Id) + (bFired ? 10 : 0) + (bOneSlot ? 50 : 0);
	return PeakShapesDetail::Find(Key, TEXT("cartridge"), [Id, bFired, bOneSlot]
	{
		const PeakCore::ShapeMesh Source = PeakCore::MakeCartridgeModel(Id, bFired);
		return bOneSlot ? Source : PeakShapesDetail::WithPlainFinishes(Source);
	}, bOneSlot);
}

const FPeakShape* PeakShapes::MagazineHand(PeakCore::WeaponId Id, PeakCore::Attire Dress)
{
	using namespace PeakCore;
	const Attire Kind = Dress == Attire::Crew || Dress == Attire::Player ? Dress : Attire::Guest;
	return PeakShapesDetail::Find(400 + static_cast<int32>(Id) + 10 * static_cast<int32>(Kind), TEXT("magazine hand"), [Id, Kind] { return MakeMagazineHand(Id, Kind); });
}

int32 PeakShapes::LooksOf(PeakCore::Attire Dress)
{
	return Dress == PeakCore::Attire::Player ? 1 : Dress == PeakCore::Attire::Crew ? 3 : PeakCore::LookCount;
}

const FPeakShape* PeakShapes::Body(PeakCore::BodyPiece Piece, PeakCore::Attire Dress, PeakCore::HandShape Hand, int32 Look)
{
	using namespace PeakCore;
	const bool bHand = Piece == BodyPiece::LeftHand || Piece == BodyPiece::RightHand;
	// Guests and the player differ in their hair and their hands only.
	const bool bOwnKind = Dress == Attire::Crew || (bHand && Dress == Attire::Player) || (Piece == BodyPiece::Head && Dress == Attire::GuestLongHair);
	const Attire Kind = bOwnKind ? Dress : Attire::Guest;
	const HandShape Shape = bHand ? Hand : HandShape::Relaxed;
	const bool bEnds = bHand || Piece == BodyPiece::LeftFoot || Piece == BodyPiece::RightFoot || (Piece == BodyPiece::Head && Dress == Attire::Crew);
	const int32 Same = bEnds ? 0 : Look; // hands, shoes and masks are the same on everybody
	const int32 Key = 1000 + static_cast<int32>(Piece) + 100 * static_cast<int32>(Kind) + 1000 * static_cast<int32>(Shape) + 10000 * Same;
	return PeakShapesDetail::Find(Key, TEXT("body piece"), [Piece, Kind, Shape, Same] { return MakeBodyModel(Piece, Kind, Shape, LookOf(Same)); });
}

bool PeakShapes::BuildAll()
{
	using namespace PeakCore;
	bool bAll = true;
	for (int32 Id = 0; Id < static_cast<int32>(WeaponId::Count); ++Id)
	{
		const WeaponId Gun = static_cast<WeaponId>(Id);
		bAll = Weapon(Gun) && WholeWeapon(Gun, true) && bAll;
		for (const bool bOneSlot : {false, true})
		{
			for (int32 Part = 0; Part < GunPartCount; ++Part)
			{
				bAll = (!GunHasPart(Gun, static_cast<GunPart>(Part)) || WeaponPart(Gun, static_cast<GunPart>(Part), bOneSlot)) && bAll;
			}
			bAll = Cartridge(Gun, true, bOneSlot) && bAll;
		}
		for (const Attire Kind : {Attire::Player, Attire::Guest, Attire::Crew})
		{
			bAll = MagazineHand(Gun, Kind) && bAll;
		}
	}
	for (int32 Dress = 0; Dress < static_cast<int32>(Attire::Count); ++Dress)
	{
		for (int32 Piece = 0; Piece < static_cast<int32>(BodyPiece::Count); ++Piece)
		{
			for (int32 Hand = 0; Hand < static_cast<int32>(HandShape::Count); ++Hand)
			{
				for (int32 Look = 0; Look < LooksOf(static_cast<Attire>(Dress)); ++Look)
				{
					bAll = Body(static_cast<BodyPiece>(Piece), static_cast<Attire>(Dress), static_cast<HandShape>(Hand), Look) && bAll;
				}
			}
		}
	}
	return bAll;
}
