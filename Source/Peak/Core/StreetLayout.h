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
	LayGround();
	BuildHouses();
	BuildPavements();
	PaintRoads();
	LightTheStreets();
	SetOutCafes();
	StrewRubble();
	StopTraffic();
	CloseStreets();
	Vec3 low{1e30, 1e30, 0}, high{-1e30, -1e30, 0};
	for (const Vec3& at : Plan.Play)
	{
		low = {std::min(low.x, at.x), std::min(low.y, at.y), 0};
		high = {std::max(high.x, at.x), std::max(high.y, at.y), 0};
	}
	constexpr double Apart = 400.0;
	for (double x = std::ceil(low.x / Apart) * Apart + 100; x < high.x; x += Apart)
	{
		for (double y = std::ceil(low.y / Apart) * Apart + 100; y < high.y; y += Apart)
		{
			const Vec3 at{x, y, 0};
			if (Inside(Plan.Play, at, -299) && Plan.IsOpen(at) && (!Plan.InTower(at, 60) || Plan.InWreckage(at)))
			{
				AddNode({x, y, Plan.HeightAt(at)}, Region::Street, 0);
			}
		}
	}
	Rng = later;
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

/** Fills a convex outline between two heights. */
inline void CityLayout::Cover(const Footprint& shape, double low, double top, Surface s)
{
	StreetPlan::CityBlock area;
	for (const Vec3& at : shape)
	{
		area.Corners.push_back({at, -1});
	}
	int longest = 0;
	for (int side = 1; side < area.Sides(); ++side)
	{
		longest = area.LengthOf(side) > area.LengthOf(longest) ? side : longest;
	}
	Frame f = area.Axes(longest);
	f.Origin.z = 0;
	double deep = 0.0;
	bool square = true; // then one box does it
	for (int side = 0; side < area.Sides(); ++side)
	{
		deep = std::max(deep, -f.ToLocal(area.At(side)).y);
		square &= std::fabs(Dot(area.Along(side), f.X) * Dot(area.Along(side), f.Y)) < 1e-6;
	}
	// Where the outline runs along at this depth.
	const auto across = [&](double depth)
	{
		double from = 1e30, to = -1e30;
		for (int side = 0; side < area.Sides(); ++side)
		{
			const Vec3 a = f.ToLocal(area.At(side)), b = f.ToLocal(area.At(area.After(side)));
			for (const double share : {0.0, 1.0, std::fabs(b.y - a.y) > 1e-6 ? (-depth - a.y) / (b.y - a.y) : 0.0})
			{
				const Vec3 p = a + (b - a) * share;
				if (share > -1e-9 && share < 1.0 + 1e-9 && std::fabs(p.y + depth) < 0.01)
				{
					from = std::min(from, p.x);
					to = std::max(to, p.x);
				}
			}
		}
		return std::pair<double, double>{from, to};
	};
	const int slices = square ? 1 : std::max(static_cast<int>(std::ceil(deep / 600.0)), 1);
	const double thick = deep / slices;
	for (int n = 0; n < slices; ++n)
	{
		const std::pair<double, double> a = across(n * thick), b = across((n + 1) * thick);
		const double from = std::max(a.first, b.first), to = std::min(a.second, b.second);
		if (to - from > 10.0)
		{
			Add(f, {from, -(n + 1) * thick, low}, {to, -n * thick, top}, s);
		}
	}
	// The slices end before the sides that run at an angle to them. A band along each of those covers the rest.
	std::vector<StreetPlan::Piece> pieces;
	for (int side = 0; side < area.Sides() && !square; ++side)
	{
		const double band = thick * std::fabs(Dot(area.Along(side), f.X)) + 5.0;
		if (side == longest || band < 6.0)
		{
			continue;
		}
		pieces.clear();
		Plan.Fill(area, side, 0.0, area.LengthOf(side), 0.0, band, 60.0, pieces);
		Frame g = area.Axes(side);
		g.Origin.z = 0;
		for (const StreetPlan::Piece& p : pieces)
		{
			Add(g, {p.From, -p.Depth, low}, {p.To, 0, top - 0.4 * (1 + side % 3)}, s); // or it flickers against its neighbours
		}
	}
}

/** One bed of asphalt for all streets, and paving where nobody built. */
inline void CityLayout::LayGround()
{
	Cover(Plan.Whole, -70, StreetPlan::Ground, Surface::Asphalt);
	for (const StreetPlan::CityBlock& block : Plan.Blocks)
	{
		if (Plan.IsPaved(block))
		{
			Cover(block.Shape(), StreetPlan::Ground - 10, StreetPlan::Pavement, Surface::Concrete);
		}
	}
}

/**
 * Rows of single houses. Each has a front from Fronts.h, a plain body behind it and a roof. Some take the ground of several and
 * go up in steps, as New York had them built for the light in its streets.
 */
inline void CityLayout::BuildHouses()
{
	struct House
	{
		FrontLot Lot;
		double From = 0.0, To = 0.0, Depth = 0.0; // along the side of its block, and away from the street
		bool Body = true, Roof = true;            // or the front round the corner has them
		int Steps = 0;                            // how often it steps back
	};
	const std::vector<StreetPlan::Row> plan = Plan.Rows();
	std::vector<std::vector<House>> rows;
	for (const StreetPlan::Row& row : plan)
	{
		std::vector<House>& houses = rows.emplace_back();
		const StreetPlan::CityBlock& block = Plan.Blocks[static_cast<size_t>(row.Block)];
		std::vector<FrontPlan> lots = PlanRow(row.Length, row.Seed);
		Random luck(row.Seed + 5000u);
		const double share = Plan.Streets[static_cast<size_t>(block.StreetOf(row.Side))].Half > 1200.0 ? 0.34 : 0.2;
		for (size_t n = 0; n < lots.size(); ++n)
		{
			FrontPlan lot = lots[n];
			House h;
			const size_t more = 1 + static_cast<size_t>(luck.Index(2));
			if (luck.Chance(share) && n + more < lots.size())
			{
				lot.To = lots[n + more].To;
				n += more;
				h.Steps = 1 + luck.Index(3);
			}
			h.From = row.From + lot.From;
			h.To = row.From + lot.To;
			h.Lot.Foot = Place(block.Axes(row.Side), {(h.From + h.To) * 0.5, 0, 0});
			h.Lot.Width = lot.To - lot.From;
			h.Lot.Height = lot.Height;
			h.Lot.Kit = lot.Kit;
			h.Lot.Seed = lot.Seed;
			// The way ends between shops that are still lit, on the left, so that whoever stands there is seen against them.
			const Vec3 along = Plan.Last.ToLocal(h.Lot.Foot.Origin);
			h.Lot.LitShops = along.y < 0 && along.y > -2000 && along.x > -3500 && along.x < 1500;
			h.Depth = Plan.HouseBehind(block, row.Side, h.From, h.To).Depth;
			houses.push_back(h);
		}
	}
	// Two fronts that meet at a corner belong to one house: the second takes after the first.
	const auto takeAfter = [](House& h, const House& main)
	{
		h.Steps = main.Steps;
		h.Lot.Height = main.Lot.Height;
		h.Lot.Kit = main.Lot.Kit;
		h.Lot.Seed = main.Lot.Seed;
	};
	for (size_t r = 0; r < plan.size(); ++r)
	{
		const StreetPlan::Row& row = plan[r];
		const StreetPlan::CityBlock& block = Plan.Blocks[static_cast<size_t>(row.Block)];
		for (size_t n = 0; n < plan.size() && row.RoundRight; ++n)
		{
			if (plan[n].Block != row.Block || plan[n].Side != block.After(row.Side) || !plan[n].RoundLeft)
			{
				continue;
			}
			House &main = rows[r].back(), &other = rows[n].front();
			takeAfter(other, main);
			other.Roof = false;
			if (std::fabs(Dot(block.Along(row.Side), block.Along(plan[n].Side))) < 0.05)
			{
				other.Body = false;
				main.Depth = other.To;
			}
			// In the tip of a wedge both sides are one house as long as there is no room for two.
			const auto through = [&](int side, const House& h) { return Plan.HouseBehind(block, side, h.From, h.To).Through; };
			for (size_t i = 1; i < rows[n].size() && block.LengthOf(row.Side) < StreetPlan::Nose + 1.0 && through(plan[n].Side, rows[n][i]); ++i)
			{
				takeAfter(rows[n][i], main);
				rows[n][i].Roof = false;
			}
			for (size_t i = rows[r].size() - 1; i-- > 0 && block.LengthOf(plan[n].Side) < StreetPlan::Nose + 1.0 && through(row.Side, rows[r][i]);)
			{
				takeAfter(rows[r][i], main);
				rows[r][i].Roof = false;
			}
		}
	}

	constexpr double Shops = 406.0;              // the ground floor
	constexpr double Panes = 30.0, Deep = 205.0; // how far behind the wall the windows and the shops reach
	std::vector<ShopLight> lights;
	std::vector<FrontSolid> solids;
	std::vector<StreetPlan::Piece> pieces;
	for (size_t r = 0; r < rows.size(); ++r)
	{
		const StreetPlan::Row& row = plan[r];
		const StreetPlan::CityBlock& block = Plan.Blocks[static_cast<size_t>(row.Block)];
		const Frame wallLine = block.Axes(row.Side);
		const double length = block.LengthOf(row.Side);
		for (const House& h : rows[r])
		{
			Random luck(h.Lot.Seed + 900u);
			double low = 0.0, back = 0.0;
			for (int step = 0; step <= h.Steps; ++step)
			{
				// Each step begins on the roof of the one below, behind the parapet, and keeps away from every street the house looks at.
				FrontLot lot = h.Lot;
				lot.Upper = step > 0;
				const double from = std::max(h.From, StreetPlan::Inset(block, row.Side, false, back)), to = std::min(h.To, length - StreetPlan::Inset(block, row.Side, true, back));
				const double high = step == 0 ? h.Lot.Height : 335.0 * (2 + luck.Index(5 - step)) + 110.0, deck = high - 101.0, half = (to - from) * 0.5;
				if (to - from < 500.0 || h.Depth - back < 400.0)
				{
					break;
				}
				lot.Foot = Place(wallLine, {(from + to) * 0.5, -back, low});
				lot.Width = to - from;
				lot.Height = high;
				const Frame& foot = lot.Foot;
				const double shopFloor = step > 0 ? 0.0 : Shops;
				if (h.Body)
				{
					for (const bool shops : {true, false})
					{
						const double behind = back + (shops ? Deep : Panes);
						pieces.clear();
						if (!shops || step == 0)
						{
							Plan.Fill(block, row.Side, std::max(h.From, StreetPlan::Inset(block, row.Side, false, behind)), std::min(h.To, length - StreetPlan::Inset(block, row.Side, true, behind)), behind, h.Depth, 300.0, pieces);
						}
						for (const StreetPlan::Piece& p : pieces)
						{
							// The two sides of a wedge overlap behind the walls.
							Add(wallLine, {p.From, -p.Depth, shops ? -70.0 : low + shopFloor}, {p.To, -behind, shops ? Shops : low + deck - (h.Roof ? 0.0 : 0.4 * (1 + row.Side % 3))}, Surface::DarkConcrete);
						}
					}
					if (h.Roof && step == h.Steps)
					{
						BuildRoof(lot, h.Depth - back, Outdoor);
						if (Luck(h.Lot.Foot.Origin, 7) < 0.14 && Inside(Plan.Play, h.Lot.Foot.Origin, 100))
						{
							AddFire(foot.ToWorld({0, (back - h.Depth) * 0.5, deck}), 350);
						}
					}
				}
				const size_t wall = Blocks.size();
				Add(foot, {-half, -Panes, shopFloor}, {half, -1, high}, Surface::DarkConcrete);
				if (step == 0)
				{
					Add(foot, {-half, -Deep, -70}, {half, -1, Shops}, Surface::DarkConcrete);
				}
				solids.clear();
				FrontSolids(lot, solids);
				for (const FrontSolid& s : solids)
				{
					Add(foot, s.Low, s.High, s.Material);
				}
				Hide(wall);
				lights.clear();
				BuildFront(lot, Outdoor, lights);
				for (const ShopLight& light : lights)
				{
					Add(foot, light.At - light.Half, light.At + light.Half, light.Warm ? Surface::WarmLight : Surface::Light);
				}
				Houses.push_back(lot);
				low += deck;
				back += 300.0 + 50.0 * luck.Index(3);
			}
		}
	}
}

/** A pavement with its kerb around every block, lids in the gutter and bins. */
inline void CityLayout::BuildPavements()
{
	using P = StreetPlan;
	constexpr double Low = P::Ground - 10.0, Apart = 0.4; // faces nearer to each other than that flicker
	const auto walk = [this](const P::CityBlock& block, int side) { return block.StreetOf(side) < 0 ? 0.0 : Plan.Streets[static_cast<size_t>(block.StreetOf(side))].Walk; };
	for (const P::CityBlock& block : Plan.Blocks)
	{
		// The kerb turns around one spot at each corner. It lies as far behind both kerbs as the bend is wide.
		const auto pivot = [&](int corner)
		{
			const int before = block.Before(corner);
			const Vec3 a = Outwards(block.Along(before)), b = Outwards(block.Along(corner));
			const double da = walk(block, before) - P::Bend, db = walk(block, corner) - P::Bend, whole = a.x * b.y - a.y * b.x;
			return block.At(corner) + Vec3{(da * b.y - db * a.y) / whole, (a.x * db - b.x * da) / whole, 0};
		};
		for (int side = 0; side < block.Sides(); ++side)
		{
			if (block.StreetOf(side) < 0)
			{
				continue;
			}
			const bool bendsLeft = block.StreetOf(block.Before(side)) >= 0, bendsRight = block.StreetOf(block.After(side)) >= 0;
			const Frame f = block.Axes(side);
			const double wide = walk(block, side), length = block.LengthOf(side);
			const double from = bendsLeft ? f.ToLocal(pivot(side)).x : 0.0, to = bendsRight ? f.ToLocal(pivot(block.After(side))).x : length;
			// Where two sides meet the pavements overlap, so neighbours never lie at the same height.
			const double top = -Apart * (side + 1 == block.Sides() ? 2 : side % 2);
			Add(f, {from, 0, Low - P::Pavement}, {to, wide, top}, Surface::Concrete);
			Add(f, {from, wide, Low - P::Pavement}, {to, wide + P::Kerb, top}, Surface::DarkConcrete);
			if (bendsLeft)
			{
				const Vec3 middle = pivot(side), first = Outwards(block.Along(block.Before(side)));
				const double turn = std::acos(Clamp(Dot(first, f.Y), -1.0, 1.0));
				const int parts = std::max(static_cast<int>(std::ceil(turn / (Pi / 8.0))), 1);
				for (int n = 0; n < parts; ++n)
				{
					const double angle = (n + 0.5) * turn / parts, half = P::Bend * std::tan(turn / parts * 0.5), up = P::Pavement - Apart * (3 + n % 2);
					Frame g;
					g.Origin = {middle.x, middle.y, 0};
					g.X = RotateAround(first, {0, 0, 1}, -angle);
					g.Y = Cross({0, 0, 1}, g.X);
					Add(g, {0, -half, Low}, {P::Bend, half, up}, Surface::Concrete);
					Add(g, {P::Bend, -half * 1.05, Low}, {P::Bend + P::Kerb, half * 1.05, up}, Surface::DarkConcrete);
				}
			}
			for (double s = 420; s < length - 400; s += 1310)
			{
				const Vec3 at = f.ToWorld({s, wide, 0});
				if (Plan.InWreckage(at) || Plan.InTower(at, 0))
				{
					continue;
				}
				Props.push_back({PropKind::Drain, PropPaint::Steel, Place(f, {s, wide + 40, P::Ground - P::Pavement}), {1, 1, 1}, Moment::Always, -1});
				if (!block.Square)
				{
					const size_t bin = Blocks.size();
					Add(f, {s + 178, wide - 60, 0}, {s + 218, wide - 20, 84}, Surface::Steel);
					DressAs(bin, PropKind::LitterBin, Place(f, {s + 198, wide - 40, 0}), PropPaint::CarGreen);
				}
			}
		}
	}
}

/** Lines between the lanes, crossings and manholes. Paint is half a centimetre thick here, or it flickers against the road. */
inline void CityLayout::PaintRoads()
{
	for (size_t n = 0; n < Plan.Streets.size(); ++n)
	{
		const StreetPlan::Street& street = Plan.Streets[n];
		const int self = static_cast<int>(n);
		const Frame f = street.Axes();
		const double length = street.Length(), road = street.Road();
		const std::vector<double> lanes = street.Lanes();
		for (double s = 300; s < length - 300; s += 900)
		{
			for (size_t lane = 0; lane + 1 < lanes.size(); ++lane)
			{
				const double y = lane == 0 ? -road + 220.0 : lane + 2 == lanes.size() ? road - 220.0 : (lanes[lane] + lanes[lane + 1]) * 0.5;
				if (Plan.StreetAt(f.ToWorld({s, y, 0}), 400, self) < 0 && Plan.StreetAt(f.ToWorld({s + 300, y, 0}), 400, self) < 0)
				{
					Add(f, {s, y - 6, 0}, {s + 300, y + 6, 0.5}, Surface::White);
				}
			}
		}
		for (double s = 940; s < length - 300; s += 1310)
		{
			Props.push_back({PropKind::Manhole, PropPaint::Steel, Place(f, {s, -225, 0}, s), {1, 1, 1}, Moment::Always, -1});
		}
		// Where another street crosses, people go over along its fronts.
		for (size_t m = 0; m < Plan.Streets.size(); ++m)
		{
			const Frame g = Plan.Streets[m].Axes();
			const double slope = Dot(f.X, g.Y);
			if (m == n || std::fabs(slope) < 0.25)
			{
				continue;
			}
			for (const double side : {-1.0, 1.0})
			{
				for (double y = -road + 60; y < road - 40; y += 110)
				{
					const double edge = side * (Plan.Streets[m].Road() + 45.0), from = (edge - g.ToLocal(f.ToWorld({0, y, 0})).y) / slope, to = from + (side * slope > 0 ? 300.0 : -300.0);
					const double over = g.ToLocal(f.ToWorld({from, y, 0})).x;
					if (std::min(from, to) > 0 && std::max(from, to) < length && over > 0 && over < Plan.Streets[m].Length())
					{
						Add(f, {std::min(from, to), y - 26, 0}, {std::max(from, to), y + 26, 0.5}, Surface::White);
					}
				}
			}
		}
	}
}

/** The foot stands on the pavement, the arm reaches over the road along y. */
inline void CityLayout::AddStreetLamp(const Frame& foot, bool lit)
{
	const double up = -foot.Origin.z; // the lamps hang at one height, whatever they stand on
	Add(foot, {-6, -6, -12}, {6, 6, up + 560}, Surface::Steel);
	Add(foot, {-5, 0, up + 552}, {5, 140, up + 560}, Surface::Steel);
	DressAs(Blocks.size() - 2, PropKind::StreetLamp, Place(foot, {0, 0, up}));
	Add(foot, {-14, 90, up + 544}, {14, 140, up + 552}, lit ? Surface::WarmLight : Surface::Steel);
}

/** Lamps stand every 22 m on both sides of a street, those of one side between those of the other. Most still burn. */
inline void CityLayout::LightTheStreets()
{
	for (size_t n = 0; n < Plan.Streets.size(); ++n)
	{
		const StreetPlan::Street& street = Plan.Streets[n];
		const Frame f = street.Axes();
		for (const double side : {-1.0, 1.0})
		{
			for (double s = street.Lamps + (side > 0 ? StreetPlan::LampsApart * 0.5 : 0.0); s < street.Length() - 300; s += StreetPlan::LampsApart)
			{
				const Frame foot = Place(f, {s, side * (street.Road() + 70.0), StreetPlan::Pavement - StreetPlan::Ground}, side > 0 ? Pi : 0.0);
				if (Plan.StreetAt(foot.Origin, 60, static_cast<int>(n)) >= 0 || Plan.InWreckage(foot.Origin) || Plan.InTower(foot.Origin, 60))
				{
					continue;
				}
				const Vec3 along = Plan.Last.ToLocal(foot.Origin);
				const bool onTheWay = along.y < 0 && along.y > -2000 && along.x > -3500 && along.x < 1300;
				AddStreetLamp(foot, onTheWay || Luck({foot.Origin.x, foot.Origin.y, 0}, 5) < 0.72);
			}
		}
	}
}

/** Tables in the parking lane, left in a hurry. */
inline void CityLayout::SetOutCafes()
{
	for (const Frame& first : Plan.Cafes)
	{
		for (int n = 0; n < 7; ++n)
		{
			const Frame f = Place(first, {n * 260.0, 0, 0});
			Add(f, {-35, -35, 74}, {35, 35, 77}, Surface::White);
			Add(f, {-4, -4, 0}, {4, 4, 74}, Surface::Steel);
			DressAs(Blocks.size() - 2, PropKind::PedestalTable, f, PropPaint::White, {0.78, 0.78, 1.02});
			Add(f, {-20, -18, 77}, {-12, -10, 87}, Surface::White);
			AddDiningChair(Place(f, {75, 0, 0}, Pi), PropPaint::Wood);
			if (Luck({f.Origin.x, f.Origin.y, 0}, 2) < 0.6)
			{
				Add(f, {5, 60, 0}, {40, 78, 28}, Surface::Fabric); // a dropped bag
				DressAs(Blocks.size() - 1, PropKind::Bag, Place(f, {22, 69, 0}), PropPaint::Navy, {0.67, 0.7, 1});
			}
		}
	}
}

/** Debris where a tower came down. */
inline void CityLayout::StrewRubble()
{
	Random luck(77);
	for (const Footprint& area : Plan.Fallen)
	{
		Vec3 low{1e30, 1e30, 0}, high{-1e30, -1e30, 0};
		for (const Vec3& at : area)
		{
			low = {std::min(low.x, at.x), std::min(low.y, at.y), 0};
			high = {std::max(high.x, at.x), std::max(high.y, at.y), 0};
		}
		for (int n = 0; n < 90; ++n)
		{
			const Vec3 at{luck.Range(low.x, high.x), luck.Range(low.y, high.y), 0};
			const double size = luck.Range(25, 150), yaw = luck.Range(0, Pi), pitch = luck.Range(-0.6, 0.6);
			if (!Plan.InWreckage(at) || std::any_of(Plan.Kept.begin(), Plan.Kept.end(), [&](const Footprint& way) { return Inside(way, at); }))
			{
				continue;
			}
			const double ground = Plan.HeightAt(at);
			Frame chunk;
			chunk.X = {std::cos(yaw) * std::cos(pitch), std::sin(yaw) * std::cos(pitch), std::sin(pitch)};
			chunk.Y = {-std::sin(yaw), std::cos(yaw), 0};
			chunk.Z = Cross(chunk.X, chunk.Y);
			chunk.Origin = {at.x, at.y, ground + 2.0 + size * 0.2};
			Add(chunk, {-size, -size * 0.7, -size * 0.3}, {size, size * 0.7, size * 0.3}, Surface::Rubble);
			const double strewn = 0.7 + size * 0.011; // it broke once more when it came down
			Props.push_back({PropKind::Crumbs, PropPaint::Rubble, Place({}, {at.x, at.y, ground}, yaw), {strewn, strewn, 0.8 + size * 0.004}});
			if (n % 9 == 0)
			{
				AddFire({at.x, at.y, ground + 2.0 + size * 0.3}, 80);
			}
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

/** Everyone tried to leave at once. The cars stand in their lanes as they stopped, some on the crossings. */
inline void CityLayout::StopTraffic()
{
	Random luck(41);
	const auto free = [this](const Vec3& at)
	{
		return std::none_of(Blocks.begin(), Blocks.end(), [&](const Block& b)
		{
			return b.Box.Origin.z > -20 && b.Box.Origin.z < 300 && std::max(std::max(b.Half.x, b.Half.y), b.Half.z) < 200 && std::hypot(b.Box.Origin.x - at.x, b.Box.Origin.y - at.y) < 270;
		});
	};
	for (size_t n = 0; n < Plan.Streets.size(); ++n)
	{
		const StreetPlan::Street& street = Plan.Streets[n];
		const Frame f = street.Axes();
		const std::vector<double> lanes = street.Lanes();
		for (size_t lane = 0; lane < lanes.size(); ++lane)
		{
			const bool parked = lane == 0 || lane + 1 == lanes.size(), back = !street.OneWay && lanes[lane] < 0.0;
			for (double s = 250 + luck.Range(0, 400); s < street.Length() - 250;)
			{
				const double gap = parked ? luck.Range(60, 200) : luck.Range(90, 420), at = s, fate = luck.Unit(), slew = luck.Unit(), drift = luck.Range(-22, 22);
				const double turn = parked ? luck.Range(-0.03, 0.03) : slew < 0.12 ? luck.Range(-0.6, 0.6) : luck.Range(-0.07, 0.07);
				const bool missing = luck.Chance(1.0 - street.Traffic * (parked ? 0.7 : 0.88));
				s += 450 + gap;
				const Vec3 spot = f.ToWorld({at, lanes[lane], 0}), along = Plan.Last.ToLocal(spot);
				const bool onTheWay = std::fabs(along.y) < street.Half && along.x > -4300 && along.x < 1100; // BuildLastStretch sets these one by one
				const int other = static_cast<int>(n);
				const bool crossing = Plan.StreetAt(spot, parked ? 500 : 100, other) >= 0;
				if (missing || onTheWay || (crossing && (parked || slew > 0.3)) || Plan.InWreckage(spot, 200) || Plan.InTower(spot, 250) || !free(spot))
				{
					continue;
				}
				AddStoppedCar(Place(f, {at, lanes[lane] + drift, 0}, turn + (back ? Pi : 0.0)), parked ? 0.75 + 0.25 * fate : fate);
			}
		}
	}
}

/** The player's world ends a few steps into the streets that lead away. */
inline void CityLayout::CloseStreets()
{
	for (const StreetPlan::Street& street : Plan.Streets)
	{
		const Frame f = street.Axes();
		constexpr double Step = 10.0;
		for (double s = Step; s < street.Length(); s += Step)
		{
			if (Inside(Plan.Play, f.ToWorld({s - Step, 0, 0})) != Inside(Plan.Play, f.ToWorld({s, 0, 0})))
			{
				Block b;
				b.Box = Place(f, {s - Step * 0.5, 0, 400});
				b.Half = {20, street.Half, 414};
				b.Material = Surface::Concrete;
				Fences.push_back(b);
			}
		}
	}
}

/** From either door to the cafe at the far end: cars to go between, the last lamps, and then nothing more to get past. */
inline void CityLayout::BuildLastStretch()
{
	struct Stopped { double X, Y, Turn; Surface Body; bool Lit, Open; };
	static constexpr Stopped Cars[] = {
		{-2900, 565, 0.4, Surface::White, true, true}, {-3322, 257, -0.2, Surface::Steel, false, false}, {-2110, -215, 2.9, Surface::Fabric, false, true},
		{-1310, -235, 0.1, Surface::DarkConcrete, true, true}, {-890, 175, -0.4, Surface::Steel, false, false}};
	const Frame& street = Plan.Last;
	const auto free = [&](const Vec3& spot)
	{
		const Vec3 at = street.ToWorld(spot);
		return std::none_of(Blocks.begin(), Blocks.end(), [&](const Block& b)
		{
			return b.When != Moment::Before && b.Box.Origin.z > -20 && b.Box.Origin.z < 300 && std::hypot(b.Box.Origin.x - at.x, b.Box.Origin.y - at.y) < 250;
		});
	};
	for (const Stopped& c : Cars)
	{
		if (free({c.X, c.Y, 0}))
		{
			AddCar(Place(street, {c.X, c.Y, 0}, c.Turn), c.Body, c.Lit, c.Open);
		}
	}
	// A bus with its lights on and its doors open, and a delivery van: tall enough to stand behind.
	const Frame bus = Place(street, {-2500, 175, 0});
	const size_t busFrom = Blocks.size();
	Add(bus, {-560, -118, 32}, {560, 118, 120}, Surface::Fabric);
	Add(bus, {-556, -114, 120}, {556, 114, 236}, Surface::Glass);
	Add(bus, {-560, -118, 236}, {560, 118, 300}, Surface::White);
	for (int post = 0; post < 7; ++post)
	{
		const double x = -556 + post * 185.0;
		Add(bus, {x - 5, -119, 120}, {x + 5, -112, 236}, Surface::DarkConcrete);
		Add(bus, {x - 5, 112, 120}, {x + 5, 119, 236}, Surface::DarkConcrete);
	}
	for (const double x : {-400.0, 380.0})
	{
		Add(bus, {x - 48, -120, 0}, {x + 48, -86, 90}, Surface::Asphalt);
		Add(bus, {x - 48, 86, 0}, {x + 48, 120, 90}, Surface::Asphalt);
	}
	for (const double x : {-545.0, 545.0}) // its corners are wide enough to hide a face
	{
		Add(bus, {x - 13, -118, 120}, {x + 13, -86, 236}, Surface::White);
		Add(bus, {x - 13, 86, 120}, {x + 13, 118, 236}, Surface::White);
	}
	Add(bus, {-460, -13, 228}, {460, 13, 234}, Surface::Light); // wide enough to count as a lamp
	Add(bus, {558, -96, 60}, {562, -60, 80}, Surface::WarmLight);
	Add(bus, {558, 60, 60}, {562, 96, 80}, Surface::WarmLight);
	DressBus(busFrom, bus);
	const Frame van = Place(street, {-1690, 165, 0}, 0.1);
	const size_t vanFrom = Blocks.size();
	// Its side door is open and the light in the hold is on: whoever stands before it stands out.
	Add(van, {-240, -98, 30}, {130, 98, 62}, Surface::White);
	Add(van, {-240, -98, 216}, {130, 98, 232}, Surface::White);
	Add(van, {-240, 92, 62}, {130, 98, 216}, Surface::White);
	Add(van, {-240, -98, 62}, {-234, 92, 216}, Surface::White);
	Add(van, {124, -98, 62}, {130, 92, 216}, Surface::White);
	Add(van, {-234, -98, 62}, {-130, -92, 216}, Surface::White);
	Add(van, {50, -98, 62}, {124, -92, 216}, Surface::White);
	Add(van, {-232, -104, 62}, {-60, -100, 216}, Surface::White); // the door, slid back
	Add(van, {-80, -20, 210}, {40, 10, 216}, Surface::Light);
	for (const double side : {-1.0, 1.0})
	{
		Add(van, {234, side * 72 - 14, 70}, {237, side * 72 + 14, 88}, Surface::WarmLight);
	}
	Add(van, {130, -94, 30}, {235, 94, 112}, Surface::White);
	Add(van, {130, -90, 112}, {180, 90, 205}, Surface::Glass);
	for (const double x : {-150.0, 150.0})
	{
		Add(van, {x - 36, -100, 0}, {x + 36, 100, 70}, Surface::Asphalt);
	}
	const int metal = DressVehicle(vanFrom, van, PropKind::VanBody, PropPaint::White, PropKind::VanWindows);
	Show(metal, PropKind::VanTrim, van, PropPaint::White);
	ShowWheels(metal, van, {-150.0, 150.0}, 98, 33);
	LightTheLastPost();
}

/** One sees and shoots through it at the height of the windows; the seats end where the box below them does. */
inline void CityLayout::DressBus(size_t from, const Frame& bus)
{
	const int set = DressVehicle(from, bus, PropKind::BusBody, PropPaint::CarRed, PropKind::BusWindows);
	Show(set, PropKind::BusTrim, bus);
	Show(set, PropKind::BusSign, bus);
	Show(set, PropKind::BusCab, bus);
	for (int bay = 0; bay < 6; ++bay)
	{
		// The first and the last window are shorter, there the corners are round.
		const double a = std::max(-556 + bay * 185.0, -530.0), b = std::min(-371 + bay * 185.0, 530.0), x = (a + b) * 0.5, wide = (b - a) / 185.0;
		const bool door = bay == 3 || bay == 5;
		Show(set, PropKind::BusBay, Place(bus, {x, 0, 0}), PropPaint::White, {wide, 1, 1});
		Show(set, PropKind::BusBay, Place(bus, {x, 0, 0}, Pi), PropPaint::White, {wide, 1, 1});
		if (door)
		{
			const double left = bay == 5 ? 437.0 : x - 83.0, right = bay == 5 ? 527.0 : x + 83.0;
			Show(set, PropKind::BusDoor, Place(bus, {(left + right) * 0.5, 0, 0}), PropPaint::White, {(right - left) / 166.0, 1, 1});
		}
		for (const double at : {-44.0, 42.0})
		{
			if (!door)
			{
				Show(set, PropKind::BusSeats, Place(bus, {x + at, 0, 0}), PropPaint::Mustard);
			}
			if (bay < 5) // the driver has the last window to himself
			{
				Show(set, PropKind::BusSeats, Place(bus, {x - at, 0, 0}, Pi), PropPaint::Mustard);
			}
		}
	}
	ShowWheels(set, bus, {-400.0, 380.0}, 116, 46);
}

/**
 * Whoever stands guard in the street has to be found at a glance, and not because he shines: there is something lighter
 * behind him from wherever the player comes. In line with the street that is a lorry with its hold lit and a fire beside it,
 * across it the lit shops of the north row. Every lamp costs, so there are few, and each lights a pale thing.
 */
inline void CityLayout::LightTheLastPost()
{
	const Frame& street = Plan.Last;
	const double fronts = -Plan.Streets[static_cast<size_t>(Plan.StreetAt(street.Origin))].Half, pavement = StreetPlan::Pavement - StreetPlan::Ground;
	const Frame lorry = Place(street, {-690, -85, 0});
	const size_t from = Blocks.size();
	Add(lorry, {-310, -120, 70}, {130, 120, 100}, Surface::Steel);
	Add(lorry, {-310, -120, 100}, {130, -115, 326}, Surface::White);
	Add(lorry, {-310, 115, 100}, {130, 120, 326}, Surface::White);
	Add(lorry, {-310, -115, 320}, {130, 115, 326}, Surface::White);
	Add(lorry, {124, -115, 100}, {130, 115, 320}, Surface::White);
	Add(lorry, {138, -108, 48}, {310, 108, 242}, Surface::Steel);
	for (const double x : {-190.0, 222.0})
	{
		Add(lorry, {x - 42, -112, 0}, {x + 42, 112, 70}, Surface::Asphalt);
	}
	DressAs(from, PropKind::Lorry, lorry, PropPaint::CarBlue);
	Show(Blocks.back().Prop, PropKind::LorryCab, lorry, PropPaint::CarBlue);
	ShowWheels(Blocks.back().Prop, lorry, {-190.0, 222.0}, 112, 46);
	Add(lorry, {-200, -14, 312}, {-60, 14, 318}, Surface::Light);
	AddFire(street.ToWorld({-890, 175, 0}), 90);

	// What falls out of three shop windows. The lamps themselves hang inside, so nothing is seen here.
	const size_t shops = Blocks.size();
	for (const double x : {-1919.0, -469.0, 256.0})
	{
		Add(street, {x - 70, fronts + 30, pavement + 214}, {x + 70, fronts + 57, pavement + 219}, Surface::WarmLight);
	}
	Hide(shops);
	const Frame stop = OnWall(street, {-1370, fronts + 60, pavement}, street.Y * -1.0);
	const size_t shelter = Blocks.size();
	Add(stop, {-155, -125, 232}, {155, 5, 242}, Surface::Steel);
	for (const double x : {-150.0, -3.0, 144.0})
	{
		Add(stop, {x, -4, 0}, {x + 6, 2, 232}, Surface::Steel);
	}
	Add(stop, {-147, -3, 26}, {147, 1, 31}, Surface::Steel);
	Add(stop, {-147, -3, 206}, {147, 1, 211}, Surface::Steel);
	Add(stop, {140, -118, 20}, {154, -4, 34}, Surface::Steel); // around the poster
	Add(stop, {140, -118, 206}, {154, -4, 220}, Surface::Steel);
	Add(stop, {140, -118, 0}, {154, -110, 232}, Surface::Steel);
	Add(stop, {140, -12, 20}, {154, -4, 220}, Surface::Steel);
	Add(stop, {-125, -48, 42}, {90, -14, 47}, Surface::Wood);
	for (const double x : {-105.0, 65.0})
	{
		Add(stop, {x, -42, 0}, {x + 5, -20, 42}, Surface::Steel);
	}
	DressAs(shelter, PropKind::BusStop, stop);
	Add(stop, {-147, -2, 31}, {144, 0, 206}, Surface::Glass);
	Add(stop, {145, -110, 34}, {149, -12, 206}, Surface::Light);
	Add(stop, {-60, -76, 226}, {60, -48, 231}, Surface::Light);
}
}
