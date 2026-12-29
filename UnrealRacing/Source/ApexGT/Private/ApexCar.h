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

/** Car parts, loaded or built once and shared by every car that wears them. */
USTRUCT()
struct FApexCarMeshes
{
	GENERATED_BODY()

	enum class EPart : uint8 { Body, Wing, Kit, Wheel, Caliper, Steering };

	/** Kind and variant follow apex::CarLook; wheels and calipers use Variant 0 right, 1 left. Null for "none". */
	UStaticMesh* Get(UObject* Outer, EPart Part, int32 Kind, int32 Variant, TArray<apex::Mat>& OutKinds);
	static FString PartName(EPart Part, int32 Kind, int32 Variant);
	static apex::Mesh Build(EPart Part, int32 Kind, int32 Variant);

	UPROPERTY() TArray<TObjectPtr<UStaticMesh>> Loaded;
	TArray<int32> Keys;
	TArray<TArray<apex::Mat>> Slots;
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

	void Setup(FApexCarMeshes& Meshes, const apex::CarSlot& Slot, bool bNight, bool bFirstPersonOwner);
	void SetCarActive(bool bActive);

	/** Swaps parts and materials to match; safe to call at any time. */
	void ApplyLook(FApexCarMeshes& Meshes, const apex::CarLook& Look);
	/** Stands the car in the garage, engine off, for the orbiting camera. */
	void ShowAt(const FVector& Where, const FQuat& Facing = FQuat::Identity);
	/** Holds a car still for menus and pause; resumes from the simulated state. */
	void SetFrozen(bool bFrozen, const apex::CarSlot& Slot);
	/** Slow orbit around the car, for the menu. */
	void SetShowroom(bool bOn) { bShowroom = bOn; bInside = bInside && bOn; }
	/** Garage: step into the driver's seat, or back out. */
	void ToggleInside() { bInside = !bInside; }
	void LeaveSeat() { bInside = false; }

	void ReadPhysics(apex::CarSlot& Slot) const;
	void Teleport(const apex::CarSlot& Slot);
	/** Runs the sub-stepped simulation and hands the result to Chaos. */
	void Drive(apex::CarSlot& Slot, float DeltaSeconds);
	void UpdateVisuals(const apex::CarSlot& Slot, float DeltaSeconds, float Volume);

	/** Chase, far chase, driver's eyes, bonnet, bumper. */
	void NextCamera() { CameraMode = (CameraMode + 1) % 5; }
	float ConsumeImpact() { const float V = PendingImpact; PendingImpact = 0.f; return V; }

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

private:
	UFUNCTION()
	void OnBodyHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit);

	UPROPERTY() TObjectPtr<UBoxComponent> Chassis;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> BodyMesh;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> WingMesh;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> KitMesh;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Wheels;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Calipers;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Helm; // steering wheel
	UPROPERTY() TObjectPtr<UPointLightComponent> GlowLight;
	UPROPERTY() TObjectPtr<UCameraComponent> Camera;
	UPROPERTY() TObjectPtr<USpotLightComponent> HeadLight;
	UPROPERTY() TObjectPtr<UPointLightComponent> NitroLight;
	UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> Beacons;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Flame;
	UPROPERTY() TObjectPtr<UApexEngineAudio> Audio;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> TailLight;

	int32 CameraMode = 0;
	float PendingImpact = 0.f;
	float Shake = 0.f;
	float SpeedMs = 0.f;
	float DriftAngle = 0.f;
	float MassKg = 1365.f;
	float WheelOut = 0.f; // extra track of the wide kit, metres
	apex::Vec3 Eye;                           // driver's, in the body
	double AxleX[2] = {1.44, -1.21};          // front and rear, from the model on show
	double NoseX = 2.34, TailX = -2.26;
	double HelmTurn = 0.0;
	FVector HelmAt = FVector::ZeroVector;
	bool bShowroom = false;
	bool bInside = false;
	bool bNitro = false;
	bool bPlayer = false;
	bool bPolice = false;
	bool bSnapCamera = true;
	FVector CameraPos = FVector::ZeroVector;
	FVector CameraAim = FVector::ZeroVector;
};
