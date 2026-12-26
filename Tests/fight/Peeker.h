#pragma once
// A player as the game wants him: he works from corners. The good one shows little, briefly, and never the same way twice.
#include <random>
#include <vector>

/** Included by FightTests.cpp after PeakBot.h, whose lines of sight it uses. */
class Peeker
{
public:
	struct Habit
	{
		double Out = 0.5;        // seconds out of the corner
		double RestLeast = 0.6;
		double RestMost = 1.5;
		int Shots = 2;           // at most, each time
		bool Varies = true;      // height, side and corner
		double ErrorDeg = 1.0;   // of an aimed shot
	};
	int Peeks = 0;
	double OutTime = 0.0;

	Peeker(APeakCharacter& body, APeakBot& mind, const APeakCity& city, const Habit& habit, int seed)
		: Me(body), Mind(mind), City(city), H(habit), Dice(static_cast<unsigned>(seed) * 77u + 5u) {}

	void Tick(double now, double dt)
	{
		Now = now;
		Dt = dt;
		Me.Intent = FPeakIntent();
		if (!Me.IsActive()) { return; }
		Watch();
		if (Me.Body().Treating() && !Seen) { Me.Intent.bCrouch = true; return; }
		if (Me.Body().Treating()) { Me.ToggleTreatment(); }
		switch (State)
		{
		case Phase::Walk: Walk(); break;
		case Phase::Settle: Settle(); break;
		case Phase::Hidden: Hidden(); break;
		case Phase::Out: Out(); break;
		}
	}
	/** He begins behind a corner five to twenty-two metres from one of them, and knows roughly where they are. */
	bool Begin()
	{
		Enemies.clear();
		for (const TObjectPtr<APeakCharacter>& entry : APeakGameMode::Only->Characters())
		{
			if (entry->Team != Me.Team) { Enemies.push_back({entry.Get(), entry->HeadLocation(), 0.0}); }
		}
		std::vector<Spot> found;
		const FVector was = Me.Feet;
		// In the building he is in. From a neighbour one may see in as well, but nobody fights there.
		const std::vector<PeakCore::NavNode>& nodes = City.Layout().Nodes;
		const PeakCore::Region where = nodes[static_cast<size_t>(City.Layout().NearestNode(Peak::ToCore(was)))].Where;
		for (const PeakCore::NavNode& node : nodes)
		{
			if (node.Where != where) { continue; }
			const FVector at = Peak::ToUnreal(node.Position);
			const double gap = FVector::Dist(at, Nearest(at)->Head);
			if (gap < 500.0 || gap > 2200.0) { continue; }
			// On a leaning floor one stands far above the other end of it, so there the storey counts.
			if (where == PeakCore::Region::Wreck ? node.Storey != StoreyOf(*Nearest(at)) : std::fabs(at.Z - Nearest(at)->Head.Z + 166.0) > 120.0) { continue; }
			Me.Place(at);
			const Spot spot = Find(false);
			if (spot.Found) { found.push_back(spot); }
		}
		Me.Place(was);
		if (found.empty()) { return false; }
		Here = found[static_cast<size_t>(Roll(0.0, static_cast<double>(found.size()) - 0.01))];
		Me.Place(Here.Feet);
		Mind.Control = (Nearest()->Head - Me.EyeLocation()).Rotation();
		Me.FaceRotation(Mind.Control, 0.0f);
		State = Phase::Hidden;
		Until = 1.5;
		return true;
	}
	const char* Name() const
	{
		static const char* Names[] = {"walks", "to a corner", "behind it", "OUT"};
		return Names[static_cast<int>(State)];
	}

private:
	enum class Phase { Walk, Settle, Hidden, Out };
	struct Known { const APeakCharacter* Who; FVector Head; double At; };
	struct Spot { FVector Feet; double Side = 0.0; bool Low = false; bool Found = false; };
	static constexpr double LeanDeg = 20.0, Reacts = 0.25, Forgets = 9.0;

	APeakCharacter& Me;
	APeakBot& Mind;
	const APeakCity& City;
	Habit H;
	std::mt19937 Dice;
	double Now = 0.0, Dt = 0.0;
	Phase State = Phase::Walk;
	std::vector<Known> Enemies;
	const APeakCharacter* Seen = nullptr; // nearest in view now
	double SeenSince = 0.0;
	bool Listened = false;
	const APeakCharacter* LastHeard = nullptr;
	Spot Here;
	double Until = 0.0, NextSearch = 0.0, NextShot = 0.0, OutSince = 0.0, NextCare = 0.0;
	int Fired = 0, Empty = 0, SameCorner = 0;
	FVector Mark, Error;
	bool bHasMark = false;

	int StoreyOf(const Known& k) const
	{
		const std::vector<PeakCore::NavNode>& nodes = City.Layout().Nodes;
		return nodes[static_cast<size_t>(City.Layout().NearestNode(Peak::ToCore(k.Head) - PeakCore::Vec3{0, 0, 166}))].Storey;
	}
	double Roll(double a, double b) { return std::uniform_real_distribution<double>(a, b)(Dice); }
	static bool Clear(const FVector& a, const FVector& b) { return APeakBot::ClearLine(GWorld, a, b, nullptr, nullptr); }

	void Watch()
	{
		const APeakCharacter* was = Seen;
		Seen = nullptr;
		double nearest = 1e30;
		const FVector eye = Me.EyeLocation();
		for (const TObjectPtr<APeakCharacter>& entry : APeakGameMode::Only->Characters())
		{
			const APeakCharacter& other = *entry.Get();
			if (other.Team == Me.Team) { continue; }
			auto known = std::find_if(Enemies.begin(), Enemies.end(), [&](const Known& k) { return k.Who == &other; });
			if (!other.IsActive()) { if (known != Enemies.end()) { Enemies.erase(known); } continue; }
			const FVector head = other.HeadLocation();
			const double gap = FVector::Dist(head, eye);
			const double off = std::fabs(FRotator::NormalizeAxis((head - eye).Rotation().Yaw - Mind.Control.Yaw));
			const bool sees = off < 50.0 && (Clear(eye, head) || Clear(eye, other.ChestLocation()));
			// Steps nearby and shots are heard, and tell well enough which corner to watch.
			const bool hears = gap < 5000.0 && (other.Intent.bTrigger || (gap < 1200.0 && other.GetVelocity().Size2D() > 200.0) || (gap < 800.0 && other.GetVelocity().Size2D() > 60.0));
			if (sees || hears)
			{
				if (known == Enemies.end()) { Enemies.push_back({&other, head, Now}); }
				else { known->Head = head; known->At = Now; }
			}
			if (sees && gap < nearest) { nearest = gap; Seen = &other; }
		}
		std::erase_if(Enemies, [&](const Known& k) { return Now - k.At > Forgets; });
		if (Seen && Seen != was)
		{
			SeenSince = Now;
			const FRotator to = (Seen->HeadLocation() - eye).Rotation();
			Listened = LastHeard == Seen && std::fabs(FRotator::NormalizeAxis(to.Yaw - Mind.Control.Yaw)) < 20.0;
		}
		LastHeard = Nearest() ? Nearest()->Who : nullptr;
	}
	const Known* Nearest() const { return Nearest(Me.Feet); }
	const Known* Nearest(const FVector& to) const
	{
		const Known* best = nullptr;
		for (const Known& k : Enemies) { if (!best || FVector::DistSquared(k.Head, to) < FVector::DistSquared(best->Head, to)) { best = &k; } }
		return best;
	}
	FVector EyeAt(const FVector& feet, double yaw, double lean, bool low) const
	{
		PeakCore::LeanPose pose;
		pose.AngleDeg = lean;
		pose.Posture.Crouch = low ? 1.0 : 0.0;
		return FTransform(FRotator(0.0, yaw, 0.0), feet).TransformPosition(Peak::ToUnreal(pose.Eye()));
	}
	/** Shoulders, elbows and the gun as well: whoever leaves one out is seen before he looks. */
	bool Covered(const FVector& feet, double yaw)
	{
		const FVector was = Me.Feet;
		const double turned = Me.Rotation.Yaw;
		const PeakCore::BodyPose pose = Me.Pose;
		Me.Place(feet);
		Me.Rotation.Yaw = yaw;
		Me.Pose.Lean.AngleDeg = 0.0;
		Me.Pose.Lean.Posture.Crouch = 0.0;
		bool covered = true;
		for (const Known& k : Enemies) { covered = covered && APeakBot::VisibleShare(*k.Who, Me, 24, 0.25, nullptr) <= 0.0; }
		Me.Place(was);
		Me.Rotation.Yaw = turned;
		Me.Pose = pose;
		return covered;
	}
	/** The nearest place where he is hidden upright from all he knows of, and a lean shows him the nearest of them. */
	Spot Find(bool another)
	{
		Spot best;
		const Known* target = Nearest();
		if (!target) { return best; }
		// He looks along the walls around him, and not every tower stands along the axes of the world.
		const PeakCore::CityLayout& map = City.Layout();
		const PeakCore::Region where = map.TowerAt(Peak::ToCore(Me.Feet));
		const PeakCore::Frame& walls = where == PeakCore::Region::Street ? map.Plan.Last : map.FrameOf(where);
		double least = 1e30;
		for (int x = -9; x <= 9; ++x)
		{
			for (int y = -9; y <= 9; ++y)
			{
				const FVector to = Me.Feet + Peak::ToUnreal(walls.X * (35.0 * x) + walls.Y * (35.0 * y));
				const double way = (to - Me.Feet).Size2D();
				if (way > 320.0 || (another && (to - Here.Feet).Size2D() < 50.0)) { continue; }
				const double yaw = (target->Head - to).Rotation().Yaw;
				if ((target->Head - to).Size2D() < 250.0 || !City.Ground.CanStand(Peak::ToCore(to))) { continue; }
				const double cost = way + Roll(0.0, 60.0);
				if (cost > least) { continue; }
				if (Clear(EyeAt(to, yaw, 0.0, false), target->Head)) { continue; }
				bool shows = false;
				for (const double side : {-1.0, 1.0}) { shows = shows || Clear(EyeAt(to, yaw, side * LeanDeg, false), target->Head); }
				if (!shows || !Covered(to, yaw)) { continue; }
				for (const double side : {-1.0, 1.0})
				{
					if (Clear(EyeAt(to, yaw, side * LeanDeg, false), target->Head) && City.Ground.CanWalk(Peak::ToCore(Me.Feet), Peak::ToCore(to)))
					{
						least = cost;
						best = {to, side, false, true};
					}
				}
			}
		}
		return best;
	}
	void Turn(const FVector& at, double speed = 400.0)
	{
		const FRotator want = (at - Me.EyeLocation()).Rotation();
		const double yaw = FRotator::NormalizeAxis(want.Yaw - Mind.Control.Yaw), pitch = FRotator::NormalizeAxis(want.Pitch - Mind.Control.Pitch);
		Mind.Control.Yaw += FMath::Clamp(yaw, -speed * Dt, speed * Dt);
		Mind.Control.Pitch += FMath::Clamp(pitch, -speed * Dt, speed * Dt);
		Me.FaceRotation(Mind.Control, 0.0f);
	}
	void Go(const FVector& to, double pace)
	{
		const FVector way = (to - Me.Feet).GetSafeNormal2D() * pace;
		const FVector local = FRotator(0.0, Mind.Control.Yaw, 0.0).UnrotateVector(way);
		Me.Intent.Move = FVector2D(local.X, local.Y);
	}
	/** At whoever is in view, after the time it takes to see him. True while there is somebody to shoot at. */
	bool Shoot(int most, double pause, bool ready = false)
	{
		if (!Seen) { return false; }
		const FVector chest = Seen->ChestLocation(), eye = Me.EyeLocation();
		const FVector at = Clear(eye, chest) ? chest : Seen->HeadLocation();
		if (!bHasMark)
		{
			bHasMark = true;
			const double off = std::tan((ready ? 1.0 : 1.8) * H.ErrorDeg * PeakCore::DegToRad) * FVector::Dist(at, eye), turn = Roll(0.0, 2.0 * 3.14159265), share = std::sqrt(-2.0 * std::log(Roll(0.05, 1.0))) * 0.8;
			Error = FVector(-std::sin(Mind.Control.Yaw * PeakCore::DegToRad) * std::cos(turn), std::cos(Mind.Control.Yaw * PeakCore::DegToRad) * std::cos(turn), std::sin(turn)) * (off * share);
		}
		Turn(at + Error);
		const FRotator want = (at + Error - eye).Rotation();
		const bool on = std::fabs(FRotator::NormalizeAxis(want.Yaw - Mind.Control.Yaw)) < 0.6 && std::fabs(FRotator::NormalizeAxis(want.Pitch - Mind.Control.Pitch)) < 0.6;
		if (H.Shots == 0) { return true; }
		if (on && Now - SeenSince > (ready ? Reacts : 1.6 * Reacts) && Now >= NextShot && Fired < most && !Me.Weapon().Reloading())
		{
			const int before = Me.Weapon().Ammo();
			Me.Intent.bTrigger = before > 0;
			++Fired;
			NextShot = Now + pause;
			bHasMark = false;
		}
		return true;
	}
	void Reload(int below) { if (Me.Weapon().Ammo() < below && !Me.Weapon().Reloading()) { Me.Reload(); } }

	void Take(const Spot& spot)
	{
		if (spot.Found) { Here = spot; State = Phase::Settle; Until = Now + 1.6; SameCorner = 0; }
	}
	void Walk()
	{
		if (Now >= NextSearch && !Enemies.empty())
		{
			NextSearch = Now + 0.3;
			Take(Find(false));
			if (State != Phase::Walk) { return; }
		}
		if (Seen) // caught in the open: shoot, and step back the way he came
		{
			Me.Intent.bAim = true;
			Shoot(1000, 0.3);
			return;
		}
		Reload(12);
		const APeakCharacter* goal = nullptr;
		for (const TObjectPtr<APeakCharacter>& entry : APeakGameMode::Only->Characters())
		{
			if (entry->Team != Me.Team && entry->IsActive() && (!goal || FVector::DistSquared(entry->Feet, Me.Feet) < FVector::DistSquared(goal->Feet, Me.Feet))) { goal = entry.Get(); }
		}
		if (!goal || Me.Weapon().Reloading()) { return; }
		const PeakCore::CityLayout& map = City.Layout();
		if (Now >= NextWay || Leg >= Way.size())
		{
			NextWay = Now + 1.0;
			Way.clear();
			Leg = 0;
			for (const int n : map.FindPath(map.NearestNode(Peak::ToCore(Me.Feet)), map.NearestNode(Peak::ToCore(goal->Feet)))) { Way.push_back(Peak::ToUnreal(map.Nodes[static_cast<size_t>(n)].Position)); }
			if (Way.size() > 1 && FVector::DistSquared(Me.Feet, Way[1]) < FVector::DistSquared(Way[0], Way[1])) { Leg = 1; }
		}
		while (Leg < Way.size() && (Way[Leg] - Me.Feet).Size2D() < 45.0) { ++Leg; }
		if (Leg >= Way.size()) { return; }
		Turn(Way[Leg] + FVector(0, 0, 160), 250.0);
		Go(Way[Leg], 0.75);
	}
	std::vector<FVector> Way;
	size_t Leg = 0;
	double NextWay = 0.0, Quiet = 0.0;

	void Settle()
	{
		const Known* target = Nearest();
		if (!target || Now > Until) { State = Phase::Walk; return; }
		Me.Intent.bAim = true;
		if (!Shoot(1000, 0.3)) { Turn(target->Head); }
		if ((Here.Feet - Me.Feet).Size2D() < 9.0) { State = Phase::Hidden; Until = Now + 0.3; return; }
		Go(Here.Feet, FMath::Clamp((Here.Feet - Me.Feet).Size2D() / 60.0, 0.2, 1.0));
	}
	void Hidden()
	{
		const Known* target = Nearest();
		Me.Intent.bAim = true;
		Me.Intent.bCrouch = Here.Low;
		Fired = Seen ? Fired : 0;
		if (!target || Empty >= 4)
		{
			// Nothing to see from here: listen for a while, and only then go and look.
			if (Quiet <= 0.0) { Quiet = Now; }
			Empty = 0;
			Enemies.clear();
			if (Now - Quiet > 12.0 && !Seen) { State = Phase::Walk; Quiet = 0.0; }
			return;
		}
		Quiet = 0.0;
		if (Seen) // somebody came round, or pushes
		{
			Shoot(1000, 0.25, Listened); // he heard the steps and has the gun on them
			if (Now - SeenSince > 1.0 && Now >= NextSearch) { NextSearch = Now + 0.4; Take(Find(true)); }
			return;
		}
		Turn(target->Head);
		Reload(12);
		if (Me.Body().ExternalBleedingMlPerSec() > 2.0 && Now >= NextCare) { NextCare = Now + 6.0; Me.ToggleTreatment(); return; }
		if (Me.Weapon().Reloading() || Now < Until) { return; }
		// The place in his mind may lie elsewhere by now.
		const double yaw = Mind.Control.Yaw;
		if (!Clear(EyeAt(Me.Feet, yaw, Here.Side * LeanDeg, Here.Low), target->Head))
		{
			if (Now < NextSearch) { return; }
			NextSearch = Now + 0.4;
			const Spot next = Find(false);
			if (next.Found) { Take(next); }
			return; // else he listens, and lets them come
		}
		State = Phase::Out;
		OutSince = Now;
		Fired = 0;
		bHasMark = false;
		++Peeks;
		++SameCorner;
	}
	void Out()
	{
		const Known* target = Nearest();
		OutTime += Dt;
		Me.Intent.bAim = true;
		Me.Intent.bCrouch = Here.Low;
		Me.Intent.LeanTargetDeg = Here.Side * LeanDeg;
		if (!Shoot(H.Shots, 0.18, true) && target) { Turn(target->Head); }
		if (Fired > 0) { Empty = 0; }
		if (Now - OutSince < H.Out && !Me.Weapon().Reloading() && Me.Weapon().Ammo() > 0) { return; }
		if (Fired == 0) { ++Empty; }
		State = Phase::Hidden;
		Until = Now + Roll(H.RestLeast, H.RestMost);
		if (!H.Varies) { return; }
		if (SameCorner >= 2)
		{
			const Spot next = Find(true);
			if (next.Found) { Take(next); return; }
		}
		// From the other height, where that shows him anything.
		if (target && Clear(EyeAt(Me.Feet, Mind.Control.Yaw, Here.Side * LeanDeg, !Here.Low), target->Head)) { Here.Low = !Here.Low; }
	}
};
