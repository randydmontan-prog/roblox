#pragma once

#include "CoreMinimal.h"
#include "ApexHub.h"
#include "GameFramework/Actor.h"
#include "ApexHubScene.generated.h"

class UCameraComponent;
class UPointLightComponent;
class USpotLightComponent;
class UStaticMeshComponent;

/**
 * Tidewater Row in the level: the shared hub mesh, its lamps, everyone on the quay and the
 * camera. Walking, collisions, shops and mini-games are all decided by apex::Hub.
 */
UCLASS()
class AApexHubScene : public AActor
{
	GENERATED_BODY()

public:
	AApexHubScene();
	void Build();
	/** Rebuilds the player's figure in the outfit being tried on. */
	void Dress(const apex::Outfit& Outfit);
	/** One frame: advances the visit, then poses everyone and places the camera. */
	void Step(float DeltaSeconds, double Ahead, double Right, bool bRun, int32& Cash);
	void SetOpen(bool bOpen);
	static FTransform CarSpot();

	apex::Hub Visit;

private:
	UStaticMeshComponent* AddPiece(const TCHAR* Name);
	void Paint(UStaticMeshComponent* Piece, const TArray<apex::Mat>& Kinds, const apex::Outfit& Outfit);
	void Pose(const TArray<TObjectPtr<UStaticMeshComponent>>& Figure, int32 First, const apex::Outfit& Outfit, const apex::Motion& Motion, const apex::Vec3& At);

	UPROPERTY() TObjectPtr<UStaticMeshComponent> Quay;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Ball;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Player;    // one per apex::Avatar part
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Strollers; // the same, one stroller after another
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> People;
	UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> Lamps;
	UPROPERTY() TObjectPtr<USpotLightComponent> Key;  // fitting-room lights: warm from one side,
	UPROPERTY() TObjectPtr<USpotLightComponent> Edge; // cool from behind
	UPROPERTY() TObjectPtr<UCameraComponent> Camera;
	apex::Outfit Worn;
	TArray<int32> Shapes;               // apex::Avatar::shapeKey of each player part now built
	TArray<TArray<apex::Mat>> PartKinds; // and the materials on it
};
