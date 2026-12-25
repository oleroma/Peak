// The outside of the bronze tower: every tile of its walls finds a model that exists, the way through its door is free, and nobody
// walks through the granite of its foot.
#include <fstream>
#include <set>
#include <sstream>
#include <string>

#include "Check.h"
#include "SkinAlder.h"
#include "StreetThings.h"

using namespace PeakCore;

namespace
{
using State = WallTile::State;
using End = WallTile::End;

constexpr State States[] = {State::Whole, State::Open, State::Stump, State::Torn, State::Blind, State::Door, State::Shut};

/** Calls `use(tile, models)` for every kind of tile there can be. */
template <class Use>
void EachTile(const Use& use)
{
	for (const State is : States)
	{
		for (const int storey : {0, 1, 2, 3, 8, 21})
		{
			for (const auto& [left, right] : {std::pair{End::GoesOn, End::GoesOn}, {End::Corner, End::GoesOn}, {End::GoesOn, End::Corner}, {End::Nook, End::GoesOn}, {End::GoesOn, End::Nook}})
			{
				for (int more = 0; more < 8; ++more)
				{
					for (const double seed : {0.0, 0.13, 0.29, 0.47, 0.61, 0.83, 0.97})
					{
						WallTile tile;
						tile.Is = is, tile.Storey = storey, tile.Left = left, tile.Right = right, tile.Seed = seed;
						tile.Last = (more & 1) != 0, tile.Home = (more & 2) != 0, tile.Shaken = (more & 4) != 0;
						PlacedList models;
						SkinAlder::Dress(tile, models);
						use(tile, models);
					}
				}
			}
		}
	}
}

/** The models of the manifest, and "Street/X:Part" for each part of its own. */
std::set<std::string> Known()
{
	const std::string credits = PEAK_CREDITS;
	std::ifstream file(credits.substr(0, credits.rfind('/')) + "/manifest/street_alder.json");
	std::stringstream all;
	all << file.rdbuf();
	const std::string text = all.str();
	std::set<std::string> known;
	std::string model;
	for (size_t at = text.find('"'); at != std::string::npos; at = text.find('"', at))
	{
		const size_t end = text.find('"', at + 1);
		const std::string word = text.substr(at + 1, end - at - 1);
		if (word.rfind("Street/", 0) == 0 && word.find('.') == std::string::npos)
		{
			model = word;
			known.insert(model);
		}
		else if (word == "Lamps")
		{
			known.insert(model + ":Lamps");
		}
		at = end + 1;
	}
	return known;
}
}

int main()
{
	const std::set<std::string> known = Known(); // git lfs is not needed for this, the list is a text
	EXPECT(known.size() > 30);

	bool there = true, covered = true, empty = true;
	EachTile([&](const WallTile& tile, const PlacedList& models)
	{
		for (const Placed& piece : models)
		{
			if (!known.count(piece.Model))
			{
				std::printf("no such model: %s\n", piece.Model);
				there = false;
			}
		}
		if (tile.Is == State::Torn)
		{
			empty = empty && (models.empty() || tile.Last);
		}
		else
		{
			covered = covered && !models.empty();
		}
	});
	EXPECT(there);
	EXPECT(covered);
	EXPECT(empty);

	// What stands in the doors, along the tile, towards the street and up.
	const auto boxes = [](State is)
	{
		WallTile tile;
		tile.Is = is;
		PlacedList models;
		SkinAlder::Dress(tile, models);
		std::vector<std::pair<Vec3, Vec3>> found;
		EachSolid(models, 0, [&](const Frame&, const Vec3& low, const Vec3& high, Surface) { found.push_back({low, high}); });
		return found;
	};
	bool free = true;
	for (const auto& [low, high] : boxes(State::Door))
	{
		free = free && (high.x <= DoorWay::From || low.x >= DoorWay::To || low.z >= DoorWay::Height);
	}
	EXPECT(free);
	EXPECT(boxes(State::Door).size() > 5);
	EXPECT(boxes(State::Shut).size() > 3);

	// The granite stands out from the wall, on both sides of every tile at the street.
	int stones = 0;
	for (const auto& [low, high] : boxes(State::Whole))
	{
		stones += low.z <= 0 && high.y >= 20 && high.z > 300 ? 1 : 0;
	}
	EXPECT(stones == 2);
	return Report();
}
