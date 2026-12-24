// Steps for PeakCharacter with Core/WeaponMotion.h. Snippets, not a file of the game.

// 0. BodyModels.h: GunHold gets a last member, and HoldGun uses it.
//      const struct HandHold* Left = nullptr; // the left hand when it is off its usual place
//      const HandHold grip = i == 0 && hold.Left ? *hold.Left : HoldOf(hold.Id, i == 0);

// 1. PeakCharacter.h
#include "Core/WeaponMotion.h"
	PeakCore::WeaponMotion Handling;
	PeakCore::LeftGrip LeftMesh = PeakCore::LeftGrip::Hold; // as drawn now
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> GunParts; // GunPartCount of them, children of WeaponRoot, for the player
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> GunFinish;    // of M_Gun; null: use bOneSlot = false and WeaponFinishes

// 2. When armed at the start: Handling.Hold(Held). Equip() keeps setting Held; what is drawn is Handling.Shown():
//    when that changed since the last frame, call BuildWeaponMesh() with Shown() in place of Held.
	for (int32 Index = 0; Index < PeakCore::GunPartCount; ++Index) // in BuildWeaponMesh, for the player
	{
		const GunPart Part = static_cast<GunPart>(Index);
		const FPeakShape* Shape = GunHasPart(Handling.Shown(), Part) ? PeakShapes::WeaponPart(Handling.Shown(), Part, GunFinish != nullptr) : nullptr;
		if (Shape && GunFinish)
		{
			GunParts[Index]->SetStaticMesh(Shape->Model);
			GunParts[Index]->SetMaterial(0, GunFinish);
		}
		else if (Shape)
		{
			Dress(GunParts[Index], *Shape, WeaponFinishes);
		}
	}
	// Bots: PeakShapes::WholeWeapon(Id, true) with GunFinish on WeaponShape is one draw call.

// 3. UpdateWeapon: drop Hip/Sighted/Retract/Kick/Dip and the SetWorldLocationAndRotation. Trace the wall with a fixed reach
//    (HipHold(Shown()).x + MuzzleForwardCm + 30). Trigger and reload only while Handling.Ready(). After Gun.Update:
	GunInput Now;
	Now.Wanted = Held;
	Now.Armed = IsArmed();
	Now.Shots = Shots;
	Now.Ammo = Guns[static_cast<int32>(Handling.Shown())].Ammo();
	Now.Reloading = Guns[static_cast<int32>(Handling.Shown())].Reloading();
	Now.Trigger = bTrigger;
	Now.Lowered = Vitals.Treating();
	Now.AimAlpha = Ads;
	Now.Handling = Condition.Handling;
	Now.Crouch = bIsCrouched ? 1.0 : 0.0;
	Now.FreeCm = bBlocked ? Wall.Distance : 1e6;
	Now.YawDeg = View.Yaw;
	Now.PitchDeg = View.Pitch;
	Now.RollDeg = View.Roll;
	Now.Velocity = Peak::ToCore(View.UnrotateVector(GetVelocity()));
	const GunPose& Held3D = Handling.Update(Now, DeltaSeconds);
	const auto ToTransform = [](const ShapeFrame& Frame)
	{
		return FTransform(FMatrix(Peak::ToUnreal(Frame.X), Peak::ToUnreal(Frame.Y), Peak::ToUnreal(Frame.Z), FVector::ZeroVector).ToQuat(), Peak::ToUnreal(Frame.Origin));
	};
	const FTransform GunFrame = ToTransform(Held3D.Gun) * FTransform(Aim, Eye); // lower Eye here for whoever has fallen, as today
	WeaponRoot->SetWorldTransform(GunFrame);
	for (int32 Index = 0; Index < GunParts.Num(); ++Index)
	{
		GunParts[Index]->SetRelativeTransform(ToTransform(Held3D.Parts[Index]));
		GunParts[Index]->SetVisibility(Handling.InHand() && Held3D.Seen[Index]);
	}
	for (const FlyingCase& Case : Held3D.Cases)
	{
		// Mesh: PeakShapes::Cartridge(Case.From, true, bOneSlot). Fly it with gravity 981 from
		// GunFrame.TransformPosition(Peak::ToUnreal(Case.At)) at GunFrame.TransformVectorNoScale(Peak::ToUnreal(Case.Velocity)) + GetVelocity().
	}
	// Held3D.Sounds: magazine out and in, bolt, shell, draw.

// 4. UpdateBodyMeshes: Grip.Id = Handling.Shown(); Grip.Left = &Handling.Pose().Left; the left hand's mesh by Pose().Grip:
//    Magazine -> PeakShapes::MagazineHand(Shown(), Wears), Open -> HandShape::Relaxed, Hold -> HandShapeOf as today.
//    Redress it when the grip, the gun or the shape changed.
