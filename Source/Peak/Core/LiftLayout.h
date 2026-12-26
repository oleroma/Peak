// The two lifts of Birch: one shaft through all storeys, its doors, the car that still hangs and the one that came down.
// A part of CityLayout, run before the storeys on the way get their rooms. It draws nothing from the dice.
#pragma once

#include "TowerTorn.h"

namespace PeakCore
{
inline void CityLayout::BuildLifts()
{
	using W = LiftWell;
	constexpr double Face = W::Front - W::Wall, Ceiling = StoreyHeight - SlabThickness, Opening = 57.0, Head = 217.0;
	const Moment before = Stage;
	Stage = Moment::Always;

	// ---------------------------------------------------------------- out with the tile that was there
	const double top = BirchStoreys * StoreyHeight - SlabThickness - 5.0; // the roof stays
	const auto inside = [&](const Vec3& world)
	{
		const Vec3 p = Birch.ToLocal(world);
		const int k = static_cast<int>(p.z / StoreyHeight);
		return p.z > -1.0 && p.z < top && p.x < W::East + 14 && p.y < W::Back + 14 && InLiftShaft(Region::Birch, k, p);
	};
	const auto isColumn = [](const Block& b) { return b.Material == Surface::Concrete && std::fabs(b.Half.x - 25) < 0.1 && std::fabs(b.Half.y - 25) < 0.1; };
	Blocks.erase(std::remove_if(Blocks.begin(), Blocks.end(), [&](const Block& b) { return !isColumn(b) && inside(b.Box.Origin); }), Blocks.end());
	Props.erase(std::remove_if(Props.begin(), Props.end(), [&](const PropPlace& p) { return inside(p.At.Origin); }), Props.end());
	Fires.erase(std::remove_if(Fires.begin(), Fires.end(), [&](const Fire& fire) { return inside(fire.Position); }), Fires.end());
	Nodes.erase(std::remove_if(Nodes.begin(), Nodes.end(), [&](const NavNode& n) { return inside(n.Position); }), Nodes.end());

	// ---------------------------------------------------------------- storey by storey
	struct Known { int Storey, Lift; double Open; bool bOpens; };
	static constexpr Known Special[] = {
		{WakeStorey, 1, 0, true}, {ListsStorey, 1, 0, true}, {OfficeStorey, 0, 0, true}, {HotelStorey, 1, 0, true}, {FlatsStorey, 1, 0, true},
		{RestaurantStorey, 1, 37, false}, // torn open when the ropes went
		{13, 0, 44, false}, {11, 1, 44, false}, {8, 1, 44, false}, {5, 0, 44, false}}; // fire came through these
	for (int k = 0; k < BirchStoreys; ++k)
	{
		const Frame g = FloorOf(Region::Birch, k);
		const double low = k == 0 ? 0.0 : -SlabThickness;
		const bool outer = !Stands(Region::Birch, k, Tiles - 1, Tiles); // otherwise more rooms lie behind the shaft
		Add(g, {W::West - 24, W::Front, low}, {W::West, W::Back, Ceiling}, Surface::Concrete);
		Add(g, {W::East, W::Front, low}, {W::East + 24, W::Back, Ceiling}, Surface::Concrete);
		Add(g, {W::West - 24, W::Back, low}, {W::East + 24, outer ? W::Back + 24 : HalfWidth, Ceiling}, Surface::Concrete);
		if (k > 0)
		{
			Add(g, {W::West, W::Front, low}, {W::East, W::Front + W::Wall, 0}, Surface::Concrete); // the edge of the floor
		}
		double from = W::West - 24;
		for (const double x : W::Doors)
		{
			Add(g, {from, Face, 0}, {x - Opening, W::Front + W::Wall, Ceiling}, Surface::Concrete);
			Add(g, {x - Opening, Face, Head}, {x + Opening, W::Front + W::Wall, Ceiling}, Surface::Concrete);
			from = x + Opening;
		}
		Add(g, {from, Face, 0}, {W::East + 24, W::Front + W::Wall, Ceiling}, Surface::Concrete);

		for (int lift = 0; lift < 2; ++lift)
		{
			LiftDoor door;
			door.At = TornParts::On(g, {W::Doors[lift], Face, 0}, Pi);
			door.Storey = k;
			door.Lift = lift;
			door.Open = 0;
			door.bOpens = false;
			for (const Known& p : Special)
			{
				if (p.Storey == k && p.Lift == lift)
				{
					door.Open = p.Open;
					door.bOpens = p.bOpens;
				}
			}
			const size_t made = Blocks.size();
			Add(door.At, {-67, 0, 0}, {-55, 6, 227}, Surface::Steel);
			Add(door.At, {55, 0, 0}, {67, 6, 227}, Surface::Steel);
			Add(door.At, {-55, 0, 215}, {55, 6, 227}, Surface::Steel);
			Decor.push_back({"Interior/ShaftPortal", door.At});
			if (door.bOpens)
			{
				LiftDoors.push_back(door);
			}
			else
			{
				for (const double side : {-1.0, 1.0})
				{
					const double x = side * door.Open;
					Add(door.At, {side < 0 ? x - 57.5 : x, -W::Behind - 3, 0}, {side < 0 ? x : x + 57.5, -W::Behind, 220}, Surface::Steel);
					Decor.push_back({side < 0 ? "Interior/ShaftLeafLeft" : "Interior/ShaftLeafRight", TornParts::On(door.At, {x, -W::Behind, 0})});
				}
			}
			Hide(made);
		}

		Decor.push_back({"Interior/ShaftWell", TornParts::On(g, {W::Middle, Face, 0}, Pi)});
		Decor.push_back({"Interior/ShaftLamp", TornParts::On(g, {W::Middle, W::Back, 268}, Pi)});
		ShowNumber(TornParts::On(g, {W::Middle, W::Back - 0.3, 150}, Pi), k, 74, PropPaint::White);
	}

	// ---------------------------------------------------------------- the cars
	const auto car = [&](const Frame& at)
	{
		const size_t made = Blocks.size();
		if (const DecorModel* model = FindDecor("Interior/ShaftCar"))
		{
			for (const ModelBox& box : model->Solid)
			{
				Add(at, box.Low, box.High, box.Material);
			}
		}
		Hide(made);
		Decor.push_back({"Interior/ShaftCar", at});
	};
	// The first stopped a step below the storey of the office.
	constexpr double Below = 35.0, Yoke = 274.0 - 230.0;
	const double roof = OfficeStorey * StoreyHeight - Below;
	const Frame doorA = TornParts::On(Birch, {W::Doors[0], Face, 0}, Pi), doorB = TornParts::On(Birch, {W::Doors[1], Face, 0}, Pi);
	car(TornParts::On(doorA, {0, 0, roof - 230.0}));
	const double height = BirchStoreys * StoreyHeight - SlabThickness - roof - Yoke;
	const int lengths = static_cast<int>(std::ceil(height / StoreyHeight));
	for (int n = 0; n < lengths; ++n)
	{
		Decor.push_back({"Interior/ShaftRopes", TornParts::On(doorA, {0, -90, roof + Yoke + n * height / lengths}), {1, 1, height / lengths / StoreyHeight}});
	}
	// The second lost its ropes and lies burning at the bottom.
	Decor.push_back({"Interior/ShaftRopes", TornParts::On(doorB, {0, -90, (BirchStoreys - 1) * StoreyHeight - SlabThickness})});
	Decor.push_back({"Interior/ShaftRopesTorn", TornParts::On(doorB, {0, -90, (BirchStoreys - 2) * StoreyHeight - SlabThickness})});
	car(TornParts::On(doorB, {4, -8, 14}, 0.05, 0.07));
	AddFire(Birch.ToWorld({W::Doors[0], 960, 0}), 65);
	AddFire(Birch.ToWorld({W::Doors[0] + 10, 1085, 0}), 50);
	Stage = before;
}
}
