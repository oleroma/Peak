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
		Controls->AreCreditsOpen() ? DrawCredits(*Controls) : DrawMenu(*Controls);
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
		Write(TEXT("Enter or Share: skip"), Canvas->ClipX - Left, Canvas->ClipY - Left, 14.0f, PeakHudStyle::Faint, 1.0f);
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

	Row(FString::Printf(TEXT("SpO2  %.0f %%"), OxygenPercent), Reading(OxygenPercent >= 92.0));
	Row(FString::Printf(TEXT("Blood volume  %.0f %%"), BloodPercent), Reading(BloodPercent >= 85.0));
	Row(FString::Printf(TEXT("Mean pressure  %.0f mmHg"), Vitals.Pressure()), Reading(Vitals.Pressure() >= 65.0));
	Row(FString::Printf(TEXT("Heart rate  %.0f /min"), Vitals.HeartRate()), Reading(Vitals.HeartRate() <= 150.0));
	Y -= 8.0f * Unit;

	if (Bleeding >= 0.05)
	{
		Row(FString::Printf(TEXT("Bleeding  %.1f ml/s"), Bleeding), PeakHudStyle::Warning);
	}
	if (Vitals.Treating())
	{
		Row(FString::Printf(TEXT("Treating wound  %.0f %%"), 100.0 * Vitals.TreatmentProgress()), PeakHudStyle::Ink);
	}
	else if (Vitals.Conscious() && Vitals.LegWoundOpen())
	{
		Row(Controls && Controls->HasSonyLayout() ? TEXT("Cannot stand: D-pad up to bandage the leg") : TEXT("Cannot stand: H to bandage the leg"), PeakHudStyle::Warning);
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
		Write(TEXT("You come round if enough blood and oxygen still reach the brain."), X, Y + 56.0f * Unit, PeakHudStyle::Body, PeakHudStyle::Faint, 0.5f);
		return;
	}
	Write(PeakHudStyle::DeathText(Body.Body().Death()), X, Y, 40.0f, PeakHudStyle::Warning, 0.5f);
	Write(TEXT("Respawning in a few seconds"), X, Y + 56.0f * Unit, PeakHudStyle::Body, PeakHudStyle::Faint, 0.5f);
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
	const float Padding = 30.0f * Unit;
	const float RowHeight = 35.0f * Unit;
	const float Text = 21.0f; // still 14 pixels high at 720p
	const float Width = FMath::Min(760.0f * Unit, Canvas->ClipX);
	const float HeadingHeight = 38.0f * Unit;
	int32 Headings = 0;
	for (const FPeakMenuRow& Entry : Rows)
	{
		Headings += Entry.Heading.IsEmpty() ? 0 : 1;
	}
	const float Height = Padding * 2.0f + RowHeight * static_cast<float>(Rows.Num() + 1) + HeadingHeight * static_cast<float>(Headings);
	const float Left = (Canvas->ClipX - Width) * 0.5f;
	const float Right = Left + Width - Padding;
	const float BarLeft = Left + Width * 0.52f;
	const float BarWidth = Width * 0.26f;
	const float Thin = FMath::Max(1.0f, 2.0f * Unit);
	float Y = (Canvas->ClipY - Height) * 0.5f;
	DrawRect(FLinearColor(0.004f, 0.006f, 0.007f, 0.86f), Left, Y, Width, Height);
	Y += Padding * 0.6f;
	for (int32 Index = 0; Index < Rows.Num(); ++Index)
	{
		const FPeakMenuRow& Entry = Rows[Index];
		if (!Entry.Heading.IsEmpty())
		{
			Y += HeadingHeight * 0.3f;
			Write(Entry.Heading, Left + Padding, Y, 15.0f, PeakHudStyle::Warning);
			Y += HeadingHeight * 0.7f;
		}
		const bool bChosen = Index == Controls.GetMenuRow();
		const FLinearColor& Ink = bChosen ? PeakHudStyle::Ink : PeakHudStyle::Faint;
		if (bChosen)
		{
			DrawRect(FLinearColor(1.0f, 1.0f, 1.0f, 0.08f), Left, Y - 5.0f * Unit, Width, RowHeight);
			DrawRect(PeakHudStyle::Warning, Left, Y - 5.0f * Unit, Thin * 1.5f, RowHeight);
		}
		Write(Entry.Label, Left + Padding, Y, Text, Ink);
		Write(Entry.Value, Right, Y, Text, Ink, 1.0f);
		if (Entry.Share >= 0.0f)
		{
			const float Middle = Y + Text * 0.5f * Unit;
			DrawRect(FLinearColor(1.0f, 1.0f, 1.0f, 0.14f), BarLeft, Middle - Thin * 0.5f, BarWidth, Thin);
			DrawRect(Ink, BarLeft, Middle - Thin * 0.5f, BarWidth * Entry.Share, Thin);
			DrawRect(Ink, BarLeft + BarWidth * Entry.Share - Thin, Middle - 6.0f * Unit, Thin * 2.0f, 12.0f * Unit);
		}
		Y += RowHeight;
	}
	Y += RowHeight * 0.35f;
	Write(TEXT("Up, down: choose     Left, right: change     Enter or Cross: press     Esc: back"),
		Left + Padding, Y, 15.0f, PeakHudStyle::Faint);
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
	Write(TEXT("Models and textures by other people"), Left, Y, 15.0f, PeakHudStyle::Warning);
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
		: FString::Printf(TEXT("%d to %d of %d     Up, down: move     Left, right: faster     Esc: back"), Controls.GetFirstCredit() + 1, Index, Credits.Num());
	Write(Place, Left, Top + Height - Padding * 1.3f, 15.0f, PeakHudStyle::Faint);
}

void APeakHud::DrawHelp(const APeakPlayerController& Controls)
{
	struct FHelpRow { const TCHAR* Action; const TCHAR* Keys; const TCHAR* Sony; const TCHAR* Xbox; };
	static const FHelpRow Rows[] = {
		{TEXT("Move"), TEXT("W A S D"), TEXT("Left stick"), TEXT("Left stick")},
		{TEXT("Look"), TEXT("Mouse"), TEXT("Turn and tilt the pad, right stick"), TEXT("Right stick, or phone")},
		{TEXT("Lean"), TEXT("Q / E, or Alt + mouse"), TEXT("Roll the pad"), TEXT("LB + stick, or roll phone")},
		{TEXT("Fire / aim"), TEXT("Left / right button"), TEXT("R2 / L2"), TEXT("RT / LT")},
		{TEXT("Sprint"), TEXT("Shift"), TEXT("L3"), TEXT("Left stick press")},
		{TEXT("Crouch"), TEXT("C or Ctrl, hold"), TEXT("Circle, toggle"), TEXT("B, toggle")},
		{TEXT("Jump"), TEXT("Space"), TEXT("Cross"), TEXT("A")},
		{TEXT("Reload"), TEXT("R"), TEXT("Square"), TEXT("X")},
		{TEXT("Weapon"), TEXT("1 - 5, wheel"), TEXT("Triangle"), TEXT("Y")},
		{TEXT("Treat wounds"), TEXT("H"), TEXT("D-pad up"), TEXT("D-pad up")},
		{TEXT("Hold the gyro still"), TEXT(""), TEXT("L1, hold"), TEXT("LB, hold (phone)")},
		{TEXT("Recentre / gyro on, off"), TEXT("T / G"), TEXT("Options / touchpad click"), TEXT("Menu / in settings (phone)")},
		{TEXT("Gyro sensitivity"), TEXT(""), TEXT("D-pad left / right"), TEXT("Same (phone)")},
		{TEXT("Lean by tilt or rate"), TEXT(""), TEXT("D-pad down"), TEXT("Same (phone)")},
		{TEXT("Settings, sensitivity"), TEXT("Esc"), TEXT("Share / Create"), TEXT("View")},
		{TEXT("This help"), TEXT("F1"), TEXT(""), TEXT("")}};
	constexpr int32 RowCount = UE_ARRAY_COUNT(Rows);

	const float Padding = 24.0f * Unit;
	const float RowHeight = 26.0f * Unit;
	const float Width = FMath::Min(1080.0f * Unit, Canvas->ClipX);
	const float Height = Padding * 2.0f + RowHeight * static_cast<float>(RowCount + 2);
	const float Left = (Canvas->ClipX - Width) * 0.5f;
	float Y = (Canvas->ClipY - Height) * 0.5f;
	DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.7f), Left, Y, Width, Height);
	Y += Padding;

	const auto Line = [&](const FHelpRow& Entry, const FLinearColor& Ink)
	{
		const float Inner = Left + Padding;
		Write(Entry.Action, Inner, Y, PeakHudStyle::Body, PeakHudStyle::Faint);
		Write(Entry.Keys, Inner + 235.0f * Unit, Y, PeakHudStyle::Body, Ink);
		Write(Entry.Sony, Inner + 470.0f * Unit, Y, PeakHudStyle::Body, Ink);
		Write(Entry.Xbox, Inner + 820.0f * Unit, Y, PeakHudStyle::Body, Ink);
		Y += RowHeight;
	};
	Line({TEXT(""), TEXT("Keyboard and mouse"), TEXT("DualSense / DualShock 4"), TEXT("Other pads")}, PeakHudStyle::Faint);
	for (const FHelpRow& Entry : Rows)
	{
		Line(Entry, PeakHudStyle::Ink);
	}
	const TCHAR* Phone = Controls.GetGyroSource() == EPeakGyroSource::Phone ? TEXT(".  Phone motion connected")
		: Controls.IsPhoneServerFound() ? TEXT(".  Phone server found, but it sends no motion") : TEXT("");
	Write((Controls.IsPadConnected() ? Controls.GetPadName() + TEXT(" connected") : FString(TEXT("No DualSense or DualShock 4 found"))) + Phone,
		Left + Padding, Y, PeakHudStyle::Body, PeakHudStyle::Faint);
}
