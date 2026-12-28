#include "ApexGarageRoom.h"

#include "ApexBridge.h"
#include "ApexShowroom.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	const FVector RoomAt(0, 0, 150000); // 1.5 km up: clear of every map and its haze
}

FVector AApexGarageRoom::CarSpot() { return RoomAt + FVector(0, 0, 47.5); }

AApexGarageRoom::AApexGarageRoom()
{
	Room = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Room"));
	Room->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetRootComponent(Room);
	for (const apex::Vec3& At : apex::Showroom::lights())
	{
		UPointLightComponent* L = CreateDefaultSubobject<UPointLightComponent>(*FString::Printf(TEXT("Lamp%d"), Lamps.Num()));
		L->SetupAttachment(Room);
		L->SetRelativeLocation(ApexBridge::ToUE(At) - FVector(0, 0, 110));
		L->SetIntensityUnits(ELightUnits::Lumens);
		L->SetIntensity(5200.f);
		L->SetAttenuationRadius(1600.f);
		L->SetLightColor(FLinearColor(1.f, 0.86f, 0.70f));
		L->SetCastShadows(Lamps.Num() % 2 == 0); // half the lamps are enough for grounding shadows
		Lamps.Add(L);
	}
}

void AApexGarageRoom::Build()
{
	TArray<apex::Mat> Kinds;
	Room->SetStaticMesh(ApexBridge::SharedMesh(this, TEXT("Garage"), [] { return apex::Showroom::room(); }, Kinds));
	for (int32 I = 0; I < Kinds.Num(); ++I)
	{
		UMaterialInstanceDynamic* M = ApexBridge::MakeMaterial(this, Kinds[I]);
		if (Kinds[I] == apex::Mat::LampGlow) M->SetScalarParameterValue(TEXT("GlowStrength"), 14.f);
		Room->SetMaterial(I, M);
	}
	SetActorLocationAndRotation(RoomAt, FQuat::Identity, false, nullptr, ETeleportType::TeleportPhysics);
}
