// The stock of a gun never goes into the invader who holds it: Core/StockRest.h, in whole movements with every gun that has a stock and with either hand.
#include <cstdio>
#include <fstream>
#include <iterator>

#include "../Tools/preview/Guard.h"
#include "Check.h"

using namespace PeakCore;

/** How far the stock would have to go sideways, up, down or forward until the point is out of it. */
static double DeepIn(const SoldierFront::Stock& stock, const Vec3& p)
{
	const double x = p.x - stock.ButtX, z = p.z - stock.LowZ;
	const int row = static_cast<int>(std::floor(x)), across = static_cast<int>(std::floor(z));
	if (row < 0 || row >= stock.Rows || across < 0 || across >= stock.Across)
	{
		return 0.0;
	}
	const uint8_t* half = stock.Half + row * stock.Across;
	int low = across, high = across;
	for (; low >= 0 && half[low] > 0; --low) {}
	for (; high < stock.Across && half[high] > 0; ++high) {}
	return std::max(std::min({half[across] * .1 - std::fabs(p.y), x, z - low - 1.0, high - z}), 0.0);
}

/** The deepest point of his vest, shoulders, upper arms or head as they are drawn. */
static double Deepest(const PersonPose& person, const ShapeFrame& gun, WeaponId id, const std::vector<SoldierFront::Dot>& dots)
{
	const auto& bind = SoldierBind();
	const SoldierFront::Stock stock = SoldierFront::StockOf(id);
	double most = 0.0;
	for (const SoldierFront::Dot& dot : dots)
	{
		const Vec3 rest{dot.X * .1, dot.Y * .1, dot.Z * .1};
		Vec3 at;
		for (int i = 0; i < 3; ++i)
		{
			const ShapeFrame& was = bind[dot.Bone[i]];
			const Vec3 off = rest - was.Origin;
			const PersonBone& now = person[dot.Bone[i]];
			at += now.At.Point({Dot(off, was.X), Dot(off, was.Y), Dot(off, was.Z) * now.Stretch}) * (dot.Share[i] * .01);
		}
		const Vec3 off = at - gun.Origin;
		most = std::max(most, DeepIn(stock, {Dot(off, gun.X), Dot(off, gun.Y), Dot(off, gun.Z)}));
	}
	return most;
}

int main()
{
	std::ifstream file(PEAK_MOTION, std::ios::binary);
	const std::vector<char> bytes((std::istreambuf_iterator<char>(file)), {});
	std::vector<uint8_t> data(bytes.size());
	std::transform(bytes.begin(), bytes.end(), data.begin(), [](char c) { return static_cast<uint8_t>(c); });
	static Takes takes;
	EXPECT(takes.Read(data.data(), data.size()));

	const char* names[] = {"standing", "walking", "running", "stairs", "leaning", "crouched"};
	for (const WeaponId id : {WeaponId::M4A1, WeaponId::AKM, WeaponId::MP5A3, WeaponId::M870})
	{
		for (const bool left : {false, true})
		{
			for (int kind = 0; kind < 6; ++kind)
			{
				Preview::Guard guard(id, 0);
				guard.Soldier = true;
				guard.Use(&takes);
				if (kind == 3)
				{
					guard.Floor = [](double x, double) { return GroundPoint{Clamp(std::floor((x - 150.0) / 28.0), 0.0, 20.0) * 18.0, {0, 0, 1}}; };
				}
				double most = 0.0, fastest = 0.0;
				Vec3 before;
				for (int i = 0; i < 420; ++i)
				{
					const double t = i / 60.0;
					Preview::Guard::Orders o;
					o.LeftHanded = left;
					o.Alert = true;
					const bool aims = std::fmod(t, 3.0) > 1.0 && std::fmod(t, 3.0) < 2.2; // up and down again
					o.Aim = aims;
					o.GunUp = std::fmod(t, 3.0) > 1.0;
					o.Way = {kind == 1 ? .545 : kind == 2 || kind == 3 ? 1.0 : 0.0, 0, 0};
					o.Sprint = (kind == 2 || kind == 3) && !aims;
					o.LeanDeg = kind == 4 ? (t < 3.5 ? 25.0 : -25.0) : 0.0;
					o.Crouch = kind == 5;
					guard.Step(o, 1.0 / 60.0);
					const ShapeFrame body = guard.Frame(), held = guard.GunAt(), &chest = guard.Drawn()[PersonBones::Spine3].At;
					const auto inside = [&](const Vec3& v) { return Vec3{Dot(v, body.X), Dot(v, body.Y), Dot(v, body.Z)}; };
					const ShapeFrame gun{inside(held.Origin - body.Origin), inside(held.X), inside(held.Y), inside(held.Z)}; // the bones are in his frame
					const Vec3 off = gun.Origin - chest.Origin, now{Dot(off, chest.X), Dot(off, chest.Y), Dot(off, chest.Z)};
					fastest = i > 60 ? std::max(fastest, Length(now - before)) : 0.0;
					before = now;
					if (i > 40 && i % 4 == 0) // from when the left hand has it
					{
						most = std::max({most, Deepest(guard.Drawn(), gun, id, SoldierFront::Body()), Deepest(guard.Drawn(), gun, id, SoldierFront::Head())});
					}
				}
				if (most > .8 || fastest > 9.0)
				{
					std::printf("  %s, %s hand, %s: %.1f cm into him, %.1f cm along his chest in a frame\n", GetWeapon(id).Name, left ? "left" : "right", names[kind], most, fastest);
				}
				EXPECT(most < .8);
				EXPECT(fastest < 9.0); // and it does not jump to keep clear
			}
		}
	}
	std::printf(Failures ? "%d failed\n" : "stock tests passed\n", Failures);
	return Failures ? 1 : 0;
}
