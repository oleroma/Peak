// The fold of the fallen tower: the crushed storeys 12 and 13, the rooms that came to rest on their own, ribs and pipes under floors whose
// storey below is gone, and small debris along broken floors. CityLayout calls CrushStoreys() and EmitLooseRoom(), TearOpen() DressFold().
#pragma once

#include "RubblePiles.h"
#include "SkinCedar.h"
#include "TowerTorn.h"

namespace PeakCore
{
/** Small things that lie about on a floor where something broke: crumbs, stones, papers. Nobody has to walk round them.
 *  `middle` on the floor, x and y along it. much: 1 for a floor covered with it. */
inline void Littered(const Frame& middle, double halfX, double halfY, double much, unsigned seed, PlacedList& out)
{
	using namespace RubbleParts;
	Random luck(seed);
	const double metres = halfX * halfY * 4.0 / 10000.0 * much;
	const auto put = [&](const char* model, double each, double least, double most)
	{
		for (double left = metres * each; left > luck.Unit(); left -= 1.0)
		{
			const double size = luck.Range(least, most), x = luck.Range(-halfX, halfX), y = luck.Range(-halfY, halfY), yaw = luck.Range(0.0, 2.0 * Pi);
			TornParts::Put(out, model, TornParts::On(middle, {x, y, 0.0}, yaw), seed, static_cast<unsigned>(out.size() % 1000), {size, size, size});
		}
	};
	put("Street/RubbleCrumbsA", 0.40, 0.8, 1.3);
	put("Street/RubbleLumpF", 0.55, 0.25, 0.75);
	put("Street/RubbleLumpE", 0.35, 0.2, 0.6);
	put("Street/RubbleLumpH", 0.22, 0.3, 0.7);
	put("Street/RubbleSlabSmall", 0.16, 0.4, 0.8);
	put("Street/TornPapers", 0.08, 0.8, 1.0);
	put("Street/TornBinders", 0.03, 1.0, 1.0);
}

/** Storeys that came down on each other along the rim of a floor, pushed out over it. `rim` lies on that floor in the middle of its edge:
 *  x along it, y out of the building, z up. gap(x, y) says how much is free over a spot, 0 where nothing may lie. */
template <class Gap>
inline void Crushed(const Frame& rim, double length, const Gap& gap, unsigned seed, PlacedList& out, RubbleBoxes* boxes = nullptr)
{
	using namespace RubbleParts;
	RubbleSite site;
	site.Room = [&](const Vec3& at) { const Vec3 p = rim.ToLocal(at); return gap(p.x, p.y); };
	Bed bed(rim, length * 0.5 + 300.0, 460.0, seed, out, site);
	Random& luck = bed.Luck;
	std::size_t last = 99;
	for (int layer = 0; layer < 12; ++layer)
	{
		bool laid = false;
		for (double x = -length * 0.5 + luck.Range(40.0, 170.0); x < length * 0.5; x += luck.Range(230.0, 370.0))
		{
			const auto beside = [&]() { return Vec3{x + luck.Range(-170.0, 170.0), luck.Range(-150.0, 150.0), 0.0}; };
			// Something is always caught between two floors, and some of it was pressed out.
			if (bed.Height(x, 20.0) + 46.0 < gap(x, 20.0))
			{
				bed.Strew(Lumps, 7000.0, 110.0, 1.0, beside);
				bed.Strew(Things, 9000.0, 320.0, 0.8, [&]() { return Vec3{x + luck.Range(-150.0, 150.0), luck.Range(0.0, 190.0), 0.0}; });
			}
			const double y = luck.Range(20.0, 130.0);
			std::size_t kind = static_cast<std::size_t>(luck.Unit() * 8.999);
			kind = kind == last ? (kind + 1) % 9 : kind;
			const double thick = Plates[kind].High;
			if (bed.Height(x, y) + thick + 12.0 > gap(x, y))
			{
				continue;
			}
			last = kind;
			const double across = luck.Chance(0.4) ? 0.5 * Pi : 0.0, yaw = across + luck.Range(-0.35, 0.35), size = luck.Range(0.86, 1.1);
			laid = bed.Drop(Plates[kind], x, y, yaw, size, 0.4) || laid;
		}
		if (!laid && layer > 3)
		{
			break;
		}
	}
	bed.Strew(Frames, length * 60.0, 400.0, 0.9, [&]() { return Vec3{luck.Range(-0.5, 0.5) * length, luck.Range(40.0, 200.0), 0.0}; });
	bed.Strew(Lumps, length * 60.0, 90.0, 1.0, [&]() { return Vec3{luck.Range(-0.5, 0.5) * length, luck.Range(-170.0, 120.0), 0.0}; }, true);
	if (boxes)
	{
		bed.Harden(*boxes);
	}
}

/** Storeys 12 and 13 of the fallen tower where they were crushed: what is left of them lies along both outer sides of storey 12, pressed
 *  together under the upper part, which came down until one can just stand below it. */
inline void CityLayout::CrushStoreys()
{
	constexpr int K = WreckBreak - 1;
	const double z = K * StoreyHeight;
	const auto gap = [&](const Vec3& p) // in the lower part's own directions, how much is free up to the upper part
	{
		if (p.x > -1080.0 && p.x < 135.0 && p.y < 1080.0)
		{
			return 0.0; // the ways across
		}
		const Vec3 q = WreckTop.ToLocal(Wreck.ToWorld({p.x, p.y, z}));
		return Clamp((WreckHead * StoreyHeight - SlabThickness - q.z) / Dot(WreckTop.Z, Wreck.Z) - 14.0, 0.0, 420.0);
	};
	const size_t made = Blocks.size();
	RubbleBoxes boxes;
	struct Rim { Vec3 Middle; bool East; };
	for (const Rim& side : {Rim{{-HalfWidth, 400.0, z}, false}, Rim{{-400.0, HalfWidth, z}, true}})
	{
		Frame rim;
		rim.Origin = Wreck.ToWorld(side.Middle);
		rim.X = side.East ? Wreck.X : Wreck.Y;
		rim.Y = side.East ? Wreck.Y : Wreck.X * -1.0;
		rim.Z = Wreck.Z;
		Crushed(rim, 1560.0, [&](double x, double y) { return gap(Wreck.ToLocal(rim.ToWorld({x, y, 0}))); }, side.East ? 4213u : 4212u, Outdoor, &boxes);
	}
	for (const RubbleBox& box : boxes)
	{
		Add(box.At, box.Half * -1.0, box.Half, Surface::Rubble);
	}
	for (int i = 0; i < Tiles; ++i)
	{
		for (int j = 0; j < Tiles; ++j)
		{
			if (!Stands(Region::Wreck, K, i, j))
			{
				Frame tile = Wreck;
				tile.Origin = Wreck.ToWorld({TileCentre(i), TileCentre(j), z});
				Littered(tile, Tile * 0.5, Tile * 0.5, 1.0, 4300u + static_cast<unsigned>(i * Tiles + j), Outdoor);
			}
		}
	}
	// The columns that stood there burst.
	unsigned seed = 77;
	for (const Vec3& at : {Vec3{-1172, -400, z}, Vec3{-1172, 400, z}, Vec3{-1172, 1172, z}, Vec3{-400, 1172, z}, Vec3{400, 1172, z}})
	{
		Frame foot = Wreck;
		foot.Origin = Wreck.ToWorld(at);
		TornColumnEnd(foot, false, ++seed, Outdoor);
		Add(foot, {-25, -25, 0}, {25, 25, 96}, Surface::Concrete);
	}
	Hide(made);
}

/** One room of 8 by 8 m that came to rest on its own. Its frame lies on the floor. What was pushed out of the break is torn to pieces. */
inline void CityLayout::EmitLooseRoom(const Frame& f, bool floor, bool torn)
{
	const double top = StoreyHeight - SlabThickness;
	LooseRooms.push_back({f, floor, torn});
	if (torn)
	{
		const size_t made = Blocks.size();
		unsigned seed = static_cast<unsigned>(std::fabs(f.Origin.x) + std::fabs(f.Origin.y) * 3.0);
		// The half towards the towers held together, the outer one hangs from it in strips.
		for (const double level : {0.0, StoreyHeight})
		{
			double y = -397.0;
			while (y < 380.0)
			{
				const double wide = std::min(Rng.Range(90, 210), 397.0 - y), kept = Rng.Range(-60, 190), hangs = Rng.Range(120, 330), angle = Rng.Range(0.7, 1.5);
				Add(f, {-397, y, level - SlabThickness}, {kept, y + wide, level}, Surface::DarkConcrete);
				if (Rng.Chance(0.7))
				{
					Frame strip;
					strip.Origin = f.ToWorld({kept - 4, y + wide * 0.5, level});
					strip.X = f.X * Exact::Cos(angle) - f.Z * Exact::Sin(angle);
					strip.Y = f.Y;
					strip.Z = Cross(strip.X, strip.Y);
					Add(strip, {0, -wide * 0.46, -SlabThickness}, {hangs, wide * 0.46, 0}, Surface::DarkConcrete);
				}
				for (int n = 0; n < 2; ++n)
				{
					const Vec3 from{kept - 20, y + wide * (0.3 + 0.4 * n), level - 12};
					AddLine(f, from, from + Vec3{Rng.Range(60, 160), Rng.Range(-30, 30), Rng.Range(-110, 10)}, 1.6, Surface::Steel);
				}
				TornHang({f.ToWorld({kept, y + wide * 0.5, level}), f.Y * -1.0, f.X, f.Z}, wide, ++seed, Outdoor);
				y += wide;
			}
			for (const double side : {-1.0, 1.0})
			{
				TornHang({f.ToWorld({-190, side * 394.0, level}), f.X * side, f.Y * side, f.Z}, 400.0, ++seed, Outdoor);
			}
		}
		for (size_t i = made; i < Blocks.size(); ++i)
		{
			if (Blocks[i].Material == Surface::DarkConcrete)
			{
				Fill(Blocks[i].Box, Blocks[i].Half, ++seed, Outdoor);
			}
		}
		Hide(made); // its floors are broken plates now
		for (const double y : {-372.0, 372.0})
		{
			Add(f, {-397, y - 25, 0}, {-347, y + 25, top}, Surface::Concrete);
		}
		return;
	}
	if (floor)
	{
		Add(f, {-397, -397, -SlabThickness}, {397, 397, 0}, Surface::DarkConcrete);
	}
	Add(f, {-397, -397, top}, {397, 397, StoreyHeight}, Surface::DarkConcrete);
	for (int n = 0; n < 4; ++n)
	{
		const double x = n % 2 == 0 ? -372 : 372, y = n / 2 == 0 ? -372 : 372;
		Add(f, {x - 25, y - 25, 0}, {x + 25, y + 25, top}, Surface::Concrete);
	}
	for (int side = 0; side < 4; ++side)
	{
		for (int n = 0; n < 2; ++n)
		{
			if (Rng.Chance(0.35))
			{
				continue;
			}
			const double a = n * 397.0 - 397.0, b = a + 397.0, high = Rng.Range(40, 90), in = 372;
			const Vec3 lo = side == West ? Vec3{-397, a, 0} : side == East ? Vec3{in, a, 0} : side == North ? Vec3{a, -397, 0} : Vec3{a, in, 0};
			const Vec3 hi = side == West ? Vec3{-in, b, high} : side == East ? Vec3{397, b, high} : side == North ? Vec3{b, -in, high} : Vec3{b, 397, high};
			Add(f, lo, hi, Surface::Concrete);
		}
	}
}

/** Undersides, loose rooms and small debris. */
inline void CityLayout::DressFold()
{
	using namespace TornParts;
	const auto seedOf = [](const Vec3& at, int salt) { return SeedOf(Luck(at, salt), 5u); };
	BlockIndex index;
	index.Build(Blocks);
	const size_t strewn = Outdoor.size();
	for (const PropPlace& p : Props)
	{
		if (p.Kind == PropKind::BrokenEdge) // what broke off and didn't fall
		{
			Littered(On(p.At, {0, -95.0, 0}), 190.0, 90.0, p.At.Z.z < 0.999 ? 0.5 : 0.3, seedOf(p.At.Origin, 37) + 11u, Outdoor);
		}
	}
	// Nothing lies in the air where a floor was torn away.
	Outdoor.erase(std::remove_if(Outdoor.begin() + static_cast<std::ptrdiff_t>(strewn), Outdoor.end(), [&](const Placed& p)
	{
		double ground = 0.0;
		return !index.FindGround(p.At.Origin.x, p.At.Origin.y, p.At.Origin.z - 12.0, p.At.Origin.z + 12.0, ground);
	}), Outdoor.end());

	// The lowest floors of both parts of the fallen tower have no storey below them any more.
	const auto below = [&](const Vec3& at, double far) // how much is free under a spot, cm
	{
		double ground = 0.0;
		return index.FindGround(at.x, at.y, at.z - far, at.z - 45.0, ground) ? at.z - ground : far;
	};
	for (const int k : {WreckStump, WreckHead})
	{
		for (int n = 0; n < 9; ++n)
		{
			DeckTile bay;
			bay.At = FrameOf(Region::Wreck, k);
			bay.At.Origin = bay.At.ToWorld({(n / 3 - 1) * 800.0, (n % 3 - 1) * 800.0, k * StoreyHeight});
			bay.Look = TowerLook::Cedar;
			bay.Edge = {n / 3 == 2, n % 3 == 2, n / 3 == 0, n % 3 == 0};
			bay.Shaken = true;
			bay.Seed = Luck(bay.At.Origin, 41);
			double least = 1e9;
			for (int m = 0; m < 9; ++m)
			{
				least = std::min(least, below(bay.At.ToWorld({(m / 3 - 1) * 330.0, (m % 3 - 1) * 330.0, 0}), 700.0));
			}
			const bool low = least < (k == WreckHead ? 262.0 : 110.0); // people pass close below the upper part only
			// Where the way goes through the floor, only the quarters that are left get ribs.
			const auto floored = [&](int quarter)
			{
				for (int m = 0; m < 9; ++m)
				{
					double top = 0.0;
					const Vec3 at = bay.At.ToWorld({(quarter / 2 ? 1.0 : -1.0) * 200.0 + (m / 3 - 1) * 150.0, (quarter % 2 ? 1.0 : -1.0) * 200.0 + (m % 3 - 1) * 150.0, 0});
					if (!index.FindGround(at.x, at.y, at.z - 12.0, at.z + 12.0, top))
					{
						return false;
					}
				}
				return true;
			};
			const std::array<bool, 4> left{floored(0), floored(1), floored(2), floored(3)};
			if (left[0] && left[1] && left[2] && left[3])
			{
				TornBelow(bay, Outdoor, low);
				continue;
			}
			for (int quarter = 0; quarter < 4; ++quarter)
			{
				if (left[static_cast<size_t>(quarter)])
				{
					Put(Outdoor, "Street/CedarFloorBelow", On(bay.At, {(quarter / 2 ? 1.0 : -1.0) * 200.0, (quarter % 2 ? 1.0 : -1.0) * 200.0, low ? -19.6 : 0.0}), SeedOf(bay.Seed, 2u) + static_cast<unsigned>(quarter), 3u, {0.5, 0.5, low ? 0.2 : 1.0});
				}
			}
		}
	}

	// Rooms that came to rest on their own: torn off all around, with the feet of their windows, and rubble on top.
	for (const LooseRoom& room : LooseRooms)
	{
		if (room.Torn)
		{
			continue; // in pieces already
		}
		for (int side = 0; side < 4; ++side)
		{
			const Frame out = On(room.At, {0, 0, 0}, side * 0.5 * Pi);
			if (std::any_of(LooseRooms.begin(), LooseRooms.end(), [&](const LooseRoom& other) { const Vec3 d = out.ToLocal(other.At.Origin); return std::fabs(d.x) < 160.0 && d.y > 600.0 && d.y < 1000.0 && std::fabs(d.z) < 160.0; }))
			{
				continue; // the next room goes on there
			}
			const unsigned seed = seedOf(room.At.Origin, 51 + side);
			TornHang(On(out, {0, 396.0, StoreyHeight}), 790.0, seed, Outdoor);
			if (room.Floor)
			{
				TornHang(On(out, {0, 396.0, 0}), 790.0, seed + 5u, Outdoor);
			}
			for (int n = 0; n < 2; ++n)
			{
				WallTile wall;
				wall.At = Frame{out.ToWorld({n * 400.0 - 400.0, 398.0, 0}), out.X, out.Y, out.Z};
				wall.Look = TowerLook::Cedar;
				wall.Is = WallTile::State::Stump;
				wall.Seed = Luck(wall.At.Origin, 53);
				if (Luck(wall.At.Origin, 54) < 0.7)
				{
					SkinCedar::Dress(wall, Outdoor);
				}
			}
		}
		DeckTile top;
		top.At = On(room.At, {0, 0, StoreyHeight});
		top.Look = TowerLook::Cedar;
		top.Edge = {true, true, true, true};
		top.Shaken = true;
		top.Seed = Luck(room.At.Origin, 55);
		Strewn(top, 0.4, Outdoor);
		DeckTile bottom = top;
		bottom.At = On(room.At, {0, 0, room.Floor ? 0.0 : StoreyHeight});
		TornBelow(bottom, Outdoor);
	}
}
}
