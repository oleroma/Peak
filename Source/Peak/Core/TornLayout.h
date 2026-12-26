// The torn places of the three towers with their models: broken ends of floors, and the pieces of floor one climbs down and crosses
// on. A part of CityLayout: it only adds to Outdoor and takes away from Props.
#pragma once

#include "TornBend.h"
#include "TowerTorn.h"

namespace PeakCore
{
/** A column that was crushed at chest height and still stands: one box for bullets and people, the model shows the break. */
inline void CityLayout::AddBurstColumn(const Frame& g, const Vec3& foot)
{
	const size_t made = Blocks.size();
	Add(g, foot + Vec3{-25, -25, 0}, foot + Vec3{25, 25, StoreyHeight - SlabThickness}, Surface::Concrete);
	Hide(made);
	TornParts::Put(Outdoor, "Street/TornColumnBurst", TornParts::On(g, foot), 571u, 2u);
}

inline void CityLayout::TearOpen()
{
	using namespace TornParts;
	const auto seedOf = [](const Vec3& at, int salt) { return SeedOf(Luck(at, salt), 5u); };

	// What burns on a floor is charred boards and coals. The glowing box stays for the rules and is not drawn.
	for (const Fire& fire : Fires)
	{
		bool lies = false;
		for (Block& b : Blocks)
		{
			const Vec3 away = b.Box.Origin - fire.Position;
			if (b.Material == Surface::Ember && b.Prop < 0 && b.Half.z < 7.1 && std::fabs(away.x) < fire.Size * 0.51 && std::fabs(away.y) < fire.Size * 0.51 && std::fabs(away.z) < 20.0)
			{
				Unseen = Unseen < 0 ? SetCount++ : Unseen;
				b.Prop = Unseen;
				lies = true;
			}
		}
		if (lies)
		{
			const double size = fire.Size / 80.0;
			Put(Outdoor, "Street/TornEmbers", On(Frame{fire.Position}, {0, 0, 0}, Luck(fire.Position, 61) * 2.0 * Pi), seedOf(fire.Position, 63), 2u, {size, size, 1.0});
		}
	}

	// Pieces of floor that one walks on, and rubble where they run out on a floor.
	struct End
	{
		Vec3 At, Across;
		double Half;
	};
	std::vector<End> ends;
	// What people walked on where a slab's upper end is still level with the floor it broke out of. A storey without
	// furniture was an office. In Cedar every storey has its floor by now, so where there is none it was a shaft or bare concrete.
	const auto trodden = [&](const FallenSlab& slab)
	{
		const Vec3 top = slab.At.ToWorld({slab.Length + 60.0, 0, 0});
		const Lining* floor = nullptr;
		double nearest = 220.0;
		for (const Lining& l : Linings)
		{
			const bool named = std::strncmp(l.Finish, "Floor", 5) == 0 || std::strncmp(l.Finish, "Carpet", 6) == 0;
			const Vec3 at = l.Box.ToLocal(top);
			if (!named || l.Half.z > 2.0 || l.Box.Z.z < 0.7 || std::fabs(at.z) > 60.0)
			{
				continue;
			}
			const double away = Length(Vec3{std::max(0.0, std::fabs(at.x) - l.Half.x), std::max(0.0, std::fabs(at.y) - l.Half.y), at.z});
			if (away < nearest)
			{
				nearest = away;
				floor = &l;
			}
		}
		if (!floor)
		{
			return InsideWreck(top, 60.0) ? Trodden::Other : Trodden::Carpet;
		}
		if (std::strncmp(floor->Finish, "CarpetOffice", 12) == 0)
		{
			return Trodden::Carpet;
		}
		const bool boards = std::strcmp(floor->Finish, "FloorOak") == 0 || std::strcmp(floor->Finish, "FloorLaminate") == 0;
		return boards ? Trodden::Boards : Trodden::Other;
	};
	for (const FallenSlab& slab : Slabs)
	{
		const unsigned seed = seedOf(slab.At.Origin, 31);
		TornWalk(slab.At, slab.Length, slab.Half, seed, trodden(slab), Outdoor);
		for (const double along : {0.0, slab.Length})
		{
			const Vec3 at = slab.At.ToWorld({along, 0, 0});
			ends.push_back({at, slab.At.Y, slab.Half});
			// Which floor is it? Its up is the one of the tower that ends here.
			const Region standing = TowerAt(at, 40.0);
			const Vec3 up = standing != Region::Street ? Vec3{0, 0, 1} : InsideWreck(at, 60.0) ? PartOf(Normalized(slab.At.Z + Wreck.Z * 0.01)).Z : slab.At.Z;
			const bool runsOut = slab.Crossing ? standing != Region::Street : along == 0.0;
			if (runsOut)
			{
				Frame floor;
				floor.Origin = at;
				floor.Z = up;
				floor.Y = Normalized(slab.At.Y - up * Dot(slab.At.Y, up));
				floor.X = Cross(floor.Y, up);
				TornFoot(along == 0.0 ? floor : On(floor, {0, 0, 0}, Pi), slab.Half, seed + 5u, Outdoor);
			}
		}
	}

	DressFold();
	DressBends(Joints, Rims, Outdoor);
	DressPlates(Plates, Outdoor);
	std::vector<const Block*> pieces;
	for (const Block& b : Blocks)
	{
		if (b.Material == Surface::Drywall && b.Box.Z.z < 0.9999 && std::fabs(b.Half.y - TornBend::Wall * 0.5) < 0.1 && b.Half.x < 100.0)
		{
			pieces.push_back(&b);
		}
	}
	DressSeams(pieces, Outdoor);

	// Where a floor stops, it is broken off. The outsides of the towers may have dressed some of these ends already.
	std::vector<Vec3> dressed;
	for (const Placed& p : Outdoor)
	{
		if (std::strncmp(p.Model, "Street/TornEdge", 15) == 0)
		{
			dressed.push_back(p.At.Origin);
		}
	}
	for (const PropPlace& p : Props)
	{
		if (p.Kind != PropKind::BrokenEdge)
		{
			continue;
		}
		const Frame edge = p.At; // y out over the hole
		if (std::any_of(dressed.begin(), dressed.end(), [&](const Vec3& at) { const Vec3 d = edge.ToLocal(at); return std::fabs(d.x) < Tile * 0.5 && std::fabs(d.y) < 40.0 && std::fabs(d.z) < 40.0; }))
		{
			continue;
		}
		const unsigned seed = seedOf(edge.Origin, 37);
		// A slab that begins or ends here goes on from the floor, so the break is narrow and nothing hangs in its way.
		double from = 1e9, to = -1e9;
		for (const End& end : ends)
		{
			const Vec3 at = edge.ToLocal(end.At);
			if (std::fabs(at.y) < 60.0 && std::fabs(at.z) < 45.0 && std::fabs(at.x) < Tile * 0.5 + end.Half)
			{
				from = std::min(from, at.x - end.Half - 6.0);
				to = std::max(to, at.x + end.Half + 6.0);
			}
		}
		constexpr double H = Tile * 0.5;
		if (from > to)
		{
			TornHang(edge, Tile, seed, Outdoor);
			continue;
		}
		from = Clamp(from, -H, H);
		to = Clamp(to, -H, H);
		Floor(On(edge, {(from + to) * 0.5, 0, -0.6}), to - from, seed + 3u, Outdoor, 0.26);
		if (from > -H + 45.0)
		{
			TornHang(On(edge, {(from - H) * 0.5, 0, 0}), from + H, seed + 5u, Outdoor);
		}
		if (to < H - 45.0)
		{
			TornHang(On(edge, {(to + H) * 0.5, 0, 0}), H - to, seed + 7u, Outdoor);
		}
	}
	Props.erase(std::remove_if(Props.begin(), Props.end(), [](const PropPlace& p) { return p.Kind == PropKind::BrokenEdge; }), Props.end());

	BlockIndex index;
	index.Build(Blocks);
	const auto below = [&](const Vec3& at, double far) // how much is free under a spot, cm
	{
		double ground = 0.0;
		return index.FindGround(at.x, at.y, at.z - far, at.z - 45.0, ground) ? at.z - ground : far;
	};

	// Nothing hangs in anybody's way: what would reach lower than a head is shortened, or taken away. Every floor keeps its torn end.
	const auto tooLow = [&](Placed& p)
	{
		const double far = HangsDown(p.Model);
		if (far <= 0.0)
		{
			return false;
		}
		double free = 1e9;
		for (const double x : {-70.0, 0.0, 70.0})
		{
			for (const double y : {5.0, 60.0})
			{
				free = std::min(free, below(p.At.ToWorld({x, y, 0}), 600.0));
			}
		}
		const double fits = (free - 196.0) / far;
		if (free >= 600.0 || fits >= 1.0)
		{
			return false;
		}
		if (std::strncmp(p.Model, "Street/TornEdge", 15) == 0) // the floor still ends there: a break from which nothing hangs
		{
			const bool wide = std::strcmp(p.Model, "Street/TornEdge400B") == 0, other = Luck(p.At.Origin, 43) < 0.5;
			p.Model = wide ? other ? "Street/TornEdge400C" : "Street/TornEdge400A" : other ? "Street/TornEdge200C" : "Street/TornEdge200A";
			return false;
		}
		p.Scale.z *= fits;
		return fits < 0.66;
	};
	Outdoor.erase(std::remove_if(Outdoor.begin(), Outdoor.end(), tooLow), Outdoor.end());

	// Carpet tiles lie on the broken edges of Cedar only where an office has them. The other rooms have boards, tiles or bare floors.
	struct Carpet { int Storey; double X0, Y0, X1, Y1; };
	static constexpr Carpet Offices[] = {{TiltedStorey, -1200, -1200, 1200, -400}, {4, -400, 420, 820, 1200}, {16, 820, 0, 1200, 700}};
	for (Placed& p : Outdoor)
	{
		const bool wide = std::strcmp(p.Model, "Street/TornEdge400C") == 0;
		if ((!wide && std::strcmp(p.Model, "Street/TornEdge200C") != 0) || !InsideWreck(p.At.Origin, 120.0))
		{
			continue;
		}
		const bool office = std::any_of(std::begin(Offices), std::end(Offices), [&](const Carpet& c)
		{
			const Vec3 at = FloorOf(Region::Wreck, c.Storey).ToLocal(p.At.Origin);
			return std::fabs(at.z) < 60.0 && at.x > c.X0 && at.x < c.X1 && at.y > c.Y0 && at.y < c.Y1;
		});
		if (!office)
		{
			p.Model = wide ? "Street/TornEdge400A" : "Street/TornEdge200A";
		}
	}

	// Papers and folders lie on a floor, not in the air behind a break at the corner of a hole.
	Outdoor.erase(std::remove_if(Outdoor.begin(), Outdoor.end(), [&](const Placed& p)
	{
		double ground = 0.0;
		return (std::strcmp(p.Model, "Street/TornPapers") == 0 || std::strcmp(p.Model, "Street/TornBinders") == 0)
			&& !index.FindGround(p.At.Origin.x, p.At.Origin.y, p.At.Origin.z - 12.0, p.At.Origin.z + 12.0, ground);
	}), Outdoor.end());
}
}
