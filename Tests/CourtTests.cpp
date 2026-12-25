// The court in front of the tower with two wings: a free way from its door to the street, room to look up along the walls, cover on
// both sides, and nothing that stands in the wreck or in something else.
#include <cstring>
#include <string>

#include "Check.h"
#include "StreetThings.h"

using namespace PeakCore;

namespace
{
struct Body
{
	Frame At;
	Vec3 Low, High;
	const char* Model;
	size_t Piece;

	Vec3 Corner(int n) const { return At.ToWorld({n & 1 ? High.x : Low.x, n & 2 ? High.y : Low.y, n & 4 ? High.z : Low.z}); }
	double Top() const
	{
		double top = -1e30;
		for (int n = 0; n < 8; ++n)
		{
			top = std::max(top, Corner(n).z);
		}
		return top;
	}
};

bool Is(const char* model, const char* kind) { return std::strstr(model, kind) != nullptr; }

std::vector<Body> BodiesOf(const PlacedList& list)
{
	std::vector<Body> bodies;
	for (size_t i = 0; i < list.size(); ++i)
	{
		const PlacedList one{list[i]};
		EachSolid(one, 0, [&](const Frame& at, const Vec3& low, const Vec3& high, Surface) { bodies.push_back({at, low, high, list[i].Model, i}); });
	}
	return bodies;
}

/** How far two boxes are apart, or below zero how deep one is in the other, along the axis that parts them best. */
double Gap(const Body& a, const Body& b)
{
	double best = -1e30;
	for (const Vec3& axis : {a.At.X, a.At.Y, a.At.Z, b.At.X, b.At.Y, b.At.Z})
	{
		double la = 1e30, ha = -1e30, lb = 1e30, hb = -1e30;
		for (int n = 0; n < 8; ++n)
		{
			const double p = Dot(a.Corner(n), axis), q = Dot(b.Corner(n), axis);
			la = std::min(la, p), ha = std::max(ha, p), lb = std::min(lb, q), hb = std::max(hb, q);
		}
		best = std::max(best, std::max(lb - ha, la - hb));
	}
	return best;
}

void Dress()
{
	const StreetPlan plan = StreetPlan::TheCorner();
	Court court;
	EXPECT(Court::Find(plan, court));
	EXPECT_NEAR(court.Door.Origin.x, -5000.0, 0.01);
	EXPECT_NEAR(court.Door.Origin.y, -200.0, 0.01);
	EXPECT_NEAR(Dot(court.Door.X, Normalized(Vec3{1, 1, 0})), 1.0, 1e-9); // to the south-east

	PlacedList list;
	DressCourt(plan, list);
	const std::vector<Body> bodies = BodiesOf(list);
	EXPECT(list.size() > 100 && bodies.size() > 50);

	bool known = true, upright = true;
	for (const Placed& piece : list)
	{
		const std::string_view model = piece.Model;
		const auto rows = SpecsOf(model.substr(0, model.find(':')));
		known &= rows.first != rows.second;
		upright &= Length(Cross(piece.At.X, piece.At.Y) - piece.At.Z) < 1e-6 && piece.At.Z.z > 0.8;
	}
	EXPECT(known);   // every model has its rows in the table
	EXPECT(upright); // left-handed like the game, and only bollards lean

	const double length = Length(Vec3{court.Wide, court.Deep, 0});
	bool wayFree = true, stripsFree = true, inside = true, clear = true, low = true;
	for (const Body& body : bodies)
	{
		for (int n = 0; n < 8; ++n)
		{
			const Vec3 corner = body.Corner(n), way = court.Door.ToLocal(corner), at = court.Left.ToLocal(corner);
			if (way.x < length && std::fabs(way.y) < Court::Way)
			{
				wayFree = false;
				std::printf("  %s reaches into the way: %.0f %.0f\n", body.Model, way.x, way.y);
			}
			if (at.x < Court::Strip || at.y < Court::Strip)
			{
				stripsFree = false;
				std::printf("  %s stands at the wing: %.0f %.0f\n", body.Model, at.x, at.y);
			}
			if (at.x > court.Wide + 4.0 || at.y > court.Deep + 4.0)
			{
				inside = false;
				std::printf("  %s stands on the pavement: %.0f %.0f\n", body.Model, at.x, at.y);
			}
			clear &= !plan.InWreckage(corner);
		}
		const double top = body.Top() - StreetPlan::Pavement;
		if (top > 111.0 && !Is(body.Model, "Tree") && !Is(body.Model, "CourtLight") && !Is(body.Model, "Sculpture") && !Is(body.Model, "Flagpole") && !Is(body.Model, "Umbrella"))
		{
			low = false;
			std::printf("  %s is %.0f high\n", body.Model, top);
		}
	}
	EXPECT(wayFree);    // four metres from the door to the street
	EXPECT(stripsFree); // three metres along both wings
	EXPECT(inside);
	EXPECT(clear);
	EXPECT(low);        // one looks over everything but trunks, light columns and the sculpture

	// Nothing stands in something else, but for what belongs together: the sculpture on its platform, a tree in its bed.
	int crossed = 0;
	for (size_t i = 0; i < bodies.size(); ++i)
	{
		for (size_t k = i + 1; k < bodies.size(); ++k)
		{
			const Body &a = bodies[i], &b = bodies[k];
			const bool together = a.Piece == b.Piece || (Is(a.Model, "CourtBedTree") && Is(b.Model, "/Tree"));
			if (!together && Gap(a, b) < 0.0)
			{
				++crossed;
				std::printf("  %s and %s share %.0f cm\n", a.Model, b.Model, -Gap(a, b));
			}
		}
	}
	EXPECT(crossed == 0);

	// Who walks to the street is never far from something to crouch behind, and at both sides something stops a bullet.
	double farthest = 0.0;
	int high = 0;
	for (double x = 900.0; x < length - 500.0; x += 50.0)
	{
		const Vec3 self = court.Door.ToWorld({x, 0, 0});
		double nearest = 1e30;
		for (const Body& body : bodies)
		{
			if (body.Top() - StreetPlan::Pavement < 40.0 || body.High.x - body.Low.x < 60.0)
			{
				continue;
			}
			const Vec3 p = body.At.ToLocal(self);
			nearest = std::min(nearest, std::hypot(std::max({body.Low.x - p.x, 0.0, p.x - body.High.x}), std::max({body.Low.y - p.y, 0.0, p.y - body.High.y})));
		}
		farthest = std::max(farthest, nearest);
	}
	for (const Body& body : bodies)
	{
		high += body.Top() - StreetPlan::Pavement > 90.0 && body.High.x - body.Low.x > 200.0 && body.High.y - body.Low.y < 60.0;
	}
	EXPECT(farthest < 400.0);
	EXPECT(high >= 3);

	int lamps = 0;
	EachLight(list, 0, [&](const Vec3& at, const Placed& piece)
	{
		lamps += Is(piece.Model, "CourtLight") && at.z > 300.0 ? 1 : 0;
	});
	EXPECT(lamps >= 4);
	EXPECT(lamps == std::count_if(list.begin(), list.end(), [](const Placed& p) { return std::strcmp(p.Model, "Street/CourtLight") == 0; })); // what stands burns
}

/** What the wreck does to a place depends on how near it is. */
void Wrecked()
{
	const StreetPlan plan = StreetPlan::TheCorner();
	PlacedList list;
	DressCourt(plan, list);
	EXPECT(std::any_of(list.begin(), list.end(), [](const Placed& p) { return Is(p.Model, "CourtWallBroken"); }));
	EXPECT(std::any_of(list.begin(), list.end(), [](const Placed& p) { return Is(p.Model, "CourtLightFallen"); }));
	EXPECT(Court::Hit(plan, {-1000, 0, 0}) > 1.0);
	EXPECT(Court::Hit(plan, {-2600, 0, 0}) > 0.6);
	EXPECT(Court::Hit(plan, {-4700, 1900, 0}) == 0.0);

	StreetPlan moved = plan;
	for (Vec3& p : moved.Fallen[0])
	{
		p.x -= 1500.0; // over the court
	}
	PlacedList less;
	DressCourt(moved, less);
	EXPECT(less.size() + 20 < list.size());
	EXPECT(std::none_of(less.begin(), less.end(), [&](const Placed& p) { return moved.InWreckage(p.At.Origin); }));
}

/** A plan without such a tower has no court. */
void None()
{
	PlacedList list;
	DressCourt(StreetPlan::InARow(-3130, 4390, 1000), list);
	EXPECT(list.empty());
}

/** The table is sorted, or a model is not found. */
void Table()
{
	bool sorted = true, sane = true;
	for (const ThingSpec* row = std::begin(StreetThingTable); row != std::end(StreetThingTable); ++row)
	{
		sorted &= row == std::begin(StreetThingTable) || std::strcmp((row - 1)->Model, row->Model) <= 0;
		sane &= row->Low.x < row->High.x && row->Low.y < row->High.y && row->Low.z < row->High.z;
	}
	EXPECT(sorted);
	EXPECT(sane);
	EXPECT(SpecsOf("Street/NoSuchThing").first == SpecsOf("Street/NoSuchThing").second);
	EXPECT(SpecsOf("Street/CourtStage").second - SpecsOf("Street/CourtStage").first == 3);
}
}

int main()
{
	Table();
	Dress();
	Wrecked();
	None();
	return Report();
}
