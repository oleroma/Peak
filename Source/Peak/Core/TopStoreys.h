// The upper part of Cedar, storeys 20 to 15, and what lies between the towers: fire splits 18, so one climbs to 20 and comes down on the
// far side. A part of CityLayout, run with the storeys on the way. Bare rooms only, Rooms/ furnishes them.
#pragma once

namespace PeakCore
{
/** A slab along x that hangs down to this storey of Cedar. */
inline void CityLayout::HangAcross(int k, double y, double foot, double top)
{
	TakeTiles(k + 1, std::min(foot, top), std::max(foot, top), y - 199, y + 199);
	const double way = top > foot ? 1.0 : -1.0, run = std::fabs(top - foot), angle = Exact::Atan2(StoreyHeight, run);
	const Frame g = FloorOf(Region::Wreck, k);
	Frame slab;
	slab.Origin = g.ToWorld({foot, y, 0});
	slab.X = g.X * (way * Exact::Cos(angle)) + g.Z * Exact::Sin(angle);
	slab.Y = g.Y * way;
	slab.Z = Cross(slab.X, slab.Y);
	AddSlab(slab, Exact::Hypot(run, StoreyHeight), Tile * 0.5 - 30.0, Surface::DarkConcrete);
	WalkSlab(slab, Exact::Hypot(run, StoreyHeight), Region::Wreck, k);
}

inline void CityLayout::BuildTopStoreys()
{
	Stage = Moment::After;
	for (const int k : {20, 19, 18, 16, 15})
	{
		OpenTilted(k, false);
	}
	// The shaft of the lifts snapped where the tower folded. Down to the school one can climb in it.
	WallShaft(20, true, false);
	WallShaft(19, false, false);
	WallShaft(18, false, true);
	WallShaft(17, false, false);
	WallShaft(16, true, true);
	WallShaft(15, false, true);
	ClimbShaft(20);
	ClimbShaft(18);

	Frame g = FloorOf(Region::Wreck, 20);
	HangAcross(19, -1000, 750, 0);
	AddWall(g, true, -390, -1175, 0);
	AddWall(g, false, 0, -390, 380, {{-160, 210}, {200, 200}});
	AddWall(g, true, 0, 400, 1175, {{800, 220}});
	AddWall(g, false, 400, -1175, 400, {{-900, 220}, {-200, 210}});
	RoomKit radio = KitFor(Region::Wreck, 20);
	Rooms::FurnishCedar20(radio);
	WalkTilted(20);

	// One comes up at +x and goes on at -x. The corner between is another way: from 20 down past here to the far side of 18.
	g = FloorOf(Region::Wreck, 19);
	HangAcross(18, -600, 50, 800);
	AddWall(g, true, -6, -1175, -400);
	AddWall(g, false, -394, -390, 800);
	AddWall(g, true, -390, -394, 1175, {{200, 210}, {800, 220}});
	AddWall(g, false, 420, -384, 394, {{0, 210}});
	RoomKit flats = KitFor(Region::Wreck, 19);
	Rooms::FurnishCedar19(flats);
	WalkTilted(19);

	// Birch ends here, and fire lies between where one comes in and the hole on the other side.
	g = FloorOf(Region::Wreck, 18);
	AddWall(g, true, 400, -400, 1175, {{620, 230}});
	AddWall(g, false, -394, 394, 800);
	AddCollapse(g, {150, 490, 0}, {425, 750, 0}, 1801);
	AddFire(g.ToWorld({120, 560, 0}), 80);
	AddFire(g.ToWorld({200, 780, 0}), 70);
	AddFire(g.ToWorld({330, 830, 0}), 60);
	AddWall(g, true, -390, 0, 1175, {{250, 210}, {900, 220}});
	AddWall(g, false, 400, -384, 394, {{-150, 210}});
	RoomKit insurance = KitFor(Region::Wreck, 18);
	Rooms::FurnishCedar18(insurance);
	WalkTilted(18);
	RoomKit rebuilt = KitFor(Region::Wreck, 17);
	Rooms::FurnishCedar17(rebuilt);
	WalkTilted(17);

	// 16: a school. Two passages and three classrooms, one of which lost its outer wall.
	g = FloorOf(Region::Wreck, 16);
	AddWall(g, false, 800, -1175, 380, {{-800, 210}, {0, 210}});
	AddWall(g, true, -390, 0, 794, {{120, 210}});
	AddWall(g, false, 240, -1175, -396, {{-930, 210}});
	AddWall(g, false, 120, -384, 380, {{-100, 210}});
	AddWall(g, true, 386, 0, 794);
	AddWall(g, false, -420, 0, 794, {{300, 210}});
	AddWall(g, true, 0, -1175, -426);
	AddWall(g, true, 824, 6, 700, {{420, 210}});
	AddWall(g, false, 700, 830, 1175);
	RoomKit school = KitFor(Region::Wreck, 16);
	Rooms::FurnishCedar16(school);
	WalkTilted(16);

	// 15: a gym. Through the changing rooms, or through the hall and the room with the mirrors.
	g = FloorOf(Region::Wreck, 15);
	AddWall(g, false, 50, -1175, -356, {{-600, 230}});
	AddWall(g, true, -350, 50, 800, {{560, 210}});
	AddWall(g, false, 800, -1175, 380, {{-900, 220}});
	AddWall(g, false, 300, -344, 380, {{100, 210}});
	AddWall(g, true, 386, 0, 794);
	AddWall(g, true, -300, -1175, -775, {{-960, 220}});
	AddWall(g, false, -775, -300, 600);
	AddWall(g, true, 200, -1175, -781, {{-960, 220}});
	AddWall(g, true, 600, -1175, -775, {{-960, 220}});
	AddCollapse(g, {120, -769, 0}, {380, -380, 0}, 1501);
	AddCollapse(g, {120, -370, 0}, {380, 40, 0}, 1502);
	AddFire(g.ToWorld({90, -420, 0}), 60);
	RoomKit gym = KitFor(Region::Wreck, 15);
	Rooms::FurnishCedar15(gym);
	WalkTilted(15);
	Stage = Moment::Always;
}

/** Lets rubble and fire down into an opening of Cedar that used to be a way. All of it can go again. */
inline void CityLayout::Shut(const Passage& p)
{
	const Frame g = FloorOf(Region::Wreck, p.WreckStorey);
	const double at = TileCentre(p.Row);
	const bool alder = p.Tower == Region::Alder;
	Random fall(2600 + static_cast<uint64_t>(p.WreckStorey) * 2 + (alder ? 1 : 0));
	// The floors above came down in it and lie on each other like pages. x runs along the opening here, y into the room.
	const Frame wall{g.ToWorld(alder ? Vec3{at, -HalfWidth, 0} : Vec3{HalfWidth, at, 0}), alder ? g.X : g.Y, alder ? g.Y : g.X * -1.0, g.Z};
	for (double z = -30; z < StoreyHeight - SlabThickness;)
	{
		const double thick = fall.Range(24, 46), aside = fall.Range(-12, 12), out = fall.Range(-34, 26), yaw = fall.Range(-0.05, 0.05), tilt = fall.Range(-0.05, 0.05);
		Add(Sloped(wall, {aside, -45 + out, z + thick * 0.5}, yaw, tilt), {-212, -75, -thick * 0.5}, {212, 75, thick * 0.5}, fall.Chance(0.6) ? Surface::DarkConcrete : Surface::Rubble);
		z += thick - 3;
	}
	AddFire(wall.ToWorld({-90, 75, 0}), 60);
}

inline void CityLayout::BuildCrossings()
{
	Stage = Moment::After;
	EmitPassage(LateSlab);
	for (const Passage& p : Passages)
	{
		if (IsShut(p))
		{
			Shut(p);
		}
	}
	// The bar is left over the slab to Alder. Through the break one could drop past the whole second tower.
	const Frame g = FloorOf(Region::Wreck, WreckHead);
	for (int j = 3; j < Tiles; ++j)
	{
		Add(g, {TileStart(0), TileStart(j), -SlabThickness}, {TileStart(1), TileStart(j) + Tile, 0}, Surface::DarkConcrete);
	}
	Stage = Moment::Always;
}

/** The second tower, 12 to 7: the holes for the slab from the bar, and the slabs that lead down where its stairs burn. Its wing stands only after the rest of the way. */
inline void CityLayout::OpenAlder()
{
	const auto open = [&](Region where, int k, int i, int side)
	{
		const Frame& f = FrameOf(where, k);
		const double x0 = TileStart(i), y = side == North ? -HalfWidth : TileStart(10), z = k * StoreyHeight;
		const auto goes = [&](const Block& b)
		{
			const Vec3 p = f.ToLocal(b.Box.Origin);
			return b.When != Moment::Before && p.x > x0 && p.x < x0 + Tile && b.Half.x > 60 && b.Half.y < 15 && std::fabs(p.y - y) < 40 && p.z > z && p.z < z + StoreyHeight - SlabThickness;
		};
		Blocks.erase(std::remove_if(Blocks.begin(), Blocks.end(), goes), Blocks.end());
		const Vec3 middle = f.ToWorld({x0 + Tile * 0.5, y, z});
		for (WallTile& tile : Walls)
		{
			if (tile.Storey == k && tile.Look == LookOf(where) && Length(tile.At.Origin - middle) < Tile * 0.6)
			{
				tile.Is = WallTile::State::Torn;
			}
		}
	};
	open(Region::Wreck, LateSlab.WreckStorey, LateSlab.Row, North);
	open(Region::Alder, LateSlab.TowerStorey, 3, South);

	// One slab in the wing or the stairs, then one on the far side of the core, and the same again. Both ways cross every storey.
	struct Down { int Storey; double X, Foot, Top; };
	static constexpr Down Ways[] = {{11, 600, 2400, 1600}, {10, 1000, -1000, -400}, {9, 600, 2400, 1600}, {8, 1000, -1000, -400}};
	for (const Down& d : Ways)
	{
		const Frame g = FloorOf(Region::Alder, d.Storey);
		const double from = std::min(d.Foot, d.Top) - 75, to = std::max(d.Foot, d.Top) + 75;
		const auto inside = [&](const Vec3& world)
		{
			const Vec3 p = g.ToLocal(world);
			const double z = p.z >= StoreyHeight ? p.z - StoreyHeight : p.z;
			return p.x > d.X - 195 && p.x < d.X + 174 && p.y > from && p.y < to && p.z > -1 && p.z < 2 * StoreyHeight && z > 0 && z < StoreyHeight - SlabThickness - 0.5;
		};
		const auto goes = [&](const Block& b)
		{
			const bool column = b.Material == Surface::Concrete && std::fabs(b.Half.x - 25) < 0.1 && std::fabs(b.Half.y - 25) < 0.1;
			return b.When != Moment::Before && !column && inside(b.Box.Origin);
		};
		Blocks.erase(std::remove_if(Blocks.begin(), Blocks.end(), goes), Blocks.end());
		Props.erase(std::remove_if(Props.begin(), Props.end(), [&](const PropPlace& p) { return inside(p.At.Origin); }), Props.end());
		Fires.erase(std::remove_if(Fires.begin(), Fires.end(), [&](const Fire& fire) { return inside(fire.Position + g.Z); }), Fires.end());
		Nodes.erase(std::remove_if(Nodes.begin(), Nodes.end(), [&](const NavNode& n) { return inside(n.Position + g.Z); }), Nodes.end());
		HangTilted(d.Storey, d.X, d.Foot, d.Top, Region::Alder);
		TakeTiles(d.Storey + 1, d.X - 199, d.X + 199, std::min(d.Foot, d.Top) - 1, std::max(d.Foot, d.Top) + 1, Region::Alder);
		AddNode(g.ToWorld({d.X, d.Foot + (d.Foot > d.Top ? 45 : -40), 0}), Region::Alder, d.Storey);
		AddNode(g.ToWorld({d.X, d.Top + (d.Foot > d.Top ? -60 : 60), StoreyHeight}), Region::Alder, d.Storey + 1);
	}
}
}
