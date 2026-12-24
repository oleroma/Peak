#include "PeakShapes.h"

#include "Core/WeaponModels.h"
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

/** Null when any step fails. */
UStaticMesh* Build(const PeakCore::ShapeMesh& Source)
{
	const int32 SectionCount = static_cast<int32>(Source.Sections.size());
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
		Instances.Add(Instance);
	}

	UStaticMesh* Model = NewObject<UStaticMesh>(GetTransientPackage(), NAME_None, RF_Transient);
	for (int32 Index = 0; Index < SectionCount; ++Index)
	{
		const PeakCore::ShapeSection& Section = Source.Sections[static_cast<size_t>(Index)];
		const FName SlotName(*FString::Printf(TEXT("Finish%d"), Section.Slot));
		Model->GetStaticMaterials().Add(FStaticMaterial(nullptr, SlotName, SlotName));
		const FPolygonGroupID Group = Description.CreatePolygonGroup();
		SlotNames[Group] = SlotName;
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
	if (!Data || Data->LODResources.Num() == 0 || Data->LODResources[0].Sections.Num() != SectionCount)
	{
		return nullptr;
	}
	for (int32 Index = 0; Index < SectionCount; ++Index)
	{
		// Sections come out in the order of their groups. Outside the editor nothing else ties them to the slots.
		Data->LODResources[0].Sections[Index].MaterialIndex = Index;
	}
	return Model;
}

/** Remembers failures too, so that they are tried and reported once. */
template <typename MakeSource>
const FPeakShape* Find(int32 Key, const TCHAR* Kind, const MakeSource& Make)
{
	static TMap<int32, TUniquePtr<FPeakShape>> Built;
	const TUniquePtr<FPeakShape>* Known = Built.Find(Key);
	if (!Known)
	{
		const PeakCore::ShapeMesh Source = Make();
		TUniquePtr<FPeakShape> Shape = MakeUnique<FPeakShape>();
		Shape->Model = Build(Source);
		if (Shape->Model)
		{
			Shape->Model->AddToRoot();
			for (const PeakCore::ShapeSection& Section : Source.Sections)
			{
				Shape->Finishes.Add(Section.Slot);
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
}

const FPeakShape* PeakShapes::Weapon(PeakCore::WeaponId Id)
{
	return PeakShapesDetail::Find(static_cast<int32>(Id), TEXT("weapon"), [Id] { return PeakCore::MakeWeaponModel(Id); });
}

const FPeakShape* PeakShapes::Body(PeakCore::BodyPiece Piece, PeakCore::Attire Dress, PeakCore::HandShape Hand)
{
	using namespace PeakCore;
	const bool bHand = Piece == BodyPiece::LeftHand || Piece == BodyPiece::RightHand;
	// Guests and the player differ in their hair and their hands only.
	const bool bOwnKind = Dress == Attire::Crew || (bHand && Dress == Attire::Player) || (Piece == BodyPiece::Head && Dress == Attire::GuestLongHair);
	const Attire Kind = bOwnKind ? Dress : Attire::Guest;
	const HandShape Shape = bHand ? Hand : HandShape::Relaxed;
	const int32 Key = 1000 + static_cast<int32>(Piece) + 100 * static_cast<int32>(Kind) + 1000 * static_cast<int32>(Shape);
	return PeakShapesDetail::Find(Key, TEXT("body piece"), [Piece, Kind, Shape] { return MakeBodyModel(Piece, Kind, Shape); });
}

bool PeakShapes::BuildAll()
{
	using namespace PeakCore;
	bool bAll = true;
	for (int32 Id = 0; Id < static_cast<int32>(WeaponId::Count); ++Id)
	{
		bAll = Weapon(static_cast<WeaponId>(Id)) && bAll;
	}
	for (int32 Dress = 0; Dress < static_cast<int32>(Attire::Count); ++Dress)
	{
		for (int32 Piece = 0; Piece < static_cast<int32>(BodyPiece::Count); ++Piece)
		{
			for (int32 Hand = 0; Hand < static_cast<int32>(HandShape::Count); ++Hand)
			{
				bAll = Body(static_cast<BodyPiece>(Piece), static_cast<Attire>(Dress), static_cast<HandShape>(Hand)) && bAll;
			}
		}
	}
	return bAll;
}
