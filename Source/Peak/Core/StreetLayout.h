// The part of CityLayout that stands outdoors: ground, houses, pavements, lamps, traffic and what fell down between them.
// StreetPlan.h says where the streets run. CityLayout.h includes this file at its end.
//
// Boxes stop people, bullets and glances. What one sees of houses, cars and furniture are the models in Outdoors, Props, and
// the boxes that belong to them are not drawn.
#pragma once

#include "CityLayout.h"

namespace PeakCore
{
inline void CityLayout::BuildStreet()
{
	// The towers were laid out and played with the numbers that come after those the first street used up.
	Random later = Rng;
	later.Skip(2022);
	Plan = StreetPlan::Around(Alder.Origin.x, Birch.Origin.x, HalfWidth);
	LayGround();
	BuildHouses();
	BuildPavements();
	LightTheStreets();
	SetOutCafes();
	StrewRubble();
	StopTraffic();
	CloseStreets();
	for (double x = Plan.West + 300; x < Plan.East - 200; x += 400)
	{
		for (double y = -StreetPlan::Wall + 300; y < StreetPlan::Wall - 200; y += 400)
		{
			if (Outdoors(x, y, 60))
			{
				AddNode({x, y, StreetPlan::Ground}, Region::Street, 0);
			}
		}
	}
	Rng = later;
}

/** Whether this spot is this far from both towers that stand. */
inline bool CityLayout::Outdoors(double x, double y, double margin) const
{
	for (const Frame* tower : {&Alder, &Birch})
	{
		if (std::fabs(x - tower->Origin.x) < HalfWidth + margin && std::fabs(y - tower->Origin.y) < HalfWidth + margin)
		{
			return false;
		}
	}
	return true;
}

/** The boxes since then stop people and bullets, but a model in Outdoor is drawn there. */
inline void CityLayout::Hide(size_t from)
{
	Unseen = Unseen < 0 ? SetCount++ : Unseen;
	for (size_t i = from; i < Blocks.size(); ++i)
	{
		Blocks[i].Prop = Unseen;
	}
}

/** A box between two corners given in any order. */
inline void CityLayout::AddBetween(const Vec3& a, const Vec3& b, Surface s)
{
	Add({}, {std::min(a.x, b.x), std::min(a.y, b.y), std::min(a.z, b.z)}, {std::max(a.x, b.x), std::max(a.y, b.y), std::max(a.z, b.z)}, s);
}

inline void CityLayout::LayGround()
{
	using P = StreetPlan;
	for (const double side : {-1.0, 1.0})
	{
		AddBetween({Plan.FarWest(), side * P::Square, -60}, {Plan.FarEast(), side * P::Wall, P::Ground}, Surface::Asphalt);
	}
	AddBetween({Plan.West, -P::Square, -60}, {Plan.SquareWest, P::Square, P::Ground}, Surface::Asphalt);
	AddBetween({Plan.SquareEast, -P::Square, -60}, {Plan.East, P::Square, P::Ground}, Surface::Asphalt);
	AddBetween({Plan.SquareWest, -P::Square, -60}, {Plan.SquareEast, P::Square, P::Ground}, Surface::Concrete);
}

/** Rows of single houses. Each has a front from Fronts.h, a plain body behind it and a roof. */
inline void CityLayout::BuildHouses()
{
	using Where = StreetPlan::Row::Place;
	struct House
	{
		FrontLot Lot;
		double Depth = 0.0;
		bool Body = true;
		bool CornerLeft = false, CornerRight = false; // another front of the same house begins there
	};
	std::vector<std::vector<House>> rows;
	for (const StreetPlan::Row& row : Plan.Rows())
	{
		std::vector<House>& houses = rows.emplace_back();
		for (const FrontPlan& plan : PlanRow(row.Length, row.Seed))
		{
			House h;
			h.Lot.Foot = Place(row.Start, {(plan.From + plan.To) * 0.5, 0, 0});
			h.Lot.Width = plan.To - plan.From;
			h.Lot.Height = plan.Height;
			h.Lot.Kit = plan.Kit;
			h.Lot.Seed = plan.Seed;
			// The last stretch of the way runs along the north row: its shops are lit, so that whoever stands there is seen against them.
			h.Lot.LitShops = row.Where == Where::North && h.Lot.Foot.Origin.x > -3500 && h.Lot.Foot.Origin.x < 1500;
			h.Depth = row.Depth;
			houses.push_back(h);
		}
	}
	// A house at a corner of the square has two fronts. The one on the street takes after the one on the square.
	const auto corner = [&rows](Where square, bool first, Where street)
	{
		std::vector<House>&on = rows[static_cast<size_t>(square)], &along = rows[static_cast<size_t>(street)];
		House& main = first ? on.front() : on.back();
		House& other = first == (square == Where::WestSquare) ? along.back() : along.front();
		other.Lot.Height = main.Lot.Height;
		other.Lot.Kit = main.Lot.Kit;
		other.Lot.Seed = main.Lot.Seed;
		other.Body = false;
		main.Depth = other.Lot.Width;
		(first ? main.CornerLeft : main.CornerRight) = true;
	};
	corner(Where::WestSquare, true, Where::WestSouth);
	corner(Where::WestSquare, false, Where::WestNorth);
	corner(Where::EastSquare, true, Where::EastNorth);
	corner(Where::EastSquare, false, Where::EastSouth);

	constexpr double Shops = 406.0;            // the ground floor
	constexpr double Panes = 30.0, Deep = 205.0; // how far behind the wall the windows and the shops reach
	std::vector<ShopLight> lights;
	std::vector<FrontSolid> solids;
	for (const std::vector<House>& row : rows)
	{
		for (const House& h : row)
		{
			const Frame& foot = h.Lot.Foot;
			const double half = h.Lot.Width * 0.5, high = h.Lot.Height, deck = high - 101.0;
			if (h.Body)
			{
				const auto body = [&](double back, double low, double top)
				{
					Add(foot, {-half + (h.CornerLeft ? back : 0.0), -h.Depth, low}, {half - (h.CornerRight ? back : 0.0), -back, top}, Surface::DarkConcrete);
				};
				body(Deep, -70, Shops);
				body(Panes, Shops, deck);
				BuildRoof(h.Lot, h.Depth, Outdoor);
				if (Luck(foot.Origin, 7) < 0.14 && Plan.OnPlot(foot.Origin.x, foot.Origin.y, 100))
				{
					AddFire(foot.ToWorld({0, -h.Depth * 0.5, deck}), 350);
				}
			}
			const size_t wall = Blocks.size();
			Add(foot, {-half, -Panes, Shops}, {half, -1, high}, Surface::DarkConcrete);
			Add(foot, {-half, -Deep, -70}, {half, -1, Shops}, Surface::DarkConcrete);
			solids.clear();
			FrontSolids(h.Lot, solids);
			for (const FrontSolid& s : solids)
			{
				Add(foot, s.Low, s.High, s.Material);
			}
			Hide(wall);
			lights.clear();
			BuildFront(h.Lot, Outdoor, lights);
			for (const ShopLight& light : lights)
			{
				Add(foot, light.At - light.Half, light.At + light.Half, light.Warm ? Surface::WarmLight : Surface::Light);
			}
			Houses.push_back(h.Lot);
		}
	}
}

/** Pavements with their kerbs, paint on the road, lids and bins. */
inline void CityLayout::BuildPavements()
{
	using P = StreetPlan;
	const Frame world;
	const auto strip = [this](double x0, double y0, double x1, double y1, Surface s) { AddBetween({x0, y0, P::Ground}, {x1, y1, P::Pavement}, s); };
	constexpr double Edge = P::Inner + P::PavementWidth, Round = 300.0; // of the kerb at a corner
	for (const double side : {-1.0, 1.0})
	{
		const double wall = side * P::Wall, edge = wall - side * P::PavementWidth, lip = edge - side * P::Kerb;
		strip(Plan.FarWest(), wall, Plan.FarEast(), edge, Surface::Concrete);
		strip(Plan.FarWest(), edge, Plan.FarEast(), lip, Surface::DarkConcrete);
	}
	for (const double side : {-1.0, 1.0}) // the blocks in the west and the east stand on theirs
	{
		const double far = side < 0 ? Plan.FarWest() : Plan.FarEast(), near = (side < 0 ? Plan.West : Plan.East) - side * P::PavementWidth;
		const double bend = near + side * Round; // here the kerb begins to turn
		strip(far, -Edge, bend, Edge, Surface::Concrete);
		strip(bend, -Edge + Round, near, Edge - Round, Surface::Concrete);
		strip(near, -Edge + Round, near - side * P::Kerb, Edge - Round, Surface::DarkConcrete);
		for (const double to : {-1.0, 1.0})
		{
			strip(far, to * Edge, bend, to * (Edge + P::Kerb), Surface::DarkConcrete);
			for (int n = 0; n < 4; ++n) // four boxes round the corner, each a millimetre lower than the last so that none flickers
			{
				const double angle = (n + 0.5) * Pi / 8.0, wide = Round * std::tan(Pi / 16.0), top = P::Pavement - 0.1 * (n + 1);
				Frame f;
				f.Origin = {bend, to * (Edge - Round), 0};
				f.X = {-side * std::cos(angle), to * std::sin(angle), 0};
				f.Y = Cross({0, 0, 1}, f.X);
				Add(f, {0, -wide, P::Ground}, {Round, wide, top}, Surface::Concrete);
				Add(f, {Round, -wide * 1.05, P::Ground}, {Round + P::Kerb, wide * 1.05, top}, Surface::DarkConcrete);
			}
		}
	}
	// Paint is half a centimetre thick here, or it flickers against the road.
	const auto paint = [this](double x0, double y0, double x1, double y1) { AddBetween({x0, y0, P::Ground}, {x1, y1, P::Ground + 0.5}, Surface::White); };
	for (const double side : {-1.0, 1.0})
	{
		for (double x = Plan.FarWest() + 300; x < Plan.FarEast() - 300; x += 900)
		{
			for (const double lane : {1830.0, 2175.0, 2520.0, 2865.0})
			{
				paint(x, side * lane - 6, x + 300, side * lane + 6);
			}
		}
		// A crossing at each corner of the square.
		for (const double x : {Plan.SquareWest + 30.0, Plan.SquareEast - 330.0})
		{
			for (double y = 1460; y < 3110; y += 110)
			{
				paint(x, side * y - 26, x + 300, side * y + 26);
			}
		}
		const double kerb = side * (P::Wall - P::PavementWidth);
		for (double x = Plan.FarWest() + 420; x < Plan.FarEast() - 400; x += 1310)
		{
			Props.push_back({PropKind::Drain, PropPaint::Steel, Place(world, {x, kerb - side * 40, P::Ground}), {1, 1, 1}, Moment::Always, -1});
			Props.push_back({PropKind::Manhole, PropPaint::Steel, Place(world, {x + 520, side * 2050, P::Ground}, x), {1, 1, 1}, Moment::Always, -1});
			const size_t from = Blocks.size();
			AddBetween({x + 178, kerb + side * 40 - 20, P::Pavement}, {x + 218, kerb + side * 40 + 20, P::Pavement + 84}, Surface::Steel);
			DressAs(from, PropKind::LitterBin, Place(world, {x + 198, kerb + side * 40, P::Pavement}, side < 0 ? Pi : 0.0), PropPaint::CarGreen);
		}
	}
}

/** The foot stands on the pavement, the arm reaches this way over the road: 1 to the south, -1 to the north. */
inline void CityLayout::AddStreetLamp(double x, double y, double way, bool lit)
{
	AddBetween({x - 6, y - 6, StreetPlan::Ground}, {x + 6, y + 6, 560}, Surface::Steel);
	AddBetween({x - 5, y, 552}, {x + 5, y + way * 140, 560}, Surface::Steel);
	DressAs(Blocks.size() - 2, PropKind::StreetLamp, Place({}, {x, y, 0}, way > 0 ? 0.0 : Pi));
	AddBetween({x - 14, y + way * 115 - 25, 544}, {x + 14, y + way * 115 + 25, 552}, lit ? Surface::WarmLight : Surface::Steel);
}

/** Lamps stand every 22 m on both sides of a street, those of one side between those of the other. Most still burn. */
inline void CityLayout::LightTheStreets()
{
	using P = StreetPlan;
	const int first = static_cast<int>(std::ceil((Plan.FarWest() + 300 + 3400) / 1100.0)), last = static_cast<int>(std::floor((Plan.FarEast() - 300 + 3400) / 1100.0));
	for (int n = first; n <= last; ++n)
	{
		const double x = -3400 + n * 1100.0;
		for (const double side : {-1.0, 1.0})
		{
			const bool atHouses = (n % 2 == 0) == (side < 0);
			const double y = side * (atHouses ? P::Wall - 180 : P::Square - 60);
			const bool onRoad = !atHouses && ((x > Plan.West + 180 && x < Plan.SquareWest + 60) || (x > Plan.SquareEast - 60 && x < Plan.East - 180));
			const bool underWreck = !atHouses && x > -1150 && x < Birch.Origin.x - HalfWidth;
			if (onRoad || underWreck)
			{
				continue;
			}
			const bool onTheWay = side < 0 && x > -3500 && x < 1300;
			AddStreetLamp(x, y, atHouses ? -side : side, onTheWay || Luck({x, y, 0}, 5) < 0.72);
		}
	}
}

/** Tables in the parking lane on each long side, left in a hurry. */
inline void CityLayout::SetOutCafes()
{
	const Frame world;
	for (int n = 0; n < 14; ++n)
	{
		const bool north = n < 7;
		const double x = (north ? -1200 : 1500) + n % 7 * 260.0, y = north ? -2980.0 : 2980.0;
		AddBetween({x - 35, y - 35, 72}, {x + 35, y + 35, 75}, Surface::White);
		AddBetween({x - 4, y - 4, -2}, {x + 4, y + 4, 72}, Surface::Steel);
		DressAs(Blocks.size() - 2, PropKind::PedestalTable, Place(world, {x, y, -2}), PropPaint::White, {0.78, 0.78, 1.02});
		AddBetween({x - 20, y - 18, 75}, {x - 12, y - 10, 85}, Surface::White);
		AddDiningChair(Place(world, {x + 75, y, -2}, Pi), PropPaint::Wood);
		if (Luck({x, y, 0}, 2) < 0.6)
		{
			AddBetween({x + 5, y + 60, -2}, {x + 40, y + 78, 26}, Surface::Fabric); // a dropped bag
			DressAs(Blocks.size() - 1, PropKind::Bag, Place(world, {x + 22, y + 69, -2}), PropPaint::Navy, {0.67, 0.7, 1});
		}
	}
}

/** Debris around the foot of the leaning tower. */
inline void CityLayout::StrewRubble()
{
	const Frame world;
	Random luck(77);
	for (int n = 0; n < 90; ++n)
	{
		const double x = luck.Range(-1150, Birch.Origin.x - HalfWidth - 150), y = luck.Range(-1700, 1700);
		const double size = luck.Range(25, 150), yaw = luck.Range(0, Pi), pitch = luck.Range(-0.6, 0.6);
		const bool wayIn = x < 1100 && y > -100 && y < 500;
		if (wayIn)
		{
			continue;
		}
		Frame chunk;
		chunk.X = {std::cos(yaw) * std::cos(pitch), std::sin(yaw) * std::cos(pitch), std::sin(pitch)};
		chunk.Y = {-std::sin(yaw), std::cos(yaw), 0};
		chunk.Z = Cross(chunk.X, chunk.Y);
		chunk.Origin = {x, y, size * 0.2};
		Add(chunk, {-size, -size * 0.7, -size * 0.3}, {size, size * 0.7, size * 0.3}, Surface::Rubble);
		const double strewn = 0.7 + size * 0.011; // it broke once more when it came down
		Props.push_back({PropKind::Crumbs, PropPaint::Rubble, Place(world, {x, y, -2}, yaw), {strewn, strewn, 0.8 + size * 0.004}});
		if (n % 9 == 0)
		{
			AddFire({x, y, size * 0.3}, 80);
		}
	}
}

/** One car of the jam. Fate says what became of it: burnt, left with the lamps on and a door open, or just left. */
inline void CityLayout::AddStoppedCar(const Frame& at, double fate)
{
	static constexpr Surface Paints[] = {Surface::White, Surface::Steel, Surface::Steel, Surface::Fabric, Surface::DarkConcrete, Surface::Asphalt, Surface::Asphalt};
	const Surface body = Paints[static_cast<size_t>(Luck(at.Origin, 8) * 7.0)];
	const bool burns = fate < 0.05, open = !burns && fate < 0.3, lit = !burns && fate < 0.72;
	AddCar(at, body, lit, open, burns ? 3.0 : Luck(at.Origin) * 3.0);
	if (burns)
	{
		AddFire(at.Origin + Vec3{0, 0, 152}, 90, true);
	}
}

/** Everyone tried to leave at once. Both streets are one way, and the cars stand in their lanes as they stopped. */
inline void CityLayout::StopTraffic()
{
	using P = StreetPlan;
	Random luck(41);
	const auto free = [this](double x, double y)
	{
		return std::none_of(Blocks.begin(), Blocks.end(), [&](const Block& b)
		{
			return b.Box.Origin.z > -20 && b.Box.Origin.z < 300 && std::max(std::max(b.Half.x, b.Half.y), b.Half.z) < 200 && std::hypot(b.Box.Origin.x - x, b.Box.Origin.y - y) < 270;
		});
	};
	for (const double side : {-1.0, 1.0})
	{
		const double yaw = side < 0 ? 0.0 : Pi; // to the east in the north, to the west in the south
		struct Lane { double Y; bool Parked; };
		for (const Lane& lane : {Lane{3020, true}, Lane{2690, false}, Lane{2345, false}, Lane{2000, false}, Lane{1530, true}})
		{
			for (double x = Plan.FarWest() + 250 + luck.Range(0, 400); x < Plan.FarEast() - 250;)
			{
				const double gap = lane.Parked ? luck.Range(60, 200) : luck.Range(90, 420), at = x, fate = luck.Unit(), slew = luck.Unit(), drift = luck.Range(-22, 22);
				const double turn = lane.Parked ? luck.Range(-0.03, 0.03) : slew < 0.12 ? luck.Range(-0.6, 0.6) : luck.Range(-0.07, 0.07);
				const bool missing = luck.Chance(lane.Parked ? 0.3 : 0.12);
				x += 450 + gap;
				const bool onTheWay = side < 0 && at > -4300 && at < 1100;      // BuildLastStretch sets these one by one
				const bool besideBlock = lane.Y > 1600 || at < Plan.West || at > Plan.East || (at > Plan.SquareWest + 500 && at < Plan.SquareEast - 500);
				const bool underWreck = lane.Y < 1900 && at > -1700 && at < 2500;
				const bool crossing = std::fabs(at - (Plan.SquareWest + 180)) < 400 || std::fabs(at - (Plan.SquareEast - 180)) < 400;
				if (missing || onTheWay || !besideBlock || underWreck || (crossing && slew > 0.3) || !free(at, side * lane.Y))
				{
					continue;
				}
				AddStoppedCar(Place({}, {at, side * lane.Y + drift, P::Ground}, yaw + turn), lane.Parked ? 0.75 + 0.25 * fate : fate);
			}
		}
	}
}

/** The player's world ends a few steps into the four streets that lead away. */
inline void CityLayout::CloseStreets()
{
	using P = StreetPlan;
	for (const double x : {Plan.West - 450.0, Plan.East + 450.0})
	{
		for (const double side : {-1.0, 1.0})
		{
			Block b;
			b.Box.Origin = {x, side * (P::Wall + P::Inner) * 0.5, 400};
			b.Half = {20, (P::Wall - P::Inner) * 0.5, 402};
			b.Material = Surface::Concrete;
			Fences.push_back(b);
		}
	}
}
}
