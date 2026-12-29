#include "ApexHubScene.h"

#include "ApexBridge.h"
#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	const FVector HubAt(0, 60000, 150000); // beside the garage, clear of every map and its haze
	FLinearColor Tint(int32 Rgb) { return FLinearColor::FromSRGBColor(FColor(uint8(Rgb >> 16), uint8(Rgb >> 8), uint8(Rgb))); }
	FQuat Turn(double Yaw) { return ApexBridge::ToUE(apex::Quat::axisAngle({0, 0, 1}, Yaw)); }
}

FTransform AApexHubScene::CarSpot() { return FTransform(Turn(apex::Hub::kCarYaw), HubAt + ApexBridge::ToUE(apex::Hub::carSpot()) + FVector(0, 0, 47.5)); }

UStaticMeshComponent* AApexHubScene::AddPiece(const TCHAR* Name)
{
	UStaticMeshComponent* C = CreateDefaultSubobject<UStaticMeshComponent>(Name);
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (Quay) C->SetupAttachment(Quay);
	return C;
}

AApexHubScene::AApexHubScene()
{
	Quay = AddPiece(TEXT("Quay"));
	SetRootComponent(Quay);
	Ball = AddPiece(TEXT("Ball"));
	for (int32 I = 0; I < apex::Avatar::kParts; ++I) Player.Add(AddPiece(*FString::Printf(TEXT("Player%d"), I)));
	for (int32 I = 0; I < apex::Avatar::kParts * apex::Hub::kWalkers; ++I) Strollers.Add(AddPiece(*FString::Printf(TEXT("Stroller%d"), I)));
	for (int32 I = 0; I < int32(apex::Hub::people().size()); ++I) People.Add(AddPiece(*FString::Printf(TEXT("Person%d"), I)));
	for (const apex::Hub::Light& At : apex::Hub::lights())
	{
		UPointLightComponent* L = CreateDefaultSubobject<UPointLightComponent>(*FString::Printf(TEXT("Lamp%d"), Lamps.Num()));
		L->SetupAttachment(Quay);
		L->SetRelativeLocation(ApexBridge::ToUE(At.at));
		L->SetIntensityUnits(ELightUnits::Lumens);
		L->SetIntensity(float(3800.0 * At.power));
		L->SetAttenuationRadius(1100.f);
		L->SetLightColor(Tint(At.colour));
		L->SetCastShadows(Lamps.Num() < 5); // the shop interiors; the sun or moon grounds everyone outside
		Lamps.Add(L);
	}
	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(Quay);
}

void AApexHubScene::Paint(UStaticMeshComponent* Piece, const TArray<apex::Mat>& Kinds, const apex::Outfit& Outfit)
{
	for (int32 I = 0; I < Kinds.Num(); ++I)
	{
		UMaterialInstanceDynamic* M = ApexBridge::MakeMaterial(this, Kinds[I]);
		const int32 Colour = Outfit.colour(Kinds[I]);
		if (Colour >= 0) M->SetVectorParameterValue(TEXT("Color"), Tint(Colour));
		Piece->SetMaterial(I, M);
	}
}

void AApexHubScene::Build()
{
	SetActorLocationAndRotation(HubAt, FQuat::Identity, false, nullptr, ETeleportType::TeleportPhysics);
	TArray<apex::Mat> Kinds;
	const apex::Outfit Plain;
	Quay->SetStaticMesh(ApexBridge::SharedMesh(this, TEXT("Hub"), [] { return apex::Hub::place(); }, Kinds));
	Paint(Quay, Kinds, Plain);
	Ball->SetStaticMesh(ApexBridge::SharedMesh(this, TEXT("HubBall"), [] { return apex::Hub::ballMesh(); }, Kinds));
	Paint(Ball, Kinds, Plain);
	for (int32 I = 0; I < People.Num(); ++I)
	{
		const apex::Hub::Person& P = apex::Hub::people()[I];
		People[I]->SetStaticMesh(ApexBridge::SharedMesh(this, FString::Printf(TEXT("Person%d"), I), [I] { return apex::Hub::standing(I); }, Kinds));
		Paint(People[I], Kinds, P.look);
		People[I]->SetRelativeLocationAndRotation(ApexBridge::ToUE(apex::Vec3(P.x, P.y, 0)), Turn(P.yaw));
	}
	for (int32 I = 0; I < Strollers.Num(); ++I)
	{
		const int32 Who = I / apex::Avatar::kParts, Part = I % apex::Avatar::kParts;
		const apex::Outfit Look = apex::Hub::walker(Who);
		Strollers[I]->SetStaticMesh(ApexBridge::SharedMesh(this, FString::Printf(TEXT("Stroller%d_%d"), Who, Part), [&Look, Part] { return apex::Avatar::part(Look, Part); }, Kinds));
		Paint(Strollers[I], Kinds, Look);
	}
}

void AApexHubScene::Dress(const apex::Outfit& Outfit)
{
	Worn = Outfit;
	TArray<apex::Mat> Kinds;
	for (int32 I = 0; I < Player.Num(); ++I)
	{
		Player[I]->SetStaticMesh(ApexBridge::MakeStaticMesh(this, apex::Avatar::part(Outfit, I), Kinds));
		Paint(Player[I], Kinds, Outfit);
	}
}

void AApexHubScene::Pose(const TArray<TObjectPtr<UStaticMeshComponent>>& Figure, int32 First, const apex::Outfit& Outfit, const apex::Motion& Motion, const apex::Vec3& At)
{
	const apex::Quat Facing = apex::Quat::axisAngle({0, 0, 1}, At.z);
	const apex::Avatar::Pose Joints = apex::Avatar::pose(Outfit, Motion);
	for (int32 I = 0; I < apex::Avatar::kParts; ++I)
		Figure[First + I]->SetRelativeLocationAndRotation(ApexBridge::ToUE(apex::Vec3(At.x, At.y, 0) + Facing.rotate(Joints[I].at)), ApexBridge::ToUE(Facing * Joints[I].turn));
}

void AApexHubScene::Step(float DeltaSeconds, double Ahead, double Right, bool bRun, int32& Cash)
{
	const double Dt = FMath::Clamp(double(DeltaSeconds), 0.0, 0.05);
	Visit.update(Dt, Ahead, Right, bRun, Cash);
	Pose(Player, 0, Worn, Visit.motion(), apex::Vec3(Visit.x, Visit.y, Visit.yaw));
	for (int32 I = 0; I < apex::Hub::kWalkers; ++I) Pose(Strollers, I * apex::Avatar::kParts, apex::Hub::walker(I), Visit.walkerMotion(I), Visit.walkerAt(I));
	Ball->SetRelativeLocation(ApexBridge::ToUE(Visit.ball()));

	const apex::Hub::View V = Visit.view(Dt);
	FVector Eye = ApexBridge::ToUE(V.at);
	const FVector Ahead3 = (ApexBridge::ToUE(V.target) - Eye).GetSafeNormal();
	const FQuat Facing = Ahead3.ToOrientationQuat();
	// The core gives a vertical field of view; Unreal wants the horizontal one, at 16:9.
	const double Half = FMath::Tan(FMath::DegreesToRadians(V.fov * 0.5)) * 16.0 / 9.0;
	// A shop's panel covers the left of the screen, so move the view until the player stands clear of it.
	if (Visit.busy >= 0) Eye = Eye - Facing.GetRightVector() * (FVector::Dist(ApexBridge::ToUE(V.target), Eye) * Half * 0.38);
	Camera->SetRelativeLocationAndRotation(Eye, Facing);
	Camera->SetFieldOfView(float(FMath::RadiansToDegrees(2.0 * FMath::Atan(Half))));
	const bool bFace = Visit.busy < 0 && FVector::Dist2D(ApexBridge::ToUE(V.at), ApexBridge::ToUE(apex::Vec3(Visit.x, Visit.y, 0))) < 75.0;
	for (UStaticMeshComponent* P : Player) P->SetVisibility(!bFace); // backed against a wall: do not look through the head
}

void AApexHubScene::SetOpen(bool bOpen)
{
	SetActorHiddenInGame(!bOpen);
	for (UPointLightComponent* L : Lamps) L->SetVisibility(bOpen);
}
