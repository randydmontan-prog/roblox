// Conversions between the engine-agnostic core (metres) and Unreal (centimetres),
// plus mesh upload and materials.
#pragma once

#include "CoreMinimal.h"
#include "ApexGame.h"
#include "ApexMesh.h"

class UProceduralMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UStaticMesh;

namespace ApexBridge
{
	inline FVector ToUE(const apex::Vec3& V) { return FVector(V.x, V.y, V.z) * 100.0; }
	inline FVector DirToUE(const apex::Vec3& V) { return FVector(V.x, V.y, V.z); }
	inline apex::Vec3 FromUE(const FVector& V) { return apex::Vec3(V.X * 0.01, V.Y * 0.01, V.Z * 0.01); }
	inline FQuat ToUE(const apex::Quat& Q) { return FQuat(Q.x, Q.y, Q.z, Q.w); }
	inline apex::Quat FromUE(const FQuat& Q) { return apex::Quat(Q.X, Q.Y, Q.Z, Q.W); }

	/** Material for a core surface. Uses /Game/Generated masters, or a plain fallback. */
	UMaterialInstanceDynamic* MakeMaterial(UObject* Outer, apex::Mat Kind, double Wetness = 0.0);
	UMaterialInterface* LoadGenerated(const TCHAR* Name);

	/** Uploads every material part as a section. Returns the index after the last one used. */
	int32 Upload(UProceduralMeshComponent* Target, const apex::Mesh& Source, const TArray<TObjectPtr<UMaterialInstanceDynamic>>& Materials, bool bCollision, int32 FirstSection = 0);

	/**
	 * Builds a static mesh. OutKinds receives the material of each slot. With an AssetName
	 * (editor only) it becomes a full asset that Nanite and distance fields can be built for.
	 */
	/** Baked asset if there is one, otherwise the same mesh built now. */
	UStaticMesh* SharedMesh(UObject* Outer, const FString& Name, TFunctionRef<apex::Mesh()> Source, TArray<apex::Mat>& OutKinds);
	FString SharedPath(const FString& Name);
	UStaticMesh* MakeStaticMesh(UObject* Outer, const apex::Mesh& Source, TArray<apex::Mat>& OutKinds, const TCHAR* AssetName = nullptr);
}
