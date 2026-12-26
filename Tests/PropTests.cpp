// The generated furniture, cars and trims: closed, lit from the right side, light enough, as large as the boxes that
// stop people and bullets, and placed without moving any of these boxes.
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <vector>

#include "Check.h"
#include "CityLayout.h"
#include "PropRig.h"
#include "ShapeHash.h"

using namespace PeakCore;

namespace
{
constexpr int KindCount = static_cast<int>(PropKind::Count);
bool IsCar(PropKind kind) { return kind <= PropKind::BurntCar; }

struct Extent
{
	Vec3 Low{1e9, 1e9, 1e9}, High{-1e9, -1e9, -1e9};

	void Take(const Vec3& p)
	{
		Low = {std::min(Low.x, p.x), std::min(Low.y, p.y), std::min(Low.z, p.z)};
		High = {std::max(High.x, p.x), std::max(High.y, p.y), std::max(High.z, p.z)};
	}
	Vec3 Size() const { return High - Low; }
};

/** Everything that would show as a hole, a black face or a missing piece. */
bool CheckMesh(const ShapeMesh& mesh, Extent& extent)
{
	bool sound = true, lit = true;
	std::vector<int> joined(mesh.Vertices.size()); // which corners touch, to look at each part on its own
	std::vector<int> spot(mesh.Vertices.size());
	std::map<std::tuple<long, long, long>, int> corners;
	for (size_t i = 0; i < mesh.Vertices.size(); ++i)
	{
		const Vec3 &p = mesh.Vertices[i].At, &n = mesh.Vertices[i].Normal;
		sound = sound && std::isfinite(p.x + p.y + p.z) && std::fabs(Length(n) - 1.0) < 1e-6;
		extent.Take(p);
		const auto key = std::make_tuple(std::lround(p.x * 1e4), std::lround(p.y * 1e4), std::lround(p.z * 1e4));
		spot[i] = corners.emplace(key, static_cast<int>(corners.size())).first->second;
		joined[i] = static_cast<int>(i);
	}
	const auto root = [&](int i)
	{
		while (joined[static_cast<size_t>(i)] != i)
		{
			i = joined[static_cast<size_t>(i)];
		}
		return i;
	};
	std::map<std::pair<int, int>, int> edges;
	std::vector<double> volumes(corners.size(), 0.0);
	for (const bool measure : {false, true}) // first which corners belong together, then how much they enclose
	{
		for (const ShapeSection& section : mesh.Sections)
		{
			sound = sound && section.Slot >= 0 && section.Slot < static_cast<int>(PropFinish::Count) && !section.Indices.empty();
			for (size_t t = 0; t + 2 < section.Indices.size(); t += 3)
			{
				const int at[3] = {section.Indices[t], section.Indices[t + 1], section.Indices[t + 2]};
				int spots[3] = {};
				Vec3 p[3];
				for (int c = 0; c < 3; ++c)
				{
					spots[c] = spot[static_cast<size_t>(at[c])];
					p[c] = mesh.Vertices[static_cast<size_t>(at[c])].At;
				}
				if (measure)
				{
					volumes[static_cast<size_t>(root(spots[0]))] += Dot(p[0], Cross(p[1], p[2]));
					continue;
				}
				const Vec3 face = Normalized(Cross(p[1] - p[0], p[2] - p[0]));
				for (int c = 0; c < 3; ++c)
				{
					lit = lit && Dot(mesh.Vertices[static_cast<size_t>(at[c])].Normal, face) > 0.0;
					++edges[{spots[c], spots[(c + 1) % 3]}];
					joined[static_cast<size_t>(root(spots[c]))] = root(spots[0]);
				}
			}
		}
	}
	int open = 0, inverted = 0;
	for (const auto& [edge, count] : edges)
	{
		const auto back = edges.find({edge.second, edge.first});
		open += back == edges.end() || back->second != count ? 1 : 0;
	}
	for (const double volume : volumes)
	{
		inverted += volume < 0.0 ? 1 : 0;
	}
	if (!sound || !lit || open > 0 || inverted > 0)
	{
		std::printf("  sound %d, lit %d, open edges %d, parts inside out %d\n", sound, lit, open, inverted);
	}
	return sound && lit && open == 0 && inverted == 0;
}

int Near[KindCount], Far[KindCount];
Extent Extents[KindCount];

void TestModels()
{
	for (int k = 0; k < KindCount; ++k)
	{
		const PropKind kind = static_cast<PropKind>(k);
		const ShapeMesh fine = MakePropModel(kind, true), simple = MakePropModel(kind, false);
		Extent plain;
		const bool whole = CheckMesh(fine, Extents[k]) && CheckMesh(simple, plain);
		Near[k] = fine.Triangles();
		Far[k] = simple.Triangles();
		const bool light = Near[k] > 0 && Far[k] > 0 && Far[k] <= Near[k] && Near[k] <= (IsCar(kind) ? 5300 : 2200) && Far[k] <= 1050;
		// Who steps back must not see the thing shrink.
		const Vec3 lost = Extents[k].Size() - plain.Size();
		const Vec3 size = Extents[k].Size();
		const double slack = std::max({3.0, size.x * 0.12, size.y * 0.12, size.z * 0.12});
		const bool same = std::max({std::fabs(lost.x), std::fabs(lost.y), std::fabs(lost.z)}) <= slack;
		// The simple level may leave a finish out, never add one the near level lacks.
		bool known = true;
		for (const ShapeSection& section : simple.Sections)
		{
			known = known && std::any_of(fine.Sections.begin(), fine.Sections.end(), [&](const ShapeSection& s) { return s.Slot == section.Slot; });
		}
		if (!whole || !light || !same || !known)
		{
			std::printf("  model %d: %d near, %d far, %.1f %.1f %.1f smaller from afar\n", k, Near[k], Far[k], lost.x, lost.y, lost.z);
		}
		EXPECT(whole);
		EXPECT(light);
		EXPECT(same);
		EXPECT(known);
		EXPECT(PropSight(kind) >= 1000.0);
	}
	// As large as the real thing.
	const Vec3 car = Extents[static_cast<int>(PropKind::Sedan)].Size();
	EXPECT(car.x > 430 && car.x < 470 && car.y > 170 && car.y < 205 && car.z > 135 && car.z < 160);
	const Vec3 chair = Extents[static_cast<int>(PropKind::DiningChair)].Size();
	EXPECT(chair.x > 35 && chair.x < 60 && chair.z > 75 && chair.z < 110);
}

/** Order, places and materials of all boxes in one number. */
uint64_t Fingerprint(const CityLayout& city)
{
	uint64_t hash = 1469598103934665603ull;
	const auto mix = [&hash](double v)
	{
		hash = (hash ^ static_cast<uint64_t>(std::llround(v * 100.0))) * 1099511628211ull;
	};
	for (const Block& b : city.Blocks)
	{
		for (const double v : {b.Box.Origin.x, b.Box.Origin.y, b.Box.Origin.z, b.Half.x, b.Half.y, b.Half.z, static_cast<double>(b.Material), static_cast<double>(b.When)})
		{
			mix(v);
		}
	}
	return hash;
}

/** The box that a model fills, as Assets/manifest/props.json says. */
bool ManifestBox(const std::string& text, const std::string& asset, Extent& box)
{
	const size_t entry = text.find("\"" + asset + "\"");
	size_t at = entry == std::string::npos ? entry : text.find("\"box_cm\"", entry);
	double value[6];
	for (double& v : value)
	{
		at = at == std::string::npos ? at : text.find_first_of("-0123456789", at);
		if (at == std::string::npos)
		{
			return false;
		}
		size_t used = 0;
		v = std::stod(text.substr(at, 24), &used);
		at += used;
	}
	box.Take({value[0], value[1], value[2]});
	box.Take({value[3], value[4], value[5]});
	return true;
}

std::string PropsManifest()
{
	std::ifstream file(std::filesystem::path(__FILE__).parent_path() / "../Assets/manifest/props.json");
	return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

void TestPlacement(const CityLayout& city)
{
	std::unordered_map<int, Extent> boxes, models;
	for (const Block& b : city.Blocks)
	{
		if (b.Prop < 0)
		{
			continue;
		}
		for (int c = 0; c < 8; ++c)
		{
			boxes[b.Prop].Take(b.Box.ToWorld({c & 1 ? b.Half.x : -b.Half.x, c & 2 ? b.Half.y : -b.Half.y, c & 4 ? b.Half.z : -b.Half.z}));
		}
	}
	bool numbers = true;
	for (const PropPlace& p : city.Props)
	{
		numbers = numbers && std::isfinite(p.At.Origin.x + p.At.Origin.y + p.At.Origin.z) && std::min({p.Scale.x, p.Scale.y, p.Scale.z}) > 0.0 && p.Kind < PropKind::Count && p.Paint < PropPaint::Count;
		numbers = numbers && std::fabs(Dot(Cross(p.At.X, p.At.Y), p.At.Z) - 1.0) < 1e-6; // Unreal would turn a mirrored one inside out
		if (p.Set < 0)
		{
			continue;
		}
		const Extent& e = Extents[static_cast<size_t>(p.Kind)];
		for (int c = 0; c < 8; ++c)
		{
			const Vec3 corner{c & 1 ? e.High.x : e.Low.x, c & 2 ? e.High.y : e.Low.y, c & 4 ? e.High.z : e.Low.z};
			models[p.Set].Take(p.At.ToWorld({corner.x * p.Scale.x, corner.y * p.Scale.y, corner.z * p.Scale.z}));
		}
	}
	EXPECT(numbers);
	// Furnished rooms draw their own models: a set belongs to one of those when its boxes lie inside it.
	const std::string outside = PropsManifest(); // a few of them are older than the kit
	std::vector<Extent> decor;
	for (const Placed& p : city.Decor)
	{
		Extent whole;
		if (const DecorModel* model = FindDecor(p.Model))
		{
			whole = {model->Low, model->High};
		}
		else if (!ManifestBox(outside, p.Model, whole))
		{
			continue;
		}
		decor.emplace_back();
		for (int c = 0; c < 8; ++c)
		{
			const Vec3 corner{c & 1 ? whole.High.x : whole.Low.x, c & 2 ? whole.High.y : whole.Low.y, c & 4 ? whole.High.z : whole.Low.z};
			decor.back().Take(p.At.ToWorld({corner.x * p.Scale.x, corner.y * p.Scale.y, corner.z * p.Scale.z}));
		}
	}
	const auto furnished = [&decor](const Extent& box)
	{
		return std::any_of(decor.begin(), decor.end(), [&box](const Extent& d)
		{
			constexpr double Loose = 10.0; // the box of a ceiling lamp is square or wide, its glass is round or a slim tube
			return box.Low.x > d.Low.x - Loose && box.Low.y > d.Low.y - Loose && box.Low.z > d.Low.z - Loose && box.High.x < d.High.x + Loose && box.High.y < d.High.y + Loose && box.High.z < d.High.z + Loose;
		});
	};
	// What stops a bullet has to be seen, where it stops it.
	int unseen = 0, astray = 0;
	double worst = 0.0;
	for (const auto& [set, box] : boxes)
	{
		const auto model = models.find(set);
		if (model == models.end())
		{
			unseen += furnished(box) ? 0 : 1;
			continue;
		}
		const Vec3 low = model->second.Low - box.Low, high = model->second.High - box.High;
		const double off = std::max({std::fabs(low.x), std::fabs(low.y), std::fabs(low.z), std::fabs(high.x), std::fabs(high.y), std::fabs(high.z)});
		worst = std::max(worst, off);
		astray += off > 50.0 ? 1 : 0;
	}
	int bare = 0; // a model that claims boxes which are drawn as well
	for (const auto& [set, model] : models)
	{
		bare += boxes.count(set) == 0 ? 1 : 0;
	}
	std::printf("  %zu sets, %d unseen, %d without boxes, %d more than 50 cm off, worst %.0f cm\n", boxes.size(), unseen, bare, astray, worst);
	EXPECT(unseen <= 10); // the plain door jambs share a set, every door frame draws its own; so do those of each furnished storey (eight so far), and the walls behind the house fronts
	EXPECT(bare == 0);
	EXPECT(astray * 50 <= static_cast<int>(boxes.size())); // the rear windows of some cars reach further than their glass boxes
}

/** Pictures, switches and boards lie flat on a wall, off its edges, and nothing stands or hangs in the same place. */
void TestWalls(const CityLayout& city)
{
	struct Hung { const PropPlace* Place; Region Where; Vec3 Low, High; };
	std::vector<Hung> all;
	const auto overlap = [](const Vec3& low, const Vec3& high, const Vec3& low2, const Vec3& high2)
	{
		return std::min({high.x - low2.x, high2.x - low.x, high.y - low2.y, high2.y - low.y, high.z - low2.z, high2.z - low.z}) > 0.3;
	};
	int loose = 0, edges = 0, deep = 0, blocked = 0, crossed = 0;
	for (const PropPlace& p : city.Props)
	{
		if (p.Kind < PropKind::WallSwitch)
		{
			continue;
		}
		const Extent& e = Extents[static_cast<size_t>(p.Kind)];
		// Along the axes of its own tower, because not all of them are those of the world.
		const Region where = city.TowerAt(p.At.Origin);
		const Frame tower = where != Region::Street ? city.FrameOf(where) : p.At.Z.z < 0.999 ? city.PartOf(p.At.Z) : Frame{};
		Extent world;
		for (int c = 0; c < 8; ++c)
		{
			world.Take(tower.ToLocal(p.At.ToWorld({(c & 1 ? e.High.x : e.Low.x) * p.Scale.x, c & 2 ? e.High.y : e.Low.y, (c & 4 ? e.High.z : e.Low.z) * p.Scale.z})));
		}
		std::vector<const Block*> near;
		const Vec3 around{40, 40, 40};
		for (const Block& b : city.Blocks)
		{
			const Vec3 d = b.Box.Origin - p.At.Origin;
			const double far = Length(b.Half) + 140.0;
			if (b.When == Moment::Before || Dot(d, d) > far * far)
			{
				continue;
			}
			near.push_back(&b);
			if (p.At.Z.z < 0.999 || b.Box.Z.z < 0.999)
			{
				continue; // the fallen tower is measured in its own frame by the layout
			}
			Extent box;
			for (int c = 0; c < 8; ++c)
			{
				box.Take(tower.ToLocal(b.Box.ToWorld({c & 1 ? b.Half.x : -b.Half.x, c & 2 ? b.Half.y : -b.Half.y, c & 4 ? b.Half.z : -b.Half.z})));
			}
			blocked += overlap(world.Low, world.High, box.Low, box.High) ? 1 : 0;
		}
		const auto wallAt = [&](const Vec3& at)
		{
			return std::any_of(near.begin(), near.end(), [&](const Block* b)
			{
				const Vec3 q = b->Box.ToLocal(at);
				return (b->Material == Surface::Drywall || b->Material == Surface::DarkConcrete) && std::fabs(q.x) < b->Half.x + 0.05 && std::fabs(q.y) < b->Half.y + 0.05 && std::fabs(q.z) < b->Half.z + 0.05;
			});
		};
		int held = 0, clear = 0;
		const double off = p.Kind == PropKind::WallSwitch ? 7.0 : 23.0;
		for (int c = 0; c < 4; ++c)
		{
			const double x = (c & 1 ? e.High.x : e.Low.x) * p.Scale.x, z = (c & 2 ? e.High.z : e.Low.z) * p.Scale.z;
			held += wallAt(p.At.ToWorld({x, -1.0, z})) ? 1 : 0;
			clear += wallAt(p.At.ToWorld({x + (c & 1 ? off : -off), -5.5, z * 0.9})) ? 1 : 0;
		}
		loose += held < 2 ? 1 : 0; // what fell leans on the wall with its upper edge
		edges += clear < 4 ? 1 : 0;
		deep += e.High.y - std::min(e.Low.y, 0.0) > (p.Kind == PropKind::WallSwitch ? 1.0 : 6.0) ? 1 : 0;
		for (const Hung& other : all)
		{
			crossed += where == other.Where && overlap(world.Low, world.High, other.Low, other.High) ? 1 : 0;
		}
		all.push_back({&p, where, world.Low, world.High});
	}
	std::printf("  %zu things on walls: %d loose, %d at an edge, %d too deep, %d behind something, %d over each other\n", all.size(), loose, edges, deep, blocked, crossed);
	EXPECT(all.size() > 1000);
	EXPECT(loose == 0);
	EXPECT(edges == 0);
	EXPECT(deep == 0);
	EXPECT(blocked == 0);
	EXPECT(crossed == 0);
	// The same picture twice in a room looks like a shop. Whatever hangs within six metres on one storey is another one.
	int twice = 0, pictures = 0;
	for (size_t a = 0; a < all.size(); ++a)
	{
		const PropPlace& p = *all[a].Place;
		if (PicturesLike(p.Kind).empty())
		{
			continue;
		}
		++pictures;
		for (size_t b = 0; b < a; ++b)
		{
			const Vec3 apart = all[b].Place->At.Origin - p.At.Origin;
			twice += all[b].Place->Kind == p.Kind && std::fabs(apart.z) < 150.0 && Length(apart) < 600.0 && Dot(all[b].Place->At.Y, apart) <= 1.0 && Dot(p.At.Y, apart) >= -1.0 ? 1 : 0;
		}
	}
	std::printf("  %d pictures, %d the same as another in sight of it\n", pictures, twice);
	EXPECT(twice == 0);
}

/** What the graphics card gets at the worst spot, before it leaves out what is behind the player. */
void TestLoad(const CityLayout& city)
{
	int worst = 0, batches = 0;
	for (size_t n = 0; n < city.Nodes.size(); n += 7)
	{
		const Vec3 eye = city.Nodes[n].Position + Vec3{0, 0, 160};
		int triangles = 0;
		std::map<std::pair<int, int>, int> drawn;
		for (const PropPlace& p : city.Props)
		{
			const double away = Length(p.At.Origin - eye);
			if (p.When == Moment::Before || away > PropSight(p.Kind))
			{
				continue;
			}
			const size_t k = static_cast<size_t>(p.Kind);
			triangles += away < std::max(900.0, 3.75 * Length(Extents[k].Size())) ? Near[k] : Far[k];
			++drawn[{static_cast<int>(p.Kind), static_cast<int>(p.Paint)}];
		}
		worst = std::max(worst, triangles);
		batches = std::max(batches, static_cast<int>(drawn.size()));
	}
	std::printf("  worst spot: %d triangles, %d batches in reach\n", worst, batches);
	EXPECT(worst < 1000000);
	EXPECT(batches < 260);
}
/** Real furniture stands where the generated stands: what is put on it, and what stops people, was made for that. */
void TestRealModels()
{
	const std::string text = PropsManifest();
	for (int index = 0; index < PropRigCount; ++index)
	{
		const PropRig& rig = GetPropRig(index);
		Extent real, drawn, made;
		const bool listed = ManifestBox(text, rig.Asset, real);
		EXPECT(listed);
		EXPECT(FindPropRig(rig.Kind, rig.Only) == index);
		if (!listed)
		{
			continue;
		}
		const PropKind k = rig.Kind;
		if (rig.Nothing || rig.Part[0] || k == PropKind::SedanDoor || k == PropKind::CarDoor)
		{
			continue; // the box is that of the whole car, whose doors are cut otherwise than the drawn ones
		}
		const bool car = k == PropKind::Sedan || k == PropKind::Hatch || k == PropKind::Offroad || k == PropKind::BurntCar;
		const double turn = rig.HalfTurn ? -1 : 1;
		for (const Vec3& p : {real.Low, real.High})
		{
			drawn.Take(Vec3{p.x * rig.Scale.x * turn, p.y * rig.Scale.y * turn, p.z * rig.Scale.z} + rig.Offset);
		}
		CheckMesh(MakePropModel(rig.Kind, true), made);
		const Vec3 low = drawn.Low - made.Low, high = drawn.High - made.High;
		// Leaves, chair legs and an open drawer may differ more than a top on which things stand.
		const bool near = std::abs(low.x) < 7 && std::abs(high.x) < 7.5 && std::abs(low.y) < 17 && std::abs(high.y) < (car ? 11 : 7) && std::abs(low.z) < (car ? 9 : 3) && std::abs(high.z) < (car ? 16 : 5);
		EXPECT(near);
		if (!near)
		{
			std::printf("%s: low %.1f %.1f %.1f, high %.1f %.1f %.1f off\n", rig.Asset, low.x, low.y, low.z, high.x, high.y, high.z);
		}
	}
	EXPECT(FindPropRig(PropKind::Cupboard, PropPaint::Wood) == -1);
	EXPECT(FindPropRig(PropKind::Suitcase, PropPaint::CarRed) == -1);
}

/** What things are made of. Grain follows the numbers of PartOf, and these fit into the 16 bits of a texture coordinate. */
void TestLooks()
{
	bool exact = true;
	for (int kind = 0; kind < KindCount; ++kind)
	{
		for (const ShapeVertex& p : MakePropModel(static_cast<PropKind>(kind), true).Vertices)
		{
			for (const double part : PartOf(p))
			{
				exact = exact && std::fabs(part) <= 9.0 && part * 16.0 == std::round(part * 16.0);
			}
		}
	}
	EXPECT(exact);
	ShapeVertex board;
	board.Part = {200, 25, 3};
	EXPECT(PartOf(board)[0] > PartOf(board)[1]);
	EXPECT(PartOf(board)[1] > 0.0);
	const auto wears = [](PropPaint paint, PropKind kind) { return std::string(LookOf(paint, kind).Material); };
	EXPECT(wears(PropPaint::Linen, PropKind::DoorFrame) == "M_Paint");
	EXPECT(wears(PropPaint::Wood, PropKind::DoorFrame) == "M_Wood");
	EXPECT(wears(PropPaint::Steel, PropKind::Pillow) == "M_Fabric");
	EXPECT(wears(PropPaint::Steel, PropKind::Cupboard) == "M_Metal");
	EXPECT(LookOf(PropPaint::Wood, PropKind::Table).Red > LookOf(PropPaint::Wood, PropKind::Cupboard).Red); // oak beside walnut
	EXPECT(LookOf(PropPaint::White, PropKind::Sedan).Roughness < LookOf(PropPaint::White, PropKind::DoorFrame).Roughness);
}
}

/** Assets are found by these numbers, so two models with the same one would swap places. */
void TestHashes()
{
	std::map<uint64_t, int> seen;
	for (int kind = 0; kind < KindCount; ++kind)
	{
		ShapeMesh model = MakePropModel(static_cast<PropKind>(kind), true);
		const uint64_t hash = ShapeHash(model);
		EXPECT(seen.emplace(hash, kind).second);
		EXPECT(ShapeHash(MakePropModel(static_cast<PropKind>(kind), true)) == hash && ShapeHash(model, 2) != hash);
		model.Vertices.back().At.z += 0.01;
		EXPECT(ShapeHash(model) != hash);
	}
}

int main()
{
	TestModels();
	TestLooks();
	TestHashes();
	const CityLayout city;
	// Bots, routes and hiding places depend on these boxes. Models are added on top and move none of them: whoever moves
	// one on purpose puts the new number here.
	EXPECT(Fingerprint(city) == 12422582925173677775ull);
	std::printf("  %zu boxes, %zu props, fingerprint %llu\n", city.Blocks.size(), city.Props.size(), static_cast<unsigned long long>(Fingerprint(city)));
	TestPlacement(city);
	TestWalls(city);
	TestLoad(city);
	TestRealModels();
	return Report();
}
