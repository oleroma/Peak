#include "Check.h"
#include "PeakMath.h"

#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

using namespace PeakCore;

namespace
{
/** The right results, rounded once from three hundred binary digits. Every machine has to hit them to the last one. */
void TestLastDigit()
{
	const double cases[][2] = {
		{Exact::Sin(-0x1.d900777c0fa58p+1), 0x1.0d3e6fd9d3382p-1},
		{Exact::Sin(-0x1.6390300f3944ep+2), 0x1.547c7171a628ep-1},
		{Exact::Sin(-0x1.7486fa6976650p+0), -0x1.fc950435825ddp-1},
		{Exact::Sin(-0x1.35251495e8a55p+2), 0x1.fc708c07093ecp-1},
		{Exact::Sin(-0x1.8467088dc7cd5p+2), 0x1.b3ba6da6e36d7p-3},
		{Exact::Sin(-0x1.60b2a349de33cp+0), -0x1.f67ca4ebe612cp-1},
		{Exact::Sin(0x1.0538ce909b83cp+14), -0x1.f40e7c05dc1f7p-1},
		{Exact::Sin(0x1.7790c0a270fe2p+13), -0x1.fecb622225c7dp-1},
		{Exact::Sin(0x1.4b740865b1e1ep+13), 0x1.df7b3125c9d6dp-2},
		{Exact::Sin(-0x1.5b96fbd8f26dfp+13), -0x1.fef2201669cebp-1},
		{Exact::Sin(0x1.6eccd2284e5e0p+10), -0x1.39463db2fcb3fp-4},
		{Exact::Sin(-0x1.17258dd96a2d9p+13), 0x1.d29179a37ab01p-1},
		{Exact::Cos(-0x1.254ae6a363ef7p+2), -0x1.08ddb4fcefe90p-3},
		{Exact::Cos(-0x1.60dc19e2affa0p+2), 0x1.6fa8aae05d6c3p-1},
		{Exact::Cos(-0x1.ffcb5f6cc6f06p+1), -0x1.4f4994702450ap-1},
		{Exact::Cos(0x1.7f04a682df240p+2), 0x1.e95ace0661b41p-1},
		{Exact::Cos(0x1.26b65d77c1d30p+2), -0x1.b78196af7d26ep-4},
		{Exact::Cos(0x1.12c2b04d2601cp+2), -0x1.a0d9df5d2527ep-2},
		{Exact::Cos(0x1.778f4eeef5e90p+13), -0x1.f9016bce96268p-3},
		{Exact::Cos(-0x1.7f349a2bff451p+13), -0x1.2e526626d2da3p-1},
		{Exact::Cos(-0x1.db6006fefcbeep+12), -0x1.f52f95c610547p-1},
		{Exact::Tan(0x1.8611ad4d0d2fcp-2), 0x1.9a1978077e98ap-2},
		{Exact::Tan(0x1.6430b5b87f490p-1), 0x1.ab7ce67dab818p-1},
		{Exact::Tan(0x1.105eb45175748p+0), 0x1.cd1188f85179dp+0},
		{Exact::Tan(0x1.23e104a3bfeecp+0), 0x1.169fb1fa03ed4p+1},
		{Exact::Tan(-0x1.3d667f6ee675cp+0), -0x1.748a1190f434cp+1},
		{Exact::Asin(0x1.b191beacc0040p-3), 0x1.b4e0058d9e40ap-3},
		{Exact::Asin(0x1.5fa503634f804p-2), 0x1.66f35eba52cb6p-2},
		{Exact::Asin(0x1.862fc7f6c5a00p-7), 0x1.8632244b1948bp-7},
		{Exact::Asin(-0x1.49f15f6057beep-1), -0x1.668903c573569p-1},
		{Exact::Asin(-0x1.b0bc6dc290a00p-5), -0x1.b0f003892da64p-5},
		{Exact::Acos(-0x1.a4826d8718134p-1), 0x1.446a5a5c64549p+1},
		{Exact::Acos(0x1.bd04bb68b062ep-1), 0x1.08d6793442cbfp-1},
		{Exact::Acos(0x1.76417b789a3f0p-1), 0x1.808a78badc9cdp-1},
		{Exact::Acos(0x1.8641f35ca23f0p-4), 0x1.79b219a3fda11p+0},
		{Exact::Acos(-0x1.9918c2fe27660p-2), 0x1.fb55bc96d3c1fp+0},
		{Exact::Exp(0x1.cedb456dbcf60p-1), 0x1.3c18a7402a1eep+1},
		{Exact::Exp(-0x1.b579df964c106p+2), 0x1.19c4ba253e538p-10},
		{Exact::Exp(0x1.2c55ec15d3f00p-2), 0x1.57414f909ab2dp+0},
		{Exact::Exp(-0x1.fadd9a333a700p-2), 0x1.381acc826aaf8p-1},
		{Exact::Exp(-0x1.09d682b20c698p+3), 0x1.02a88c6bd1237p-12},
		{Exact::Log(0x1.4b2a8cd408c55p+4), 0x1.83d813f5acbcep+1},
		{Exact::Log(0x1.df22eacaef0c4p+4), 0x1.b31f6d62238f2p+1},
		{Exact::Log(0x1.58d7f0bd5d452p+4), 0x1.890635cbae35bp+1},
		{Exact::Log(0x1.0223ca6d37529p+3), 0x1.0b3be5bf19425p+1},
		{Exact::Log(0x1.e83367054d4f1p+3), 0x1.5ccc8040a28b1p+1},
		{Exact::Hypot(0x1.86bd8abe17a24p+12, -0x1.1d79d84e8a7dap+13), 0x1.59ed83b7607a8p+13},
		{Exact::Atan2(0x1.86bd8abe17a24p+12, -0x1.1d79d84e8a7dap+13), 0x1.454dc7c2e4625p+1},
		{Exact::Hypot(-0x1.1b8c7aebba9b0p+13, 0x1.3be07a2635c20p+11), 0x1.265709bbc0571p+13},
		{Exact::Atan2(-0x1.1b8c7aebba9b0p+13, 0x1.3be07a2635c20p+11), -0x1.4c96cfd035792p+0},
		{Exact::Hypot(-0x1.12755f4ded1dep+12, 0x1.5a37cb7dff630p+9), 0x1.15d97d0237811p+12},
		{Exact::Atan2(-0x1.12755f4ded1dep+12, 0x1.5a37cb7dff630p+9), -0x1.6a163b5dee660p+0},
		{Exact::Hypot(-0x1.1f996129e6d00p+9, -0x1.88e44f64aafb0p+11), 0x1.8f6aa28289547p+11},
		{Exact::Atan2(-0x1.1f996129e6d00p+9, -0x1.88e44f64aafb0p+11), -0x1.7af4be3cce88cp+1},
		{Exact::Hypot(0x1.36cc9eafa3938p+13, -0x1.7c887b581e762p+12), 0x1.6c69fc631f5cap+13},
		{Exact::Atan2(0x1.36cc9eafa3938p+13, -0x1.7c887b581e762p+12), 0x1.0f60525e0cfa1p+1},
		{Exact::Hypot(-0x1.b406d6fd0ae90p+10, -0x1.73a9671f873c8p+12), 0x1.83514c0ef985dp+12},
		{Exact::Atan2(-0x1.b406d6fd0ae90p+10, -0x1.73a9671f873c8p+12), -0x1.6d9b2d87fdd0ap+1},
		{Exact::Sin(0x1.921fb54442d18p-2), 0x1.87de2a6aea963p-2},
		{Exact::Cos(0x1.921fb54442d18p-2), 0x1.d906bcf328d46p-1},
		{Exact::Sin(0x1.921fb54442d18p-1), 0x1.6a09e667f3bccp-1},
		{Exact::Cos(0x1.921fb54442d18p-1), 0x1.6a09e667f3bcdp-1},
		{Exact::Sin(0x1.921fb54442d18p+0), 0x1.0000000000000p+0},
		{Exact::Cos(0x1.921fb54442d18p+0), 0x1.1a62633145c07p-54},
		{Exact::Sin(0x1.921fb54442d18p+1), 0x1.1a62633145c07p-53},
		{Exact::Cos(0x1.921fb54442d18p+1), -0x1.0000000000000p+0},
	};
	for (const auto& [is, should] : cases)
	{
		if (is != should)
		{
			std::printf("  case %d: %a instead of %a\n", static_cast<int>(&is - &cases[0][0]) / 2, is, should);
		}
		EXPECT(is == should);
	}
}

void TestEdges()
{
	EXPECT(Exact::Sin(0.0) == 0.0 && Exact::Cos(0.0) == 1.0 && Exact::Tan(0.0) == 0.0);
	EXPECT(Exact::Asin(1.0) == Pi * 0.5 && Exact::Asin(-1.0) == -Pi * 0.5 && Exact::Asin(0.0) == 0.0);
	EXPECT(Exact::Acos(1.0) == 0.0 && Exact::Acos(-1.0) == Pi && Exact::Acos(0.0) == Pi * 0.5);
	EXPECT(Exact::Hypot(0.0, 0.0) == 0.0 && Exact::Hypot(3.0, -4.0) == 5.0);
	EXPECT(Exact::Exp(0.0) == 1.0 && Exact::Log(1.0) < 1e-30 && Exact::Log(1.0) > -1e-30);
	for (const double y : {0.0, 1.0, -1.0, 250.0})
	{
		for (const double x : {0.0, 1.0, -1.0, 250.0})
		{
			EXPECT(Exact::Atan2(y, x) == std::atan2(y, x)); // the axes and diagonals
		}
	}
}

/** What builds the map takes none of these from the library of the machine. */
void TestMapUsesThem()
{
	const std::filesystem::path core = std::filesystem::path(__FILE__).parent_path().parent_path() / "Source/Peak/Core";
	std::vector<std::filesystem::path> files;
	for (const char* name : {"PeakMath.h", "Frame.h", "CityLayout.h", "Encounters.h", "Indoors.h", "Decor.h", "Fronts.h", "Placed.h", "StreetPlan.h", "StreetLayout.h",
		"StreetGround.h", "StreetDress.h", "StreetThings.h", "GroundDress.h", "RubblePiles.h", "TowerWalls.h", "TowerTorn.h", "TowerSkin.h", "SkinAlder.h", "SkinBirch.h",
		"SkinCedar.h", "TornLayout.h", "TornFold.h", "Vehicles.h", "Skyline.h", "Spots.h"})
	{
		files.push_back(core / name);
	}
	for (const auto& entry : std::filesystem::directory_iterator(core / "Rooms"))
	{
		files.push_back(entry.path());
	}
	for (const std::filesystem::path& file : files)
	{
		std::ifstream in(file);
		EXPECT(in.good());
		std::string line;
		for (int n = 1; std::getline(in, line); ++n)
		{
			for (const char* call : {"std::sin(", "std::cos(", "std::tan(", "std::asin(", "std::acos(", "std::atan(", "std::atan2(", "std::hypot(", "std::exp(", "std::log("})
			{
				const bool used = line.find(call) != std::string::npos;
				if (used)
				{
					std::printf("  %s:%d uses %s...), take the one in Exact.h\n", file.filename().string().c_str(), n, call);
				}
				EXPECT(!used);
			}
		}
	}
}
}

int main()
{
	TestLastDigit();
	TestEdges();
	TestMapUsesThem();
	return Report();
}
