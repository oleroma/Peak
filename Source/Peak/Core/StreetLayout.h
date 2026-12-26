// The part of CityLayout that stands outdoors: ground, houses, pavements, lamps, traffic and what fell down between them.
// StreetPlan.h says where the streets run. CityLayout.h includes this file at its end.
//
// Boxes stop people, bullets and glances. What one sees of houses, cars and furniture are the models in Outdoors, Props, and
// the boxes that belong to them are not drawn.
#pragma once

#include "CityLayout.h"
#include "GroundDress.h"
#include "RubblePiles.h"
#include "StreetDress.h"
#include "StreetGround.h"
#include "StreetThings.h"
#include "TowerSkin.h"
#include "Vehicles.h"

#include <cstring>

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
	PileUp();
	DressStreets();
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
			// It was an ordinary evening until a few minutes ago, so most shops are open. The way ends between lit ones on the left,
			// where whoever stands there is seen against them, and shut ones on the right.
			const Vec3 along = Plan.Last.ToLocal(h.Lot.Foot.Origin);
			const bool ends = along.x > -3500 && along.x < 1500 && std::fabs(along.y) < 2000;
			h.Lot.LitShops = ends ? along.y < 0 : Luck(h.Lot.Foot.Origin, 6) < 0.62;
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
		const auto turnTo = [&](int next) { return Exact::Acos(Clamp(Dot(block.Along(row.Side), block.Along(next)), -1.0, 1.0)); };
		for (size_t n = 0; n < rows[r].size(); ++n)
		{
			const House& h = rows[r][n];
			const bool roundLeft = row.RoundLeft && n == 0, roundRight = row.RoundRight && n + 1 == rows[r].size();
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
				lot.TurnLeft = roundLeft ? turnTo(block.Before(row.Side)) : 0.0;
				lot.TurnRight = roundRight ? turnTo(block.After(row.Side)) : 0.0;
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
					if (pieces.size() == 1 && Inside(Plan.Play, foot.Origin, 10000.0))
					{
						// Bare walls: the back, and the sides above lower neighbours or where nobody has built.
						const StreetPlan::Piece& p = pieces.front();
						const auto roofOf = [&](size_t other) { return step > 0 ? low : rows[r][other].Lot.Height - 101.0; };
						// Of the houses farther off only what looks this way: moonlight on a wall without bricks shines out of a dark street.
						const bool near = Inside(Plan.Play, foot.Origin, 4000.0);
						const auto dress = [&](const Vec3& left, const Vec3& x, const Vec3& y, double wide, double above)
						{
							const Vec3 corner = wallLine.ToWorld(left);
							if (near || std::any_of(Plan.Play.begin(), Plan.Play.end(), [&](const Vec3& at) { return Dot(at - corner, y) > 0.0; }))
							{
								BuildSide({corner, x, y, wallLine.Z}, wide, above, low + deck, lot, Outdoor);
							}
						};
						const Vec3 &a = wallLine.X, &b = wallLine.Y;
						dress({p.To, -p.Depth, 0}, a * -1.0, b * -1.0, p.To - p.From, low);
						if (!roundLeft)
						{
							dress({p.From, -p.Depth, 0}, b, a * -1.0, p.Depth - back, n > 0 ? roofOf(n - 1) : low);
						}
						if (!roundRight)
						{
							dress({p.To, -back, 0}, b * -1.0, a, p.Depth - back, n + 1 < rows[r].size() ? roofOf(n + 1) : low);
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

/** A pavement with its kerb around every block: boxes to walk on, and over them the stones one sees. */
inline void CityLayout::BuildPavements()
{
	using P = StreetPlan;
	constexpr double Low = P::Ground - 10.0, Apart = 0.4; // faces nearer to each other than that flicker
	for (const P::CityBlock& block : Plan.Blocks)
	{
		for (int side = 0; side < block.Sides(); ++side)
		{
			if (block.StreetOf(side) < 0)
			{
				continue;
			}
			const bool bendsLeft = block.StreetOf(block.Before(side)) >= 0, bendsRight = block.StreetOf(block.After(side)) >= 0;
			const Frame f = block.Axes(side);
			const double wide = Plan.WalkOf(block, side), length = block.LengthOf(side);
			const Vec3 left = f.ToLocal(Plan.Pivot(block, side)), right = f.ToLocal(Plan.Pivot(block, block.After(side)));
			const double from = bendsLeft ? left.x : 0.0, to = bendsRight ? right.x : length;
			// Where two sides meet the pavements overlap, so neighbours never lie at the same height.
			const double top = -Apart * (side + 1 == block.Sides() ? 2 : side % 2);
			Add(f, {from, 0, Low - P::Pavement}, {to, wide, top}, Surface::Concrete);
			Add(f, {from, wide, Low - P::Pavement}, {to, wide + P::Kerb, top}, Surface::DarkConcrete);
			// Where a narrow pavement meets a wide one, neither reaches the corner of the house.
			if (bendsLeft && from > 1.0 && left.y > 1.0)
			{
				Add(f, {0, 0, Low - P::Pavement}, {from, left.y, -Apart * 5}, Surface::Concrete);
			}
			if (bendsRight && to < length - 1.0 && right.y > 1.0)
			{
				Add(f, {to, 0, Low - P::Pavement}, {length, right.y, -Apart * 5}, Surface::Concrete);
			}
			if (bendsLeft)
			{
				const Vec3 middle = Plan.Pivot(block, side), first = Outwards(block.Along(block.Before(side)));
				const double turn = Exact::Acos(Clamp(Dot(first, f.Y), -1.0, 1.0));
				const int parts = std::max(static_cast<int>(std::ceil(turn / (Pi / 8.0))), 1);
				for (int n = 0; n < parts; ++n)
				{
					const double angle = (n + 0.5) * turn / parts, half = P::Bend * Exact::Tan(turn / parts * 0.5), up = P::Pavement - Apart * (3 + n % 2);
					Frame g;
					g.Origin = {middle.x, middle.y, 0};
					g.X = RotateAround(first, {0, 0, 1}, -angle);
					g.Y = Cross({0, 0, 1}, g.X);
					Add(g, {0, -half, Low}, {P::Bend, half, up}, Surface::Concrete);
					Add(g, {P::Bend, -half * 1.05, Low}, {P::Bend + P::Kerb, half * 1.05, up}, Surface::DarkConcrete);
				}
			}
		}
	}
	LayPavements(Plan, Outdoor);
}

/** Lines between the lanes and crossings. Paint is half a centimetre thick here, or it flickers against the road. */
inline void CityLayout::PaintRoads()
{
	StreetGround(Plan, Outdoor).Paint();
}

/** The foot stands on the pavement, the arm reaches over the road along y. The tall ones light the wide streets. */
inline void CityLayout::AddStreetLamp(const Frame& foot, bool tall, bool lit)
{
	const double high = tall ? 860.0 : 561.0, reach = tall ? 215.0 : 115.0;
	const size_t from = Blocks.size();
	Add(foot, {-10, -10, 0}, {10, 10, high}, Surface::Steel);
	Add(foot, {-14, reach - 25, high - 17}, {14, reach + 25, high - 9}, lit ? Surface::WarmLight : Surface::Steel);
	Hide(from);
	Outdoor.push_back({tall ? "Street/LampCobraTall" : "Street/LampCobra", foot});
	if (lit)
	{
		Outdoor.push_back({tall ? "Street/LampCobraTall:Lamps" : "Street/LampCobra:Lamps", foot});
	}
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
				AddStreetLamp(foot, street.Half > 1050.0, onTheWay || Luck({foot.Origin.x, foot.Origin.y, 0}, 5) < 0.72);
			}
		}
	}
}

/** Signals, trees, hydrants and all the rest, with the boxes that stop people. */
inline void CityLayout::DressStreets()
{
	StreetDresser dresser(Plan, Outdoor);
	for (const Placed& p : Outdoor)
	{
		if (std::strncmp(p.Model, "Street/Lamp", 11) == 0)
		{
			dresser.Keep(p.At.Origin, 110);
		}
	}
	for (const StreetPlan::Cafe& cafe : Plan.Cafes)
	{
		for (int n = 0; n < cafe.Tables; ++n)
		{
			dresser.Keep(cafe.First.ToWorld({n * 260.0, 0, 0}), 200);
		}
	}
	const size_t from = Outdoor.size(), hidden = Blocks.size();
	dresser.Dress();
	DressCourt(Plan, Outdoor);
	EachSolid(Outdoor, from, [this](const Frame& at, const Vec3& low, const Vec3& high, Surface s) { Add(at, low, high, s); });
	EachLight(Outdoor, from, [this](const Vec3& at, const Placed& p)
	{
		if (std::strcmp(p.Model, "Street/CourtLight:Lamps") == 0) // the small ones at the way only glow
		{
			Add(Place({}, at), {-14, -14, -3}, {14, 14, 3}, Surface::WarmLight);
		}
	});
	Hide(hidden);
}

/** Tables outside a cafe, left in a hurry. */
inline void CityLayout::SetOutCafes()
{
	const size_t models = Outdoor.size();
	for (const StreetPlan::Cafe& cafe : Plan.Cafes)
	{
		for (int n = 0; n < cafe.Tables; ++n)
		{
			const Frame f = Place(cafe.First, {n * 260.0, 0, 0});
			GroundDress::Dice dice(f.Origin, 61);
			Outdoor.push_back({"Street/CafeTable", GroundDress::On(f, {0, 0, 0}, dice.Range(-0.3, 0.3)), {1, 1, 1}, {1, 1, 1}, dice.Next()});
			for (const double side : {0.0, Pi})
			{
				const bool fell = dice.Next() < 0.35;
				const double around = side + dice.Range(-0.25, 0.25), reach = dice.Range(72, 88) + (fell ? 20.0 : 0.0);
				// A chair looks to its +y, so to the table.
				const Frame chair = GroundDress::On(f, Vec3{Exact::Cos(around), Exact::Sin(around), 0} * reach, around + Pi * 0.5 + (fell ? dice.Range(-0.9, 0.9) : dice.Range(-0.3, 0.3)));
				Outdoor.push_back({fell ? "Street/CafeChairFallen" : "Street/CafeChair", chair, {1, 1, 1}, {1, 1, 1}, dice.Next()});
			}
			if (Luck({f.Origin.x, f.Origin.y, 0}, 2) < 0.6)
			{
				Add(f, {-18, 36, 0}, {17, 54, 28}, Surface::Fabric); // a dropped bag
				DressAs(Blocks.size() - 1, PropKind::Bag, Place(f, {-1, 45, 0}), PropPaint::Navy, {0.67, 0.7, 1});
			}
		}
	}
	const size_t hidden = Blocks.size();
	EachSolid(Outdoor, models, [this](const Frame& at, const Vec3& low, const Vec3& high, Surface s) { Add(at, low, high, s); });
	Hide(hidden);
}

/** The outsides of the three towers, over the walls that CityLayout built. Doors and piers bring boxes of their own, and their lamps burn. */
inline void CityLayout::CoverTowers()
{
	const size_t models = Outdoor.size(), boxes = Blocks.size();
	DressTowers(Walls, Decks, Outdoor);
	EachSolid(Outdoor, models, [this](const Frame& at, const Vec3& low, const Vec3& high, Surface s) { Add(at, low, high, s); });
	Hide(boxes);
	EachLight(Outdoor, models, [this](const Vec3& lens, const Placed& p)
	{
		if (lens.z < 400.0) // the line of light over the hall only glows
		{
			Add({lens, p.At.X, p.At.Y, p.At.Z}, {-14, -14, -1}, {14, 14, 1}, Surface::WarmLight);
		}
	});
}

/** Debris where a tower came down, for plans without a wreck of their own: PileUp has far more. */
inline void CityLayout::StrewRubble()
{
	if (!Plan.Wrecks.empty())
	{
		return;
	}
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
			chunk.X = {Exact::Cos(yaw) * Exact::Cos(pitch), Exact::Sin(yaw) * Exact::Cos(pitch), Exact::Sin(pitch)};
			chunk.Y = {-Exact::Sin(yaw), Exact::Cos(yaw), 0};
			chunk.Z = Cross(chunk.X, chunk.Y);
			chunk.Origin = {at.x, at.y, ground + 2.0 + size * 0.2};
			const Vec3 half{size, size * 0.7, size * 0.3};
			const size_t from = Blocks.size();
			Add(chunk, half * -1.0, half, Surface::Rubble);
			Hide(from);
			Fill(chunk, half, 1000u + static_cast<unsigned>(n), Outdoor);
			const double strewn = 0.7 + size * 0.011; // it broke once more when it came down
			Outdoor.push_back({n % 3 ? "Street/RubbleCrumbsA" : "Street/RubbleCrumbsB", Place({}, {at.x, at.y, ground}, yaw), {strewn, strewn, strewn}});
			if (n % 9 == 0)
			{
				AddFire({at.x, at.y, ground + 2.0 + size * 0.3}, 80);
			}
		}
	}
}

/** The heaps of the plan, and what flew away from them. Boxes stop people and bullets where rubble is seen. */
inline void CityLayout::PileUp()
{
	RubbleSite site;
	site.Ground = [this](const Vec3& at) { return Plan.HeightAt(at); };
	site.Room = [this](const Vec3& at)
	{
		const auto within = [&](const Footprint& shape) { return Inside(shape, at); };
		const auto stands = [&](const Footprint& base) // the tower that fell does not
		{
			return within(base) && std::none_of(Plan.Wrecks.begin(), Plan.Wrecks.end(), [&](const StreetPlan::Wreck& wreck) { return Inside(base, wreck.Foot.Origin); });
		};
		if (std::none_of(Plan.Fallen.begin(), Plan.Fallen.end(), within) || !Plan.IsOpen(at) || std::any_of(Plan.Towers.begin(), Plan.Towers.end(), stands))
		{
			return 0.0;
		}
		return std::any_of(Plan.Kept.begin(), Plan.Kept.end(), within) ? 16.0 : 1e9; // one can walk over crumbs
	};
	RubbleBoxes boxes;
	unsigned seed = 300;
	for (const StreetPlan::Wreck& wreck : Plan.Wrecks)
	{
		Wreckage(wreck.Foot, wreck.Half, wreck.Way, wreck.Reach, ++seed, Outdoor, site, &boxes);
	}
	for (const StreetPlan::Heap& heap : Plan.Heaps)
	{
		Pile(Place({}, heap.At, Luck(heap.At) * Pi), heap.Width, heap.Height, ++seed, Outdoor, site, &boxes);
	}
	const size_t from = Blocks.size();
	for (const RubbleBox& box : boxes)
	{
		Add(box.At, box.Half * -1.0, box.Half, Surface::Rubble);
	}
	Hide(from);
	// It burns in a few places, not near each other.
	std::vector<Vec3> burning;
	for (const RubbleBox& box : boxes)
	{
		const Vec3 top = box.At.ToWorld({0, 0, box.Half.z});
		if (box.Half.x > 40.0 && box.Half.y > 40.0 && Luck(top) < 0.2 && std::none_of(burning.begin(), burning.end(), [&](const Vec3& other) { return Length(other - top) < 900.0; }))
		{
			AddFire(top, 80);
			burning.push_back(top);
		}
	}
}

/** A vehicle from Vehicles.h. Its boxes stop people and bullets, its lamps light the road. Far off only the lamps matter, and what burns
 *  needs something under the flames. */
inline void CityLayout::AddVehicle(const VehicleSpec& v, const Frame& at, bool open, bool lit, double paint)
{
	const size_t from = Blocks.size();
	if (!v.Lamps || Inside(Plan.Play, at.Origin, 2000.0))
	{
		EachVehicleBox(v, at, open, [this](const Frame& f, const Vec3& half, Surface s, bool) { Add(f, half * -1.0, half, s); });
	}
	for (const double side : {-1.0, 1.0})
	{
		const Vec3 front{v.HeadLamp.x, v.HeadLamp.y * side, v.HeadLamp.z}, back{v.TailLamp.x, v.TailLamp.y * side, v.TailLamp.z};
		if (lit)
		{
			Add(at, front - Vec3{1.5, 16, 7}, front + Vec3{1.5, 16, 7}, Surface::WarmLight);
			Add(at, back - Vec3{1.5, 16, 6}, back + Vec3{1.5, 16, 6}, Surface::Ember);
		}
	}
	Hide(from);
	PlaceVehicle(v, at, Vehicles::Paint(paint), open, Outdoor, lit);
}

/** One car of the jam. Fate says what became of it: burnt, left with the lamps on and a door open, or just left. What the tower hit is crushed. */
inline void CityLayout::AddStoppedCar(const Frame& at, double fate, bool parked)
{
	const double kind = Luck(at.Origin, 9), paint = Luck(at.Origin, 8), hit = Luck(at.Origin, 10);
	const auto near = [&](double reach) { return Plan.InWreckage(at.Origin, reach); };
	const bool burns = fate < (near(2500) ? 0.12 : 0.05), open = !burns && fate < 0.3, lit = !burns && fate < 0.72;
	if (!Plan.Heaps.empty() && !burns && hit < (near(500) ? 1.0 : near(1300) ? 0.6 : near(2600) ? 0.15 : 0.0))
	{
		static const VehicleSpec* const Under[] = {&Vehicles::WreckCrushed, &Vehicles::WreckTaxiCrushed, &Vehicles::WreckRoofIn, &Vehicles::WreckTaxiSide, &Vehicles::WreckOnRoof, &Vehicles::WreckRoofIn};
		static const VehicleSpec* const Beside[] = {&Vehicles::WreckRoofIn, &Vehicles::WreckTaxiSide, &Vehicles::WreckBonnetUp, &Vehicles::WreckBonnetUp};
		const VehicleSpec& v = near(500) ? *Under[static_cast<size_t>(kind * 6.0)] : *Beside[static_cast<size_t>(kind * 4.0)];
		AddVehicle(v, at, false, v.Lamps && hit < 0.3, paint);
		return;
	}
	if (burns)
	{
		AddVehicle(*Vehicles::Burnt[static_cast<size_t>(kind * 2.6)], at, false, false, 0);
		AddFire(at.Origin + Vec3{0, 0, 90}, 90, true); // out of the seats
		return;
	}
	static const VehicleSpec* const Usual[] = {&Vehicles::CarSaloon, &Vehicles::CarHatchback, &Vehicles::CarSuv, &Vehicles::CarSaloon, &Vehicles::CarEstate, &Vehicles::CarPickup, &Vehicles::CarHatchback, &Vehicles::CarSuv};
	const VehicleSpec& v = kind < (parked ? 0.04 : 0.30) ? Vehicles::CarTaxi : kind > (parked ? 0.88 : 0.90) ? Vehicles::DeliveryVan : !parked && kind > 0.86 ? Vehicles::CarPolice : *Usual[static_cast<size_t>(Luck(at.Origin, 11) * 8.0)];
	AddVehicle(v, at, open, lit, paint);
}

/** Everyone tried to leave at once. The cars stand in their lanes as they stopped, some on the crossings. */
inline void CityLayout::StopTraffic()
{
	Random luck(41);
	const auto free = [this](const Vec3& at)
	{
		return std::none_of(Blocks.begin(), Blocks.end(), [&](const Block& b)
		{
			return b.Box.Origin.z > -20 && b.Box.Origin.z < 300 && std::max(std::max(b.Half.x, b.Half.y), b.Half.z) < 200 && Exact::Hypot(b.Box.Origin.x - at.x, b.Box.Origin.y - at.y) < 270;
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
				if (missing || onTheWay || (crossing && (parked || slew > 0.3)) || Plan.InWreckage(spot, Plan.Heaps.empty() ? 200.0 : -120.0) || Plan.InTower(spot, 250) || !free(spot))
				{
					continue;
				}
				AddStoppedCar(Place(f, {at, lanes[lane] + drift, 0}, turn + (back ? Pi : 0.0)), parked ? 0.75 + 0.25 * fate : fate, parked);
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
	struct Stopped { double X, Y, Turn; const VehicleSpec& Kind; bool Lit, Open; double Paint; };
	static const Stopped Cars[] = {
		{-2900, 565, 0.4, Vehicles::CarSaloon, true, true, 0.1}, {-3322, 257, -0.2, Vehicles::CarSuv, false, false, 0.4}, {-2110, -215, 2.9, Vehicles::CarEstate, false, true, 0.6},
		{-1310, -235, 0.1, Vehicles::CarHatchback, true, true, 0.8}, {-890, 92, 0.06, Vehicles::WreckBurntSaloon, false, false, 0.0}};
	const Frame& street = Plan.Last;
	const auto free = [&](const Vec3& spot)
	{
		const Vec3 at = street.ToWorld(spot);
		return std::none_of(Blocks.begin(), Blocks.end(), [&](const Block& b)
		{
			return b.When != Moment::Before && b.Box.Origin.z > -20 && b.Box.Origin.z < 300 && Exact::Hypot(b.Box.Origin.x - at.x, b.Box.Origin.y - at.y) < 250;
		});
	};
	for (const Stopped& c : Cars)
	{
		if (free({c.X, c.Y, 0}))
		{
			AddVehicle(c.Kind, Place(street, {c.X, c.Y, 0}, c.Turn), c.Open, c.Lit, c.Paint);
		}
	}
	// A bus with its lights on, and a delivery van with its hold open and lit: tall enough to stand behind.
	AddVehicle(Vehicles::CityBus, Place(street, {-2500, 175, 0}), false, true, 0);
	AddVehicle(Vehicles::DeliveryVan, Place(street, {-1640, 165, 0}, 0.1), false, true, 0); // 0 is white, and whoever stands before it stands out
	LightTheLastPost();
	StreetGround(Plan, Outdoor).Litter(Blocks);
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
	AddVehicle(Vehicles::BoxLorry, Place(street, {-690, -85, 0}), false, true, 0);
	AddFire(street.ToWorld({-925, 110, 90}), 110, true);

	// What falls out of three shop windows. The lamps themselves hang inside, so nothing is seen here.
	const size_t shops = Blocks.size();
	for (const double x : {-1919.0, -469.0, 256.0})
	{
		Add(street, {x - 70, fronts + 30, pavement + 214}, {x + 70, fronts + 57, pavement + 219}, Surface::WarmLight);
	}
	Hide(shops);
	const Frame stop = OnWall(street, {-1370, fronts + 60, pavement}, {0, 1, 0});
	const size_t shelter = Blocks.size(), from = Outdoor.size();
	for (const char* part : {"Street/BusShelter", "Street/BusShelter:Windows", "Street/BusShelter:Lamps"})
	{
		Outdoor.push_back({part, stop});
	}
	EachSolid(Outdoor, from, [this](const Frame& at, const Vec3& low, const Vec3& high, Surface s) { Add(at, low, high, s); });
	Hide(shelter);
}
}
