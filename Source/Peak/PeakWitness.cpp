#include "PeakWitness.h"

#include "PeakBot.h"
#include "PeakCharacter.h"
#include "PeakGameMode.h"

using namespace PeakCore;

namespace PeakWitnessRules
{
constexpr int32 Strips = 5;           // coarse: this is for one sentence
constexpr double Farthest = 6000.0;
constexpr double InView = 0.35;       // cosine of what he has in front of him
}

void FPeakWitness::Update(const APeakGameMode& Mode, const APeakCharacter& Player, double DeltaSeconds)
{
	if (Life.Get() != &Player)
	{
		*this = FPeakWitness();
		Life = &Player;
	}
	HitAge += DeltaSeconds;
	Down = Player.IsActive() ? 0.0 : Down + DeltaSeconds;

	Watchers.RemoveAll([](const FWatcher& Entry) { return !Entry.Person.IsValid() || !Entry.Person->IsActive(); });
	if (Player.IsActive())
	{
		for (const TObjectPtr<APeakCharacter>& Person : Mode.Characters())
		{
			if (IsValid(Person) && Person->Team == 1 && Person->IsActive()
				&& !Watchers.ContainsByPredicate([&](const FWatcher& Entry) { return Entry.Person.Get() == Person.Get(); }))
			{
				FWatcher Entry;
				Entry.Person = Person.Get();
				Watchers.Add(Entry);
			}
		}
		for (FWatcher& Entry : Watchers)
		{
			Entry.Waited += DeltaSeconds;
		}
		if (Watchers.Num() > 0)
		{
			// One of them each frame, or a fight would pay for it.
			FWatcher& Entry = Watchers[++Turn % Watchers.Num()];
			const APeakCharacter& Person = *Entry.Person;
			const FVector Gap = Player.ChestLocation() - Person.EyeLocation();
			const bool bLooks = Gap.Size() < PeakWitnessRules::Farthest && FVector::DotProduct(Gap.GetSafeNormal(), Person.ViewRotation().Vector()) > PeakWitnessRules::InView;
			Entry.Eyes.Watch(bLooks ? APeakBot::VisibleShare(Person, Player, PeakWitnessRules::Strips) : 0.0, Entry.Waited);
			Entry.Waited = 0.0;
		}
	}

	const std::vector<Wound>& Wounds = Player.Body().Wounds();
	const int32 Count = static_cast<int32>(Wounds.size());
	const APeakCharacter* Shooter = Player.LastAttacker.Get();
	if (Count > WoundsKnown && Shooter && Down <= DeltaSeconds) // what hits him on the floor explains nothing
	{
		HitAge = 0.0;
		Hit = FHit();
		Hit.bShot = true;
		Hit.Where = Wounds.back().Where;
		Hit.Gun = Shooter->Weapon().Current();
		const FVector From = Shooter->ChestLocation() - Player.ChestLocation();
		Hit.Metres = From.Size() / 100.0;
		const FVector InViewOf = FRotator(0.0, Player.ViewRotation().Yaw, 0.0).UnrotateVector(From.GetSafeNormal2D());
		Hit.Side = InViewOf.Y;
		Hit.Ahead = InViewOf.X;
		if (const FWatcher* Entry = Watchers.FindByPredicate([&](const FWatcher& Other) { return Other.Person.Get() == Shooter; }))
		{
			Hit.SeenShare = Entry->Eyes.Share();
			Hit.SeenSeconds = Entry->Eyes.For();
		}
	}
	WoundsKnown = Count;
}
