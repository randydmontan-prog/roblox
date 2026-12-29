#include "ApexWorld.h"

#include "ApexBridge.h"
#include "ApexCar.h"
#include "ApexHub.h"
#include "ApexShowroom.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Engine/StaticMesh.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/PackageName.h"
#include "PhysicsEngine/BodySetup.h"
#include "ProceduralMeshComponent.h"
#include "UObject/Package.h"

using namespace ApexBridge;

namespace
{
	constexpr int32 ChunkNodes = 60;  // 120 m of road per piece
	constexpr int32 PuffCount = 220;
	constexpr int32 SkidCount = 2400;
	constexpr int32 LampLights = 14;

	FString BakedPath(int32 Map, const FString& Name) { return FString::Printf(TEXT("/Game/Generated/Meshes/SM_Map%d_%s"), Map, *Name); }

	/** Visits every piece of a circuit once: name, mesh, needs collision. */
	void ForEachPiece(const apex::Track& T, TFunctionRef<void(const FString&, const apex::Mesh&, bool)> Visit)
	{
		const apex::TrackMesh M(T);
		for (int32 I = 0, N = 0; I < T.count(); I += ChunkNodes, ++N)
		{
			const int32 To = FMath::Min(I + ChunkNodes, T.count());
			Visit(FString::Printf(TEXT("Road%03d"), N), M.roadChunk(I, To), true);
			Visit(FString::Printf(TEXT("Detail%03d"), N), M.detailChunk(I, To), false);
			Visit(FString::Printf(TEXT("Wall%03d"), N), M.wallChunk(I, To), true); // collision only
		}
		Visit(TEXT("Landmarks"), M.landmarks(), false);
		Visit(TEXT("Crowd"), M.crowd(), false);
		Visit(TEXT("Scenery"), M.scenery(7), false);
		double X0, Y0, X1, Y1;
		M.bounds(700, X0, Y0, X1, Y1);
		Visit(TEXT("Terrain"), M.terrain(X0, Y0, int((X1 - X0) / 8), int((Y1 - Y0) / 8), 8), false);
	}

	FLinearColor Rgb(const double* C) { return FLinearColor(float(C[0]), float(C[1]), float(C[2])); }
}

AApexWorld::AApexWorld()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

template <class T> T* AApexWorld::AddPart(const TCHAR* Name)
{
	T* C = NewObject<T>(this, MakeUniqueObjectName(this, T::StaticClass(), Name));
	C->SetupAttachment(GetRootComponent());
	AddInstanceComponent(C);
	return C;
}

void AApexWorld::Build(const apex::Track& Track, int32 MapIndex, double Wetness)
{
	Materials.Reset();
	for (int32 K = 0; K < apex::kMatCount; ++K) Materials.Add(MakeMaterial(this, apex::Mat(K), Wetness));
	if (Track.info.theme != apex::Theme::Desert) Materials[int32(apex::Mat::Rock)]->SetScalarParameterValue(TEXT("Grey"), 1.f);

	// Baked assets bring Nanite and distance fields; without them the same geometry is made live.
	const bool bBaked = FPackageName::DoesPackageExist(BakedPath(MapIndex, TEXT("Terrain")));
	if (!bBaked)
	{
		UE_LOG(LogTemp, Warning, TEXT("Neon Redline: map %d is not baked; using live geometry (no Nanite). See README, 'Bake'."), MapIndex);
	}
	ForEachPiece(Track, [&](const FString& Name, const apex::Mesh& Mesh, bool bCollision) {
		if (Mesh.triangles() == 0) return;
		const bool bCollisionOnly = Name.StartsWith(TEXT("Wall"));
		const FString Path = BakedPath(MapIndex, Name);
		UStaticMesh* Asset = bBaked && FPackageName::DoesPackageExist(Path) ? LoadObject<UStaticMesh>(nullptr, *(Path + TEXT(".") + FPackageName::GetShortName(Path))) : nullptr;
		if (!Asset)
		{
			AddPiece(Name, Mesh, bCollision, bCollisionOnly);
			return;
		}
		UStaticMeshComponent* C = AddPart<UStaticMeshComponent>(*Name);
		C->SetMobility(EComponentMobility::Movable);
		C->SetStaticMesh(Asset);
		C->SetVisibility(!bCollisionOnly);
		C->SetCastShadow(!bCollisionOnly && !Name.StartsWith(TEXT("Terrain")));
		C->SetCollisionEnabled(bCollision ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
		C->SetCollisionResponseToAllChannels(ECR_Block);
		const TArray<FStaticMaterial>& Slots = Asset->GetStaticMaterials();
		for (int32 I = 0; I < Slots.Num(); ++I)
		{
			const int32 Kind = FCString::Atoi(*Slots[I].MaterialSlotName.ToString().RightChop(3)); // "Mat12"
			if (Materials.IsValidIndex(Kind)) C->SetMaterial(I, Materials[Kind]);
		}
		C->RegisterComponent();
	});

	Lamps.Reset();
	for (const apex::Vec3& L : apex::TrackMesh(Track).lampPositions()) Lamps.Add(ToUE(L));
	LampPool.Reset();
	for (int32 I = 0; I < FMath::Min(LampLights, Lamps.Num()); ++I)
	{
		UPointLightComponent* L = AddPart<UPointLightComponent>(TEXT("Lamp"));
		L->SetIntensityUnits(ELightUnits::Lumens);
		L->SetIntensity(900.f); // scaled to this world's 5 lux sunset, not to a real lamp
		L->SetUseTemperature(true);
		L->SetTemperature(2900.f);
		L->SetAttenuationRadius(3200.f);
		L->SetSourceRadius(18.f);
		L->SetVolumetricScatteringIntensity(1.5f);
		L->RegisterComponent();
		LampPool.Add(L);
	}
	BuildSky(Track.info, Wetness);
	BuildPlants(Track);
	BuildGrass(Track);
	BuildEffects();
}

void AApexWorld::AddPiece(const FString& Name, const apex::Mesh& Mesh, bool bCollision, bool bCollisionOnly)
{
	UProceduralMeshComponent* C = AddPart<UProceduralMeshComponent>(*Name);
	C->SetVisibility(!bCollisionOnly);
	C->SetCastShadow(!bCollisionOnly);
	C->bUseAsyncCooking = false; // walls must be solid before the lights go out
	C->SetCollisionEnabled(bCollision ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	C->SetCollisionResponseToAllChannels(ECR_Block);
	C->RegisterComponent();
	Upload(C, Mesh, Materials, bCollision);
}

void AApexWorld::BuildSky(const apex::TrackInfo& Info, double Wetness)
{
	const bool bOvercast = Wetness > 0.3;

	UDirectionalLightComponent* Sun = AddPart<UDirectionalLightComponent>(TEXT("Sun"));
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->SetWorldRotation(FRotator(Info.sunPitch, Info.sunYaw, 0));
	Sun->SetIntensity(float(Info.sunLux) * (bOvercast ? 0.35f : 1.f));
	Sun->SetLightColor(Rgb(Info.sunColor));
	Sun->SetAtmosphereSunLight(true);
	Sun->SetLightSourceAngle(bOvercast ? 6.f : 0.5357f); // the sun's real angular size gives real penumbrae
	Sun->SetDynamicShadowDistanceMovableLight(18000.f);
	Sun->bCastCloudShadows = true;
	Sun->bCastVolumetricShadow = true;
	Sun->RegisterComponent();

	AddPart<USkyAtmosphereComponent>(TEXT("Atmosphere"))->RegisterComponent();
	AddPart<UVolumetricCloudComponent>(TEXT("Clouds"))->RegisterComponent();

	USkyLightComponent* Sky = AddPart<USkyLightComponent>(TEXT("SkyLight"));
	Sky->SetMobility(EComponentMobility::Movable);
	Sky->bRealTimeCapture = true; // ambient and reflections follow the actual sky
	Sky->SetIntensity(Info.night ? 1.4f : 1.f);
	Sky->RegisterComponent();

	UExponentialHeightFogComponent* Fog = AddPart<UExponentialHeightFogComponent>(TEXT("Haze"));
	Fog->SetFogDensity(float(Info.fogDensity) * (bOvercast ? 2.5f : 1.f));
	Fog->SetFogHeightFalloff(0.12f);
	Fog->SetFogInscatteringColor(Rgb(Info.fogColor) * 0.25f);
	Fog->SetVolumetricFog(true);
	Fog->SetVolumetricFogScatteringDistribution(0.35f);
	Fog->RegisterComponent();

	UPostProcessComponent* Post = AddPart<UPostProcessComponent>(TEXT("Lens"));
	Post->bUnbound = true;
	FPostProcessSettings& P = Post->Settings;
#define APEX_SET(Field, Value) P.bOverride_##Field = true; P.Field = Value
	APEX_SET(DynamicGlobalIlluminationMethod, EDynamicGlobalIlluminationMethod::Lumen);
	APEX_SET(ReflectionMethod, EReflectionMethod::Lumen);
	// Quality comes from the graphics preset; overriding it here would break the frame budget.
	APEX_SET(LumenSceneLightingQuality, 1.f);
	APEX_SET(LumenReflectionQuality, 1.f);
	APEX_SET(LumenFrontLayerTranslucencyReflections, false); // glass uses cheaper sky reflections
	// Camera: gentle eye adaptation, light bloom, half-shutter blur capped low.
	APEX_SET(AutoExposureSpeedUp, 2.5f);
	APEX_SET(AutoExposureSpeedDown, 1.2f);
	APEX_SET(AutoExposureBias, Info.night ? 0.3f : 0.f);
	APEX_SET(BloomIntensity, Info.night ? 0.5f : 0.22f);
	APEX_SET(MotionBlurAmount, 0.22f);
	APEX_SET(MotionBlurMax, 1.5f);
	APEX_SET(VignetteIntensity, 0.25f);
	APEX_SET(SceneFringeIntensity, 0.15f);
	APEX_SET(FilmGrainIntensity, 0.08f);
	// Grade: one small push per map, so each has a mood without looking filtered.
	const FVector4 Neutral(1, 1, 1, 1);
	APEX_SET(ColorSaturation, bOvercast ? FVector4(0.88, 0.88, 0.90, 1) : FVector4(0.96, 0.96, 0.96, 1));
	APEX_SET(ColorContrast, FVector4(1.04, 1.04, 1.04, 1));
	APEX_SET(ColorGainShadows, Info.theme == apex::Theme::NeonCoast ? FVector4(0.96, 0.95, 1.08, 1) : Neutral);
#undef APEX_SET
	Post->RegisterComponent();
}

void AApexWorld::BuildPlants(const apex::Track& Track)
{
	const std::vector<apex::TrackMesh::Plant> All = apex::TrackMesh(Track).plants(7);
	for (int32 K = 0; K < apex::TrackMesh::kPlantKinds; ++K)
	{
		TArray<FTransform> At;
		for (const apex::TrackMesh::Plant& P : All)
			if (P.kind == K) At.Add(FTransform(FQuat(FVector::ZAxisVector, P.at.yaw), ToUE(P.at.pos), FVector(P.at.scale)));
		if (At.Num() == 0) continue;
		const bool bShrub = K >= 6;
		TArray<apex::Mat> Kinds;
		UHierarchicalInstancedStaticMeshComponent* C = AddPart<UHierarchicalInstancedStaticMeshComponent>(TEXT("Plants"));
		C->SetStaticMesh(SharedMesh(this, FString::Printf(TEXT("Plant%d"), K), [K] { return apex::TrackMesh::plant(K); }, Kinds));
		for (int32 I = 0; I < Kinds.Num(); ++I) C->SetMaterial(I, Materials[int32(Kinds[I])]);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		if (bShrub) C->SetCullDistances(22000, 30000);
		C->WorldPositionOffsetDisableDistance = 6000; // distant trees stand still, so their shadows stay cached
		C->RegisterComponent();
		C->AddInstances(At, false, true);
	}
}

void AApexWorld::BuildGrass(const apex::Track& Track)
{
	const std::vector<apex::TrackMesh::Placement> Spots = apex::TrackMesh(Track).grassSpots(3);
	if (Spots.empty()) return;
	constexpr int32 Variants = 4;
	for (int32 V = 0; V < Variants; ++V)
	{
		TArray<apex::Mat> Kinds;
		UHierarchicalInstancedStaticMeshComponent* C = AddPart<UHierarchicalInstancedStaticMeshComponent>(TEXT("Grass"));
		C->SetStaticMesh(SharedMesh(this, FString::Printf(TEXT("Tuft%d"), V), [V] { return apex::TrackMesh::grassTuft(5 + V); }, Kinds));
		C->WorldPositionOffsetDisableDistance = 3000;
		UMaterialInstanceDynamic* M = MakeMaterial(this, apex::Mat::Foliage);
		M->SetVectorParameterValue(TEXT("Color"), Track.info.theme == apex::Theme::Desert ? FLinearColor(0.42f, 0.30f, 0.12f) : FLinearColor(0.085f, 0.13f, 0.028f));
		C->SetMaterial(0, M);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCullDistances(6000, 11000);
		C->SetCastShadow(false); // contact shadows do the job at this size
		C->RegisterComponent();
		TArray<FTransform> At;
		for (size_t I = V; I < Spots.size(); I += Variants)
		{
			const apex::TrackMesh::Placement& P = Spots[I];
			At.Add(FTransform(FQuat(FVector::ZAxisVector, P.yaw), ToUE(P.pos), FVector(0.35 + P.scale, 0.35 + P.scale, P.scale)));
		}
		C->AddInstances(At, false, true);
	}
}

void AApexWorld::BuildEffects()
{
	UStaticMesh* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
	auto Make = [&](const TCHAR* Name, const TCHAR* Material, int32 Count) -> UInstancedStaticMeshComponent* {
		UMaterialInterface* M = LoadGenerated(Material);
		if (!Plane || !M) return nullptr; // opaque squares would look worse than nothing
		UInstancedStaticMeshComponent* C = AddPart<UInstancedStaticMeshComponent>(Name);
		C->SetStaticMesh(Plane);
		C->SetMaterial(0, M);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCastShadow(false);
		C->SetNumCustomDataFloats(1);
		C->RegisterComponent();
		TArray<FTransform> Hidden;
		Hidden.Init(FTransform(FQuat::Identity, FVector(0, 0, -100000), FVector(0.001)), Count);
		C->AddInstances(Hidden, false, true);
		return C;
	};
	Smoke = Make(TEXT("Smoke"), TEXT("M_Smoke"), PuffCount);
	Skids = Make(TEXT("Skids"), TEXT("M_Skid"), SkidCount);
	Puffs.SetNum(PuffCount);
}

void AApexWorld::AddTyreEffects(const apex::CarSlot& Slot, float DeltaSeconds)
{
	for (int32 I = 0; I < 4; ++I)
	{
		const apex::WheelState& W = Slot.v.wheel[I];
		const uint64 Key = uint64(Slot.number) * 4 + I;
		const bool bPaved = W.surface == apex::Surface::Asphalt || W.surface == apex::Surface::Kerb;
		const double Slide = W.contact ? apex::saturate((W.tire.slipSpeed - 2.5) / 9.0) : 0.0;
		if (Slide <= 0 || (bPaved && W.tire.saturation < 1.1))
		{
			LastSkid.Remove(Key);
			continue;
		}
		const FVector Point = ToUE(Slot.v.ground[I].point);
		const FVector Normal = DirToUE(Slot.v.ground[I].normal);
		if (Smoke && FMath::FRand() < Slide * DeltaSeconds * 45.0)
		{
			FPuff& P = Puffs[NextPuff];
			NextPuff = (NextPuff + 1) % PuffCount;
			P.Pos = Point + FVector(0, 0, 18);
			P.Vel = ToUE(Slot.v.body.vel) * 0.18 + FMath::VRand() * 60.0 + FVector(0, 0, 70);
			P.Age = 0.f;
			P.Life = FMath::FRandRange(0.9f, 1.8f);
			P.Size = FMath::FRandRange(0.7f, 1.2f);
			P.Alpha = float(Slide) * 0.42f;
		}
		if (!Skids || !bPaved) continue;
		if (const FVector* Last = LastSkid.Find(Key))
		{
			const FVector Step = Point - *Last;
			const double Length = Step.Size();
			if (Length < 35.0) continue;
			if (Length < 500.0)
			{
				const FQuat Turn = FRotationMatrix::MakeFromZX(Normal, Step).ToQuat();
				Skids->UpdateInstanceTransform(NextSkid, FTransform(Turn, (Point + *Last) * 0.5 + Normal * 0.8, FVector(Length * 0.0104, 0.27, 1.0)), true, true, true);
				Skids->SetCustomDataValue(NextSkid, 0, float(Slide) * 0.75f, true);
				NextSkid = (NextSkid + 1) % SkidCount;
			}
		}
		LastSkid.Add(Key, Point);
	}
}

void AApexWorld::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const APlayerCameraManager* View = UGameplayStatics::GetPlayerCameraManager(this, 0);
	if (!View) return;
	const FVector Eye = View->GetCameraLocation();

	if (Smoke)
	{
		TArray<FTransform> At;
		At.Reserve(PuffCount);
		for (int32 I = 0; I < PuffCount; ++I)
		{
			FPuff& P = Puffs[I];
			P.Age += DeltaSeconds;
			if (P.Age > P.Life)
			{
				At.Add(FTransform(FQuat::Identity, FVector(0, 0, -100000), FVector(0.001)));
				continue;
			}
			P.Vel *= FMath::Exp(-1.6 * DeltaSeconds);
			P.Pos += P.Vel * DeltaSeconds;
			const float Age = P.Age / P.Life;
			At.Add(FTransform(FRotationMatrix::MakeFromZ(Eye - P.Pos).ToQuat(), P.Pos, FVector(P.Size * (0.6f + 3.2f * Age))));
			Smoke->SetCustomDataValue(I, 0, P.Alpha * FMath::Square(1.f - Age) * FMath::Min(1.f, Age * 12.f), false);
		}
		Smoke->BatchUpdateInstancesTransforms(0, At, true, true, true);
	}

	// Real lights only where they can be seen; far lamps keep their glowing heads.
	LampTimer -= DeltaSeconds;
	if (LampPool.Num() == 0 || LampTimer > 0.f) return;
	LampTimer = 0.25f;
	const FVector Focus = Eye + View->GetCameraRotation().Vector() * 4500.0;
	Lamps.Sort([&Focus](const FVector& A, const FVector& B) { return FVector::DistSquared(A, Focus) < FVector::DistSquared(B, Focus); });
	// Keep lights that are already in place, so none of them flicker.
	TArray<FVector> Wanted(Lamps.GetData(), LampPool.Num());
	TArray<UPointLightComponent*> Free;
	for (UPointLightComponent* L : LampPool)
		if (Wanted.RemoveAll([L](const FVector& P) { return P.Equals(L->GetComponentLocation(), 1.0); }) == 0) Free.Add(L);
	for (int32 I = 0; I < Wanted.Num() && I < Free.Num(); ++I) Free[I]->SetWorldLocation(Wanted[I]);
}

#if WITH_EDITOR
static FString BakeOne(const FString& Path, const apex::Mesh& Source, bool bCollision)
{
	UPackage* Package = CreatePackage(*Path);
	Package->FullyLoad();
	TArray<apex::Mat> Kinds;
	UStaticMesh* Mesh = MakeStaticMesh(Package, Source, Kinds, *FPackageName::GetShortName(Path));
	if (bCollision)
	{
		Mesh->CreateBodySetup();
		Mesh->GetBodySetup()->CollisionTraceFlag = CTF_UseComplexAsSimple;
	}
	FAssetRegistryModule::AssetCreated(Mesh);
	Mesh->MarkPackageDirty();
	return Path;
}
#endif

TArray<FString> UApexBakeLibrary::BakeMap(int32 MapIndex)
{
	TArray<FString> Out;
#if WITH_EDITOR
	ForEachPiece(apex::Track::make(MapIndex), [&](const FString& Name, const apex::Mesh& Source, bool bCollision) {
		if (Source.triangles() == 0) return;
		Out.Add(BakeOne(BakedPath(MapIndex, Name), Source, bCollision));
	});
#endif
	return Out;
}

TArray<FString> UApexBakeLibrary::BakeShared()
{
	TArray<FString> Out;
#if WITH_EDITOR
	using EPart = FApexCarMeshes::EPart;
	auto Part = [&Out](EPart P, int32 Kind, int32 Variant) { Out.Add(BakeOne(SharedPath(FApexCarMeshes::PartName(P, Kind, Variant)), FApexCarMeshes::Build(P, Kind, Variant), false)); };
	for (int32 C = 0; C < apex::kCarModels; ++C)
	{
		Part(EPart::Body, C, 0);
		Part(EPart::Steering, C, 0);
		for (int32 V = 1; V < apex::CarLook::choices(apex::CarLook::Wing); ++V) Part(EPart::Wing, C, V);
		for (int32 V = 1; V < apex::CarLook::choices(apex::CarLook::Kit); ++V) Part(EPart::Kit, C, V);
	}
	for (int32 Side = 0; Side < 2; ++Side)
	{
		for (int32 K = 0; K < apex::CarLook::choices(apex::CarLook::Wheels); ++K) Part(EPart::Wheel, K, Side);
		Part(EPart::Caliper, 0, Side);
	}
	Out.Add(BakeOne(SharedPath(TEXT("Garage")), apex::Showroom::room(), false));
	Out.Add(BakeOne(SharedPath(TEXT("Hub")), apex::Hub::place(), false));
	Out.Add(BakeOne(SharedPath(TEXT("HubBall")), apex::Hub::ballMesh(), false));
	for (int32 I = 0; I < int32(apex::Hub::people().size()); ++I) Out.Add(BakeOne(SharedPath(FString::Printf(TEXT("Person%d"), I)), apex::Hub::standing(I), false));
	for (int32 Who = 0; Who < apex::Hub::kWalkers; ++Who)
		for (int32 I = 0; I < apex::Avatar::kParts; ++I) Out.Add(BakeOne(SharedPath(FString::Printf(TEXT("Stroller%d_%d"), Who, I)), apex::Avatar::part(apex::Hub::walker(Who), I, 0.6), false));
	for (int32 K = 0; K < apex::TrackMesh::kPlantKinds; ++K) Out.Add(BakeOne(SharedPath(FString::Printf(TEXT("Plant%d"), K)), apex::TrackMesh::plant(K), false));
	for (int32 V = 0; V < 4; ++V) Out.Add(BakeOne(SharedPath(FString::Printf(TEXT("Tuft%d"), V)), apex::TrackMesh::grassTuft(5 + V), false));
#endif
	return Out;
}
