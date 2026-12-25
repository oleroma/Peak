#include "PeakBake.h"

#include "Core/ShapeHash.h"
#include "Engine/StaticMesh.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpression.h"
#include "MeshDescription.h"
#include "Misc/PackageName.h"
#include "PhysicsEngine/BodySetup.h"
#include "StaticMeshAttributes.h"
#include "UObject/Package.h"

namespace PeakModels
{
static const TCHAR* const Folder = TEXT("/Game/Peak/Shapes/");
constexpr uint64 Recipe = 2; // of these assets. Raising it bakes all of them again

FShape::FShape(PeakCore::PropKind Kind)
	: Levels{PeakCore::MakePropModel(Kind, true), PeakCore::MakePropModel(Kind, false)}
{
	for (const PeakCore::ShapeMesh& Level : Levels)
	{
		for (const PeakCore::ShapeSection& Section : Level.Sections)
		{
			Finishes.AddUnique(Section.Slot);
		}
	}
}

FName SlotName(int32 Finish)
{
	return FName(*FString::Printf(TEXT("Finish%d"), Finish));
}

static FVector3f ToFloat(const PeakCore::Vec3& V)
{
	return FVector3f(static_cast<float>(V.x), static_cast<float>(V.y), static_cast<float>(V.z));
}

void Describe(const PeakCore::ShapeMesh& Source, FMeshDescription& Description)
{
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
	TVertexInstanceAttributesRef<FVector2f> Parts = Attributes.GetVertexInstanceUVs();
	TPolygonGroupAttributesRef<FName> SlotNames = Attributes.GetPolygonGroupMaterialSlotNames();
	TArray<FVertexInstanceID> Corners;
	Corners.Reserve(VertexCount);
	for (const PeakCore::ShapeVertex& Point : Source.Vertices)
	{
		const FVertexID Vertex = Description.CreateVertex();
		Positions[Vertex] = ToFloat(Point.At);
		const FVertexInstanceID Corner = Description.CreateVertexInstance(Vertex);
		// Nothing here has a texture that needs a certain tangent, so any will do.
		const PeakCore::Vec3 Across = FMath::Abs(Point.Normal.z) < 0.9 ? PeakCore::Vec3(0, 0, 1) : PeakCore::Vec3(1, 0, 0);
		Normals[Corner] = ToFloat(Point.Normal);
		Tangents[Corner] = ToFloat(PeakCore::Normalized(PeakCore::Cross(Across, Point.Normal)));
		BinormalSigns[Corner] = 1.0f;
		const std::array<double, 2> Part = PeakCore::PartOf(Point);
		Parts.Set(Corner, 0, FVector2f(static_cast<float>(Part[0]), static_cast<float>(Part[1])));
		Corners.Add(Corner);
	}
	for (const PeakCore::ShapeSection& Section : Source.Sections)
	{
		const FPolygonGroupID Group = Description.CreatePolygonGroup();
		SlotNames[Group] = SlotName(Section.Slot);
		for (size_t Index = 0; Index + 2 < Section.Indices.size(); Index += 3)
		{
			// Unreal's front faces run the other way around than Core's.
			const FVertexInstanceID Triangle[3] = {Corners[Section.Indices[Index]], Corners[Section.Indices[Index + 2]], Corners[Section.Indices[Index + 1]]};
			Description.CreateTriangle(Group, MakeArrayView(Triangle, 3));
		}
	}
}

float FarSize(double Radius)
{
	return static_cast<float>(1.78 * Radius / FMath::Max(900.0, 7.5 * Radius));
}

static FString PathOf(PeakCore::PropKind Kind, const FShape& Shape)
{
	const uint64 Hash = PeakCore::ShapeHash(Shape.Levels[1], PeakCore::ShapeHash(Shape.Levels[0], Recipe));
	return FString::Printf(TEXT("%sSM_%d_%016llX"), Folder, static_cast<int32>(Kind), static_cast<unsigned long long>(Hash));
}

UStaticMesh* FindBaked(PeakCore::PropKind Kind, const FShape& Shape)
{
	const FString Package = PathOf(Kind, Shape);
	UStaticMesh* Mesh = FPackageName::DoesPackageExist(Package) ? LoadObject<UStaticMesh>(nullptr, *(Package + TEXT(".") + FPackageName::GetShortName(Package))) : nullptr;
	return Mesh && Mesh->GetStaticMaterials().Num() == Shape.Finishes.Num() ? Mesh : nullptr;
}

#if WITH_EDITOR
/** An empty asset with these material slots. */
static UStaticMesh* MakeAsset(const FString& Package, const TArray<FName>& Slots)
{
	UStaticMesh* Mesh = NewObject<UStaticMesh>(CreatePackage(*Package), *FPackageName::GetShortName(Package), RF_Public | RF_Standalone);
	for (const FName& Slot : Slots)
	{
		Mesh->GetStaticMaterials().Add(FStaticMaterial(nullptr, Slot, Slot));
	}
	Mesh->bAutoComputeLODScreenSize = false;
	return Mesh;
}

/** One level of detail. SlotOf has the material slot of each section. */
static void AddLevel(UStaticMesh& Mesh, FMeshDescription&& Description, const TArray<int32>& SlotOf, float ScreenSize, float FieldDetail)
{
	const int32 Level = Mesh.GetNumSourceModels();
	FStaticMeshSourceModel& Source = Mesh.AddSourceModel();
	Source.BuildSettings.bRecomputeNormals = false;
	Source.BuildSettings.bRecomputeTangents = false;
	Source.BuildSettings.bGenerateLightmapUVs = false;
	Source.BuildSettings.DistanceFieldResolutionScale = FieldDetail;
	Source.ScreenSize.Default = ScreenSize;
	Mesh.CreateMeshDescription(Level, MoveTemp(Description));
	Mesh.CommitMeshDescription(Level);
	for (int32 Section = 0; Section < SlotOf.Num(); ++Section)
	{
		FMeshSectionInfo Info;
		Info.MaterialIndex = SlotOf[Section];
		Mesh.GetSectionInfoMap().Set(Level, Section, Info);
		Mesh.GetOriginalSectionInfoMap().Set(Level, Section, Info);
	}
}
#endif
}

UStaticMesh* UPeakBake::MakeBlock()
{
#if WITH_EDITOR
	FMeshDescription Cube;
	FStaticMeshAttributes Attributes(Cube);
	Attributes.Register();
	const FPolygonGroupID Group = Cube.CreatePolygonGroup();
	const FName Slot(TEXT("Block"));
	Attributes.GetPolygonGroupMaterialSlotNames()[Group] = Slot;
	FVertexID Corners[8];
	for (int32 Index = 0; Index < 8; ++Index)
	{
		Corners[Index] = Cube.CreateVertex();
		Attributes.GetVertexPositions()[Corners[Index]] = FVector3f(Index & 1 ? 50.0f : -50.0f, Index & 2 ? 50.0f : -50.0f, Index & 4 ? 50.0f : -50.0f);
	}
	for (int32 Face = 0; Face < 6; ++Face)
	{
		const int32 Axis = Face / 2;
		FVector3f Normal(0.0f, 0.0f, 0.0f);
		Normal[Axis] = Face % 2 == 0 ? 1.0f : -1.0f;
		// The picture on a face runs from left to right and from top to bottom for somebody who stands in front of it.
		const FVector3f Up = Axis == 2 ? FVector3f(1.0f, 0.0f, 0.0f) : FVector3f(0.0f, 0.0f, 1.0f);
		const FVector3f Right = FVector3f::CrossProduct(Normal, Up);
		FVertexInstanceID Around[4]; // from the upper left clockwise
		for (int32 Index = 0; Index < 4; ++Index)
		{
			const float U = Index == 1 || Index == 2 ? 1.0f : 0.0f, V = Index >= 2 ? 1.0f : 0.0f;
			const FVector3f Place = Normal + Right * (U * 2.0f - 1.0f) + Up * (1.0f - V * 2.0f);
			Around[Index] = Cube.CreateVertexInstance(Corners[(Place.X > 0.0f ? 1 : 0) + (Place.Y > 0.0f ? 2 : 0) + (Place.Z > 0.0f ? 4 : 0)]);
			Attributes.GetVertexInstanceNormals()[Around[Index]] = Normal;
			Attributes.GetVertexInstanceTangents()[Around[Index]] = Right;
			Attributes.GetVertexInstanceBinormalSigns()[Around[Index]] = 1.0f;
			Attributes.GetVertexInstanceUVs().Set(Around[Index], 0, FVector2f(U, V));
		}
		// Unreal's front faces run against the clock in this order of corners.
		const FVertexInstanceID First[3] = {Around[0], Around[2], Around[1]}, Second[3] = {Around[0], Around[3], Around[2]};
		Cube.CreateTriangle(Group, MakeArrayView(First, 3));
		Cube.CreateTriangle(Group, MakeArrayView(Second, 3));
	}
	UStaticMesh* Mesh = PeakModels::MakeAsset(TEXT("/Game/Peak/SM_Block"), {Slot});
	PeakModels::AddLevel(*Mesh, MoveTemp(Cube), {0}, 1.0f, 1.0f);
	Mesh->CreateBodySetup();
	Mesh->GetBodySetup()->AggGeom.BoxElems.Add(FKBoxElem(100.0f, 100.0f, 100.0f));
	return Mesh;
#else
	return nullptr;
#endif
}

int32 UPeakBake::PropCount()
{
	return static_cast<int32>(PeakCore::PropKind::Count);
}

FString UPeakBake::PropPath(int32 Kind)
{
	const PeakCore::PropKind Prop = static_cast<PeakCore::PropKind>(FMath::Clamp(Kind, 0, PropCount() - 1));
	return PeakModels::PathOf(Prop, PeakModels::FShape(Prop));
}

bool UPeakBake::TakesNanite(int32 Kind)
{
	const PeakCore::PropKind Prop = static_cast<PeakCore::PropKind>(FMath::Clamp(Kind, 0, PropCount() - 1));
	return !PeakModels::FShape(Prop).Finishes.Contains(static_cast<int32>(PeakCore::PropFinish::Glass));
}

UStaticMesh* UPeakBake::MakeProp(int32 Kind)
{
#if WITH_EDITOR
	const PeakCore::PropKind Prop = static_cast<PeakCore::PropKind>(FMath::Clamp(Kind, 0, PropCount() - 1));
	const PeakModels::FShape Shape(Prop);
	if (!Shape.IsWhole())
	{
		return nullptr;
	}
	TArray<FName> Slots;
	for (const int32 Finish : Shape.Finishes)
	{
		Slots.Add(PeakModels::SlotName(Finish));
	}
	UStaticMesh* Mesh = PeakModels::MakeAsset(PeakModels::PathOf(Prop, Shape), Slots);
	FBox Bounds(ForceInit);
	for (const PeakCore::ShapeVertex& Vertex : Shape.Levels[0].Vertices)
	{
		Bounds += FVector(Vertex.At.x, Vertex.At.y, Vertex.At.z);
	}
	const double Radius = Bounds.GetExtent().Size();
	for (int32 Level = 0; Level < 2; ++Level)
	{
		FMeshDescription Description;
		PeakModels::Describe(Shape.Levels[Level], Description);
		TArray<int32> SlotOf;
		for (const PeakCore::ShapeSection& Section : Shape.Levels[Level].Sections)
		{
			SlotOf.Add(Shape.Finishes.IndexOfByKey(Section.Slot));
		}
		// A distance field of a cup is only memory.
		PeakModels::AddLevel(*Mesh, MoveTemp(Description), SlotOf, Level == 0 ? 1.0f : PeakModels::FarSize(Radius), Level == 0 && Radius > 40.0 ? 1.0f : 0.0f);
	}
	return Mesh;
#else
	return nullptr;
#endif
}

bool UPeakBake::ConnectCoat(UMaterialExpression* From, const FString& OutputName, bool bRoughness)
{
#if WITH_EDITOR
	UMaterial* Material = From ? Cast<UMaterial>(From->GetOuter()) : nullptr;
	FExpressionInput* Input = Material ? Material->GetExpressionInputForProperty(bRoughness ? MP_CustomData1 : MP_CustomData0) : nullptr;
	if (!Input)
	{
		return false;
	}
	const TArray<FExpressionOutput>& Outputs = From->GetOutputs();
	const int32 Index = OutputName.IsEmpty() ? 0 : Outputs.IndexOfByPredicate([&OutputName](const FExpressionOutput& Output) { return Output.OutputName == FName(*OutputName); });
	if (!Outputs.IsValidIndex(Index))
	{
		return false;
	}
	Input->Connect(Index, From);
	return true;
#else
	return false;
#endif
}
