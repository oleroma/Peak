// What you see is what you can hit: the drawn skin against what a bullet meets, ray by ray.
#include <algorithm>
#include <cstring>
#include <functional>
#include <iterator>
#include <vector>

#include "Check.h"
#include "Gait.h"
#include "Outline.h"

using namespace PeakCore;

namespace
{
struct SkinSpot
{
	Vec3 At;
	int Bones[3];
	double Shares[2];
};
#include "OutlineSkin.inl"

struct Look
{
	const char* Name;
	const SkinSpot* Spots;
	size_t Count;
	const int (*Faces)[3];
	size_t FaceCount;
	const int (*Gear)[3];
	size_t GearCount;
	const std::array<ShapeFrame, PersonBones::Count>& Rest() const;
};
#define LOOK(name) {#name, name##Spots, std::size(name##Spots), name##Faces, std::size(name##Faces), name##GearFaces, std::size(name##GearFaces)}
// The five soldiers have one body, and one of them no helmet.
const Look Looks[] = {LOOK(SoldierOlive), LOOK(SoldierOlive), LOOK(SoldierOlive), LOOK(SoldierGrey), LOOK(SoldierOlive), LOOK(ManTan), LOOK(ManBlack), LOOK(ManGreen), LOOK(ManGrey), LOOK(ManCap), LOOK(Crew), LOOK(CrewDark), LOOK(CrewCamo), LOOK(CrewHeavy), LOOK(CrewBrown)};
#undef LOOK
static_assert(std::size(Looks) == 3 * OutlineData::GuardLooks);

const std::array<ShapeFrame, PersonBones::Count>& Look::Rest() const { return RestOf(Attire::Crew, static_cast<int>(this - Looks)); }

bool RigOfSoldier = false; // whether those posed next are the soldier
bool HandsOfMan = false; // whether those posed next have the hands of the new men

struct Posed
{
	const char* Name;
	BodyPose Pose;
	PersonPose Bones;
};

/** Somebody with a rifle as the game poses them, after some time on flat ground. */
Posed Guard(const char* name, double lean, double crouch, double aim, double speed = 0.0, double down = 0.0, bool conscious = true)
{
	Posed out{name, {}, {}};
	BodyPose& pose = out.Pose;
	pose.Lean.AngleDeg = lean;
	pose.Lean.Posture = {crouch + DuckBehindGun(1.0, 0.0, aim, lean) * (1.0 - crouch), down};
	Gait gait;
	GaitInput in;
	in.Hold = in.Shouldered = 1.0;
	in.Aim = aim;
	in.Velocity = {speed, 0, 0};
	constexpr double Dt = 1.0 / 120.0;
	for (int frame = 0; frame < 260; ++frame)
	{
		in.Conscious = conscious || frame < 60;
		in.Position += in.Velocity * Dt;
		gait.Update(pose, in, Dt, [](double, double, double) { return GroundPoint{0.0, {0, 0, 1}}; });
	}
	GunHold hold;
	hold.Firmness = conscious ? 1.0 : 0.0;
	hold.Shouldered = 1.0;
	hold.Man = HandsOfMan;
	hold.Soldier = RigOfSoldier;
	const Vec3 origin = pose.AimPoint({});
	hold.Gun = {pose.AimPoint({8, 0, 165}), pose.AimPoint({1, 0, 0}) - origin, pose.AimPoint({0, 1, 0}) - origin, pose.AimPoint({0, 0, 1}) - origin};
	hold.Gun.Origin = hold.Gun.Point(HipHold(hold.Id) * (1.0 - aim) + SightedHold(hold.Id) * aim + ShoulderedHold(hold.Id, aim)
		+ (hold.Man ? StockSettled(hold.Id, aim, pose.Lean.Posture.Crouch, pose.Lean.AngleDeg, 1.0) : Vec3{}));
	HoldGun(pose, hold);
	out.Bones = PosePerson(PlaceBody(pose, hold), hold);
	return out;
}

std::vector<Vec3> Skin(const PersonPose& person, const Look& look)
{
	std::vector<Vec3> out;
	for (size_t n = 0; n < look.Count; ++n)
	{
		const SkinSpot& spot = look.Spots[n];
		Vec3 at;
		for (int i = 0; i < 3; ++i)
		{
			const auto bone = static_cast<size_t>(spot.Bones[i]);
			const ShapeFrame& rest = look.Rest()[bone];
			const Vec3 d = spot.At - rest.Origin;
			const double share = i < 2 ? spot.Shares[i] : 1.0 - spot.Shares[0] - spot.Shares[1];
			at += person[bone].At.Point({Dot(d, rest.X), Dot(d, rest.Y), Dot(d, rest.Z) * person[bone].Stretch}) * share;
		}
		out.push_back(at);
	}
	return out;
}

/** Two pictures of the same view, a cell for each ray. */
struct Picture
{
	static constexpr double Cell = 1.0;
	Vec3 From, Across, Up;
	double Left = 1e9, Low = 1e9;
	int Wide = 0, High = 0;
	std::vector<char> Drawn, Shown, Hit; // the person, the person with pouches and holster, what a bullet meets

	Picture(const std::vector<Vec3>& skin, const Look& look, double yawDeg, const std::function<bool(const Vec3&, const Vec3&)>& hits)
	{
		const double yaw = yawDeg * DegToRad;
		From = {std::cos(yaw), std::sin(yaw), 0};
		Across = {-std::sin(yaw), std::cos(yaw), 0};
		Up = {0, 0, 1};
		double right = -1e9, top = -1e9;
		for (const Vec3& p : skin)
		{
			Left = std::min(Left, Dot(p, Across));
			right = std::max(right, Dot(p, Across));
			Low = std::min(Low, Dot(p, Up));
			top = std::max(top, Dot(p, Up));
		}
		Left -= 15.0;
		Low -= 15.0;
		Wide = static_cast<int>((right - Left + 15.0) / Cell);
		High = static_cast<int>((top - Low + 15.0) / Cell);
		Drawn.assign(static_cast<size_t>(Wide) * static_cast<size_t>(High), 0);
		Hit = Drawn;
		for (size_t n = 0; n < look.FaceCount; ++n)
		{
			const auto& face = look.Faces[n];
			Fill(Drawn, skin[static_cast<size_t>(face[0])], skin[static_cast<size_t>(face[1])], skin[static_cast<size_t>(face[2])]);
		}
		Shown = Drawn;
		for (size_t n = 0; n < look.GearCount; ++n)
		{
			const auto& face = look.Gear[n];
			Fill(Shown, skin[static_cast<size_t>(face[0])], skin[static_cast<size_t>(face[1])], skin[static_cast<size_t>(face[2])]);
		}
		for (int y = 0; y < High; ++y)
		{
			for (int x = 0; x < Wide; ++x)
			{
				Hit[At(x, y)] = hits(Across * (Left + x * Cell) + Up * (Low + y * Cell) + From * 400.0, -From);
			}
		}
	}

	size_t At(int x, int y) const { return static_cast<size_t>(y) * static_cast<size_t>(Wide) + static_cast<size_t>(x); }

	void Fill(std::vector<char>& picture, const Vec3& a, const Vec3& b, const Vec3& c)
	{
		const Vec3 corners[] = {a, b, c};
		double x[3], y[3];
		for (int i = 0; i < 3; ++i)
		{
			x[i] = (Dot(corners[i], Across) - Left) / Cell;
			y[i] = (Dot(corners[i], Up) - Low) / Cell;
		}
		const double area = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]);
		if (std::fabs(area) < 1e-9)
		{
			return;
		}
		for (int v = static_cast<int>(std::ceil(std::min({y[0], y[1], y[2]}))); v <= std::max({y[0], y[1], y[2]}); ++v)
		{
			for (int u = static_cast<int>(std::ceil(std::min({x[0], x[1], x[2]}))); u <= std::max({x[0], x[1], x[2]}); ++u)
			{
				const double s = ((u - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (v - y[0])) / area;
				const double t = ((x[1] - x[0]) * (v - y[0]) - (u - x[0]) * (y[1] - y[0])) / area;
				if (s >= 0.0 && t >= 0.0 && s + t <= 1.0)
				{
					picture[At(u, v)] = 1;
				}
			}
		}
	}

	struct Gap
	{
		double Area = 0.0, Furthest = 0.0; // cm2, and cm from the worst ray to the other picture
	};
	Gap Beyond(const std::vector<char>& one, const std::vector<char>& other) const
	{
		constexpr int Reach = 14;
		Gap gap;
		for (int y = 0; y < High; ++y)
		{
			for (int x = 0; x < Wide; ++x)
			{
				if (!one[At(x, y)] || other[At(x, y)])
				{
					continue;
				}
				gap.Area += Cell * Cell;
				double nearest = Reach;
				for (int v = std::max(y - Reach, 0); v <= std::min(y + Reach, High - 1); ++v)
				{
					for (int u = std::max(x - Reach, 0); u <= std::min(x + Reach, Wide - 1); ++u)
					{
						nearest = other[At(u, v)] ? std::min(nearest, std::hypot(u - x, v - y) * Cell) : nearest;
					}
				}
				gap.Furthest = std::max(gap.Furthest, nearest);
			}
		}
		return gap;
	}
};

const Cartridge& Rifle() { return GetWeapon(WeaponId::M4A1).Round; }

TissueTrack Shoot(const Posed& who, const std::vector<BodyCapsule<Zone>>& outline, const Vec3& from, const Vec3& way, double reach = 1000.0)
{
	return TraceOutlined(who.Pose, outline, from, way, reach, Rifle(), 900.0);
}

std::vector<Posed> Guards(int look = 0)
{
	HandsOfMan = IsMan(Attire::Crew, look);
	RigOfSoldier = IsSoldier(Attire::Crew, look);
	return {Guard("gun held", 0, 0, 0), Guard("aiming", 0, 0, 1), Guard("lean 16", 16, 0, 1), Guard("lean -16", -16, 0, 1), Guard("lean 32", 32, 0, 1), Guard("lean -32", -32, 0, 1),
		Guard("crouched", 0, 1, 1), Guard("crouched, lean 32", 32, 1, 1), Guard("crouched, lean -32", -32, 1, 1), Guard("running", 0, 0, 0, 500), Guard("sitting", 0, 0, 0, 0, 1), Guard("fallen", 0, 0, 0, 0, 0, false)};
}

void TestSeenIsHit()
{
	for (int look = 0; look < 3 * OutlineData::GuardLooks; ++look)
	{
		if (look == 1 || look == 2 || look == 4)
		{
			continue; // the same body as the first
		}
		for (const Posed& who : Guards(look))
		{
			const auto outline = BodyOutline(Attire::Crew, who.Bones, who.Pose, look);
			const std::vector<Vec3> skin = Skin(who.Bones, Looks[look]);
			for (const double yaw : {0.0, 45.0, -45.0, 90.0})
			{
				const Picture both(skin, Looks[look], yaw, [&](const Vec3& from, const Vec3& way) { return Shoot(who, outline, from, way).Hit; });
				const Picture::Gap lost = both.Beyond(both.Drawn, both.Hit), ghost = both.Beyond(both.Hit, both.Shown);
				const double drawn = static_cast<double>(std::count(both.Drawn.begin(), both.Drawn.end(), char(1)));
				std::printf("%s, %s from %.0f: only drawn %.0f cm2, %.1f cm; only hit %.0f cm2, %.1f cm\n", Looks[look].Name, who.Name, yaw, lost.Area, lost.Furthest, ghost.Area, ghost.Furthest);
				// The skin here is a small copy of the drawn one, which costs up to a centimetre. The zones alone lose about 13 of 100.
				EXPECT(lost.Area < drawn * .035 && lost.Furthest < 4.5);
				EXPECT(ghost.Area < drawn * .065 && ghost.Furthest < (std::strcmp(who.Name, "fallen") == 0 || std::strcmp(who.Name, "sitting") == 0 ? 5.5 : std::strcmp(who.Name, "running") == 0 ? 7.5 : 4.5)); // a body on the floor folds as it likes, and a raised arm uncovers the ribs of somebody who runs with the gun up
			}
		}
	}
}

/** Inside the outline a bullet does what it always did, and beside the zones it only grazes. */
void TestDamageStays()
{
	int same = 0, grazes = 0, misses = 0;
	for (const Posed& who : Guards())
	{
		const auto outline = BodyOutline(Attire::Crew, who.Bones, who.Pose);
		for (const double yaw : {0.0, 70.0, 160.0})
		{
			const Vec3 from{std::cos(yaw * DegToRad), std::sin(yaw * DegToRad), 0}, across{-from.y, from.x, 0};
			for (double y = -60; y <= 60; y += 1.5)
			{
				for (double z = 1; z < 190; z += 1.5)
				{
					const Vec3 start = from * 300.0 + across * y + Vec3{0, 0, z};
					const TissueTrack now = Shoot(who, outline, start, -from), zones = TraceBody(who.Pose, start, -from, 1000.0, Rifle(), 900.0);
					if (!now.Hit)
					{
						++misses;
						continue;
					}
					if (zones.Hit)
					{
						++same;
						bool equal = now.EntryDistance == zones.EntryDistance && now.ExitSpeed == zones.ExitSpeed && now.EntryZone == zones.EntryZone;
						for (int i = 0; i < static_cast<int>(Organ::Count); ++i)
						{
							equal = equal && now.OrganDamage[i] == zones.OrganDamage[i] && now.OrganHit[i] == zones.OrganHit[i];
						}
						for (int i = 0; i < static_cast<int>(Zone::Count); ++i)
						{
							equal = equal && now.ZoneDamage[i] == zones.ZoneDamage[i];
						}
						if (!equal)
						{
							EXPECT(equal);
						}
						continue;
					}
					++grazes;
					// Rifle bullets tumble after 4 cm, so nothing of that is left here, and no graze is as bad as a hit.
					double flesh = 0.0;
					for (const double damage : now.ZoneDamage)
					{
						flesh += damage;
					}
					const double widest = Pi * .25 * Rifle().CavityCm * Rifle().CavityCm * (GrazeCm + .25);
					if (!(flesh > 0.0 && flesh <= widest && now.ExitSpeed > 300.0 && !now.Struck(Organ::Heart) && !now.Struck(Organ::ThoracicSpine)))
					{
						EXPECT(!"a graze is a shallow wound");
					}
				}
			}
		}
	}
	std::printf("%d shots did the same as before, %d grazed, %d missed\n", same, grazes, misses);
	EXPECT(same > 20000 && grazes > 1000 && misses > 20000);
}

void TestCorners()
{
	const Posed who = Guard("aiming", 0, 0, 1);
	const auto outline = BodyOutline(Attire::Crew, who.Bones, who.Pose);
	// The front of the helmet is out of reach for a bullet that ends in a wall before it.
	const Vec3 head = who.Pose.TrunkPoint({0, 0, 168});
	EXPECT(Shoot(who, outline, head + Vec3{300, 0, 0}, {-1, 0, 0}).Hit);
	EXPECT(!Shoot(who, outline, head + Vec3{300, 0, 0}, {-1, 0, 0}, 250.0).Hit);
	EXPECT(!Shoot(who, outline, head + Vec3{300, 0, 0}, {1, 0, 0}).Hit);
	EXPECT(Shoot(who, outline, head + Vec3{300, 0, 0}, {-1, 0, 0}).Struck(Organ::Brain));
	// The top of the helmet, over the skull. The first soldier wears one.
	const ShapeFrame& skull = who.Bones[PersonBones::Head].At;
	const TissueTrack rim = Shoot(who, BodyOutline(Attire::Crew, who.Bones, who.Pose, 0), skull.Point({300, 0, 180.2}), skull.X * -1.0);
	EXPECT(rim.Hit && rim.EntryZone == Zone::Head && !rim.Struck(Organ::Brain));
	// Left is left.
	for (const Attire outfit : {Attire::Player, Attire::Guest, Attire::GuestLongHair, Attire::Crew})
	{
		const auto parts = BodyOutline(outfit, who.Bones, who.Pose);
		int arms[2] = {}, legs[2] = {};
		for (const auto& part : parts)
		{
			arms[0] += part.Id == Zone::LeftArm;
			arms[1] += part.Id == Zone::RightArm;
			legs[0] += part.Id == Zone::LeftLeg;
			legs[1] += part.Id == Zone::RightLeg;
			EXPECT(part.Radius > .5 && part.Radius < 20.0);
			if (part.Id == Zone::LeftLeg && part.A.z < 12.0)
			{
				EXPECT(Length(part.A - who.Pose.LegPoint(2, -1.0)) < Length(part.A - who.Pose.LegPoint(2, 1.0)));
			}
		}
		EXPECT(arms[0] == arms[1] && legs[0] == legs[1] && arms[0] > 5 && legs[0] > 5 && parts.size() < 130);
	}
}
}

int main()
{
	TestSeenIsHit();
	TestDamageStays();
	TestCorners();
	return Report();
}
