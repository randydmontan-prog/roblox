#include "ApexBridge.h"

#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSourceData.h"
#include "MaterialDomain.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "MeshDescription.h"
#include "MeshDescriptionBuilder.h"
#include "Misc/PackageName.h"
#include "ProceduralMeshComponent.h"
#include "StaticMeshAttributes.h"

namespace
{
	struct FSurfaceLook
	{
		const TCHAR* Master;  // under /Game/Generated
		const TCHAR* Hex;     // sRGB
		float Roughness;
		float Metallic;
		const TCHAR* Glow;    // sRGB, or null
		float GlowStrength;
	};

	// Same order as apex::Mat.
	const FSurfaceLook Looks[] = {
		{TEXT("M_Paint"), TEXT("E0341F"), 0.28f, 0.45f, nullptr, 0},       // Paint
		{TEXT("M_Paint"), TEXT("F2F2F2"), 0.30f, 0.10f, nullptr, 0},       // Accent
		{TEXT("M_Surface"), TEXT("0C0D0F"), 0.42f, 0.10f, nullptr, 0},     // Carbon
		{TEXT("M_Glass"), TEXT("06080A"), 0.04f, 0.00f, nullptr, 0},       // Glass
		{TEXT("M_Surface"), TEXT("FFFFFF"), 0.10f, 0.00f, TEXT("FFF3D8"), 60}, // HeadLight
		{TEXT("M_Surface"), TEXT("550404"), 0.20f, 0.00f, TEXT("FF1208"), 12}, // TailLight
		{TEXT("M_Surface"), TEXT("A9ADB3"), 0.24f, 1.00f, nullptr, 0},     // Rim
		{TEXT("M_Surface"), TEXT("121212"), 0.88f, 0.00f, nullptr, 0},     // Rubber
		{TEXT("M_Surface"), TEXT("6E6A66"), 0.35f, 1.00f, nullptr, 0},     // Disc
		{TEXT("M_Paint"), TEXT("E0B000"), 0.35f, 0.00f, nullptr, 0},       // Caliper
		{TEXT("M_Asphalt"), TEXT("FFFFFF"), 0.90f, 0.00f, nullptr, 0},     // Asphalt
		{TEXT("M_RoadPaint"), TEXT("D8D8D4"), 0.65f, 0.00f, nullptr, 0},     // WhiteLine
		{TEXT("M_RoadPaint"), TEXT("A01510"), 0.60f, 0.00f, nullptr, 0},     // KerbRed
		{TEXT("M_Grass"), TEXT("FFFFFF"), 0.95f, 0.00f, nullptr, 0},       // Grass
		{TEXT("M_Sand"), TEXT("C9BDA8"), 0.98f, 0.00f, nullptr, 0},        // Gravel
		{TEXT("M_Concrete"), TEXT("FFFFFF"), 0.88f, 0.00f, nullptr, 0},    // Concrete
		{TEXT("M_Surface"), TEXT("80868C"), 0.42f, 0.90f, nullptr, 0},     // Steel
		{TEXT("M_Foliage"), TEXT("3C5A24"), 0.80f, 0.00f, nullptr, 0},     // Foliage
		{TEXT("M_Bark"), TEXT("FFFFFF"), 0.95f, 0.00f, nullptr, 0},     // Bark
		{TEXT("M_Surface"), TEXT("1F4C93"), 0.60f, 0.00f, nullptr, 0},     // Seat
		{TEXT("M_Concrete"), TEXT("FFFFFF"), 0.75f, 0.00f, nullptr, 0},    // Building
		{TEXT("M_Paint"), TEXT("0E1620"), 0.05f, 0.30f, nullptr, 0},       // Window
		{TEXT("M_Surface"), TEXT("1147A8"), 0.45f, 0.00f, nullptr, 0},     // BoardBlue
		{TEXT("M_Surface"), TEXT("E8B51C"), 0.50f, 0.00f, nullptr, 0},     // BoardYellow
		{TEXT("M_Surface"), TEXT("151515"), 0.92f, 0.00f, nullptr, 0},     // TyreWall
		{TEXT("M_Concrete"), TEXT("CFC6C0"), 0.90f, 0.00f, nullptr, 0},    // Sidewalk
		{TEXT("M_Sand"), TEXT("FFFFFF"), 0.98f, 0.00f, nullptr, 0},        // Sand
		{TEXT("M_Rock"), TEXT("FFFFFF"), 0.92f, 0.00f, nullptr, 0},        // Rock
		{TEXT("M_Water"), TEXT("0A2C3C"), 0.06f, 0.00f, nullptr, 0},       // Water
		{TEXT("M_Concrete"), TEXT("C99A86"), 0.80f, 0.00f, nullptr, 0},    // PastelPink
		{TEXT("M_Concrete"), TEXT("9DB4A6"), 0.80f, 0.00f, nullptr, 0},    // PastelMint
		{TEXT("M_Concrete"), TEXT("DCCDAE"), 0.80f, 0.00f, nullptr, 0},    // PastelCream
		{TEXT("M_Surface"), TEXT("401028"), 0.40f, 0.00f, TEXT("FF2A8C"), 40}, // NeonPink
		{TEXT("M_Surface"), TEXT("08333A"), 0.40f, 0.00f, TEXT("18DCFF"), 40}, // NeonCyan
		{TEXT("M_Surface"), TEXT("443010"), 0.40f, 0.00f, TEXT("FFB868"), 80}, // LampGlow
		{TEXT("M_Surface"), TEXT("4A3A22"), 0.30f, 0.00f, TEXT("FFB25A"), 5},  // LitWindow
		{TEXT("M_Surface"), TEXT("4A6B3B"), 0.85f, 0.00f, nullptr, 0},     // Cactus
		{TEXT("M_Asphalt"), TEXT("B8B8BC"), 0.92f, 0.00f, nullptr, 0},     // Patch
		{TEXT("M_Surface"), TEXT("121315"), 0.62f, 0.00f, nullptr, 0},     // Tar
		{TEXT("M_Surface"), TEXT("6B5A45"), 0.98f, 0.00f, nullptr, 0},     // Dirt
		{TEXT("M_Surface"), TEXT("6D5C4A"), 0.88f, 0.00f, nullptr, 0},     // Wood
		{TEXT("M_Surface"), TEXT("0D0E10"), 0.82f, 0.00f, nullptr, 0},     // Interior
		{TEXT("M_Leaf"), TEXT("FFFFFF"), 0.75f, 0.00f, nullptr, 0},        // Leaf
		{TEXT("M_Needle"), TEXT("FFFFFF"), 0.80f, 0.00f, nullptr, 0},      // Needle
		{TEXT("M_Surface"), TEXT("5F7462"), 0.98f, 0.00f, nullptr, 0},     // Hill
		{TEXT("M_Brick"), TEXT("FFFFFF"), 0.90f, 0.00f, nullptr, 0},       // Brick
		{TEXT("M_Stone"), TEXT("FFFFFF"), 0.80f, 0.00f, nullptr, 0},       // Stone
		{TEXT("M_Paving"), TEXT("FFFFFF"), 0.85f, 0.00f, nullptr, 0},      // Paving
		{TEXT("M_City"), TEXT("FFFFFF"), 0.80f, 0.00f, TEXT("FFFFFF"), 4}, // Atlas
		{TEXT("M_RoadPaint"), TEXT("C8901C"), 0.62f, 0.00f, nullptr, 0},   // YellowLine
		{TEXT("M_RoadPaint"), TEXT("8A4A35"), 0.80f, 0.00f, nullptr, 0},   // BikeLane
		{TEXT("M_Paint"), TEXT("E0341F"), 0.28f, 0.45f, nullptr, 0},       // Hood
		{TEXT("M_Paint"), TEXT("E0341F"), 0.28f, 0.45f, nullptr, 0},       // Stripe
		{TEXT("M_Paint"), TEXT("E0341F"), 0.28f, 0.45f, nullptr, 0},       // Sash
		{TEXT("M_Surface"), TEXT("4A4D55"), 0.70f, 0.00f, nullptr, 0},     // Trim
		{TEXT("M_Surface"), TEXT("202428"), 0.40f, 0.00f, TEXT("DCEBFF"), 6},  // Dial
		{TEXT("M_Skin"), TEXT("BE8A62"), 0.48f, 0.00f, nullptr, 0},     // Skin
		{TEXT("M_Skin"), TEXT("9A5A48"), 0.40f, 0.00f, nullptr, 0},     // Lip
		{TEXT("M_Cloth"), TEXT("2E1F16"), 0.55f, 0.00f, nullptr, 0},     // Hair
		{TEXT("M_Cloth"), TEXT("E6E4DE"), 0.88f, 0.00f, nullptr, 0},     // Top
		{TEXT("M_Cloth"), TEXT("25272B"), 0.88f, 0.00f, nullptr, 0},     // TopTrim
		{TEXT("M_Cloth"), TEXT("2F4566"), 0.90f, 0.00f, nullptr, 0},     // Bottoms
		{TEXT("M_Cloth"), TEXT("E6E4DE"), 0.65f, 0.00f, nullptr, 0},     // Shoe
		{TEXT("M_Surface"), TEXT("E9E6DF"), 0.75f, 0.00f, nullptr, 0},     // Sole
		{TEXT("M_Cloth"), TEXT("B3261E"), 0.85f, 0.00f, nullptr, 0},     // Hat
		{TEXT("M_Surface"), TEXT("C98B3E"), 0.80f, 0.00f, nullptr, 0},     // Thread
		{TEXT("M_Surface"), TEXT("CFC8BE"), 0.08f, 0.00f, nullptr, 0},     // Eye
		{TEXT("M_Surface"), TEXT("6A4526"), 0.08f, 0.00f, nullptr, 0},     // Iris
		{TEXT("M_Lens"), TEXT("FFFFFF"), 0.03f, 0.00f, nullptr, 0},        // Lens
		{TEXT("M_Lens"), TEXT("B00408"), 0.04f, 0.00f, nullptr, 0},        // RedLens
		{TEXT("M_Surface"), TEXT("E6E8EA"), 0.07f, 1.00f, nullptr, 0},     // Chrome
		{TEXT("M_Surface"), TEXT("9C9D9E"), 0.52f, 0.85f, nullptr, 0},     // Cast
		{TEXT("M_Surface"), TEXT("7A3A06"), 0.25f, 0.00f, TEXT("FF7A10"), 2}, // Amber
		{TEXT("M_Surface"), TEXT("B8744A"), 0.30f, 1.00f, nullptr, 0},     // Copper
		{TEXT("M_Surface"), TEXT("D9D6C6"), 0.45f, 0.00f, nullptr, 0},     // LitPlastic
	};
	static_assert(UE_ARRAY_COUNT(Looks) == apex::kMatCount, "Every apex::Mat needs a look");

	FLinearColor Srgb(const TCHAR* Hex) { return FLinearColor::FromSRGBColor(FColor::FromHex(Hex)); }
}

UMaterialInterface* ApexBridge::LoadGenerated(const TCHAR* Name)
{
	const FString Package = FString::Printf(TEXT("/Game/Generated/%s"), Name);
	if (!FPackageName::DoesPackageExist(Package)) return nullptr;
	return LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("%s.%s"), *Package, Name));
}

UMaterialInstanceDynamic* ApexBridge::MakeMaterial(UObject* Outer, apex::Mat Kind, double Wetness)
{
	const FSurfaceLook& L = Looks[int32(Kind)];
	UMaterialInterface* Base = LoadGenerated(L.Master);
	if (!Base)
	{
		// The editor script has not built the materials yet: still playable, just plain.
		static bool bWarned = false;
		if (!bWarned)
		{
			bWarned = true;
			UE_LOG(LogTemp, Warning, TEXT("Neon Redline: /Game/Generated is missing. In the editor run Tools > Execute Python Script > Content/Python/apex_build_materials.py"));
		}
		Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	}
	if (!Base) Base = UMaterial::GetDefaultMaterial(MD_Surface);
	UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Base, Outer);
	M->SetVectorParameterValue(TEXT("Color"), Srgb(L.Hex));
	M->SetScalarParameterValue(TEXT("Roughness"), L.Roughness);
	M->SetScalarParameterValue(TEXT("Metallic"), L.Metallic);
	M->SetScalarParameterValue(TEXT("Wetness"), float(Wetness));
	M->SetVectorParameterValue(TEXT("Glow"), L.Glow ? Srgb(L.Glow) : FLinearColor::Black);
	M->SetScalarParameterValue(TEXT("GlowStrength"), L.GlowStrength);
	return M;
}

int32 ApexBridge::Upload(UProceduralMeshComponent* Target, const apex::Mesh& Source, const TArray<TObjectPtr<UMaterialInstanceDynamic>>& Materials, bool bCollision, int32 FirstSection)
{
	int32 Section = FirstSection;
	for (int32 K = 0; K < apex::kMatCount; ++K)
	{
		const apex::MeshPart& P = Source.part[K];
		if (P.idx.empty()) continue;
		const int32 Count = int32(P.v.size());
		TArray<FVector> Vertices, Normals;
		TArray<FVector2D> UVs;
		TArray<FLinearColor> Colors;
		TArray<FProcMeshTangent> Tangents;
		TArray<int32> Indices;
		Vertices.Reserve(Count); Normals.Reserve(Count); UVs.Reserve(Count); Colors.Reserve(Count); Tangents.Reserve(Count);
		for (int32 I = 0; I < Count; ++I)
		{
			Vertices.Add(ToUE(P.v[I]));
			const FVector N = DirToUE(P.n[I]);
			Normals.Add(N);
			UVs.Add(FVector2D(P.uv[2 * I], P.uv[2 * I + 1]));
			Colors.Add(FLinearColor(P.shade.empty() ? 0.f : FMath::Max(0.f, float(P.shade[I])), P.shade.empty() ? 0.f : FMath::Max(0.f, -float(P.shade[I])), 0.f, 1.f)); // red darkens, green is wear
			const FVector Side = FMath::Abs(N.X) < 0.9 ? FVector::XAxisVector : FVector::YAxisVector;
			Tangents.Add(FProcMeshTangent((Side - N * (Side | N)).GetSafeNormal(), false));
		}
		Indices.Reserve(int32(P.idx.size()));
		for (size_t I = 0; I + 2 < P.idx.size(); I += 3) // Unreal's front faces wind the other way
		{
			Indices.Add(P.idx[I]); Indices.Add(P.idx[I + 2]); Indices.Add(P.idx[I + 1]);
		}
		Target->CreateMeshSection_LinearColor(Section, Vertices, Indices, Normals, UVs, Colors, Tangents, bCollision);
		if (Materials.IsValidIndex(K)) Target->SetMaterial(Section, Materials[K]);
		++Section;
	}
	return Section;
}

UStaticMesh* ApexBridge::MakeStaticMesh(UObject* Outer, const apex::Mesh& Source, TArray<apex::Mat>& OutKinds, const TCHAR* AssetName)
{
	UStaticMesh* Mesh = AssetName ? NewObject<UStaticMesh>(Outer, AssetName, RF_Public | RF_Standalone) : NewObject<UStaticMesh>(Outer);
	Mesh->GetStaticMaterials().Reset();
	FMeshDescription Description;
	FStaticMeshAttributes Attributes(Description);
	Attributes.Register();
	FMeshDescriptionBuilder Builder;
	Builder.SetMeshDescription(&Description);
	Builder.EnablePolyGroups();
	Builder.SetNumUVLayers(1);

	OutKinds.Reset();
	for (int32 K = 0; K < apex::kMatCount; ++K)
	{
		const apex::MeshPart& P = Source.part[K];
		if (P.idx.empty()) continue;
		const FName Slot(*FString::Printf(TEXT("Mat%d"), K));
		FStaticMaterial Material(nullptr, Slot);
#if WITH_EDITORONLY_DATA
		Material.ImportedMaterialSlotName = Slot;
#endif
		Mesh->GetStaticMaterials().Add(Material);
		const FPolygonGroupID Group = Builder.AppendPolygonGroup();
		Attributes.GetPolygonGroupMaterialSlotNames()[Group] = Slot;
		TArray<FVertexInstanceID> Corners;
		Corners.Reserve(int32(P.v.size()));
		for (size_t I = 0; I < P.v.size(); ++I)
		{
			const FVertexInstanceID Id = Builder.AppendInstance(Builder.AppendVertex(ToUE(P.v[I])));
			Builder.SetInstanceNormal(Id, DirToUE(P.n[I]));
			Builder.SetInstanceUV(Id, FVector2D(P.uv[2 * I], P.uv[2 * I + 1]), 0);
			// The mesh build stores colours as sRGB; undo that here so materials read back the same number.
			const float Shade = P.shade.empty() ? 0.f : FMath::Clamp(float(P.shade[I]), 0.f, 1.f);
			const float Worn = P.shade.empty() ? 0.f : FMath::Clamp(-float(P.shade[I]), 0.f, 1.f); // cloth rubbed lighter
			const FLinearColor Stored = FLinearColor::FromSRGBColor(FColor(uint8(FMath::RoundToInt32(Shade * 255.f)), uint8(FMath::RoundToInt32(Worn * 255.f)), 0));
			Builder.SetInstanceColor(Id, FVector4f(Stored.R, Stored.G, 0.f, 1.f));
			Corners.Add(Id);
		}
		for (size_t I = 0; I + 2 < P.idx.size(); I += 3)
			Builder.AppendTriangle(Corners[P.idx[I]], Corners[P.idx[I + 2]], Corners[P.idx[I + 1]], Group);
		OutKinds.Add(apex::Mat(K));
	}

#if WITH_EDITOR
	if (AssetName)
	{
		Mesh->SetNumSourceModels(1);
		FMeshBuildSettings& Build = Mesh->GetSourceModel(0).BuildSettings;
		Build.bRecomputeNormals = false;
		Build.bRecomputeTangents = true;
		Build.bGenerateLightmapUVs = false;
		Mesh->CreateMeshDescription(0, MoveTemp(Description));
		Mesh->CommitMeshDescription(0);
		Mesh->Build(true);
		return Mesh;
	}
#endif

	UStaticMesh::FBuildMeshDescriptionsParams Params;
	Params.bBuildSimpleCollision = false;
	Params.bFastBuild = true;
	Params.bAllowCpuAccess = false;
	TArray<const FMeshDescription*> Lods;
	Lods.Add(&Description);
	Mesh->BuildFromMeshDescriptions(Lods, Params);
	return Mesh;
}

FString ApexBridge::SharedPath(const FString& Name) { return FString::Printf(TEXT("/Game/Generated/Meshes/SM_%s"), *Name); }

UStaticMesh* ApexBridge::SharedMesh(UObject* Outer, const FString& Name, TFunctionRef<apex::Mesh()> Source, TArray<apex::Mat>& OutKinds)
{
	const FString Path = SharedPath(Name);
	if (FPackageName::DoesPackageExist(Path))
	{
		if (UStaticMesh* Asset = LoadObject<UStaticMesh>(nullptr, *(Path + TEXT(".") + FPackageName::GetShortName(Path))))
		{
			OutKinds.Reset();
			for (const FStaticMaterial& Slot : Asset->GetStaticMaterials()) OutKinds.Add(apex::Mat(FCString::Atoi(*Slot.MaterialSlotName.ToString().RightChop(3))));
			return Asset;
		}
	}
	return MakeStaticMesh(Outer, Source(), OutKinds);
}
