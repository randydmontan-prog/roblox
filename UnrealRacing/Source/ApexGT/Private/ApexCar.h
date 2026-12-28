#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "ApexGame.h"
#include "ApexMesh.h"
#include "ApexCar.generated.h"

class UApexEngineAudio;
class UBoxComponent;
class UCameraComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class USpotLightComponent;
class UStaticMesh;
class UStaticMeshComponent;

/** Meshes shared by every car on the grid. */
USTRUCT()
struct FApexCarMeshes
{
	GENERATED_BODY()

	UPROPERTY() TObjectPtr<UStaticMesh> Body;
	UPROPERTY() TObjectPtr<UStaticMesh> WheelRight;
	UPROPERTY() TObjectPtr<UStaticMesh> WheelLeft;
	TArray<apex::Mat> BodyKinds, WheelKinds;
};

/**
 * One car. A Chaos rigid body owns position and collisions; the core Vehicle computes the
 * velocity change for the frame, which is applied as acceleration.
 */
UCLASS()
class AApexCar : public APawn
{
	GENERATED_BODY()

public:
	AApexCar();

	void Setup(const FApexCarMeshes& Meshes, const apex::CarSlot& Slot, int32 PaintIndex, bool bNight, bool bFirstPersonOwner);
	void SetCarActive(bool bActive);

	void SetPaint(int32 PaintIndex);
	/** Holds a car still for menus and pause; resumes from the simulated state. */
	void SetFrozen(bool bFrozen, const apex::CarSlot& Slot);
	/** Slow orbit around the car, for the menu. */
	void SetShowroom(bool bOn) { bShowroom = bOn; }

	void ReadPhysics(apex::CarSlot& Slot) const;
	void Teleport(const apex::CarSlot& Slot);
	/** Runs the sub-stepped simulation and hands the result to Chaos. */
	void Drive(apex::CarSlot& Slot, float DeltaSeconds);
	void UpdateVisuals(const apex::CarSlot& Slot, float DeltaSeconds, float Volume);

	void NextCamera() { CameraMode = (CameraMode + 1) % 4; }
	float ConsumeImpact() { const float V = PendingImpact; PendingImpact = 0.f; return V; }

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

private:
	UFUNCTION()
	void OnBodyHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit);

	UPROPERTY() TObjectPtr<UBoxComponent> Chassis;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> BodyMesh;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Wheels;
	UPROPERTY() TObjectPtr<UCameraComponent> Camera;
	UPROPERTY() TObjectPtr<USpotLightComponent> HeadLight;
	UPROPERTY() TObjectPtr<UPointLightComponent> NitroLight;
	UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> Beacons;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Flame;
	UPROPERTY() TObjectPtr<UApexEngineAudio> Audio;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> TailLight;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> PaintMaterial;

	int32 CameraMode = 0;
	float PendingImpact = 0.f;
	float Shake = 0.f;
	float SpeedMs = 0.f;
	float DriftAngle = 0.f;
	float MassKg = 1365.f;
	bool bShowroom = false;
	bool bNitro = false;
	bool bPlayer = false;
	bool bPolice = false;
	bool bSnapCamera = true;
	FVector CameraPos = FVector::ZeroVector;
	FVector CameraAim = FVector::ZeroVector;
};
