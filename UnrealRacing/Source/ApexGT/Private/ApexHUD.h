#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "ApexHUD.generated.h"

class AApexGameMode;

/** Everything drawn over the 3D view. Laid out on a 1080-line virtual screen. */
UCLASS()
class AApexHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

private:
	enum class EAlign : uint8 { Left, Center, Right };
	void Text(const FString& S, double X, double Y, int32 Size, const FLinearColor& Color, EAlign Align = EAlign::Left);
	void Bar(double X, double Y, double W, double H, double Fill, const FLinearColor& Color);
	void Arc(const FVector2D& Center, double Radius, double From, double To, double Thickness, const FLinearColor& Color);
	void DrawMenu(const AApexGameMode& Game);
	void DrawHub(const AApexGameMode& Game);
	void DrawDriving(const AApexGameMode& Game);
	void DrawMinimap(const AApexGameMode& Game);
	void DrawResults(const AApexGameMode& Game);

	double Scale = 1.0;
	double SmoothMs = 16.7;
	double Width = 1920.0; // virtual width; height is always 1080
};
