// Films what the player sees of their own arms and gun, with the game's own maths but without Unreal. Player below does what
// PeakCharacter.cpp does with them, line by line; if one of them changes, so must the other.
//   g++ -std=c++20 -O3 -march=native -fno-math-errno -I Source/Peak/Core -I Tools/preview Tools/preview/arms_view.cpp -o arms_view -pthread
//   arms_view SCENE GUN OUT.mp4 [STRIP.png [FROM TO [EVERY [SMALLER]]]]
// SCENE is one of idle, walk, jog, sprint, stop, turn, aim, shots, burst, tactical, empty, switch, land and crouch. GUN is 0 to 4:
// M4A1, AKM, MP5A3, Glock 17, 870. OUT.mp4 may be - when only the strip is wanted. The strip shows 10 pictures a second, or one
// every EVERY seconds, from one time to another. With left- in front of SCENE the gun is in the left hand. Built with an older Core and -DPEAK_BEFORE it films how that looked.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <map>
#include <string>

#include "Gait.h"
#include "HandSwap.h"
#include "Motion.h"
#include "PersonRig.h"
#include "Physiology.h"
#include "ShotKick.h"
#include "Stage.h"

using namespace PeakCore;

namespace
{
constexpr double Dt = 1.0 / 60.0;

/** What the player's hands ask for, as in FPeakIntent, and how they turn the view. */
struct Wish
{
	double Ahead = 0.0, Aside = 0.0, Lean = 0.0;
	bool Sprint = false, Crouch = false, Aim = false, Trigger = false, Reload = false, Jump = false;
	double YawRate = 0.0, PitchRate = 0.0; // degrees a second
	int Gun = -1;
};

struct FlyCase
{
	Vec3 At, Speed, Spin;
	ShapeFrame Turn;
	WeaponId From = WeaponId::M4A1;
};

ShapeFrame Rotation(double pitch, double yaw, double roll) { return TurnedFrame({}, {pitch, yaw, roll}); }

/** One person with a gun on level ground. */
struct Player
{
	WeaponAction Guns[static_cast<int>(WeaponId::Count)];
	WeaponId Held = WeaponId::M4A1, Shown = WeaponId::M4A1;
	WeaponMotion Handling;
	BodyMotion Motion;
	LegDrive Legs;
	SprintBreath Breath;
	Gait Stride;
	BodyPose Pose;
	ShotKick Recoil;
	LeftHandWork LeftHand;
	Physiology Vitals;
	Random Dice{11};
	Vec3 At, Velocity;
	double Yaw = 0.0, Pitch = 0.0, Ads = 0.0, Grasp = 1.0, SwayTime = 0.0, SwayYaw = 0.0, SwayPitch = 0.0;
	double LookedYaw = 0.0, LookedPitch = 0.0;
	bool LeftHanded = false;
	bool Grounded = true, Crouched = false, Sprinting = false;
	int Shots = 0;
	double CameraMotion = 1.0;
	std::vector<FlyCase> Cases;

	// For the picture
	ShapeFrame Eye, Gun; // in the world
	double Fov = 90.0;
	PersonPose Bones;
	ShapeFrame Body;

	explicit Player(WeaponId id)
	{
		for (int i = 0; i < static_cast<int>(WeaponId::Count); ++i)
		{
			Guns[i].Equip(static_cast<WeaponId>(i));
		}
		Held = Shown = id;
		Handling.Hold(id);
	}
	WeaponAction& Weapon() { return Guns[static_cast<int>(Held)]; }
	const WeaponAction& ShownGun() const { return Guns[static_cast<int>(Shown)]; }

	ShapeFrame Frame() const
	{
		ShapeFrame f = Rotation(0, Yaw, 0);
		f.Origin = At;
		return f;
	}
	Vec3 ViewPoint() const { return Frame().Point(Pose.EyePoint() + Motion.HeadShift); }
	ShapeFrame ViewTilted() const
	{
		return Rotation(Clamp(Pitch + Recoil.PitchDeg(), -89.0, 89.0), Yaw + Recoil.YawDeg(), Pose.Lean.AngleDeg + Motion.ViewRollDeg + Recoil.RollDeg() * CameraMotion);
	}

	void Step(const Wish& wish, double dt)
	{
		Vitals.Update(dt, Clamp((std::hypot(Velocity.x, Velocity.y) - 150.0) / 470.0, 0.0, 1.0));
		const Function condition = Vitals.GetFunction();
		Move(wish, condition, dt);
		Carry(dt, wish);
		Look(wish, condition, dt);
		Handle(wish, condition, dt);
		Draw(dt);
	}

	void Move(const Wish& wish, const Function& condition, double dt)
	{
		const double kg = Weapon().Spec().LoadedMassKg;
		const bool ran = Sprinting;
		Crouched = wish.Crouch;
		Sprinting = wish.Sprint && condition.CanSprint && wish.Ahead > .5 && !Crouched && !wish.Aim;
		if (Sprinting && !ran)
		{
			Weapon().CancelReload();
		}
		if (wish.Gun >= 0 && wish.Gun != static_cast<int>(Held))
		{
			Weapon().CancelReload();
			Held = static_cast<WeaponId>(wish.Gun);
			Ads = 0.0;
		}
		if (wish.Reload)
		{
			Weapon().StartReload();
		}
		Breath.Update(Sprinting && std::hypot(Velocity.x, Velocity.y) > Pace::Jog, dt);
		double speed = Crouched ? Pace::Crouch : Sprinting ? Pace::Sprint * Pace::Load(kg) * Breath.Speed() : Pace::Jog;
		speed *= Pace::Direction(wish.Ahead, wish.Aside) * Motion.LandingSpeed() * condition.MoveSpeed * Lerp(1.0, .6, Ads);
		Yaw += wish.YawRate * dt;
		Pitch = Clamp(Pitch + wish.PitchRate * dt, -88.0, 88.0);
		if (Grounded)
		{
			Velocity = Legs.Update(Velocity, Rotation(0, Yaw, 0).Turn({wish.Ahead * speed, wish.Aside * speed, 0}), kg, dt);
			if (wish.Jump)
			{
				Grounded = false;
				Velocity.z = 380.0;
			}
		}
		else
		{
			Velocity.z -= 981.0 * dt;
		}
		At += Velocity * dt;
		if (!Grounded && At.z <= 0.0 && Velocity.z < 0.0)
		{
			Grounded = true;
			Motion.Land(-Velocity.z);
			At.z = Velocity.z = 0.0;
		}
		Pose.Lean.AngleDeg = MoveTowards(Pose.Lean.AngleDeg, wish.Lean, 420.0 * dt);
	}

	void Carry(double dt, const Wish& wish)
	{
		MotionInput in;
		in.DeltaSeconds = dt;
		in.Velocity = {Velocity.x, Velocity.y, Velocity.z};
		in.FeetHeight = At.z;
		in.YawDeg = Yaw;
		in.PitchDeg = Pitch;
		in.LeanDeg = Pose.Lean.AngleDeg;
		in.Grounded = Grounded;
		in.Crouched = Crouched;
		in.Sprinting = Sprinting && std::hypot(Velocity.x, Velocity.y) > Pace::Jog;
		in.Ready = wish.Trigger || wish.Aim;
		in.Aim = Ads;
		in.Strain = std::max(Ramp(Vitals.HeartRate(), 75.0, 160.0), 1.0 - Breath.Left);
		in.GunKg = Weapon().Spec().LoadedMassKg;
		in.CameraMotion = CameraMotion;
		in.GunTrails = false;
		Motion.Update(in);
		Pose.AimPitchDeg = Pitch;
		Pose.Lean.Posture.Crouch = std::min(Motion.Crouch + Motion.Landing / 48.0, 1.0);

		GaitInput walk;
		walk.Position = At;
		walk.YawDeg = Yaw;
		walk.Velocity = Velocity;
		walk.Grounded = Grounded;
		walk.Hold = Grasp;
		walk.Aim = Ads;
		walk.Stance = GunStance(Shown);
		walk.Effort = in.Strain;
		walk.StrideCm = Motion.StrideLength;
		walk.StridePhase = Motion.StridePhase;
		walk.Busy = wish.Trigger || Weapon().Reloading() || !Handling.Ready();
		Stride.Update(Pose, walk, dt, [](double, double, double) { return GroundPoint{}; });
	}

	void Look(const Wish&, const Function& condition, double dt)
	{
		const ShotKick::Turn kept = Recoil.Answer(Yaw - LookedYaw, Pitch - LookedPitch), thrown = Recoil.Update(dt);
		Yaw += kept.Yaw + thrown.Yaw;
		Pitch = Clamp(Pitch + kept.Pitch + thrown.Pitch, -88.0, 88.0);
		LookedYaw = Yaw;
		LookedPitch = Pitch;
		const HandSway wander = SwayOf(Shown);
		SwayTime += dt * wander.Tempo;
		const double t = SwayTime, steady = (Crouched ? .65 : 1.0) * wander.Size;
		SwayYaw = condition.SwayDeg * steady * (.6 * std::sin(t * 1.13) + .3 * std::sin(t * 2.71 + 1.0) + .1 * std::sin(t * 7.3));
		SwayPitch = condition.SwayDeg * steady * (.6 * std::sin(t * 1.57 + 2.0) + .3 * std::sin(t * 3.19) + .1 * std::sin(t * 8.9));
		Eye = ViewTilted();
		Eye.Origin = ViewPoint();
		Fov = Lerp(90.0, 65.0, AimPathAt(Shown, Ads).Share) + Recoil.WidenDeg() * CameraMotion;
	}

	void Handle(const Wish& wish, const Function& condition, double dt)
	{
		WeaponAction& gun = Weapon();
		const WeaponSpec& spec = gun.Spec();
		const bool busy = gun.Reloading() || !Handling.Ready();
		Ads = MoveTowards(Ads, wish.Aim && !busy ? 1.0 : 0.0, dt * std::max(condition.Handling, .2) / spec.AdsSeconds * Lowering(wish.Aim && !busy));
		Grasp += ((Handling.InHand() ? 1.0 : 0.0) - Grasp) * Clamp(dt * 8.0, 0.0, 1.0);
		const bool trigger = Handling.Ready() && wish.Trigger;
		Shots = gun.Update(dt, trigger, condition.Handling);
		if (trigger && gun.Ammo() == 0 && !gun.Reloading() && Shots == 0)
		{
			gun.StartReload();
		}
		const ShapeFrame view = ViewTilted(), aim = view.Inside(Rotation(SwayPitch, SwayYaw, 0));
		const Vec3 eye = ViewPoint();
		GunInput now;
		now.Wanted = Held;
		now.Shots = Shots;
		now.Ammo = ShownGun().Ammo();
		now.Reloading = ShownGun().Reloading();
		now.Chambering = ShownGun().Chambering();
		now.ReloadShare = ShownGun().ReloadShare();
		now.Trigger = trigger;
		now.AimAlpha = Ads;
		now.Handling = condition.Handling;
		now.Crouch = Crouched ? 1.0 : 0.0;
		now.YawDeg = Yaw + Recoil.YawDeg();
		now.PitchDeg = Pitch + Recoil.PitchDeg();
		now.RollDeg = Pose.Lean.AngleDeg + Motion.ViewRollDeg + Recoil.RollDeg() * CameraMotion;
		now.Velocity = {Dot(Velocity, view.X), Dot(Velocity, view.Y), Dot(Velocity, view.Z)};
		const double hand = LeftHanded ? -1.0 : 1.0;
		now.Side = hand;
		const GunPose& held = Handling.Update(now, dt);
		Shown = Handling.Shown();
		Shaken(Motion, held, hand);

		const ShapeFrame carried = Rotation(Motion.GunPitchDeg, Motion.GunYawDeg * hand, Motion.GunRollDeg * hand);
		ShapeFrame inView = LeftHanded ? Mirrored(held.Gun) : held.Gun;
		const Vec3 offset = inView.Origin + Vec3{Motion.GunShift.x, Motion.GunShift.y * hand, Motion.GunShift.z};
		inView.Origin = {};
		Gun = aim.Inside(carried.Inside(inView));
		Gun.Origin = eye + aim.Turn(offset);

		for (FlyCase& c : Cases)
		{
			c.Speed.z -= 981.0 * dt;
			c.At += c.Speed * dt;
			if (c.At.z < .6)
			{
				c.At.z = .6;
				c.Speed = c.Speed * .35;
				c.Speed.z = std::fabs(c.Speed.z);
				c.Spin = c.Spin * .4;
			}
			c.Turn = c.Turn.Inside(TurnedFrame({}, c.Spin * dt));
		}
		for (const FlyingCase& c : held.Cases)
		{
			ShapeFrame turn = Gun;
			turn.Origin = {};
			Cases.push_back({Gun.Point(c.At), Gun.Turn(c.Velocity) + Velocity, c.SpinDeg, turn, c.From});
		}
		for (int shot = 0; shot < Shots; ++shot)
		{
			const double control = std::pow(std::max(condition.Handling, .15), .7) * (Crouched ? 1.18 : 1.0) * Lerp(.85, 1.0, Ads), up = spec.MuzzleRiseDeg() / control;
			Recoil.Shot(Held, up, Pose.Lean.AngleDeg, true, [this] { return Dice.Unit(); });
			Stride.Kick(up);
		}
	}

	void Draw(double dt)
	{
		Body = Frame();
		GunHold hold;
		hold.Gun = PersonRig::SeenFrom(Body, Gun);
		hold.Id = Shown;
		hold.Firmness = Grasp;
		const GunPose& work = Handling.Pose();
		hold.Left = &work.Left;
		HoldRight(hold, work);
		LeftHand.Step(work.Grip, dt);
		Bones = PosePerson(HoldEitherWay(Pose, hold, LeftHanded ? 1.0 : 0.0), LeftHand);
	}

	// What came later than the first state of the game that this films: without it these do nothing.
	template <typename Body, typename Work>
	void Shaken(Body& body, const Work& work, double hand)
	{
		if constexpr (requires { body.Nudge(work.Nudge, work.NudgeRoll); })
		{
			body.Nudge({work.Nudge.x, work.Nudge.y * hand, work.Nudge.z}, work.NudgeRoll * hand);
		}
	}
	template <typename Hold, typename Work>
	void HoldRight(Hold& hold, const Work& work)
	{
		if constexpr (requires { hold.Arms = &work.Arms; })
		{
			hold.Arms = &work.Arms;
		}
	}
	double Lowering(bool up) const
	{
#ifdef PEAK_BEFORE
		return up ? 1.0 : 1.0;
#else
		return up ? 1.0 : AimDown;
#endif
	}
};

// ---------------------------------------------------------------- scenes

struct Scene
{
	const char* Name;
	double Seconds;
	std::function<Wish(double)> At; // what the hands ask for at a time
	std::function<void(Player&)> Before; // what happened before the film starts
};

bool Between(double t, double from, double to) { return t >= from && t < to; }
/** True for one frame. */
bool Tap(double t, double at) { return t >= at && t < at + Dt * .99; }
/** A turn of so many degrees that starts and ends softly, as the speed of the mouse. */
double Flick(double t, double from, double seconds, double degrees)
{
	return Between(t, from, from + seconds) ? degrees / seconds * (1.0 - std::cos(2 * Pi * (t - from) / seconds)) : 0.0;
}
void Let(Player& player, double seconds, const Wish& wish)
{
	for (double t = 0; t < seconds; t += Dt)
	{
		player.Step(wish, Dt);
	}
}

std::vector<Scene> Scenes(int gun)
{
	const auto walking = [](double ahead, double aside = 0.0) { Wish w; w.Ahead = ahead; w.Aside = aside; return w; };
	const auto rested = [](Player& p) { Let(p, 2.5, {}); };
	const auto shotOff = [](int left) // fires until so many rounds are left, and waits for the gun to rest
	{
		return [left](Player& p)
		{
			Let(p, 1.0, {});
			for (int guard = 0; guard < 4000 && p.Weapon().Ammo() > left; ++guard)
			{
				Wish w;
				w.Trigger = guard % 12 < 6;
				p.Step(w, Dt);
			}
			Let(p, 1.4, {});
			p.Pitch = 0.0;
			Let(p, .6, {});
			p.Cases.clear();
		};
	};
	const double reload = GetWeapon(static_cast<WeaponId>(gun)).ReloadSeconds;
	const bool pump = gun == 4;
	const int many = GetWeapon(static_cast<WeaponId>(gun)).MagazineSize;
	return {
		{"idle", 6.0, [](double) { return Wish(); }, rested},
		{"walk", 5.0, [=](double t) { return walking(t < .4 ? 0.0 : t < 4.2 ? .42 : 0.0); }, rested},
		{"jog", 5.0, [=](double t) { return walking(t < .4 ? 0.0 : t < 4.2 ? 1.0 : 0.0); }, rested},
		{"sprint", 6.0, [=](double t) { Wish w = walking(t < .3 ? 0.0 : t < 5.0 ? 1.0 : 0.0); w.Sprint = Between(t, 1.2, 4.0); return w; }, rested},
		{"stop", 5.0, [=](double t) { return Between(t, .3, 1.5) ? walking(1.0) : Between(t, 2.4, 3.2) ? walking(0, 1.0) : Between(t, 3.2, 4.0) ? walking(0, -1.0) : Wish(); }, rested},
		{"turn", 5.0, [](double t) { Wish w; w.YawRate = Flick(t, .4, .3, 90) + Flick(t, 1.6, .4, -160) + Flick(t, 3.0, .25, 45); w.PitchRate = Flick(t, 3.8, .25, 25) + Flick(t, 4.3, .25, -25); return w; }, rested},
		{"aim", 5.0, [](double t) { Wish w; w.Aim = Between(t, .4, 1.6) || Between(t, 2.4, 4.0); w.YawRate = Flick(t, 3.0, .3, 20); return w; }, rested},
		{"shots", 5.0, [](double t) { Wish w; w.Aim = Between(t, 1.9, 4.6); w.Trigger = Tap(t, .4) || Tap(t, 1.1) || Tap(t, 2.6) || Tap(t, 3.3) || Tap(t, 4.0); return w; }, rested},
		{"burst", 5.0, [gun](double t) { Wish w; w.Aim = Between(t, 1.9, 4.6); const bool each = gun == 3 || gun == 4; w.Trigger = (Between(t, .4, 1.1) || Between(t, 2.6, 3.4)) && (!each || std::fmod(t, .17) < .05); return w; }, rested},
		{"tactical", (pump ? 4.0 : 1.0) * reload + 1.0, [](double t) { Wish w; w.Reload = Tap(t, .4); return w; }, shotOff(pump ? many - 3 : many / 3)},
		{"empty", (pump ? 5.0 : 1.0) * reload + 1.0, [](double t) { Wish w; w.Reload = Tap(t, .4); return w; }, shotOff(0)},
		{"switch", 4.0, [gun](double t) { Wish w; w.Gun = Between(t, .4, 2.2) ? (gun == 3 ? 0 : 3) : gun; return w; }, rested},
		{"land", 3.0, [](double t) { Wish w; w.Jump = Tap(t, .4); return w; }, rested},
		{"crouch", 4.0, [=](double t) { Wish w = walking(Between(t, 1.6, 2.6) ? 1.0 : 0.0); w.Crouch = Between(t, .4, 3.0); return w; }, rested},
	};
}

/** Walls and a table, so that turning and walking can be seen. Those who run need a longer hall. */
void Furnish(Preview::Stage& stage, double far)
{
	const Vec3 wall{.42, .41, .38}, dark{.20, .22, .25}, wood{.32, .20, .11}, green{.16, .24, .17};
	stage.Box({far, -700, 0}, {far + 20, 700, 300}, wall);
	stage.Box({-700, -720, 0}, {far + 20, -700, 300}, wall);
	stage.Box({-700, 700, 0}, {far + 20, 720, 300}, wall);
	stage.Box({-720, -700, 0}, {-700, 700, 300}, wall);
	for (double x = -500.0; x < far - 300.0; x += 450.0)
	{
		stage.Box({x, -700, 0}, {x + 95, -694, 210}, dark);
		stage.Box({x + 140, 694, 0}, {x + 235, 700, 210}, wood);
	}
	stage.Box({far - 6, -120, 0}, {far, 0, 210}, dark);
	stage.Box({700, 260, 0}, {820, 420, 75}, wood);
	stage.Box({950, -420, 0}, {1010, -330, 120}, green);
	stage.Box({400, -520, 0}, {520, -450, 90}, green);
}
}

int main(int argc, char** argv)
{
	if (argc < 4)
	{
		std::fprintf(stderr, "arms_view SCENE GUN OUT.mp4|- [STRIP.png [FROM TO [EVERY [SMALLER]]]]\n");
		return 1;
	}
	const int gun = std::atoi(argv[2]);
	const bool left = std::strncmp(argv[1], "left-", 5) == 0;
	const char* wantedScene = argv[1] + (left ? 5 : 0);
	const std::string film = argv[3], strip = argc > 4 ? argv[4] : "";
	for (const Scene& scene : Scenes(gun))
	{
		if (std::strcmp(scene.Name, wantedScene) != 0)
		{
			continue;
		}
		constexpr int Wide = 1280, High = 720;
		Preview::Stage stage(Wide, High, 2);
		const int arms = stage.Person("PlayerArms");
		std::map<int, int> guns;
		const auto model = [&](WeaponId id)
		{
			const int key = static_cast<int>(id);
			if (!guns.count(key))
			{
				guns[key] = stage.Gun(id);
			}
			return guns[key];
		};
		Furnish(stage, scene.At(1.0).Ahead > 0.0 ? 4200.0 : 1500.0);
		stage.Lamp({-.35, .55, .85});
		Player player(static_cast<WeaponId>(gun));
		player.LeftHanded = left;
		scene.Before(player);
		std::unique_ptr<Preview::Film> out;
		if (film != "-")
		{
			out = std::make_unique<Preview::Film>(film, Wide, High, 60);
		}
		std::vector<Preview::Image> pictures;
		const double from = argc > 6 ? std::atof(argv[5]) : 0.0, to = argc > 6 ? std::atof(argv[6]) : scene.Seconds, every = argc > 7 ? std::atof(argv[7]) : .1;
		const int smaller = argc > 8 ? std::atoi(argv[8]) : 3;
		double next = from;
		const std::string name = std::string(GetWeapon(static_cast<WeaponId>(gun)).Name) + (left ? ", left hand, " : ", ") + scene.Name;
		for (int frame = 0; frame < static_cast<int>(scene.Seconds / Dt); ++frame)
		{
			const double t = frame * Dt;
			player.Step(scene.At(t), Dt);
			const bool wanted = !strip.empty() && t >= next - 1e-9 && t <= to + 1e-9;
			if (!out && !wanted)
			{
				continue;
			}
			stage.Begin();
			Preview::Camera camera;
			camera.Eye = player.Eye.Origin;
			camera.At = player.Eye.Origin + player.Eye.X * 100.0;
			camera.FovDeg = player.Fov;
			camera.RollDeg = std::atan2(-player.Eye.Y.z, player.Eye.Z.z) * RadToDeg;
			stage.Look(camera);
			stage.DrawPerson(arms, player.Body, player.Bones);
			stage.DrawGun(model(player.Shown), player.Gun, player.Handling.Pose());
			for (const FlyCase& c : player.Cases)
			{
				ShapeFrame at = c.Turn;
				at.Origin = c.At;
				stage.DrawShape(WeaponModels::CartridgeShape(c.From, true), at, {.62, .45, .16}, .3);
			}
			char label[160];
			std::snprintf(label, sizeof(label), "%s %.2f s", name.c_str(), t);
			stage.Write(16, 16, "preview, not the game");
			stage.Write(16, 36, label);
			const Preview::Image& picture = stage.End();
			if (out)
			{
				out->Add(picture);
			}
			if (wanted)
			{
				pictures.push_back(Preview::Smaller(picture, smaller));
				next += every;
			}
		}
		if (!strip.empty())
		{
			Preview::SaveStrip(strip, pictures, smaller <= 2 ? 3 : smaller == 3 ? 4 : 6);
		}
		return 0;
	}
	std::fprintf(stderr, "there is no scene %s\n", wantedScene);
	return 1;
}

