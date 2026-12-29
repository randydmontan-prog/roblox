#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "ApexCar.h"
#include "ApexGame.h"
#include "ApexHub.h"
#include "ApexGameMode.generated.h"

class AApexGarageRoom;
class AApexHubScene;
class AApexWorld;
class UApexSave;

/** Runs one apex::Session: reads input, thinks, then hands each car to Chaos. */
UCLASS()
class AApexGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	enum class EScreen : uint8 { Menu, Garage, Hub, Loading, Driving, Paused, Results };
	enum EMenuRow : int32 { RowStart, RowHub, RowGarage, RowMap, RowMode, RowLaps, RowOpponents, RowDifficulty, RowWeather, RowGears, RowHandling, RowUnits, RowGraphics, RowFps, RowCount };
	/** Garage rows: every look option, every upgrade, then back. */
	enum : int32 { GarageUpgrades = apex::CarLook::OptionCount, GarageBack = GarageUpgrades + apex::Garage::PartCount, GarageRows };

	AApexGameMode();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	const apex::Session& GetSession() const { return Session; }
	EScreen GetScreen() const { return Screen; }
	int32 GetRow() const { return Row; }
	const apex::Garage& GetGarage() const { return Setup.garage; }
	bool UseMph() const;
	bool ShowFps() const;
	float GetBestLap() const;
	int32 GetRowCount() const { return Screen == EScreen::Garage ? int32(GarageRows) : Screen == EScreen::Hub ? HubRows().Num() : int32(RowCount); }
	const apex::CarLook& GetLook() const { return Setup.look; }
	/** The hub visit, or null when nobody is there. */
	const apex::Hub* GetHub() const;
	int32 GetSwatch(int32 Index) const;
	/** Result of the mini-game in play, or a shop's hint. */
	FString GetHubNote() const;
	int32 GetPayout() const { return PaidOut; }
	void DescribeRow(int32 Index, FString& Label, FString& Value) const;

private:
	void ApplyGraphics() const;
	void StartEvent(bool bMenu);
	void SetFrozen(bool bFrozen);
	void MenuInput(const APlayerController* PC);
	void GarageInput(const APlayerController* PC);
	void OpenGarage(bool bOpen);
	void DescribeGarageRow(int32 Index, FString& Label, FString& Value) const;
	/** What the open shop lists: outfit options, or a drink, or an action. */
	enum : int32 { HubDrink = 100, HubPlay = 200, HubMap, HubMode, HubDrive, HubDone };
	TArray<int32> HubRows() const;
	void DescribeHubRow(int32 Index, FString& Label, FString& Value) const;
	void HubInput(APlayerController* PC, float DeltaSeconds);
	void OpenHub(bool bOpen);
	void LeaveShop();
	void Change(int32 Step);
	apex::DriverInput ReadDriver(const APlayerController* PC);
	void FinishEvent();
	/** -ApexBenchmark: drives itself, times each preset, keeps the best that holds 60 fps, then quits. */
	void RunBenchmark(float DeltaSeconds);
	void Save();

	apex::Session Session;
	apex::EventSetup Setup;
	apex::Wardrobe Closet;
	apex::Outfit Trial; // on the player now, bought or not

	UPROPERTY() TObjectPtr<AApexWorld> World;
	UPROPERTY() TObjectPtr<AApexGarageRoom> GarageRoom;
	UPROPERTY() TObjectPtr<AApexHubScene> HubScene;
	UPROPERTY() TArray<TObjectPtr<AApexCar>> Cars;
	UPROPERTY() FApexCarMeshes Meshes;
	UPROPERTY() TObjectPtr<UApexSave> Profile;
	TArray<uint32> SeenTeleports;

	apex::Driver Autopilot;
	TArray<float> FrameMs;
	FString BenchmarkReport;
	double BenchmarkClock = 0.0;
	bool bBenchmark = false;

	EScreen Screen = EScreen::Loading;
	int32 Row = 0, LoadingFrames = 2;
	int32 BuiltMap = -1;
	double BuiltWetness = -1.0;
	bool bPaidOut = false, bLoadIntoMenu = true;
	bool bHubNext = false, bGarageFromHub = false; // where to go once the grid is rebuilt; who opened the garage
	int32 PaidOut = 0;
};
