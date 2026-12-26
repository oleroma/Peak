// The stock of a gun never goes into the man who holds it. SoldierFront.h knows where his vest, shoulders, upper arms and head are;
// here the gun comes forward until its stock lies on them, along the barrel while he aims, so that the sights stay where they are,
// and away from his chest while he carries it. The head gives way where the stock would go into the cheek.
#pragma once

#include "HandSwap.h"
#include "PersonRig.h"
#include "SoldierFront.h"
#include "SoldierMotion.h"

namespace PeakCore
{
class StockRest
{
public:
	/** What is kept clear of the drawn skin, which the points only sample. */
	static constexpr double SkinCm = .35;

	void Reset() { Ahead = 0.0; Nods = 0.0; Out = 0.0; Tips = 0.0; Fresh = true; }

	/** The gun where its stock is free of him, and in hold.Nod how far his head goes aside. change is HandSwap::Change, aims how far he looks through the sights. */
	ShapeFrame Place(const BodyPose& pose, GunHold& hold, double change, double aims, double dt)
	{
		hold.Nod = {};
		hold.ElbowOut = -1.0;
		if (hold.Id == WeaponId::Glock17 || !hold.Soldier || hold.Firm(false) + hold.Firm(true) <= 0.0)
		{
			Reset();
			return hold.Gun;
		}
		const BoneFrame& chest = pose.Bones.Chest;
		// Where the forearm still runs into the stock the butt comes up a little, round the grip.
		const double loose = 1.0 - Clamp(aims, 0.0, 1.0), tips = Tips * loose * DegToRad;
		hold.Gun = {hold.Gun.Origin, RotateAround(hold.Gun.X, hold.Gun.Y, tips), hold.Gun.Y, RotateAround(hold.Gun.Z, hold.Gun.Y, tips)};
		hold.Gun.Origin += chest.Y * IntoShoulder(chest, hold, change) * loose;
		const ShapeFrame from = hold.Gun;
		const double swaps = 4.0 * change * (1.0 - change), carried = std::max(Clamp(hold.Carried, 0.0, 1.0), Clamp(swaps, 0.0, 1.0));
		const Vec3 way = Normalized(from.X * (1.0 - carried) + chest.X * carried, chest.X);
		const double side = 1.0 - 2.0 * Clamp(change, 0.0, 1.0);
		// The elbow goes out to pass the stock and stays there while it swings to and fro.
		BodyPose arms = pose;
		hold.ElbowOut = -1.0;
		hold.Gun.Origin = from.Origin + way * Ahead;
		HoldEitherWay(arms, hold, change);
		const double wants = arms.Bones.ElbowOut;
		Out = Fresh ? wants : wants > Out ? std::min(wants, Out + 400.0 * dt) : std::max(wants, Out - 12.0 * dt);
		hold.ElbowOut = Out;
		const double deep = arms.Bones.SleeveDeep;
		Tips = deep > 0.0 ? std::min(Tips + std::min(deep * 90.0, 90.0) * dt, MostTipsDeg) : deep < -1.5 ? std::max(Tips - 6.0 * dt, 0.0) : Tips;
		// The arms follow the gun, so it is looked at again where it has gone.
		Since += dt;
		const bool looks = Fresh || Since > .045;
		Since = looks ? 0.0 : Since;
		double needs = 0.0;
		for (int round = 0; round < 4; ++round)
		{
			hold.Gun.Origin = from.Origin + way * needs;
			Near(SoldierFront::Body(), Posed(pose, hold, change), hold, way, MostAhead, CloseBody, round > 0 || !looks);
			const double more = Free(hold, way, MostAhead - needs);
			needs += more;
			if (more <= 0.0)
			{
				break;
			}
		}
		Follow(Ahead, needs, dt);
		hold.Gun.Origin = from.Origin + way * Ahead;
		const Vec3 aside = Normalized(hold.Gun.Z * .55 - hold.Gun.Y * (side < 0.0 ? -1.0 : 1.0));
		Near(SoldierFront::Head(), Posed(pose, hold, change), hold, aside * -1.0, MostNod, CloseHead, !looks);
		Follow(Nods, Free(hold, aside * -1.0, MostNod), dt);
		hold.Nod = aside * Nods;
		Fresh = false;
		return hold.Gun;
	}

	double AheadCm() const { return Ahead; }
	double NodCm() const { return Nods; }
	double ElbowOutDeg() const { return Out; }
	double TipsDeg() const { return Tips; }

private:
	static constexpr double MostAhead = 42.0, MostNod = 14.0, Step = .25, HollowCm = 12.5, MostTipsDeg = 16.0;

	/** How far to his right the gun has to go until the butt is before the hollow of the shoulder and not under his chin. Low across the belly it may hang where it likes. */
	static double IntoShoulder(const BoneFrame& chest, const GunHold& hold, double change)
	{
		const SoldierFront::Stock stock = SoldierFront::StockOf(hold.Id);
		const Vec3 butt = hold.Gun.Origin + hold.Gun.X * stock.ButtX - chest.Origin;
		const double side = 1.0 - 2.0 * Clamp(change, 0.0, 1.0), aside = Dot(butt, chest.Y) * (side < 0.0 ? -1.0 : 1.0);
		return std::max(HollowCm - aside, 0.0) * Ramp(Dot(butt, chest.Z), 132.0, 144.0) * side;
	}

	static PersonPose Posed(BodyPose pose, const GunHold& hold, double change) { return PosePerson(HoldEitherWay(pose, hold, change)); }

	/** Out at once, and back without haste. */
	void Follow(double& has, double needs, double dt) const { has = Fresh ? needs : std::max(needs, has - 60.0 * dt); }

	/** The points of the skin that the stock could meet on its way, in the gun's frame. Again: he has moved a little, so only those that were close. */
	void Near(const std::vector<SoldierFront::Dot>& dots, const PersonPose& person, const GunHold& hold, const Vec3& way, double most, std::vector<int>& close, bool again)
	{
		const auto& bind = SoldierBind();
		std::array<ShapeFrame, PersonBones::Count> moves;
		for (size_t bone = 0; bone < moves.size(); ++bone)
		{
			// Straight from the place at rest into the gun's frame, with the stretch along the bone that the skin has too.
			const ShapeFrame &rest = bind[bone], &now = person[bone].At;
			const double longer = person[bone].Stretch;
			const auto turned = [&](const Vec3& axis) { return In(hold.Gun, now.X * Dot(axis, rest.X) + now.Y * Dot(axis, rest.Y) + now.Z * (Dot(axis, rest.Z) * longer)); };
			ShapeFrame& m = moves[bone];
			m.X = turned({1, 0, 0});
			m.Y = turned({0, 1, 0});
			m.Z = turned({0, 0, 1});
			m.Origin = In(hold.Gun, now.Origin - hold.Gun.Origin) - (m.X * rest.Origin.x + m.Y * rest.Origin.y + m.Z * rest.Origin.z);
		}
		const Vec3 goes = In(hold.Gun, way) * most;
		const SoldierFront::Stock stock = SoldierFront::StockOf(hold.Id);
		const Vec3 low{stock.ButtX + std::min(goes.x, 0.0), -2.6 + std::min(goes.y, 0.0), stock.LowZ + std::min(goes.z, 0.0)};
		const Vec3 high{stock.ButtX + stock.Rows + std::max(goes.x, 0.0), 2.6 + std::max(goes.y, 0.0), stock.LowZ + stock.Across + std::max(goes.z, 0.0)};
		const auto within = [&](const Vec3& p, double by) { return p.x > low.x - by && p.x < high.x + by && p.y > low.y - by && p.y < high.y + by && p.z > low.z - by && p.z < high.z + by; };
		Points.clear();
		if (!again)
		{
			close.clear();
		}
		const size_t count = again ? close.size() : dots.size();
		for (size_t i = 0; i < count; ++i)
		{
			const SoldierFront::Dot& dot = dots[again ? static_cast<size_t>(close[i]) : i];
			const Vec3 rest{dot.X * .1, dot.Y * .1, dot.Z * .1};
			Vec3 at = moves[dot.Bone[0]].Point(rest);
			if (dot.Share[0] < 100)
			{
				if (!within(at, 12.0))
				{
					continue;
				}
				at = at * (dot.Share[0] * .01) + moves[dot.Bone[1]].Point(rest) * (dot.Share[1] * .01) + moves[dot.Bone[2]].Point(rest) * (dot.Share[2] * .01);
			}
			if (!again && within(at, 8.0))
			{
				close.push_back(static_cast<int>(i));
			}
			if (within(at, 1.0))
			{
				Points.push_back(at);
			}
		}
	}

	/** How far the stock has to go that way until none of the points is in it. */
	double Free(const GunHold& hold, const Vec3& way, double most) const
	{
		const SoldierFront::Stock stock = SoldierFront::StockOf(hold.Id);
		const Vec3 step = In(hold.Gun, way);
		double gone = 0.0;
		for (bool again = true; again && gone < most;)
		{
			again = false;
			for (const Vec3& point : Points)
			{
				while (gone < most && Inside(stock, point - step * gone))
				{
					gone += Step;
					again = true;
				}
			}
		}
		return gone;
	}

	static bool Inside(const SoldierFront::Stock& stock, const Vec3& p)
	{
		const double x = p.x - stock.ButtX + SkinCm, z = p.z - stock.LowZ;
		const int row = static_cast<int>(std::floor(x)), across = static_cast<int>(std::floor(z));
		if (row < 0 || row >= stock.Rows || across < 0 || across >= stock.Across)
		{
			return false;
		}
		const int half = stock.Half[row * stock.Across + across];
		return half > 0 && std::fabs(p.y) < half * .1 + SkinCm;
	}

	static Vec3 In(const ShapeFrame& frame, const Vec3& v) { return {Dot(v, frame.X), Dot(v, frame.Y), Dot(v, frame.Z)}; }

	std::vector<Vec3> Points;
	std::vector<int> CloseBody, CloseHead;
	double Ahead = 0.0, Nods = 0.0, Out = 0.0, Tips = 0.0, Since = 0.0;
	bool Fresh = true;
};
}
