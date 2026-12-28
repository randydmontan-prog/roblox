#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "ApexGame.h"
#include "ApexMesh.h"
#include "ApexWorld.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;

/** One circuit: geometry, vegetation, sky, light, street lamps, tyre smoke and skid marks. */
UCLASS()
class AApexWorld : public AActor
{
	GENERATED_BODY()

public:
	AApexWorld();

	void Build(const apex::Track& Track, int32 MapIndex, double Wetness);
	/** Leaves smoke and rubber where tyres are sliding. */
	void AddTyreEffects(const apex::CarSlot& Slot, float DeltaSeconds);

	virtual void Tick(float DeltaSeconds) override;

private:
	void AddPiece(const FString& Name, const apex::Mesh& Mesh, bool bCollision, bool bCollisionOnly);
	void BuildSky(const apex::TrackInfo& Info, double Wetness);
	void BuildPlants(const apex::Track& Track);
	void BuildGrass(const apex::Track& Track);
	void BuildEffects();

	template <class T> T* AddPart(const TCHAR* Name);

	struct FPuff { FVector Pos, Vel; float Age = 1e9f, Life = 1.f, Size = 0.f, Alpha = 0.f; };

	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> Materials;
	UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> LampPool;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Smoke;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Skids;

	TArray<FVector> Lamps;
	TArray<FPuff> Puffs;
	TMap<uint64, FVector> LastSkid;
	int32 NextPuff = 0, NextSkid = 0;
	float LampTimer = 0.f;
};

/** Editor step, called by Content/Python/apex_build_materials.py. */
UCLASS()
class UApexBakeLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Saves circuit geometry as static mesh assets, so Nanite and Lumen can use it. Returns asset paths. */
	UFUNCTION(BlueprintCallable, Category = "Neon Redline")
	static TArray<FString> BakeMap(int32 MapIndex);

	/** Saves the car, wheels, trees, shrubs and grass. */
	UFUNCTION(BlueprintCallable, Category = "Neon Redline")
	static TArray<FString> BakeShared();
};
