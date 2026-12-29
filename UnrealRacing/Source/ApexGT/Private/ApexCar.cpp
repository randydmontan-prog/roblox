#include "ApexCar.h"

#include "ApexBridge.h"
#include "ApexEngineAudio.h"
#include "Camera/CameraComponent.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "PhysicalMaterials/PhysicalMaterial.h"

using namespace ApexBridge;

namespace
{
	/** Roughness, metallic and clear coat for apex::CarLook::Finish. */
	const float Finishes[5][3] = {{0.28f, 0.50f, 1.f}, {0.36f, 0.f, 1.f}, {0.24f, 0.70f, 1.f}, {0.46f, 0.35f, 0.25f}, {0.72f, 0.f, 0.f}};

	FLinearColor FromHex(int32 C) { return FLinearColor::FromSRGBColor(FColor(uint8(C >> 16), uint8(C >> 8), uint8(C))); }
	FLinearColor Swatch(int32 Option, const apex::CarLook& Look) { return FromHex(apex::CarLook::swatch(Option, Look.pick[Option])); }
}

FString FApexCarMeshes::PartName(EPart Part, int32 Kind, int32 Variant)
{
	switch (Part)
	{
	case EPart::Body: return FString::Printf(TEXT("CarBody%d"), Kind);
	case EPart::Wing: return FString::Printf(TEXT("CarWing%d_%d"), Kind, Variant);
	case EPart::Kit: return FString::Printf(TEXT("CarKit%d_%d"), Kind, Variant);
	case EPart::Wheel: return FString::Printf(TEXT("Wheel%d_%d"), Kind, Variant);
	case EPart::Steering: return FString::Printf(TEXT("CarSteering%d"), Kind);
	default: return FString::Printf(TEXT("CarCaliper%d"), Variant);
	}
}

apex::Mesh FApexCarMeshes::Build(EPart Part, int32 Kind, int32 Variant)
{
	const apex::VehicleParams P;
	switch (Part)
	{
	case EPart::Body: return apex::CarMesh::body(P, Kind);
	case EPart::Wing: return apex::CarMesh::wing(P, Kind, Variant);
	case EPart::Kit: return apex::CarMesh::kit(P, Kind, Variant);
	case EPart::Wheel: return apex::CarMesh::wheel(P, Variant != 0, Kind);
	case EPart::Steering: return apex::CarMesh::steering(Kind);
	default: return apex::CarMesh::caliper(Variant != 0);
	}
}

UStaticMesh* FApexCarMeshes::Get(UObject* Outer, EPart Part, int32 Kind, int32 Variant, TArray<apex::Mat>& OutKinds)
{
	OutKinds.Reset();
	if ((Part == EPart::Wing || Part == EPart::Kit) && Variant == 0) return nullptr;
	const int32 Key = int32(Part) * 10000 + Kind * 100 + Variant;
	for (int32 I = 0; I < Keys.Num(); ++I)
		if (Keys[I] == Key) { OutKinds = Slots[I]; return Loaded[I]; }
	UStaticMesh* Mesh = SharedMesh(Outer, PartName(Part, Kind, Variant), [=] { return Build(Part, Kind, Variant); }, OutKinds);
	Keys.Add(Key);
	Loaded.Add(Mesh);
	Slots.Add(OutKinds);
	return Mesh;
}

AApexCar::AApexCar()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics; // camera follows the solved position

	// Centred on the centre of mass. The underside sits 16 cm up so only the tyres,
	// simulated in the core, touch the road in normal driving.
	Chassis = CreateDefaultSubobject<UBoxComponent>(TEXT("Chassis"));
	Chassis->InitBoxExtent(FVector(226.0, 95.0, 28.0));
	Chassis->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Chassis->SetCollisionObjectType(ECC_Vehicle);
	Chassis->SetCollisionResponseToAllChannels(ECR_Block);
	Chassis->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Chassis->SetNotifyRigidBodyCollision(true);
	Chassis->SetEnableGravity(false); // gravity is part of the core simulation
	Chassis->BodyInstance.bUseCCD = true;
	Chassis->SetLinearDamping(0.f);
	Chassis->SetAngularDamping(0.f);
	SetRootComponent(Chassis);

	auto MakeMesh = [this](const TCHAR* Name) {
		UStaticMeshComponent* C = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		C->SetupAttachment(Chassis);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		return C;
	};
	BodyMesh = MakeMesh(TEXT("Body"));
	WingMesh = MakeMesh(TEXT("Wing"));
	KitMesh = MakeMesh(TEXT("Kit"));
	Wheels.Add(MakeMesh(TEXT("WheelFL")));
	Wheels.Add(MakeMesh(TEXT("WheelFR")));
	Wheels.Add(MakeMesh(TEXT("WheelRL")));
	Wheels.Add(MakeMesh(TEXT("WheelRR")));
	Calipers.Add(MakeMesh(TEXT("CaliperFL")));
	Calipers.Add(MakeMesh(TEXT("CaliperFR")));
	Calipers.Add(MakeMesh(TEXT("CaliperRL")));
	Calipers.Add(MakeMesh(TEXT("CaliperRR")));
	Helm = MakeMesh(TEXT("SteeringWheel"));
	Flame = MakeMesh(TEXT("Flame"));
	Flame->SetCastShadow(false);
	Flame->SetVisibility(false);

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(Chassis);
	Camera->SetUsingAbsoluteLocation(true);
	Camera->SetUsingAbsoluteRotation(true);

	HeadLight = CreateDefaultSubobject<USpotLightComponent>(TEXT("HeadLight"));
	HeadLight->SetupAttachment(Chassis);
	HeadLight->SetRelativeLocationAndRotation(FVector(212, 0, 20), FRotator(-3.5, 0, 0));
	HeadLight->SetIntensityUnits(ELightUnits::Candelas);
	HeadLight->SetIntensity(700.f); // in step with the dusk sun
	HeadLight->SetAttenuationRadius(11000.f);
	HeadLight->SetInnerConeAngle(10.f);
	HeadLight->SetOuterConeAngle(32.f);
	HeadLight->SetLightColor(FLinearColor(1.f, 0.95f, 0.86f));

	NitroLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("NitroLight"));
	NitroLight->SetupAttachment(Chassis);
	NitroLight->SetRelativeLocation(FVector(-262, 0, 0));
	NitroLight->SetLightColor(FLinearColor(0.2f, 0.6f, 1.f));
	NitroLight->SetAttenuationRadius(700.f);
	NitroLight->SetCastShadows(false);
	NitroLight->SetIntensityUnits(ELightUnits::Candelas);
	NitroLight->SetIntensity(0.f);

	GlowLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("GlowLight"));
	GlowLight->SetupAttachment(Chassis);
	GlowLight->SetRelativeLocation(FVector(0, 0, -30));
	GlowLight->SetAttenuationRadius(320.f);
	GlowLight->SetCastShadows(false);
	GlowLight->SetIntensityUnits(ELightUnits::Candelas);
	GlowLight->SetIntensity(0.f);

	for (int32 I = 0; I < 2; ++I)
	{
		UPointLightComponent* B = CreateDefaultSubobject<UPointLightComponent>(I ? TEXT("BeaconBlue") : TEXT("BeaconRed"));
		B->SetupAttachment(Chassis);
		B->SetRelativeLocation(FVector(-35, I ? 32 : -32, 98));
		B->SetLightColor(I ? FLinearColor(0.05f, 0.15f, 1.f) : FLinearColor(1.f, 0.03f, 0.03f));
		B->SetAttenuationRadius(2600.f);
		B->SetCastShadows(false);
		B->SetIntensityUnits(ELightUnits::Candelas);
		B->SetIntensity(0.f);
		Beacons.Add(B);
	}

	Audio = CreateDefaultSubobject<UApexEngineAudio>(TEXT("Audio"));
	Audio->SetupAttachment(Chassis);
}

void AApexCar::BeginPlay()
{
	Super::BeginPlay();
	Chassis->OnComponentHit.AddDynamic(this, &AApexCar::OnBodyHit);
}

void AApexCar::Setup(FApexCarMeshes& Meshes, const apex::CarSlot& Slot, bool bNight, bool bFirstPersonOwner)
{
	bPlayer = bFirstPersonOwner;
	bPolice = Slot.police;
	MassKg = float(Slot.v.p.mass);

	ApplyLook(Meshes, Slot.look);
	if (UStaticMesh* Cone = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cone.Cone")))
	{
		Flame->SetStaticMesh(Cone);
		Flame->SetMaterial(0, MakeMaterial(this, apex::Mat::NeonCyan));
		Flame->SetRelativeRotation(FRotator(90, 0, 0)); // tip points backwards
	}

	UPhysicalMaterial* Slippery = NewObject<UPhysicalMaterial>(this);
	Slippery->Friction = 0.12f; // glance off walls instead of sticking to them
	Slippery->Restitution = 0.18f;
	Chassis->SetPhysMaterialOverride(Slippery);
	Chassis->SetSimulatePhysics(true);
	Chassis->SetMassOverrideInKg(NAME_None, MassKg, true);

	HeadLight->SetVisibility(bNight);
	HeadLight->SetCastShadows(bPlayer);
	Audio->Start();
	Teleport(Slot);
	SetCarActive(Slot.active);
}

void AApexCar::ApplyLook(FApexCarMeshes& Meshes, const apex::CarLook& Look)
{
	using EPart = FApexCarMeshes::EPart;
	using CL = apex::CarLook;
	const FLinearColor Paint = Swatch(CL::Paint, Look), Second = Swatch(CL::LiveryPaint, Look);
	const float* Finish = Finishes[Look.pick[CL::Finish]];
	const int32 Livery = Look.pick[CL::Livery], Model = Look.pick[CL::Model];
	TailLight = nullptr;

	// One material per kind, shared by all of this car's parts.
	TArray<TObjectPtr<UMaterialInstanceDynamic>> Made;
	Made.SetNumZeroed(apex::kMatCount);
	auto Material = [&](apex::Mat Kind) -> UMaterialInstanceDynamic* {
		if (Kind == apex::Mat::Hood && Look.pick[CL::Bonnet] == 1) Kind = apex::Mat::Carbon;
		if (UMaterialInstanceDynamic* Have = Made[int32(Kind)]) return Have;
		UMaterialInstanceDynamic* M = MakeMaterial(this, Kind);
		Made[int32(Kind)] = M;
		const bool bStripe = Kind == apex::Mat::Stripe, bSash = Kind == apex::Mat::Sash;
		if (Kind == apex::Mat::Paint || Kind == apex::Mat::Hood || bStripe || bSash)
		{
			M->SetVectorParameterValue(TEXT("Color"), (bStripe && (Livery & 1)) || (bSash && (Livery & 2)) ? Second : Paint);
			M->SetScalarParameterValue(TEXT("Roughness"), Finish[0]);
			M->SetScalarParameterValue(TEXT("Metallic"), Finish[1]);
			M->SetScalarParameterValue(TEXT("Coat"), Finish[2]);
		}
		if (Kind == apex::Mat::Rim) M->SetVectorParameterValue(TEXT("Color"), Swatch(CL::WheelPaint, Look));
		if (Kind == apex::Mat::Caliper) M->SetVectorParameterValue(TEXT("Color"), Swatch(CL::Caliper, Look));
		if (Kind == apex::Mat::Glass) M->SetScalarParameterValue(TEXT("Tint"), 0.28f + 0.26f * Look.pick[CL::Tint]);
		if (Kind == apex::Mat::Accent && bPolice) M->SetVectorParameterValue(TEXT("Color"), FLinearColor::FromSRGBColor(FColor::FromHex(TEXT("12337A"))));
		if (Kind == apex::Mat::Trim) M->SetVectorParameterValue(TEXT("Color"), FromHex(apex::carModel(Model).trim));
		if (Kind == apex::Mat::Dial) M->SetVectorParameterValue(TEXT("Glow"), FromHex(apex::carModel(Model).dial));
		if (Kind == apex::Mat::TailLight) TailLight = M;
		return M;
	};
	auto Dress = [&](UStaticMeshComponent* Target, EPart Part, int32 Kind, int32 Variant) {
		TArray<apex::Mat> Kinds;
		UStaticMesh* Mesh = Meshes.Get(GetWorld(), Part, Kind, Variant, Kinds);
		Target->SetStaticMesh(Mesh);
		Target->SetVisibility(Mesh != nullptr);
		for (int32 I = 0; I < Kinds.Num(); ++I) Target->SetMaterial(I, Material(Kinds[I]));
	};
	Dress(BodyMesh, EPart::Body, Model, 0);
	Dress(WingMesh, EPart::Wing, Model, Look.pick[CL::Wing]);
	Dress(KitMesh, EPart::Kit, Model, Look.pick[CL::Kit]);
	for (int32 W = 0; W < 4; ++W)
	{
		const int32 Left = (W & 1) ? 0 : 1;
		Dress(Wheels[W], EPart::Wheel, Look.pick[CL::Wheels], Left);
		Dress(Calipers[W], EPart::Caliper, 0, Left);
	}
	Dress(Helm, EPart::Steering, Model, 0);
	// Everything placed by hand sits where this model's own chassis puts it.
	const apex::VehicleParams P = apex::chassis(Model);
	AxleX[0] = P.cgToFront();
	AxleX[1] = -P.cgToRear();
	Eye = apex::CarMesh::eye(Model, P.cgHeight);
	NoseX = apex::CarMesh::shape(Model).nose;
	TailX = apex::CarMesh::shape(Model).tail;
	HelmAt = ToUE(apex::CarMesh::hub(Model, P.cgHeight));
	HeadLight->SetRelativeLocation(FVector(NoseX * 100.0 - 22.0, 0, 20));
	NitroLight->SetRelativeLocation(FVector(TailX * 100.0 - 36.0, 0, 0));
	WheelOut = Look.pick[CL::Kit] == 2 ? 0.03f : 0.f;
	GlowLight->SetLightColor(Swatch(CL::Glow, Look));
	GlowLight->SetIntensity(Look.pick[CL::Glow] ? 3.f : 0.f);
}

void AApexCar::ShowAt(const FVector& Where, const FQuat& Facing)
{
	Chassis->SetSimulatePhysics(false);
	SetActorLocationAndRotation(Where, Facing, false, nullptr, ETeleportType::TeleportPhysics);
	bShowroom = true;
}

void AApexCar::SetFrozen(bool bFrozen, const apex::CarSlot& Slot)
{
	if (IsHidden()) return;
	Chassis->SetSimulatePhysics(!bFrozen);
	if (!bFrozen)
	{
		Teleport(Slot);
		return;
	}
	apex::SynthTargets Silent;
	Silent.gain = 0.f;
	Audio->SetTargets(Silent);
}

void AApexCar::SetCarActive(bool bActive)
{
	if (IsHidden() == !bActive && Chassis->IsSimulatingPhysics() == bActive) return;
	SetActorHiddenInGame(!bActive);
	SetActorEnableCollision(bActive);
	Chassis->SetSimulatePhysics(bActive);
	if (!bActive)
	{
		apex::SynthTargets Silent;
		Silent.gain = 0.f;
		Audio->SetTargets(Silent);
		for (UPointLightComponent* B : Beacons) B->SetIntensity(0.f);
	}
}

void AApexCar::ReadPhysics(apex::CarSlot& Slot) const
{
	apex::RigidState& B = Slot.v.body;
	B.pos = FromUE(Chassis->GetComponentLocation());
	B.rot = FromUE(Chassis->GetComponentQuat());
	B.vel = FromUE(Chassis->GetPhysicsLinearVelocity());
	const FVector W = Chassis->GetPhysicsAngularVelocityInRadians();
	B.angVel = apex::Vec3(W.X, W.Y, W.Z);
}

void AApexCar::Teleport(const apex::CarSlot& Slot)
{
	const apex::RigidState& B = Slot.v.body;
	SetActorLocationAndRotation(ToUE(B.pos), ToUE(B.rot), false, nullptr, ETeleportType::TeleportPhysics);
	Chassis->SetPhysicsLinearVelocity(ToUE(B.vel));
	Chassis->SetPhysicsAngularVelocityInRadians(DirToUE(B.angVel));
	bSnapCamera = true;
}

void AApexCar::Drive(apex::CarSlot& Slot, float DeltaSeconds)
{
	apex::Vehicle& V = Slot.v;
	const apex::RigidState Before = V.body;
	V.advance(DeltaSeconds);
	const apex::Vec3 Accel = (V.body.vel - Before.vel) * (1.0 / DeltaSeconds);
	const apex::Vec3 Spin = (V.body.angVel - Before.angVel) * (1.0 / DeltaSeconds);
	Chassis->AddForce(ToUE(Accel), NAME_None, true);
	Chassis->AddTorqueInRadians(DirToUE(Spin), NAME_None, true);
}

void AApexCar::UpdateVisuals(const apex::CarSlot& Slot, float DeltaSeconds, float Volume)
{
	const apex::Vehicle& V = Slot.v;
	SpeedMs = float(V.speed);
	DriftAngle = float(V.driftAngle);
	bNitro = V.nitroActive;

	double Squeal = 0, Rumble = 0;
	for (int32 I = 0; I < 4; ++I)
	{
		const apex::WheelState& W = V.wheel[I];
		apex::Vec3 Hub = V.wheelAnchor(I);
		Hub.x = AxleX[I < 2 ? 0 : 1]; // the garage can show a model the session is not running
		Hub.z = W.hubDrop;
		const FQuat Rotation = FQuat(FVector::ZAxisVector, W.steer) * FQuat(FVector::YAxisVector, W.spin);
		Hub.y += (I & 1) ? WheelOut : -WheelOut;
		Wheels[I]->SetRelativeLocationAndRotation(ToUE(Hub), Rotation);
		Calipers[I]->SetRelativeLocationAndRotation(ToUE(Hub), FQuat(FVector::ZAxisVector, W.steer));
		if (!W.contact) continue;
		Squeal = FMath::Max(Squeal, apex::saturate((W.tire.saturation - 1.0) / 1.5) * apex::saturate(W.tire.slipSpeed / 6.0));
		if (W.surface == apex::Surface::Kerb) Rumble = 0.6;
	}
	HelmTurn = FMath::FInterpTo(HelmTurn, FMath::Clamp(V.wheel[0].steer * 7.0, -1.9, 1.9), double(DeltaSeconds), 14.0);
	Helm->SetRelativeLocationAndRotation(HelmAt, FQuat(FVector::YAxisVector, apex::Cabin::kRake) * FQuat(FVector::XAxisVector, -HelmTurn));
	if (TailLight) TailLight->SetScalarParameterValue(TEXT("GlowStrength"), V.input.brake > 0.05 ? 32.f : 8.f);

	Flame->SetVisibility(bNitro);
	NitroLight->SetIntensity(bNitro ? FMath::FRandRange(10.f, 18.f) : 0.f);
	if (bNitro)
	{
		const double Length = FMath::FRandRange(0.35, 0.65);
		Flame->SetRelativeLocation(FVector(TailX * 100.0 - 10.0 - 50.0 * Length, 0, -2));
		Flame->SetRelativeScale3D(FVector(0.13, 0.13, Length));
	}
	if (bPolice)
	{
		const bool bRed = FMath::Fmod(GetWorld()->GetTimeSeconds() * 4.5 + Slot.number * 0.13, 1.0) < 0.5;
		Beacons[0]->SetIntensity(bRed ? 100.f : 0.f);
		Beacons[1]->SetIntensity(bRed ? 0.f : 100.f);
	}

	apex::SynthTargets T;
	const apex::CarModel& Model = apex::carModel(Slot.look[apex::CarLook::Model]);
	T.engine = Model.engine;
	T.rpm = float(V.rpm() * Model.redline / V.p.limiterRpm);
	T.load = float(V.appliedThrottle);
	T.squeal = float(Squeal);
	T.speed = bPlayer ? SpeedMs : 0.f;
	T.rumble = float(Rumble);
	T.gain = (bPlayer ? 0.8f : 0.65f) * Volume;
	T.siren = bPolice ? 1.f : 0.f;
	Audio->SetTargets(T);

	if (bPlayer) Shake = FMath::Max(Shake * FMath::Exp(-6.f * DeltaSeconds), FMath::Min(1.f, float(Slot.impact) / 12.f));
}

void AApexCar::OnBodyHit(UPrimitiveComponent*, AActor*, UPrimitiveComponent*, FVector NormalImpulse, const FHitResult& Hit)
{
	if (Hit.ImpactNormal.Z > 0.7) return; // bottoming out on the road is not a crash
	PendingImpact = FMath::Max(PendingImpact, float(NormalImpulse.Size() / (MassKg * 100.0))); // kg cm/s -> m/s
}

void AApexCar::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bPlayer) return;
	if (bShowroom && bInside)
	{
		// In the driver's seat, looking slowly around the cabin.
		const FTransform Seat = Chassis->GetComponentTransform();
		const double Turn = 0.35 + 0.55 * FMath::Sin(GetWorld()->GetTimeSeconds() * 0.35);
		const FVector From = Seat.TransformPosition(ToUE(Eye));
		Camera->SetWorldLocationAndRotation(From, (Seat.TransformPosition(ToUE(Eye) + FVector(FMath::Cos(Turn), FMath::Sin(Turn), -0.30) * 100.0) - From).Rotation());
		Camera->SetFieldOfView(95.f);
		bSnapCamera = true;
		return;
	}
	if (bShowroom)
	{
		const double A = GetWorld()->GetTimeSeconds() * 0.22;
		const FVector Target = Chassis->GetComponentLocation();
		const FVector At = Target + FVector(FMath::Cos(A) * 560.0, FMath::Sin(A) * 560.0, 75.0 + 35.0 * FMath::Sin(A * 1.7));
		// Aim left of the car so it sits clear of the menu panel.
		const FRotator Look = (Target - At).Rotation() - FRotator(0, 13, 0);
		Camera->SetWorldLocationAndRotation(At, Look);
		Camera->SetFieldOfView(52.f);
		bSnapCamera = true;
		return;
	}

	const FTransform Car = Chassis->GetComponentTransform();
	if (CameraMode < 2)
	{
		// Chase: follows a blend of heading and travel direction, so slides show off the car.
		const FVector Forward = Car.GetUnitAxis(EAxis::X);
		const FVector Behind = FVector(Forward.X, Forward.Y, 0).GetSafeNormal().RotateAngleAxis(FMath::RadiansToDegrees(DriftAngle) * 0.55, FVector::UpVector);
		const double Distance = (CameraMode ? 760.0 : 540.0) + SpeedMs * 1.2;
		const FVector WantPos = Car.GetLocation() - Behind * Distance + FVector(0, 0, CameraMode ? 235.0 : 165.0);
		const FVector WantAim = Car.GetLocation() + Behind * 700.0 + FVector(0, 0, 55.0);
		const double A = bSnapCamera ? 1.0 : 1.0 - FMath::Exp(-11.0 * DeltaSeconds);
		const double B = bSnapCamera ? 1.0 : 1.0 - FMath::Exp(-16.0 * DeltaSeconds);
		bSnapCamera = false;
		CameraPos = FMath::Lerp(CameraPos, WantPos, A);
		CameraAim = FMath::Lerp(CameraAim, WantAim, B);
		CameraPos = Car.GetLocation() + (CameraPos - Car.GetLocation()).GetClampedToMaxSize(Distance + 260.0);
	}
	else
	{
		// Driver's eyes, bonnet or bumper.
		const FVector Mount = CameraMode == 2 ? ToUE(Eye) : CameraMode == 3 ? FVector(95, 0, 72) : FVector(NoseX * 100.0 + 10.0, 0, 15);
		CameraPos = Car.TransformPosition(Mount);
		CameraAim = Car.TransformPosition(CameraMode == 2 ? Mount + FVector(3000, 0, -330) : FVector(3000, 0, 40));
		bSnapCamera = true;
	}
	const double Jitter = Shake * 11.0 + FMath::Max(0.0, SpeedMs - 55.0) * 0.05;
	const FVector From = CameraPos + FMath::VRand() * Jitter;
	Camera->SetWorldLocationAndRotation(From, (CameraAim - From).Rotation());
	const float Fov = 72.f + SpeedMs * 0.17f + (bNitro ? 10.f : 0.f);
	Camera->SetFieldOfView(FMath::FInterpTo(Camera->FieldOfView, Fov, DeltaSeconds, 5.f));
}
