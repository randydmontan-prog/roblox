#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ApexGarageRoom.generated.h"

class UPointLightComponent;
class UStaticMeshComponent;

/** The player's garage: the shared boathouse mesh plus its lights. Kept far above the tracks. */
UCLASS()
class AApexGarageRoom : public AActor
{
	GENERATED_BODY()

public:
	AApexGarageRoom();
	void Build();
	/** Where the car's centre of mass sits when parked on the turntable. */
	static FVector CarSpot();

private:
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Room;
	UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> Lamps;
};
