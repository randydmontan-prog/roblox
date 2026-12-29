#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "ApexSave.generated.h"

UCLASS()
class UApexSave : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY() int32 Cash = 2000;
	UPROPERTY() TArray<int32> Upgrades;
	UPROPERTY() TArray<float> BestLaps; // per map, seconds; 0 = none
	UPROPERTY() TArray<int32> Look; // one choice per apex::CarLook option
	UPROPERTY() TArray<int32> Outfit;  // one choice per apex::Outfit option
	UPROPERTY() TArray<int32> Clothes; // bit mask of what is owned, per option
	UPROPERTY() int32 Boost = 0;       // percent extra on the next event, from the cafe
	UPROPERTY() bool bMph = false;
	UPROPERTY() int32 Graphics = 1; // 0 performance, 1 balanced, 2 quality
	UPROPERTY() bool bShowFps = false;
};
