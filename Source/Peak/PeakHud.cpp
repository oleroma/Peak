#include "PeakHud.h"

#include "CanvasItem.h"
#include "Core/Lean.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "PeakCharacter.h"
#include "PeakGameMode.h"
#include "PeakPlayerController.h"
#include "PeakStory.h"

using namespace PeakCore;

namespace PeakHudStyle
{
const FLinearColor Ink(0.86f, 0.86f, 0.82f, 0.9f);
const FLinearColor Faint(0.70f, 0.70f, 0.67f, 0.6f);
const FLinearColor Warning(0.90f, 0.42f, 0.28f, 0.95f);
constexpr float Margin = 36.0f;
constexpr float Row = 24.0f;
constexpr float Body = 18.0f;

static FLinearColor Dim(const FLinearColor& Full, float Share)
{
	return FLinearColor(Full.R, Full.G, Full.B, Full.A * Share);
}

static const TCHAR* DeathText(CauseOfDeath Cause)
{
	switch (Cause)
	{
	case CauseOfDeath::BrainDestroyed: return TEXT("Brain destroyed");
	case CauseOfDeath::BloodLoss: return TEXT("Bled to death");
	case CauseOfDeath::HeartFailure: return TEXT("Heart failure");
	case CauseOfDeath::Suffocation: return TEXT("Suffocated");
	case CauseOfDeath::Fall: return TEXT("Killed by the fall");
	default: return TEXT("Dead");
	}
}
}

float APeakHud::FReading::Update(bool bMatters, float Stay, float Delta)
{
	Seconds = bMatters ? Stay : FMath::Max(Seconds - Delta, 0.0f);
	// Quickly in, slowly out.
	Shown = FMath::Clamp(Shown + (Seconds > 0.0f ? Delta / 0.12f : -Delta / 0.9f), 0.0f, 1.0f);
	return Shown;
}

void APeakHud::DrawHUD()
{
	Super::DrawHUD();
	if (!Canvas || !GEngine)
	{
		return;
	}
	Unit = Canvas->ClipY / 1080.0f;
	// The engine's fonts differ in size between versions, so measure instead of assuming.
	float SampleWidth = 0.0f;
	float SampleHeight = 0.0f;
	GetTextSize(TEXT("Ag"), SampleWidth, SampleHeight, GEngine->GetLargeFont(), 1.0f);
	FontScale = 1.0f / FMath::Max(SampleHeight, 1.0f);

	const APeakPlayerController* Controls = Cast<APeakPlayerController>(GetOwningPlayerController());
	if (Controls && Controls->IsMenuOpen())
	{
		Controls->AreCreditsOpen() ? DrawCredits(*Controls) : Controls->AreControlsOpen() ? DrawHelp(*Controls) : DrawMenu(*Controls);
		return;
	}
	const APeakGameMode* Mode = APeakGameMode::Get(this);
	const APeakStory* Story = Mode ? Mode->Story() : nullptr;
	if (Story && Story->Black() > 0.002)
	{
		DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, static_cast<float>(Story->Black())), 0.0f, 0.0f, Canvas->ClipX, Canvas->ClipY);
	}
	if (Story && (Story->Act() < EPeakAct::Waking || Story->Act() == EPeakAct::End))
	{
		// A party needs no heart rate on the screen.
		DrawStory(*Story);
		DrawLeanTip(Controls);
		if (Controls && Controls->IsHelpVisible() && !Story->IsHeld())
		{
			DrawHelp(*Controls);
		}
		return;
	}
	if (const APeakCharacter* Character = Cast<APeakCharacter>(GetOwningPawn()))
	{
		const float Darkness = static_cast<float>(1.0 - Character->Body().GetFunction().Vision);
		if (Darkness > 0.0f)
		{
			DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, Darkness), 0.0f, 0.0f, Canvas->ClipX, Canvas->ClipY);
		}
		if (Character->IsActive())
		{
			DrawLean(*Character);
			DrawVitals(*Character);
			if (Character->IsArmed())
			{
				DrawWeapon(*Character);
			}
		}
		else
		{
			DrawCollapse(*Character);
		}
	}
	DrawStatus(Controls);
	if (Story)
	{
		DrawStory(*Story);
	}
	DrawLeanTip(Controls);
	if (Controls && Controls->IsHelpVisible())
	{
		DrawHelp(*Controls);
	}
}

void APeakHud::Write(const FString& Line, float X, float Y, float Pixels, const FLinearColor& Ink, float Align)
{
	if (Line.IsEmpty())
	{
		return;
	}
	UFont* Font = GEngine->GetLargeFont();
	const float Scale = Pixels * Unit * FontScale;
	if (Align > 0.0f)
	{
		float Width = 0.0f;
		float Height = 0.0f;
		GetTextSize(Line, Width, Height, Font, Scale);
		X -= Width * Align;
	}
	FCanvasTextItem Item(FVector2D(X, Y), FText::FromString(Line), Font, Ink);
	Item.Scale = FVector2D(Scale, Scale);
	Item.EnableShadow(FLinearColor(0.0f, 0.0f, 0.0f, 0.6f * Ink.A)); // readable against the sky
	Canvas->DrawItem(Item);
}

void APeakHud::DrawStory(const APeakStory& Story)
{
	const float Middle = Canvas->ClipX * 0.5f;
	const APeakPlayerController* Controls = Cast<APeakPlayerController>(GetOwningPlayerController());
	const FString Goal = Story.Objective();
	const bool bAsked = Controls && Controls->IsHelpVisible(); // F1 also brings the goal back
	const float Bright = GoalShown.Update(bAsked || Goal != LastGoal, 7.0f, RenderDelta);
	LastGoal = Goal;
	Write(Story.Subtitle(), Middle, Canvas->ClipY * 0.80f, 24.0f, PeakHudStyle::Ink, 0.5f);
	const float Left = PeakHudStyle::Margin * Unit;
	Write(Goal, Left, Left + 32.0f * Unit, 20.0f, PeakHudStyle::Dim(PeakHudStyle::Ink, FMath::Lerp(0.35f, 1.0f, Bright)));
	if (Story.CanSkip())
	{
		Write((Controls ? Controls->KeyName(Prompt::Skip) : FString(TEXT("Enter"))) + TEXT(": skip"), Canvas->ClipX - Left, Canvas->ClipY - Left, PeakHudStyle::Body, PeakHudStyle::Faint, 1.0f);
	}
}

void APeakHud::DrawLeanTip(const APeakPlayerController* Controls)
{
	if (Controls && Controls->IsLeanTipVisible())
	{
		Write(TEXT("Lean to look round corners: ") + Controls->LeanKeys(), Canvas->ClipX * 0.5f, Canvas->ClipY * 0.74f, 22.0f, PeakHudStyle::Ink, 0.5f);
	}
}

void APeakHud::DrawVitals(const APeakCharacter& Body)
{
	const Physiology& Vitals = Body.Body();
	const double BloodPercent = 100.0 * Vitals.BloodMl() / Physiology::FullBloodMl;
	const double OxygenPercent = 100.0 * Vitals.Oxygen();
	const double Bleeding = Vitals.BleedingMlPerSec();
	const APeakPlayerController* Controls = Cast<APeakPlayerController>(GetOwningPlayerController());
	// A healthy body feels like nothing. The numbers come with the first drop of blood lost, or on F1.
	const bool bMatters = Bleeding >= 0.05 || Vitals.Treating() || Vitals.LegWoundOpen() || Vitals.BloodMl() < LastBlood - 0.5 || OxygenPercent < 92.0
		|| BloodPercent < 85.0 || Vitals.Pressure() < 65.0 || (Controls && Controls->IsHelpVisible());
	LastBlood = Vitals.BloodMl();
	const float Steady = VitalsShown.Update(bMatters, 6.0f, RenderDelta);
	const float X = PeakHudStyle::Margin * Unit;
	float Y = Canvas->ClipY - (PeakHudStyle::Margin + PeakHudStyle::Row) * Unit;
	// Rows are stacked upwards, so the steady readings never move when a warning appears.
	const auto Row = [&](const FString& Line, const FLinearColor& Ink)
	{
		Write(Line, X, Y, PeakHudStyle::Body, Ink);
		Y -= PeakHudStyle::Row * Unit;
	};
	const auto Reading = [Steady](bool bNormal) { return bNormal ? PeakHudStyle::Dim(PeakHudStyle::Ink, Steady) : PeakHudStyle::Warning; };

	Row(FString::Printf(TEXT("Blood oxygen  %.0f %%"), OxygenPercent), Reading(OxygenPercent >= 92.0));
	Row(FString::Printf(TEXT("Blood volume  %.0f %%"), BloodPercent), Reading(BloodPercent >= 85.0));
	Row(FString::Printf(TEXT("Blood pressure  %.0f mmHg"), Vitals.Pressure()), Reading(Vitals.Pressure() >= 65.0));
	Row(FString::Printf(TEXT("Heart rate  %.0f /min"), Vitals.HeartRate()), Reading(Vitals.HeartRate() <= 150.0));
	Y -= 8.0f * Unit;

	const WoundAdvice Advice = AdviceFor(Vitals);
	const FString BandageKey = Controls ? Controls->KeyName(Prompt::Bandage) : FString(TEXT("H"));
	if (Bleeding >= 0.05)
	{
		Row(FString::Printf(TEXT("Bleeding  %.1f ml/s"), Bleeding) + (Advice == WoundAdvice::Bleeding ? TEXT(": ") + BandageKey + TEXT(" to bandage") : FString()), PeakHudStyle::Warning);
	}
	if (Vitals.Treating())
	{
		Row(FString::Printf(TEXT("Bandaging  %.0f %%"), 100.0 * Vitals.TreatmentProgress()), PeakHudStyle::Ink);
	}
	else if (Advice == WoundAdvice::Leg)
	{
		Row(TEXT("Cannot stand: ") + BandageKey + TEXT(" to bandage the leg"), PeakHudStyle::Warning);
	}
	struct FLimb { Zone Where; const TCHAR* Name; };
	static const FLimb Limbs[] = {
		{Zone::RightLeg, TEXT("Right leg")}, {Zone::LeftLeg, TEXT("Left leg")},
		{Zone::RightArm, TEXT("Right arm")}, {Zone::LeftArm, TEXT("Left arm")}};
	for (const FLimb& Limb : Limbs)
	{
		if (Vitals.Broken(Limb.Where))
		{
			Row(FString::Printf(TEXT("%s broken"), Limb.Name), PeakHudStyle::Warning);
		}
		else if (Vitals.LimbDamage(Limb.Where) > 0.3)
		{
			Row(FString::Printf(TEXT("%s badly hurt"), Limb.Name), PeakHudStyle::Warning);
		}
	}
}

void APeakHud::DrawWeapon(const APeakCharacter& Body)
{
	const WeaponAction& Gun = Body.Weapon();
	const WeaponSpec& Spec = Gun.Spec();
	const float Right = Canvas->ClipX - PeakHudStyle::Margin * Unit;
	const float Bottom = Canvas->ClipY - PeakHudStyle::Margin * Unit;

	const bool bChanged = &Gun != LastGun || Gun.Ammo() != LastRounds;
	LastGun = &Gun;
	LastRounds = Gun.Ammo();
	const bool bLow = Gun.Ammo() * 4 <= Spec.MagazineSize;
	const float Loaded = WeaponShown.Update(bChanged || bLow || Gun.Reloading(), 3.5f, RenderDelta);

	// A full magazine with one more cartridge in the chamber reads 30+1.
	const FString Rounds = Gun.Ammo() > Spec.MagazineSize
		? FString::Printf(TEXT("%d+%d"), Spec.MagazineSize, Gun.Ammo() - Spec.MagazineSize)
		: FString::Printf(TEXT("%d"), Gun.Ammo());
	Write(Rounds, Right, Bottom - 62.0f * Unit, 36.0f, PeakHudStyle::Dim(Gun.Ammo() > 0 ? PeakHudStyle::Ink : PeakHudStyle::Warning, Loaded), 1.0f);
	const FString Name = ANSI_TO_TCHAR(Spec.Name);
	Write(Gun.Reloading() ? Name + TEXT("  reloading") : Name, Right, Bottom - PeakHudStyle::Row * Unit, PeakHudStyle::Body, PeakHudStyle::Dim(PeakHudStyle::Faint, Loaded), 1.0f);

	const float Hip = static_cast<float>(1.0 - Ramp(Body.AimAlpha(), 0.0, 0.3));
	if (Hip > 0.0f)
	{
		const float Size = FMath::Max(2.0f, 3.0f * Unit);
		DrawRect(FLinearColor(0.9f, 0.9f, 0.86f, 0.5f * Hip), (Canvas->ClipX - Size) * 0.5f, (Canvas->ClipY - Size) * 0.5f, Size, Size);
	}
}

void APeakHud::DrawLean(const APeakCharacter& Body)
{
	const float Tilted = LeanShown.Update(FMath::Abs(Body.LeanDeg()) > 1.5, 0.5f, RenderDelta);
	if (Tilted <= 0.0f)
	{
		return;
	}
	const FLinearColor Scale = PeakHudStyle::Dim(PeakHudStyle::Faint, 0.7f * Tilted);
	const float CenterX = Canvas->ClipX * 0.5f;
	const float Y = Canvas->ClipY - 48.0f * Unit;
	const float HalfWidth = 90.0f * Unit;
	const float Line = FMath::Max(1.0f, 1.5f * Unit);
	DrawRect(Scale, CenterX - HalfWidth, Y - Line * 0.5f, HalfWidth * 2.0f, Line);
	for (int32 Side = -1; Side <= 1; ++Side)
	{
		const float Tick = (Side == 0 ? 5.0f : 3.0f) * Unit;
		DrawRect(Scale, CenterX + static_cast<float>(Side) * HalfWidth - Line * 0.5f, Y - Tick, Line, Tick * 2.0f);
	}
	const float Share = static_cast<float>(Clamp(Body.LeanDeg() / LeanPose::FullLeanDeg, -1.0, 1.0));
	const float Marker = 4.0f * Unit;
	DrawRect(PeakHudStyle::Dim(PeakHudStyle::Ink, Tilted), CenterX + Share * HalfWidth - Marker * 0.5f, Y - 7.0f * Unit, Marker, 14.0f * Unit);
}

void APeakHud::DrawCollapse(const APeakCharacter& Body)
{
	const float X = Canvas->ClipX * 0.5f;
	const float Y = Canvas->ClipY * 0.42f;
	if (Body.Body().Alive() && !Body.Body().Dying())
	{
		Write(TEXT("UNCONSCIOUS"), X, Y, 40.0f, PeakHudStyle::Ink, 0.5f);
		Write(TEXT("You come round if enough blood and oxygen still reach the brain."), X, Y + 56.0f * Unit, PeakHudStyle::Body, PeakHudStyle::Ink, 0.5f);
		return;
	}
	Write(PeakHudStyle::DeathText(Body.Body().Death()), X, Y, 40.0f, PeakHudStyle::Warning, 0.5f);
	Write(TEXT("You start again in a few seconds"), X, Y + 56.0f * Unit, PeakHudStyle::Body, PeakHudStyle::Ink, 0.5f);
}

void APeakHud::DrawStatus(const APeakPlayerController* Controls)
{
	const float Top = PeakHudStyle::Margin * Unit;
	if (const APeakGameMode* Game = APeakGameMode::Get(this))
	{
		// The story keeps no score.
		const float Fresh = KillsShown.Update(!Game->Story() && Game->Kills() != LastKills, 4.0f, RenderDelta);
		LastKills = Game->Kills();
		if (Fresh > 0.0f)
		{
			Write(FString::Printf(TEXT("Kills  %d"), LastKills), Canvas->ClipX - Top, Top, PeakHudStyle::Body, PeakHudStyle::Dim(PeakHudStyle::Ink, Fresh), 1.0f);
		}
	}
	FString Status;
	const bool bPhone = Controls && Controls->GetGyroSource() == EPeakGyroSource::Phone;
	if (Controls && (bPhone || Controls->IsPadConnected()))
	{
		const FString Source = !bPhone ? Controls->GetPadName()
			: Controls->IsPhonePad() ? FString(TEXT("Phone: motion and buttons"))
			: Controls->IsPadConnected() ? Controls->GetPadName() + TEXT(", motion from phone (DSU)") : FString(TEXT("Motion from phone (DSU)"));
		const FString Gyro = Controls->IsGyroOn()
			? FString::Printf(TEXT("gyro %.2fx, %s lean"), Controls->GetGyroSensitivity(),
				Controls->GetLeanMode() == LeanMode::Tilt ? TEXT("tilt") : TEXT("rate"))
			: FString(TEXT("gyro off"));
		Status = Source + TEXT("   ") + Gyro;
	}
	else if (!LastStatus.IsEmpty())
	{
		Status = TEXT("Controller disconnected");
	}
	const bool bAsked = Controls && Controls->IsHelpVisible();
	const float Known = StatusShown.Update(bAsked || Status != LastStatus, 4.0f, RenderDelta);
	LastStatus = Status;
	if (Known > 0.0f)
	{
		Write(Status, Top, Top, PeakHudStyle::Body, PeakHudStyle::Dim(PeakHudStyle::Faint, Known));
	}
}

void APeakHud::DrawMenu(const APeakPlayerController& Controls)
{
	const TArray<FPeakMenuRow> Rows = Controls.DescribeMenu();
	const MenuShape Shape = APeakPlayerController::ShapeOf(Rows);
	const float Padding = MenuShape::Padding * Unit;
	const float RowHeight = MenuShape::RowHeight * Unit;
	constexpr float Text = 21.0f; // still 14 pixels high at 720p
	constexpr float Small = 18.0f;
	const float Width = MenuShape::Width * Unit;
	const float Left = (Canvas->ClipX - Width) * 0.5f;
	const float Right = Left + Width - Padding;
	const float BarLeft = Left + MenuShape::BarLeft * Unit;
	const float BarWidth = MenuShape::BarWidth * Unit;
	const float Thin = FMath::Max(1.0f, 2.0f * Unit);
	DrawRect(FLinearColor(0.004f, 0.006f, 0.007f, 0.9f), Left, Shape.Top * Unit, Width, Shape.Height * Unit);
	for (int32 Index = 0; Index < Rows.Num(); ++Index)
	{
		const FPeakMenuRow& Entry = Rows[Index];
		const float Top = Shape.Rows[Index] * Unit;
		const float Y = Top + 5.0f * Unit;
		if (!Entry.Heading.IsEmpty())
		{
			Write(Entry.Heading, Left + Padding, Top - 23.0f * Unit, Small, PeakHudStyle::Warning);
		}
		const bool bChosen = Index == Controls.GetMenuRow();
		const FLinearColor& Ink = bChosen ? PeakHudStyle::Ink : PeakHudStyle::Faint;
		if (bChosen)
		{
			DrawRect(FLinearColor(1.0f, 1.0f, 1.0f, 0.08f), Left, Top, Width, RowHeight);
			DrawRect(PeakHudStyle::Warning, Left, Top, Thin * 1.5f, RowHeight);
		}
		Write(Entry.Label, Left + Padding, Y, Text, Ink);
		Write(Entry.Value, Right, Y, Text, Ink, 1.0f);
		if (Entry.Share >= 0.0f)
		{
			const float Middle = Top + RowHeight * 0.5f;
			DrawRect(FLinearColor(1.0f, 1.0f, 1.0f, 0.14f), BarLeft, Middle - Thin * 0.5f, BarWidth, Thin);
			DrawRect(Ink, BarLeft, Middle - Thin * 0.5f, BarWidth * Entry.Share, Thin);
			DrawRect(Ink, BarLeft + BarWidth * Entry.Share - Thin, Middle - 6.0f * Unit, Thin * 2.0f, 12.0f * Unit);
		}
	}
	float Y = Shape.HintTop() * Unit + 12.0f * Unit;
	if (Rows.IsValidIndex(Controls.GetMenuRow()))
	{
		for (const FString& Line : Wrap(Rows[Controls.GetMenuRow()].Hint, Small, Width - Padding * 2.0f))
		{
			Write(Line, Left + Padding, Y, Small, PeakHudStyle::Ink);
			Y += 24.0f * Unit;
		}
	}
	const FString Keys = Controls.GetLastDevice() == InputDevice::Keyboard
		? FString(TEXT("Mouse, or arrow keys and Enter     Esc or right button: back"))
		: FString::Printf(TEXT("D-pad: choose and change     %s: press     %s: back"), *Controls.KeyName(Prompt::Press), *Controls.KeyName(Prompt::Back));
	Write(Keys, Left + Padding, (Shape.Top + Shape.Height - 32.0) * Unit, Small, PeakHudStyle::Faint);
	if (Controls.IsPointerVisible())
	{
		const FVector2D Tip(Canvas->ClipX * 0.5 + Controls.GetPointer().X * Unit, Controls.GetPointer().Y * Unit);
		FCanvasTriangleItem Arrow(Tip, Tip + FVector2D(0.0, 22.0) * Unit, Tip + FVector2D(16.0, 16.0) * Unit, GWhiteTexture);
		Arrow.SetColor(PeakHudStyle::Ink);
		Canvas->DrawItem(Arrow);
	}
}

TArray<FString> APeakHud::Wrap(const FString& Line, float Pixels, float Widest)
{
	TArray<FString> Words;
	Line.ParseIntoArray(Words, TEXT(" "));
	TArray<FString> Lines;
	for (const FString& Word : Words)
	{
		const FString Longer = Lines.Num() > 0 ? Lines.Last() + TEXT(" ") + Word : Word;
		float Width = 0.0f;
		float Height = 0.0f;
		GetTextSize(Longer, Width, Height, GEngine->GetLargeFont(), Pixels * Unit * FontScale);
		if (Lines.Num() > 0 && Width <= Widest)
		{
			Lines.Last() = Longer;
		}
		else
		{
			Lines.Add(Word);
		}
	}
	return Lines;
}

void APeakHud::DrawCredits(const APeakPlayerController& Controls)
{
	constexpr float Title = 21.0f, Small = 18.0f; // 14 and 12 pixels high at 720p
	const TArray<FPeakCredit>& Credits = Controls.GetCredits();
	const float Padding = 30.0f * Unit;
	const float Width = FMath::Min(1300.0f * Unit, Canvas->ClipX);
	const float Height = FMath::Min(960.0f * Unit, Canvas->ClipY);
	const float Left = (Canvas->ClipX - Width) * 0.5f + Padding;
	const float Top = (Canvas->ClipY - Height) * 0.5f;
	const float Bottom = Top + Height - Padding * 2.0f;
	const float Inner = Width - Padding * 2.0f;
	DrawRect(FLinearColor(0.004f, 0.006f, 0.007f, 0.94f), Left - Padding, Top, Width, Height);
	float Y = Top + Padding * 0.6f;
	Write(TEXT("Models and textures by other people"), Left, Y, Small, PeakHudStyle::Warning);
	Y += 34.0f * Unit;
	int32 Index = Controls.GetFirstCredit();
	for (; Index < Credits.Num(); ++Index)
	{
		const FPeakCredit& Entry = Credits[Index];
		const TArray<FString> Head = Wrap(Entry.Title, Title, Inner), Terms = Wrap(Entry.Terms, Small, Inner);
		const float Needed = (27.0f * static_cast<float>(Head.Num()) + 23.0f * static_cast<float>(Terms.Num() + 1)) * Unit;
		if (Y + Needed > Bottom)
		{
			break;
		}
		for (const FString& Line : Head)
		{
			Write(Line, Left, Y, Title, PeakHudStyle::Ink);
			Y += 27.0f * Unit;
		}
		for (const FString& Line : Terms)
		{
			Write(Line, Left, Y, Small, PeakHudStyle::Faint);
			Y += 23.0f * Unit;
		}
		Write(Entry.Link, Left, Y, Small, PeakHudStyle::Faint);
		Y += 37.0f * Unit;
	}
	const FString Place = Credits.Num() == 0 ? TEXT("Assets/CREDITS.md is missing")
		: FString::Printf(TEXT("%d to %d of %d     Up, down: move     Left, right: faster     %s: back"), Controls.GetFirstCredit() + 1, Index, Credits.Num(), *Controls.KeyName(Prompt::Back));
	Write(Place, Left, Top + Height - Padding * 1.3f, Small, PeakHudStyle::Faint);
}

void APeakHud::DrawHelp(const APeakPlayerController& Controls)
{
	constexpr float Columns[] = {250.0f, 530.0f, 870.0f}; // one per InputDevice
	const float Padding = 24.0f * Unit;
	const float RowHeight = 26.0f * Unit;
	const float Width = FMath::Min(1210.0f * Unit, Canvas->ClipX);
	const float Height = Padding * 2.0f + RowHeight * static_cast<float>(UE_ARRAY_COUNT(HelpLines) + 3);
	const float Left = (Canvas->ClipX - Width) * 0.5f;
	float Y = (Canvas->ClipY - Height) * 0.5f;
	DrawRect(FLinearColor(0.004f, 0.006f, 0.007f, 0.86f), Left, Y, Width, Height);
	Y += Padding;

	const int32 Used = static_cast<int32>(Controls.GetLastDevice()); // its column is the bright one
	const auto Line = [&](const HelpLine& Entry)
	{
		Write(ANSI_TO_TCHAR(Entry.Action), Left + Padding, Y, PeakHudStyle::Body, PeakHudStyle::Ink);
		for (int32 Column = 0; Column < InputDevices; ++Column)
		{
			Write(ANSI_TO_TCHAR(Entry.Keys[Column]), Left + Padding + Columns[Column] * Unit, Y, PeakHudStyle::Body, Column == Used ? PeakHudStyle::Ink : PeakHudStyle::Faint);
		}
		Y += RowHeight;
	};
	Line({"", {"Keyboard and mouse", "DualSense / DualShock 4", "Other pads"}});
	for (const HelpLine& Entry : HelpLines)
	{
		Line(Entry);
	}
	Y += RowHeight * 0.4f;
	const TCHAR* Phone = Controls.GetGyroSource() == EPeakGyroSource::Phone ? TEXT(".  Phone motion connected")
		: Controls.IsPhoneServerFound() ? TEXT(".  Phone server found, but it sends no motion") : TEXT("");
	Write((Controls.IsPadConnected() ? Controls.GetPadName() + TEXT(" connected") : FString(TEXT("No DualSense or DualShock 4 found"))) + Phone,
		Left + Padding, Y, PeakHudStyle::Body, PeakHudStyle::Faint);
	const FString Way = Controls.AreControlsOpen() ? Controls.KeyName(Prompt::Back) + TEXT(": back")
		: Controls.KeyName(Prompt::Settings) + TEXT(": settings") + (Controls.GetLastDevice() == InputDevice::Keyboard ? TEXT("     F1: this help") : TEXT(""));
	Write(Way, Left + Width - Padding, Y, PeakHudStyle::Body, PeakHudStyle::Ink, 1.0f);
}
