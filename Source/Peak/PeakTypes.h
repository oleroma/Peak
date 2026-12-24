// Conversions between the simulation core and Unreal, and the shared engine meshes and materials.
#pragma once

#include "CoreMinimal.h"
#include "Core/CityLayout.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

namespace Peak
{
inline FVector ToUnreal(const PeakCore::Vec3& V) { return FVector(V.x, V.y, V.z); }
inline PeakCore::Vec3 ToCore(const FVector& V) { return PeakCore::Vec3(V.X, V.Y, V.Z); }

inline FTransform ToUnreal(const PeakCore::Frame& F)
{
	const FMatrix Axes(ToUnreal(F.X), ToUnreal(F.Y), ToUnreal(F.Z), FVector::ZeroVector);
	return FTransform(FQuat(Axes), ToUnreal(F.Origin));
}

/** A tinted copy of a project material, or of the engine's plain one when the project's is missing. */
inline UMaterialInstanceDynamic* MakeMaterial(UObject* Owner, const TCHAR* Name, const FLinearColor& Color)
{
	const FString Path = FString::Printf(TEXT("/Game/Peak/%s.%s"), Name, Name);
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Base)
	{
		Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	}
	UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(Base, Owner);
	if (Material)
	{
		Material->SetVectorParameterValue(TEXT("Color"), Color);
	}
	return Material;
}
}
