#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "ApexCar.h"
#include "ApexGame.h"
#include "ApexGameMode.generated.h"

class AApexGarageRoom;
class AApexWorld;
class UApexSave;

/** Runs one apex::Session: reads input, thinks, then hands each car to Chaos. */
UCLASS()
class AApexGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	enum class EScreen : uint8 { Menu, Garage, Loading, Driving, Paused, Results };
	enum EMenuRow : int32 { RowStart, RowGarage, RowMap, RowMode, RowLaps, RowOpponents, RowDifficulty, RowWeather, RowGears, RowHandling, RowUnits, RowGraphics, RowFps, RowCount };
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
	int32 GetRowCount() const { return Screen == EScreen::Garage ? int32(GarageRows) : int32(RowCount); }
	const apex::CarLook& GetLook() const { return Setup.look; }
	void DescribeRow(int32 Index, FString& Label, FString& Value) const;

private:
	void ApplyGraphics() const;
	void StartEvent(bool bMenu);
	void SetFrozen(bool bFrozen);
	void MenuInput(const APlayerController* PC);
	void GarageInput(const APlayerController* PC);
	void OpenGarage(bool bOpen);
	void DescribeGarageRow(int32 Index, FString& Label, FString& Value) const;
	void Change(int32 Step);
	apex::DriverInput ReadDriver(const APlayerController* PC);
	void FinishEvent();
	/** -ApexBenchmark: drives itself, times each preset, keeps the best that holds 60 fps, then quits. */
	void RunBenchmark(float DeltaSeconds);
	void Save();

	apex::Session Session;
	apex::EventSetup Setup;

	UPROPERTY() TObjectPtr<AApexWorld> World;
	UPROPERTY() TObjectPtr<AApexGarageRoom> GarageRoom;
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
};
