#include "PeakBodyMesh.h"

#include "Engine/StaticMesh.h"
#include "MeshDescription.h"
#include "PeakTypes.h"
#include "StaticMeshAttributes.h"

using namespace PeakCore;

namespace
{
struct FMadePiece
{
	UStaticMesh* Mesh = nullptr; // kept from the garbage collector until the program ends
	TArray<int32> Fabrics; // of each slot
};

FMadePiece MakePiece(BodyPiece Piece)
{
	FMadePiece Made;
	const ShapeMesh Shape = ShapeOf(Piece);
	FMeshDescription Description;
	FStaticMeshAttributes Attributes(Description);
	Attributes.Register();
	const auto Positions = Attributes.GetVertexPositions();
	const auto Normals = Attributes.GetVertexInstanceNormals();
	const auto Tangents = Attributes.GetVertexInstanceTangents();
	const auto Signs = Attributes.GetVertexInstanceBinormalSigns();
	const auto SlotNames = Attributes.GetPolygonGroupMaterialSlotNames();

	const int32 Points = static_cast<int32>(Shape.Points.size());
	Description.ReserveNewVertices(Points);
	Description.ReserveNewVertexInstances(Points);
	Description.ReserveNewTriangles(static_cast<int32>(Shape.Fabrics.size()));
	TArray<FVertexInstanceID> Corners;
	for (int32 Index = 0; Index < Points; ++Index)
	{
		const FVertexID Vertex = Description.CreateVertex();
		Positions[Vertex] = FVector3f(Peak::ToUnreal(Shape.Points[static_cast<size_t>(Index)]));
		const FVertexInstanceID Corner = Description.CreateVertexInstance(Vertex);
		const FVector Normal = Peak::ToUnreal(Shape.Normals[static_cast<size_t>(Index)]);
		Normals[Corner] = FVector3f(Normal);
		FVector Along, Unused;
		Normal.FindBestAxisVectors(Along, Unused);
		Tangents[Corner] = FVector3f(Along);
		Signs[Corner] = 1.0f;
		Corners.Add(Corner);
	}
	UStaticMesh* Mesh = NewObject<UStaticMesh>(GetTransientPackage(), NAME_None, RF_Transient);
	TMap<int32, FPolygonGroupID> Groups;
	for (size_t Triangle = 0; Triangle < Shape.Fabrics.size(); ++Triangle)
	{
		const int32 Fabric = static_cast<int32>(Shape.Fabrics[Triangle]);
		if (!Groups.Contains(Fabric))
		{
			const FName Slot(*FString::Printf(TEXT("Fabric%d"), Fabric));
			const FPolygonGroupID Group = Description.CreatePolygonGroup();
			SlotNames[Group] = Slot;
			Groups.Add(Fabric, Group);
			Made.Fabrics.Add(Fabric);
			Mesh->GetStaticMaterials().Add(FStaticMaterial(nullptr, Slot, Slot));
		}
		const auto Corner = [&](size_t Index) { return Corners[Shape.Triangles[Triangle * 3 + Index]]; };
		Description.CreateTriangle(Groups[Fabric], {Corner(0), Corner(2), Corner(1)}); // the engine counts the other way round
	}
	UStaticMesh::FBuildMeshDescriptionsParams Params;
	Params.bFastBuild = true;
	Params.bMarkPackageDirty = false;
	Params.bCommitMeshDescription = false;
	Mesh->BuildFromMeshDescriptions({&Description}, Params);
	Mesh->AddToRoot();
	Made.Mesh = Mesh;
	return Made;
}

const FMadePiece& PieceOf(BodyPiece Piece)
{
	static FMadePiece Pieces[static_cast<int32>(BodyPiece::Count)];
	FMadePiece& Made = Pieces[static_cast<int32>(Piece)];
	if (!Made.Mesh)
	{
		Made = MakePiece(Piece);
	}
	return Made;
}
}

UStaticMesh* Peak::BodyMesh(BodyPiece Piece)
{
	return PieceOf(Piece).Mesh;
}

int32 Peak::FabricOf(BodyPiece Piece, int32 Slot)
{
	const TArray<int32>& Fabrics = PieceOf(Piece).Fabrics;
	return Fabrics.IsValidIndex(Slot) ? Fabrics[Slot] : 0;
}
