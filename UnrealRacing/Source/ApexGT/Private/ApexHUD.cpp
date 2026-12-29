#include "ApexHUD.h"

#include "ApexGameMode.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/World.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"

namespace
{
	const FLinearColor White(1.f, 0.96f, 0.90f), Dim(0.72f, 0.70f, 0.72f), Teal(0.10f, 0.80f, 0.72f), Red(1.f, 0.10f, 0.08f), Amber(1.f, 0.55f, 0.08f), Panel(0.012f, 0.010f, 0.022f, 0.72f);

	FString Clock(double S)
	{
		if (S <= 0) return TEXT("-:--.--");
		const int32 Cs = FMath::FloorToInt32(S * 100.0);
		return FString::Printf(TEXT("%d:%02d.%02d"), Cs / 6000, Cs / 100 % 60, Cs % 100);
	}
}

void AApexHUD::Text(const FString& S, double X, double Y, int32 Size, const FLinearColor& Color, EAlign Align)
{
	const FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle("Bold", FMath::Max(6, FMath::RoundToInt32(Size * Scale * 0.75)));
	double Left = X * Scale;
	if (Align != EAlign::Left)
	{
		const double W = FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(S, Font).X;
		Left -= Align == EAlign::Center ? W * 0.5 : W;
	}
	FCanvasTextItem Item(FVector2D(Left, Y * Scale), FText::FromString(S), Font, Color);
	Item.EnableShadow(FLinearColor(0, 0, 0, 0.7f), FVector2D(1.5, 1.5) * Scale);
	Canvas->DrawItem(Item);
}

void AApexHUD::Bar(double X, double Y, double W, double H, double Fill, const FLinearColor& Color)
{
	DrawRect(Panel, X * Scale, Y * Scale, W * Scale, H * Scale);
	DrawRect(Color, X * Scale, Y * Scale, W * FMath::Clamp(Fill, 0.0, 1.0) * Scale, H * Scale);
}

void AApexHUD::Arc(const FVector2D& C, double Radius, double From, double To, double Thickness, const FLinearColor& Color)
{
	const int32 Steps = FMath::Max(2, FMath::CeilToInt32(FMath::Abs(To - From) / 0.06));
	FVector2D Last;
	for (int32 I = 0; I <= Steps; ++I)
	{
		const double A = FMath::Lerp(From, To, double(I) / Steps);
		const FVector2D At = (C + FVector2D(FMath::Cos(A), FMath::Sin(A)) * Radius) * Scale;
		if (I) DrawLine(Last.X, Last.Y, At.X, At.Y, Color, Thickness * Scale);
		Last = At;
	}
}

void AApexHUD::DrawHUD()
{
	Super::DrawHUD();
	const AApexGameMode* Game = GetWorld()->GetAuthGameMode<AApexGameMode>();
	if (!Game || !Canvas) return;
	Scale = Canvas->ClipY / 1080.0;
	Width = Canvas->ClipX / Scale;
	switch (Game->GetScreen())
	{
	case AApexGameMode::EScreen::Loading:
		DrawRect(FLinearColor(0.008f, 0.006f, 0.016f), 0, 0, Canvas->ClipX, Canvas->ClipY);
		Text(TEXT("Neon Redline"), Width / 2, 470, 72, White, EAlign::Center);
		Text(TEXT("Building the circuit"), Width / 2, 570, 28, Dim, EAlign::Center);
		break;
	case AApexGameMode::EScreen::Menu:
	case AApexGameMode::EScreen::Garage: DrawMenu(*Game); break;
	case AApexGameMode::EScreen::Hub: DrawHub(*Game); break;
	case AApexGameMode::EScreen::Results: DrawResults(*Game); break;
	case AApexGameMode::EScreen::Paused:
		DrawDriving(*Game);
		DrawRect(FLinearColor(0, 0, 0, 0.6f), 0, 0, Canvas->ClipX, Canvas->ClipY);
		Text(TEXT("Paused"), Width / 2, 400, 72, White, EAlign::Center);
		Text(TEXT("Esc  Resume      Enter  Restart      Backspace  Menu"), Width / 2, 520, 28, White, EAlign::Center);
		break;
	default: DrawDriving(*Game); break;
	}
}

void AApexHUD::DrawMenu(const AApexGameMode& Game)
{
	DrawRect(Panel, 0, 0, 760 * Scale, Canvas->ClipY);
	const bool bGarage = Game.GetScreen() == AApexGameMode::EScreen::Garage;
	const apex::Hub* Hub = Game.GetHub();
	Text(Hub ? FString(UTF8_TO_TCHAR(apex::Hub::place(Hub->busy).name)) : FString(bGarage ? TEXT("Garage") : TEXT("Neon Redline")), 70, 56, 68, White);
	if (Hub) Text(Game.GetHubNote(), 230, 154, 24, Dim);
	if (bGarage) Text(UTF8_TO_TCHAR(apex::carModel(Game.GetLook().pick[apex::CarLook::Model]).blurb), 230, 154, 24, Dim);
	Text(FString::Printf(TEXT("$%d"), Game.GetGarage().cash), 70, 148, 34, Teal);
	double Y = 214;
	for (int32 I = 0; I < Game.GetRowCount(); ++I)
	{
		FString Label, Value;
		Game.DescribeRow(I, Label, Value);
		const bool bOn = I == Game.GetRow();
		if (bOn) DrawRect(FLinearColor(0.75f, 0.03f, 0.10f, 0.9f), 50 * Scale, (Y - 4) * Scale, 660 * Scale, 40 * Scale);
		Text(Label, 70, Y, 26, bOn ? White : Dim);
		Text(Value, 690, Y, 26, White, EAlign::Right);
		const int32 Colour = bGarage || Hub ? Game.GetSwatch(I) : -1;
		if (Colour >= 0) DrawRect(FLinearColor::FromSRGBColor(FColor(uint8(Colour >> 16), uint8(Colour >> 8), uint8(Colour))), 330 * Scale, (Y + 4) * Scale, 54 * Scale, 24 * Scale);
		Y += 42;
	}
	Text(Hub ? TEXT("Arrows or D-pad to choose, Enter or A to confirm, Esc or B to leave") : bGarage ? TEXT("Arrows or D-pad to choose, Enter or A to buy, C or X to sit inside") : TEXT("Arrows or D-pad to choose, Enter or A to confirm"), 70, 1022, 20, Dim);
}

void AApexHUD::DrawHub(const AApexGameMode& Game)
{
	const apex::Hub* Hub = Game.GetHub();
	if (!Hub) return;
	if (Hub->busy < 0)
	{
		Text(FString::Printf(TEXT("$%d"), Game.GetGarage().cash), 70, 56, 40, Teal);
		const int32 Near = Hub->nearest();
		if (Near >= 0) Text(FString::Printf(TEXT("E  %s: %s"), UTF8_TO_TCHAR(apex::Hub::place(Near).name), *FString(UTF8_TO_TCHAR(apex::Hub::place(Near).action)).ToLower()), Width / 2, 860, 34, White, EAlign::Center);
		Text(TEXT("W A S D or left stick walks, Shift runs, mouse looks, 1 2 3 wave, dance and cheer, Esc leaves"), 70, 1022, 20, Dim);
		return;
	}
	DrawMenu(Game);
	if (Hub->busy == apex::Hub::Arcade)
	{
		const apex::ReactionGame& R = Hub->lights3;
		for (int32 I = 0; I < 4; ++I)
		{
			const bool bOn = I < 3 ? R.state == apex::ReactionGame::Staging && I < R.ambers() : R.state == apex::ReactionGame::Go;
			DrawRect(R.state == apex::ReactionGame::Done && R.foul ? Red : bOn ? (I < 3 ? Amber : FLinearColor(0.05f, 0.75f, 0.15f)) : FLinearColor(0.05f, 0.04f, 0.08f), (110 + 140 * I) * Scale, 420 * Scale, 110 * Scale, 110 * Scale);
		}
	}
	if (Hub->busy == apex::Hub::Court)
	{
		const apex::HoopGame& G = Hub->hoop;
		const double At = G.state == apex::HoopGame::Fly ? G.power : G.state == apex::HoopGame::Aim ? G.needle() : 0.0;
		DrawRect(FLinearColor(0.05f, 0.04f, 0.08f), 70 * Scale, 420 * Scale, 620 * Scale, 50 * Scale);
		DrawRect(Teal, (70 + 620 * (apex::HoopGame::kIdeal - G.band())) * Scale, 420 * Scale, 1240 * G.band() * Scale, 50 * Scale);
		DrawRect(White, (67 + 620 * At) * Scale, 412 * Scale, 6 * Scale, 66 * Scale);
	}
}

void AApexHUD::DrawMinimap(const AApexGameMode& Game)
{
	const apex::Session& S = Game.GetSession();
	double X0 = 1e9, Y0 = 1e9, X1 = -1e9, Y1 = -1e9;
	for (const apex::TrackNode& N : S.track.nodes) { X0 = FMath::Min(X0, N.pos.x); X1 = FMath::Max(X1, N.pos.x); Y0 = FMath::Min(Y0, N.pos.y); Y1 = FMath::Max(Y1, N.pos.y); }
	const double K = 230.0 / FMath::Max(X1 - X0, Y1 - Y0);
	auto At = [&](const apex::Vec3& P) { return FVector2D(50 + (P.x - X0) * K, 1030 - (Y1 - Y0) * K + (P.y - Y0) * K) * Scale; };
	for (int32 I = 0; I < S.track.count(); I += 8)
	{
		const FVector2D A = At(S.track.at(I).pos), B = At(S.track.at(FMath::Min(I + 8, S.track.count())).pos);
		DrawLine(A.X, A.Y, B.X, B.Y, White, 4 * Scale);
	}
	const bool bBlue = FMath::Fmod(GetWorld()->GetTimeSeconds() * 3.0, 1.0) < 0.5;
	for (int32 I = int32(S.cars.size()) - 1; I >= 0; --I)
	{
		const apex::CarSlot& C = S.cars[I];
		if (!C.active) continue;
		const FVector2D P = At(C.v.body.pos);
		const double R = (C.player ? 8.0 : 6.0) * Scale;
		DrawRect(C.player ? Teal : C.police && bBlue ? FLinearColor(0.1f, 0.25f, 1.f) : Red, P.X - R, P.Y - R, 2 * R, 2 * R);
	}
}

void AApexHUD::DrawDriving(const AApexGameMode& Game)
{
	const apex::Session& S = Game.GetSession();
	const apex::CarSlot& P = S.player();
	const apex::Vehicle& V = P.v;

	// Dial: revs outside, nitrous inside, speed and gear in the middle.
	const FVector2D C(Width - 210, 870);
	const double A0 = PI * 0.75, Sweep = PI * 1.5, Limit = V.p.limiterRpm;
	const double Revs = FMath::Clamp(V.rpm() / Limit, 0.0, 1.0);
	Arc(C, 150, A0, A0 + Sweep, 16, Panel);
	Arc(C, 150, A0 + Sweep * 0.91, A0 + Sweep, 16, Red);
	Arc(C, 150, A0, A0 + Sweep * Revs, 16, Revs > 0.91 ? Red : White);
	Arc(C, 128, A0, A0 + Sweep, 9, Panel);
	if (V.nitro > 0.005) Arc(C, 128, A0, A0 + Sweep * V.nitro, 9, V.nitroActive ? White : Teal);
	Text(FString::FromInt(FMath::RoundToInt32(V.speed * (Game.UseMph() ? 2.23694 : 3.6))), C.X, C.Y - 62, 78, White, EAlign::Center);
	Text(Game.UseMph() ? TEXT("mph") : TEXT("km/h"), C.X, C.Y + 34, 22, Dim, EAlign::Center);
	Text(V.gear < 0 ? FString(TEXT("R")) : V.gear == 0 ? FString(TEXT("N")) : FString::FromInt(V.gear), C.X, C.Y + 70, 42, White, EAlign::Center);

	double Y = 40;
	auto Line = [&](const FString& T, const FLinearColor& Col) { Text(T, Width - 50, Y, 30, Col, EAlign::Right); Y += 42; };
	if (S.setup.mode == apex::GameMode::Circuit)
	{
		Text(FString::Printf(TEXT("%d/%d"), S.position, int32(S.cars.size())), 50, 30, 74, White);
		Line(FString::Printf(TEXT("Lap %d of %d"), FMath::Min(P.entry.lap + 1, S.setup.laps), S.setup.laps), White);
	}
	if (S.setup.mode == apex::GameMode::Drift) Line(FString::Printf(TEXT("Time left %d"), FMath::CeilToInt32(FMath::Max(0.0, apex::Session::kDriftTime - FMath::Max(0.0, S.clock)))), White);
	if (S.setup.mode == apex::GameMode::Circuit || S.setup.mode == apex::GameMode::TimeTrial)
	{
		Line(Clock(P.entry.lapTime), P.entry.lapValid ? White : Red);
		Line(TEXT("Last ") + Clock(P.entry.lastLap), Dim);
		Line(TEXT("Best ") + Clock(Game.GetBestLap()), Dim);
	}
	Line(FString::Printf(TEXT("Style %d"), int32(S.style.total)), Teal);
	if (V.damage > 0.02) Line(FString::Printf(TEXT("Damage %d%%"), FMath::RoundToInt32(V.damage * 100)), Amber);
	if (S.style.chain > 1.0) Text(FString::Printf(TEXT("%d  x%.1f"), int32(S.style.chain), S.style.multiplier), Width / 2, 760, 52, Amber, EAlign::Center);

	if (S.setup.mode == apex::GameMode::Pursuit && S.clock > 0)
	{
		Text(FString::Printf(TEXT("Heat %d   Units left %d"), int32(S.pursuit.heat), S.unitsLeft()), Width / 2, 34, 40, Amber, EAlign::Center);
		const bool bLosing = S.pursuit.evade > 0.01;
		Bar(Width / 2 - 180, 92, 360, 14, bLosing ? S.pursuit.evade : S.pursuit.bust, bLosing ? Teal : Red);
		Text(bLosing ? TEXT("Losing them") : TEXT("Keep moving"), Width / 2, 112, 24, White, EAlign::Center);
	}
	if (S.clock < 0) Text(FString::FromInt(FMath::Clamp(FMath::CeilToInt32(-S.clock), 1, 3)), Width / 2, 300, 190, White, EAlign::Center);
	else if (S.clock < 1.0) Text(TEXT("Go"), Width / 2, 300, 190, Teal, EAlign::Center);

	const apex::TrackNode& N = S.track.at(P.here.index);
	if (S.clock > 2 && V.speed > 5 && V.body.vel.x * N.tx + V.body.vel.y * N.ty < -3) Text(TEXT("Wrong way"), Width / 2, 210, 60, Red, EAlign::Center);
	DrawMinimap(Game);
	if (Game.ShowFps())
	{
		const double Ms = FMath::Max(0.1, GetWorld()->GetDeltaSeconds() * 1000.0);
		SmoothMs += (Ms - SmoothMs) * 0.05;
		Text(FString::Printf(TEXT("%.0f fps  %.1f ms"), 1000.0 / SmoothMs, SmoothMs), Width / 2, 1040, 22, SmoothMs > 16.9 ? Amber : White, EAlign::Center);
	}
}

void AApexHUD::DrawResults(const AApexGameMode& Game)
{
	const apex::Session& S = Game.GetSession();
	DrawRect(Panel, (Width / 2 - 420) * Scale, 250 * Scale, 840 * Scale, 540 * Scale);
	FString Title = TEXT("Session over");
	if (S.setup.mode == apex::GameMode::Circuit) Title = S.position == 1 ? FString(TEXT("You won")) : FString::Printf(TEXT("Finished %d of %d"), S.position, int32(S.cars.size()));
	if (S.setup.mode == apex::GameMode::Pursuit) Title = S.pursuit.state == apex::Pursuit::State::Escaped ? TEXT("You got away") : TEXT("Busted");
	if (S.setup.mode == apex::GameMode::Drift) Title = TEXT("Time's up");
	Text(Title, Width / 2, 290, 72, White, EAlign::Center);
	Text(FString::Printf(TEXT("Style %d"), int32(S.style.total)), Width / 2, 430, 34, White, EAlign::Center);
	if (S.player().entry.bestLap > 0) Text(TEXT("Best lap ") + Clock(S.player().entry.bestLap), Width / 2, 482, 34, White, EAlign::Center);
	Text(FString::Printf(TEXT("Earned $%d"), Game.GetPayout()), Width / 2, 560, 48, Teal, EAlign::Center);
	Text(TEXT("Enter  Menu      R  Go again"), Width / 2, 710, 28, Dim, EAlign::Center);
}
