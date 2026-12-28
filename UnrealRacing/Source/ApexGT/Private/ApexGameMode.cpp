#include "ApexGameMode.h"

#include "ApexBridge.h"
#include "ApexGarageRoom.h"
#include "ApexHUD.h"
#include "ApexSave.h"
#include "ApexWorld.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "InputCoreTypes.h"
#include "TimerManager.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#if WITH_EDITOR
#include "ShaderCompiler.h"
#endif

namespace
{
	const TCHAR* const SaveSlot = TEXT("NeonRedline");

	bool Pressed(const APlayerController* PC, std::initializer_list<FKey> Keys)
	{
		for (const FKey& K : Keys) if (PC->WasInputKeyJustPressed(K)) return true;
		return false;
	}
	bool Held(const APlayerController* PC, std::initializer_list<FKey> Keys)
	{
		for (const FKey& K : Keys) if (PC->IsInputKeyDown(K)) return true;
		return false;
	}
	int32 Cycle(int32 Value, int32 Step, int32 Count) { return ((Value + Step) % Count + Count) % Count; }
}

AApexGameMode::AApexGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;
	DefaultPawnClass = nullptr;
	HUDClass = AApexHUD::StaticClass();
}

void AApexGameMode::BeginPlay()
{
	Super::BeginPlay();
	Profile = Cast<UApexSave>(UGameplayStatics::LoadGameFromSlot(SaveSlot, 0));
	if (!Profile) Profile = Cast<UApexSave>(UGameplayStatics::CreateSaveGameObject(UApexSave::StaticClass()));
	Profile->Upgrades.SetNumZeroed(apex::Garage::PartCount);
	Profile->BestLaps.SetNumZeroed(apex::Track::kMapCount);
	Setup.garage.cash = Profile->Cash;
	for (int32 I = 0; I < apex::Garage::PartCount; ++I) Setup.garage.level[I] = FMath::Clamp(Profile->Upgrades[I], 0, 3);

	for (int32 I = 0; I < apex::CarLook::OptionCount && I < Profile->Look.Num(); ++I) Setup.look.set(I, Profile->Look[I]);

	bBenchmark = FParse::Param(FCommandLine::Get(), TEXT("ApexBenchmark"));
	if (bBenchmark)
	{
		Setup.map = 0; // the densest scenery
		Setup.laps = 20;
		Profile->Graphics = 2;
		bLoadIntoMenu = false;
		for (const TCHAR* Name : {TEXT("r.VSync"), TEXT("t.MaxFPS")})
			if (IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(Name)) V->Set(0.f, ECVF_SetByGameSetting);
	}
	ApplyGraphics();
}

/**
 * Balanced is the preset for an RTX 5050 at 1080p60. Epic's Lumen guide names High (2) as
 * the 60 fps level; TSR then rebuilds 1080p from 67% resolution. Quality aims at 30-45 fps.
 */
void AApexGameMode::ApplyGraphics() const
{
	struct FKnob { const TCHAR* Name; float Value[3]; };
	static const FKnob Knobs[] = {
		{TEXT("sg.GlobalIlluminationQuality"), {1, 2, 3}},
		{TEXT("sg.ReflectionQuality"), {1, 2, 3}},
		{TEXT("sg.ShadowQuality"), {1, 2, 3}},
		{TEXT("sg.TextureQuality"), {2, 2, 3}},
		{TEXT("sg.EffectsQuality"), {1, 2, 3}},
		{TEXT("sg.PostProcessQuality"), {2, 2, 3}},
		{TEXT("sg.FoliageQuality"), {1, 2, 3}},
		{TEXT("sg.ShadingQuality"), {2, 2, 3}},
		{TEXT("sg.ViewDistanceQuality"), {1, 2, 3}},
		{TEXT("sg.AntiAliasingQuality"), {2, 3, 3}},
		{TEXT("r.ScreenPercentage"), {58, 67, 80}},
		{TEXT("r.VolumetricFog"), {0, 1, 1}},
		{TEXT("r.Tonemapper.Sharpen"), {0.3f, 0.2f, 0.f}},
	};
	const int32 Level = FMath::Clamp(Profile ? Profile->Graphics : 1, 0, 2);
	for (const FKnob& K : Knobs)
		if (IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(K.Name)) V->Set(K.Value[Level], ECVF_SetByGameSetting);
}

bool AApexGameMode::ShowFps() const { return Profile && Profile->bShowFps; }

bool AApexGameMode::UseMph() const { return Profile && Profile->bMph; }
float AApexGameMode::GetBestLap() const { return Profile && Profile->BestLaps.IsValidIndex(Setup.map) ? Profile->BestLaps[Setup.map] : 0.f; }

void AApexGameMode::StartEvent(bool bMenu)
{
	for (AApexCar* C : Cars) if (C) C->Destroy();
	Cars.Reset();
	SeenTeleports.Reset();
	Session.begin(Setup);
	if (!World || BuiltMap != Setup.map || BuiltWetness != Setup.wetness)
	{
		if (World) World->Destroy();
		World = GetWorld()->SpawnActor<AApexWorld>();
		World->Build(Session.track, Setup.map, Setup.wetness);
		BuiltMap = Setup.map;
		BuiltWetness = Setup.wetness;
	}
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	for (size_t I = 0; I < Session.cars.size(); ++I)
	{
		const apex::CarSlot& Slot = Session.cars[I];
		AApexCar* Car = GetWorld()->SpawnActor<AApexCar>(AApexCar::StaticClass(), FTransform(ApexBridge::ToUE(Slot.v.body.rot), ApexBridge::ToUE(Slot.v.body.pos)), Spawn);
		Car->Setup(Meshes, Slot, Session.track.info.night || Setup.wetness > 0.3, I == 0);
		Cars.Add(Car);
		SeenTeleports.Add(Slot.teleports);
	}
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		AddTickPrerequisiteActor(PC); // read this frame's input, not the last one's
		PC->Possess(Cars[0]);
	}
	Cars[0]->SetShowroom(bMenu);
	bPaidOut = false;
	SetFrozen(bMenu);
	Screen = bMenu ? EScreen::Menu : EScreen::Driving;
}

void AApexGameMode::SetFrozen(bool bFrozen)
{
	for (int32 I = 0; I < Cars.Num(); ++I) Cars[I]->SetFrozen(bFrozen, Session.cars[I]);
}

apex::DriverInput AApexGameMode::ReadDriver(const APlayerController* PC)
{
	apex::DriverInput In;
	const float Stick = PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftX);
	const float Dead = FMath::Abs(Stick) < 0.12f ? 0.f : FMath::Sign(Stick) * FMath::Square((FMath::Abs(Stick) - 0.12f) / 0.88f);
	In.steer = FMath::Clamp(double(Dead) + Held(PC, {EKeys::D, EKeys::Right}) - Held(PC, {EKeys::A, EKeys::Left}), -1.0, 1.0);
	const double Gas = FMath::Max(double(PC->GetInputAnalogKeyState(EKeys::Gamepad_RightTriggerAxis)), Held(PC, {EKeys::W, EKeys::Up}) ? 1.0 : 0.0);
	const double Stop = FMath::Max(double(PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftTriggerAxis)), Held(PC, {EKeys::S, EKeys::Down}) ? 1.0 : 0.0);
	In.throttle = Gas;
	In.brake = Stop;
	In.handbrake = Held(PC, {EKeys::SpaceBar, EKeys::Gamepad_FaceButton_Bottom}) ? 1.0 : 0.0;
	In.nitro = Held(PC, {EKeys::LeftShift, EKeys::RightShift, EKeys::Gamepad_FaceButton_Right});

	apex::Vehicle& V = Session.player().v;
	if (Pressed(PC, {EKeys::E, EKeys::Gamepad_RightShoulder})) V.shiftUp();
	if (Pressed(PC, {EKeys::Q, EKeys::Gamepad_LeftShoulder})) V.shiftDown();
	// The brake doubles as reverse once stopped.
	if (V.gear == -1)
	{
		In.throttle = Stop;
		In.brake = Gas;
		if (Gas > 0.0 && V.speed < 1.0) V.shiftUp();
	}
	else if (Stop > 0.0 && Gas < 0.05 && V.speed < 1.0 && Session.state == apex::Session::State::Running) V.shiftDown();
	else if (V.gear == 0 && !V.shifting()) V.shiftUp();
	return In;
}

void AApexGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC) return;

	if (Screen == EScreen::Loading)
	{
		// Give the HUD a frame to show the loading card before the work blocks the thread.
		if (--LoadingFrames <= 0) StartEvent(bLoadIntoMenu);
		return;
	}
	if (Screen == EScreen::Menu)
	{
		MenuInput(PC);
		if (Screen != EScreen::Menu) return;
		for (int32 I = 0; I < Cars.Num(); ++I) Cars[I]->UpdateVisuals(Session.cars[I], DeltaSeconds, 0.f);
		return;
	}
	if (Screen == EScreen::Garage)
	{
		GarageInput(PC);
		Cars[0]->UpdateVisuals(Session.cars[0], DeltaSeconds, 0.f);
		return;
	}
	auto Load = [this](bool bMenu) { bLoadIntoMenu = bMenu; LoadingFrames = 2; Screen = EScreen::Loading; };
	if (Screen == EScreen::Paused)
	{
		if (Pressed(PC, {EKeys::Escape, EKeys::P, EKeys::Gamepad_Special_Right})) { SetFrozen(false); Screen = EScreen::Driving; }
		else if (Pressed(PC, {EKeys::Enter, EKeys::Gamepad_FaceButton_Top})) Load(false);
		else if (Pressed(PC, {EKeys::BackSpace, EKeys::Gamepad_FaceButton_Right})) Load(true);
		return;
	}
	if (Screen == EScreen::Results)
	{
		if (Pressed(PC, {EKeys::Enter, EKeys::Gamepad_FaceButton_Bottom})) { Load(true); return; }
		if (Pressed(PC, {EKeys::R, EKeys::Gamepad_FaceButton_Top})) { Load(false); return; }
	}
	else if (Pressed(PC, {EKeys::Escape, EKeys::P, EKeys::Gamepad_Special_Right}))
	{
		SetFrozen(true);
		Screen = EScreen::Paused;
		return;
	}

	const float Dt = FMath::Clamp(DeltaSeconds, 0.0005f, 1.f / 30.f);
	for (int32 I = 0; I < Cars.Num(); ++I)
	{
		apex::CarSlot& Slot = Session.cars[I];
		if (!Slot.active) continue;
		Cars[I]->ReadPhysics(Slot);
		Session.onImpact(Slot, Cars[I]->ConsumeImpact());
	}
	apex::DriverInput In = ReadDriver(PC);
	if (bBenchmark)
	{
		apex::CarSlot& Me = Session.player();
		In = Autopilot.update(Session.track, Me.v, Me.here, {}, Dt);
		if (Autopilot.wantsReset) Session.recoverPlayer();
		RunBenchmark(DeltaSeconds);
	}
	if (Pressed(PC, {EKeys::R, EKeys::Gamepad_FaceButton_Top}) && Screen == EScreen::Driving) Session.recoverPlayer();
	if (Pressed(PC, {EKeys::C, EKeys::Gamepad_FaceButton_Left})) Cars[0]->NextCamera();
	Session.think(In, Dt);

	for (int32 I = 0; I < Cars.Num(); ++I)
	{
		apex::CarSlot& Slot = Session.cars[I];
		Cars[I]->SetCarActive(Slot.active);
		if (!Slot.active) continue;
		if (SeenTeleports[I] != Slot.teleports)
		{
			SeenTeleports[I] = Slot.teleports;
			Cars[I]->Teleport(Slot);
		}
		Session.sampleGround(Slot);
		Cars[I]->Drive(Slot, Dt);
		Cars[I]->UpdateVisuals(Slot, DeltaSeconds, 1.f);
		World->AddTyreEffects(Slot, DeltaSeconds);
	}

	float& Best = Profile->BestLaps[Setup.map];
	const float Lap = float(Session.player().entry.bestLap);
	if (!bBenchmark && Lap > 0.f && (Best <= 0.f || Lap < Best)) { Best = Lap; Save(); }
	if (Session.state == apex::Session::State::Finished && !bPaidOut) FinishEvent();
}

void AApexGameMode::RunBenchmark(float DeltaSeconds)
{
#if WITH_EDITOR
	if (GShaderCompilingManager && GShaderCompilingManager->IsCompiling()) { BenchmarkClock = 0.0; return; }
#endif
	constexpr double WarmUp = 12.0, Measure = 40.0;
	static const TCHAR* const Names[] = {TEXT("Performance"), TEXT("Balanced"), TEXT("Quality")};
	BenchmarkClock += DeltaSeconds;
	if (BenchmarkClock < WarmUp) { FrameMs.Reset(); return; }
	FrameMs.Add(DeltaSeconds * 1000.f);
	if (BenchmarkClock < WarmUp + Measure) return;

	FrameMs.Sort();
	double Sum = 0.0;
	for (float Ms : FrameMs) Sum += Ms;
	const double Average = Sum / FrameMs.Num(), Slow = FrameMs[FMath::Min(FrameMs.Num() - 1, FrameMs.Num() * 95 / 100)];
	const int32 Level = Profile->Graphics;
	const bool bHolds = Slow <= 16.7;
	BenchmarkReport += FString::Printf(TEXT("%s: %.0f fps average, 95%% of frames within %.1f ms\n"), Names[Level], 1000.0 / Average, Slow);
	FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Benchmark_%s.png"), Names[Level]), false, false);
	BenchmarkClock = 0.0;
	if (!bHolds && Level > 0)
	{
		--Profile->Graphics;
		ApplyGraphics();
		return;
	}
	Save();
	BenchmarkReport += FString::Printf(TEXT("Chosen: %s%s\n"), Names[Level], bHolds ? TEXT("") : TEXT(" (still under 60 fps)"));
	FFileHelper::SaveStringToFile(BenchmarkReport, *(FPaths::ProjectSavedDir() / TEXT("Benchmark.txt")));
	bBenchmark = false;
	// Leave time for the last screenshot to be written.
	FTimerHandle Timer;
	GetWorldTimerManager().SetTimer(Timer, FTimerDelegate::CreateWeakLambda(this, [this] {
		UKismetSystemLibrary::QuitGame(this, GetWorld()->GetFirstPlayerController(), EQuitPreference::Quit, false);
	}), 3.f, false);
}

void AApexGameMode::FinishEvent()
{
	bPaidOut = true;
	Setup.garage.cash += Session.reward;
	Save();
	Screen = EScreen::Results;
}

void AApexGameMode::Save()
{
	Profile->Cash = Setup.garage.cash;
	for (int32 I = 0; I < apex::Garage::PartCount; ++I) Profile->Upgrades[I] = Setup.garage.level[I];
	Profile->Look.Reset();
	for (int32 I = 0; I < apex::CarLook::OptionCount; ++I) Profile->Look.Add(Setup.look.pick[I]);
	UGameplayStatics::SaveGameToSlot(Profile, SaveSlot, 0);
}

void AApexGameMode::MenuInput(const APlayerController* PC)
{
	if (Pressed(PC, {EKeys::Up, EKeys::W, EKeys::Gamepad_DPad_Up})) Row = Cycle(Row, -1, RowCount);
	if (Pressed(PC, {EKeys::Down, EKeys::S, EKeys::Gamepad_DPad_Down})) Row = Cycle(Row, 1, RowCount);
	if (Pressed(PC, {EKeys::Left, EKeys::A, EKeys::Gamepad_DPad_Left})) Change(-1);
	if (Pressed(PC, {EKeys::Right, EKeys::D, EKeys::Gamepad_DPad_Right})) Change(1);
	if (!Pressed(PC, {EKeys::Enter, EKeys::SpaceBar, EKeys::Gamepad_FaceButton_Bottom})) return;
	if (Row == RowStart) { bLoadIntoMenu = false; LoadingFrames = 2; Screen = EScreen::Loading; }
	else if (Row == RowGarage) OpenGarage(true);
	else Change(1);
}

void AApexGameMode::Change(int32 Step)
{
	switch (Row)
	{
	case RowMap: Setup.map = Cycle(Setup.map, Step, apex::Track::kMapCount); break;
	case RowMode: Setup.mode = apex::GameMode(Cycle(int32(Setup.mode), Step, int32(apex::GameMode::Count))); break;
	case RowLaps: Setup.laps = FMath::Clamp(Setup.laps + Step, 1, 20); break;
	case RowOpponents: Setup.opponents = FMath::Clamp(Setup.opponents + Step, 1, 11); break;
	case RowDifficulty: Setup.difficulty = FMath::Clamp(Setup.difficulty + 0.2 * Step, 0.0, 1.0); break;
	case RowWeather: Setup.wetness = Setup.wetness > 0.0 ? 0.0 : 0.8; break;
	case RowGears: Setup.manualGears = !Setup.manualGears; break;
	case RowHandling: Setup.arcade = !Setup.arcade; break;
	case RowGraphics: Profile->Graphics = Cycle(Profile->Graphics, Step, 3); ApplyGraphics(); Save(); break;
	case RowFps: Profile->bShowFps = !Profile->bShowFps; Save(); break;
	case RowUnits: Profile->bMph = !Profile->bMph; Save(); break;
	default: break;
	}
}

// Building a circuit takes tens of milliseconds, so the menu must not do it every frame.
static FString MapName(int32 Map)
{
	static const FString Names[] = {UTF8_TO_TCHAR(apex::Track::make(0).info.name), UTF8_TO_TCHAR(apex::Track::make(1).info.name), UTF8_TO_TCHAR(apex::Track::make(2).info.name)};
	return Names[FMath::Clamp(Map, 0, 2)];
}

void AApexGameMode::DescribeRow(int32 Index, FString& Label, FString& Value) const
{
	Value.Reset();
	if (Screen == EScreen::Garage) { DescribeGarageRow(Index, Label, Value); return; }
	switch (Index)
	{
	case RowStart: Label = TEXT("Start event"); break;
	case RowGarage: Label = TEXT("Garage"); Value = UTF8_TO_TCHAR(apex::carModel(Setup.look.pick[apex::CarLook::Model]).name); break;
	case RowMap: Label = TEXT("Map"); Value = MapName(Setup.map); break;
	case RowMode: Label = TEXT("Event"); Value = UTF8_TO_TCHAR(apex::modeName(Setup.mode)); break;
	case RowLaps: Label = TEXT("Laps"); Value = FString::FromInt(Setup.laps); break;
	case RowOpponents: Label = TEXT("Opponents"); Value = FString::FromInt(Setup.opponents); break;
	case RowDifficulty: Label = TEXT("Difficulty"); Value = FString::Printf(TEXT("%d%%"), FMath::RoundToInt32(Setup.difficulty * 100)); break;
	case RowWeather: Label = TEXT("Road"); Value = Setup.wetness > 0 ? TEXT("Wet") : TEXT("Dry"); break;
	case RowGears: Label = TEXT("Gearbox"); Value = Setup.manualGears ? TEXT("Manual") : TEXT("Automatic"); break;
	case RowHandling: Label = TEXT("Handling"); Value = Setup.arcade ? TEXT("Street") : TEXT("Simulation"); break;
	case RowGraphics: Label = TEXT("Graphics"); Value = Profile && Profile->Graphics == 0 ? TEXT("Performance") : Profile && Profile->Graphics == 2 ? TEXT("Quality") : TEXT("Balanced"); break;
	case RowFps: Label = TEXT("Frame rate readout"); Value = ShowFps() ? TEXT("On") : TEXT("Off"); break;
	case RowUnits: Label = TEXT("Speed in"); Value = UseMph() ? TEXT("mph") : TEXT("km/h"); break;
	default: break;
	}
}

void AApexGameMode::OpenGarage(bool bOpen)
{
	Row = bOpen ? 0 : int32(RowGarage);
	Cars[0]->LeaveSeat();
	Screen = bOpen ? EScreen::Garage : EScreen::Menu;
	if (!bOpen)
	{
		Save();
		// Rebuild the grid, so the new car stands on it with its own weight and power.
		bLoadIntoMenu = true;
		LoadingFrames = 2;
		Screen = EScreen::Loading;
		return;
	}
	if (!GarageRoom)
	{
		GarageRoom = GetWorld()->SpawnActor<AApexGarageRoom>();
		GarageRoom->Build();
	}
	Cars[0]->ShowAt(AApexGarageRoom::CarSpot());
}

void AApexGameMode::GarageInput(const APlayerController* PC)
{
	if (Pressed(PC, {EKeys::C, EKeys::Gamepad_FaceButton_Left})) Cars[0]->ToggleInside();
	if (Pressed(PC, {EKeys::Up, EKeys::W, EKeys::Gamepad_DPad_Up})) Row = Cycle(Row, -1, GarageRows);
	if (Pressed(PC, {EKeys::Down, EKeys::S, EKeys::Gamepad_DPad_Down})) Row = Cycle(Row, 1, GarageRows);
	const bool bConfirm = Pressed(PC, {EKeys::Enter, EKeys::SpaceBar, EKeys::Gamepad_FaceButton_Bottom});
	if (Pressed(PC, {EKeys::Escape, EKeys::BackSpace, EKeys::Gamepad_FaceButton_Right}) || (bConfirm && Row == GarageBack)) { OpenGarage(false); return; }
	const int32 Step = int32(bConfirm || Pressed(PC, {EKeys::Right, EKeys::D, EKeys::Gamepad_DPad_Right})) - int32(Pressed(PC, {EKeys::Left, EKeys::A, EKeys::Gamepad_DPad_Left}));
	if (Row < GarageUpgrades && Step != 0)
	{
		Setup.look.set(Row, Setup.look.pick[Row] + Step);
		Cars[0]->ApplyLook(Meshes, Setup.look);
		Save();
	}
	else if (Row >= GarageUpgrades && Row < GarageBack && bConfirm && Setup.garage.buy(Row - GarageUpgrades)) Save();
}

void AApexGameMode::DescribeGarageRow(int32 Index, FString& Label, FString& Value) const
{
	if (Index == GarageBack) { Label = TEXT("Back to menu"); return; }
	if (Index < GarageUpgrades)
	{
		Label = UTF8_TO_TCHAR(apex::CarLook::optionName(Index));
		Value = UTF8_TO_TCHAR(apex::CarLook::choiceName(Index, Setup.look.pick[Index]));
		return;
	}
	const int32 Part = Index - GarageUpgrades;
	Label = FString::Printf(TEXT("Upgrade %s"), *FString(UTF8_TO_TCHAR(apex::Garage::partName(Part))).ToLower());
	Value = Setup.garage.level[Part] >= 3 ? FString(TEXT("Level 3, full")) : FString::Printf(TEXT("Level %d, next $%d"), Setup.garage.level[Part], Setup.garage.price(Part));
}
