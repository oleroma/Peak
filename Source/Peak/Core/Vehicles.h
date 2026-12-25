// Vehicles that stand about: the models they are drawn with and the boxes that stop people and bullets.
// Everything is measured from the models of Tools/assets/street/build_vehicles.py, vehicles_more.py and vehicles_wrecks.py, in cm. x points
// to the front, y negative is the driver's side, z counts from the road.
#pragma once

#include "Ballistics.h"
#include "Frame.h"
#include "Placed.h"

#include <vector>

namespace PeakCore
{
/** A part of a vehicle that stops something: sheet metal, a pane, a wheel. */
struct VehicleBox
{
	Frame Box; // in the axes of the vehicle, origin is the centre
	Vec3 Half;
	Surface Material;
	bool Breaks = false;

	static VehicleBox Upright(const Vec3& lo, const Vec3& hi, Surface s) { return {Frame{(lo + hi) * 0.5}, (hi - lo) * 0.5, s}; }

	/** A leaning sheet between its lower and its upper edge: across the vehicle, half as wide as given. */
	static VehicleBox Across(double lowX, double lowZ, double highX, double highZ, double half, Surface s = Surface::Glass, double thick = 1.0)
	{
		const Vec3 up = Normalized({highX - lowX, 0, highZ - lowZ});
		return {{{(lowX + highX) * 0.5, 0, (lowZ + highZ) * 0.5}, Cross({0, 1, 0}, up), {0, 1, 0}, up},
			{thick * 0.5, half, Exact::Hypot(highX - lowX, highZ - lowZ) * 0.5}, s, s == Surface::Glass};
	}
	/** The same along one side, from the back to the front. */
	static VehicleBox Along(double backX, double frontX, double lowY, double lowZ, double highY, double highZ, Surface s = Surface::Glass, double thick = 1.0)
	{
		const Vec3 up = Normalized({0, highY - lowY, highZ - lowZ});
		return {{{(backX + frontX) * 0.5, (lowY + highY) * 0.5, (lowZ + highZ) * 0.5}, {1, 0, 0}, Cross(up, {1, 0, 0}), up},
			{(frontX - backX) * 0.5, thick * 0.5, Exact::Hypot(highY - lowY, highZ - lowZ) * 0.5}, s, s == Surface::Glass};
	}
	/** An upright sheet from one corner to the other, seen from above. */
	static VehicleBox Between(double fromX, double fromY, double toX, double toY, double lowZ, double highZ, Surface s, double thick = 1.0)
	{
		const Vec3 along = Normalized({toX - fromX, toY - fromY, 0});
		return {{{(fromX + toX) * 0.5, (fromY + toY) * 0.5, (lowZ + highZ) * 0.5}, along, Cross({0, 0, 1}, along), {0, 0, 1}},
			{Exact::Hypot(toX - fromX, toY - fromY) * 0.5, thick * 0.5, (highZ - lowZ) * 0.5}, s, s == Surface::Glass};
	}
	/** A slab that came to lie on something: the middle of its underside, its size and its turns about x, then y, then z in degrees. */
	static VehicleBox Leaning(const Vec3& at, const Vec3& size, const Vec3& turns, Surface s = Surface::Concrete)
	{
		const Vec3 c{Exact::Cos(turns.x * DegToRad), Exact::Cos(turns.y * DegToRad), Exact::Cos(turns.z * DegToRad)};
		const Vec3 n{Exact::Sin(turns.x * DegToRad), Exact::Sin(turns.y * DegToRad), Exact::Sin(turns.z * DegToRad)};
		const Vec3 up{c.z * n.y * c.x + n.z * n.x, n.z * n.y * c.x - c.z * n.x, c.y * c.x};
		return {{at + up * (size.z * 0.5), {c.z * c.y, n.z * c.y, -n.y}, {c.z * n.y * n.x - n.z * c.x, n.z * n.y * n.x + c.z * c.x, c.y * n.x}, up}, size * 0.5, s};
	}
};

struct VehicleSpec
{
	const char* Body; // ids of the models. Windows, door and lamps are parts of the same file, null where a vehicle has none
	const char* Windows;
	const char* Door; // the driver's, can stand open
	const char* Lamps;
	Vec3 Low, High; // without mirrors and antennas
	double AxleFront, AxleBack, Radius;
	Vec3 HeadLamp, TailLamp; // the left ones, the right ones mirror them
	std::vector<VehicleBox> Boxes;
	Vec3 Hinge{}; // of the door
	double Opens = 0.0; // how far, in radians
	std::vector<VehicleBox> DoorBoxes{}; // the door while it is shut, only needed once it stands open
	const char* Slab = nullptr; // the piece of a tower that lies on it, a part too
};

namespace Vehicles
{
/** The boxes of one vehicle and two more for its four wheels. */
inline std::vector<VehicleBox> Parts(std::initializer_list<VehicleBox> own, double axleFront, double axleBack, double radius, double out)
{
	std::vector<VehicleBox> all(own);
	for (const double x : {axleFront, axleBack})
	{
		all.push_back(VehicleBox::Upright({x - radius, -out, 0}, {x + radius, out, radius * 2.0}, Surface::Asphalt));
	}
	return all;
}

using B = VehicleBox;

inline const VehicleSpec CarSaloon{"Street/CarSaloon", "Street/CarSaloon:Windows", "Street/CarSaloon:Door", "Street/CarSaloon:Lamps",
	{-222, -88, 0}, {222, 88, 142}, 143.7, -117.7, 32.3, {190, -69, 66}, {-208, -63, 82},
	Parts({
		B::Upright({-220, -83, 26}, {-162, 83, 102}, Surface::Steel), // boot
		B::Upright({-162, -87, 20}, {90, 87, 93}, Surface::Steel),
		B::Upright({90, -86, 24}, {162, 86, 92}, Surface::Steel),
		B::Upright({162, -84, 24}, {216, 84, 82}, Surface::Steel),
		B::Upright({-116, -58, 134}, {26, 58, 141}, Surface::Steel), // roof
		B::Upright({-40, -66, 93}, {-28, 66, 118}, Surface::Fabric), // seats
		B::Across(93, 95, 32, 131, 65), B::Across(-172, 103, -110, 134, 62),
		B::Along(-135, 60, -76, 93, -61, 134), B::Along(-135, 60, 76, 93, 61, 134)}, 143.7, -117.7, 32.3, 86),
	{86, -79, 0}, 62 * DegToRad, {B::Upright({-27, -87, 27}, {86, -78, 92}, Surface::Steel), B::Along(-20, 60, -78, 92, -63, 133)}};

inline const VehicleSpec CarTaxi{"Street/CarTaxi", "Street/CarTaxi:Windows", "Street/CarTaxi:Door", "Street/CarTaxi:Lamps",
	{-248, -90, 0}, {245, 90, 146}, 150.7, -128.1, 33.5, {230, -52, 67}, {-235, -69, 84},
	Parts({
		B::Upright({-246, -83, 27}, {-166, 83, 100}, Surface::Steel), // boot
		B::Upright({-166, -89, 22}, {100, 89, 95}, Surface::Steel),
		B::Upright({100, -88, 24}, {172, 88, 94}, Surface::Steel),
		B::Upright({172, -84, 26}, {242, 84, 82}, Surface::Steel),
		B::Upright({-116, -62, 138}, {40, 62, 146}, Surface::Steel), // roof
		B::Upright({-102, -15, 148}, {20, 15, 179}, Surface::White), // the advert
		B::Upright({-18, -70, 95}, {-5, 70, 116}, Surface::Fabric), // seats
		B::Across(105, 95, 38, 138, 70), B::Across(-167, 98, -113, 137, 68), B::Across(-20, 95, -18, 138, 64),
		B::Along(-135, 80, -81, 94, -64, 138), B::Along(-135, 80, 81, 94, 64, 138)}, 150.7, -128.1, 33.5, 86),
	{94, -82, 0}, 62 * DegToRad, {B::Upright({-19, -90, 28}, {94, -80, 94}, Surface::Steel), B::Along(-12, 70, -81, 94, -65, 137)}};

inline const VehicleSpec CarPolice{"Street/CarPolice", "Street/CarPolice:Windows", nullptr, "Street/CarPolice:Lamps",
	{-245, -91, 0}, {257, 91, 146}, 148.5, -122.0, 33.3, {228, -65, 70}, {-231, -68, 84},
	Parts({
		B::Upright({-243, -84, 28}, {-162, 84, 101}, Surface::Steel), // boot
		B::Upright({-162, -90, 22}, {96, 90, 96}, Surface::Steel),
		B::Upright({96, -89, 26}, {172, 89, 95}, Surface::Steel),
		B::Upright({172, -84, 27}, {238, 84, 86}, Surface::Steel),
		B::Upright({238, -46, 34}, {257, 46, 86}, Surface::Steel), // push bar
		B::Upright({-114, -60, 137}, {32, 60, 145}, Surface::Steel), // roof
		B::Upright({-48, -58, 148}, {-4, 58, 163}, Surface::White), // its lights
		B::Upright({-20, -72, 96}, {-6, 72, 118}, Surface::Fabric), // seats
		B::Across(94, 95, 29, 139, 70), B::Across(-163, 99, -114, 137, 68), B::Across(-20, 95, -26, 138, 65),
		B::Along(-135, 70, -78, 95, -60, 137), B::Along(-135, 70, 78, 95, 60, 137)}, 148.5, -122.0, 33.3, 87)};

inline const VehicleSpec CarHatchback{"Street/CarHatchback", "Street/CarHatchback:Windows", nullptr, "Street/CarHatchback:Lamps",
	{-203, -85, 0}, {203, 85, 151}, 116.6, -136.0, 32.3, {174, -60, 78}, {-182, -64, 91},
	Parts({
		B::Upright({-201, -80, 28}, {-168, 80, 100}, Surface::Steel), // tailgate
		B::Upright({-168, -84, 22}, {90, 84, 92}, Surface::Steel),
		B::Upright({90, -84, 22}, {150, 84, 96}, Surface::Steel),
		B::Upright({150, -72, 24}, {198, 72, 76}, Surface::Steel),
		B::Upright({-160, -58, 141}, {18, 58, 150}, Surface::Steel), // roof
		B::Upright({-34, -62, 92}, {-21, 62, 115}, Surface::Fabric), // seats
		B::Across(122, 100, 30, 138, 62), B::Across(-192, 104, -166, 142, 58),
		B::Along(-165, 72, -77, 92, -61, 139), B::Along(-165, 72, 77, 92, 61, 139)}, 116.6, -136.0, 32.3, 84)};

/** A long one of the eighties, its front wheels turned. */
inline const VehicleSpec CarEstate{"Street/CarEstate", "Street/CarEstate:Windows", "Street/CarEstate:Door", "Street/CarEstate:Lamps",
	{-247, -89, 0}, {247, 89, 143}, 142.0, -120.9, 30.5, {213, -60, 70}, {-231, -67, 71},
	Parts({
		B::Upright({-246, -80, 30}, {-212, 80, 100}, Surface::Steel), // tailgate
		B::Upright({-212, -87, 24}, {88, 87, 92}, Surface::Steel),
		B::Upright({88, -87, 24}, {206, 87, 90}, Surface::Steel),
		B::Upright({206, -80, 28}, {246, 80, 74}, Surface::Steel),
		B::Upright({-182, -58, 131}, {24, 58, 142}, Surface::Steel), // roof and rack
		B::Upright({-26, -66, 92}, {-14, 66, 113}, Surface::Fabric), // seats
		B::Across(92, 97, 28, 131, 63), B::Across(-206, 106, -174, 131, 56),
		B::Along(-196, 62, -76, 92, -61, 131), B::Along(-196, 62, 76, 92, 61, 131)}, 142.0, -120.9, 30.5, 88),
	{86, -80, 0}, 62 * DegToRad, {B::Upright({-20, -87, 31}, {86, -74, 92}, Surface::Steel), B::Along(-14, 64, -75, 92, -61, 130)}};

/** High enough to hide a man who stands bent. */
inline const VehicleSpec CarSuv{"Street/CarSuv", "Street/CarSuv:Windows", nullptr, "Street/CarSuv:Lamps",
	{-242, -88, 0}, {242, 88, 189}, 162.5, -113.5, 41.5, {217, -50, 93}, {-226, -77, 89},
	Parts({
		B::Upright({-242, -88, 44}, {-222, 88, 66}, Surface::Steel), // bumpers
		B::Upright({214, -88, 45}, {242, 88, 65}, Surface::Steel),
		B::Upright({-228, -81, 46}, {92, 81, 122}, Surface::Steel),
		B::Upright({92, -81, 46}, {216, 81, 120}, Surface::Steel),
		B::Upright({-216, -74, 180}, {38, 74, 188}, Surface::Steel), // roof
		B::Upright({-18, -66, 122}, {-6, 66, 150}, Surface::Fabric), // seats
		B::Across(88, 127, 38, 182, 72), B::Across(-228, 124, -214, 180, 72),
		B::Along(-214, 72, -80, 122, -73, 181), B::Along(-214, 72, 80, 122, 73, 181)}, 162.5, -113.5, 41.5, 78)};

/** A spare wheel and lamps on its roof, a frame of bars over the open bed. */
inline const VehicleSpec CarPickup{"Street/CarPickup", "Street/CarPickup:Windows", nullptr, "Street/CarPickup:Lamps",
	{-249, -88, 0}, {249, 88, 216}, 172.5, -149.5, 41.5, {228, -48, 93}, {-229, -77, 89},
	Parts({
		B::Upright({-249, -88, 44}, {-232, 88, 66}, Surface::Steel), // bumpers
		B::Upright({224, -88, 45}, {249, 88, 65}, Surface::Steel),
		B::Upright({-232, -82, 46}, {-60, 82, 76}, Surface::Steel), // the bed and its sides
		B::Upright({-232, -82, 76}, {-60, -74, 124}, Surface::Steel), B::Upright({-232, 74, 76}, {-60, 82, 124}, Surface::Steel),
		B::Upright({-236, -80, 66}, {-228, 80, 124}, Surface::Steel),
		B::Upright({-60, -81, 46}, {100, 81, 125}, Surface::Steel), // cab
		B::Upright({100, -82, 46}, {226, 82, 120}, Surface::Steel),
		B::Upright({-52, -74, 180}, {46, 74, 189}, Surface::Steel),
		B::Upright({-44, -40, 190}, {30, 40, 216}, Surface::Asphalt), // what it carries on the roof
		B::Across(97, 128, 48, 182, 72), B::Across(-52, 126, -47, 181, 68),
		B::Along(-20, 76, -79, 125, -73, 182), B::Along(-20, 76, 79, 125, 73, 182)}, 172.5, -149.5, 41.5, 80)};

/** Its hold is open at the back, lit and half full. The walls hide whoever stands in it and stop next to nothing. */
inline const VehicleSpec BoxLorry{"Street/BoxLorry", "Street/BoxLorry:Windows", nullptr, "Street/BoxLorry:Lamps",
	{-310, -118, 0}, {310, 118, 316}, 184.6, -160.0, 41.3, {290, -56, 94}, {-296, -72, 68},
	Parts({
		B::Upright({-296, -50, 45}, {122, 50, 90}, Surface::Steel),
		B::Upright({-301, -109, 90}, {111, 109, 98}, Surface::Wood),
		B::Upright({-301, -108, 98}, {111, -103, 306}, Surface::White), B::Upright({-301, 104, 98}, {111, 109, 306}, Surface::White),
		B::Upright({92, -103, 98}, {111, 104, 306}, Surface::White),
		B::Upright({-301, -109, 306}, {111, 109, 316}, Surface::White),
		B::Upright({-303, -118, 98}, {-197, -114, 303}, Surface::White), B::Upright({-303, 114, 98}, {-197, 118, 303}, Surface::White), // the doors
		B::Upright({-190, -99, 98}, {92, 99, 180}, Surface::Fabric), // boxes and blankets
		B::Upright({122, -107, 42}, {290, 107, 158}, Surface::Steel), // cab
		B::Upright({122, -93, 232}, {252, 93, 246}, Surface::Steel),
		B::Across(284, 160, 258, 232, 99),
		B::Along(151, 251, -105, 158, -96, 228), B::Along(151, 251, 105, 158, 96, 228),
		B::Upright({-200, -14, 304}, {30, 14, 308}, Surface::Light)}, 184.6, -160.0, 41.3, 113)};

/** The side door on the driver's side stands open, the hold behind it is lit. */
inline const VehicleSpec DeliveryVan{"Street/DeliveryVan", "Street/DeliveryVan:Windows", nullptr, "Street/DeliveryVan:Lamps",
	{-250, -99, 0}, {250, 93, 232}, 164.1, -146.3, 32.9, {226, -72, 80}, {-246, -84, 90},
	Parts({
		B::Upright({-242, -86, 26}, {49, 88, 56}, Surface::White),
		B::Along(-242, 49, 89, 56, 75, 222, Surface::White, 6),
		B::Along(-232, -86, -93, 56, -80, 222, Surface::White, 12), // with the door slid back outside it
		B::Upright({-245, -86, 30}, {-232, 86, 226}, Surface::White),
		B::Upright({46, -88, 56}, {49, 88, 224}, Surface::White),
		B::Upright({-232, -70, 222}, {62, 70, 231}, Surface::White),
		B::Upright({49, -91, 24}, {190, 91, 121}, Surface::Steel), // cab
		B::Upright({190, -86, 26}, {246, 86, 104}, Surface::Steel),
		B::Upright({49, -72, 194}, {96, 72, 216}, Surface::Steel),
		B::Across(178, 121, 108, 190, 80),
		B::Along(56, 140, -86, 121, -80, 186), B::Along(56, 140, 86, 121, 80, 186),
		B::Upright({-226, 42, 56}, {30, 82, 172}, Surface::Fabric), // shelves
		B::Upright({-120, -14, 211}, {-40, 14, 216}, Surface::Light)}, 164.1, -146.3, 32.9, 90)};

/** One sees and shoots through it at the height of the windows; what crouches behind it is hidden from end to end. */
inline const VehicleSpec CityBus{"Street/CityBus", "Street/CityBus:Windows", nullptr, "Street/CityBus:Lamps",
	{-561, -118, 0}, {558, 118, 308}, 314.5, -264.5, 45.9, {557, -90, 78}, {-560, -106, 95},
	Parts({
		B::Upright({-558, -117, 31}, {555, 117, 134}, Surface::White),
		B::Upright({-556, -116, 249}, {538, 116, 301}, Surface::White),
		B::Upright({-558, -112, 134}, {-541, 112, 195}, Surface::White),
		B::Upright({-558, -117, 134}, {-520, -95, 249}, Surface::White), B::Upright({-558, 95, 134}, {-520, 117, 249}, Surface::White), // the corners
		B::Upright({529, -117, 134}, {555, -110, 249}, Surface::White), B::Upright({529, 110, 134}, {555, 117, 249}, Surface::White),
		B::Upright({-406, -117, 134}, {-314, -110, 176}, Surface::White), // the way out in an emergency has a smaller pane
		B::Upright({379, -112, 134}, {399, -48, 249}, Surface::White), // behind the driver
		B::Across(557, 134, 540, 285, 109), B::Across(-554, 195, -552, 286, 103),
		B::Along(-520, 529, -115, 134, -115, 249), B::Along(-520, 529, 114, 134, 114, 249),
		B::Upright({-420, -14, 281}, {357, 14, 286}, Surface::Light)}, 314.5, -264.5, 45.9, 117)};

// ---- What does not drive any more. A crazed windscreen hides whoever sits behind it and stops nothing.

/** A floor of a tower came down flat on it: nothing of it is higher than its doors. */
inline const VehicleSpec WreckCrushed{"Street/WreckCrushed", nullptr, nullptr, "Street/WreckCrushed:Lamps",
	{-222, -88, 0}, {222, 88, 106}, 143.7, -117.7, 32.3, {190, -69, 59}, {-208, -63, 75},
	Parts({
		B::Upright({-222, -82, 20}, {-175, 82, 80}, Surface::Steel),
		B::Upright({-175, -87, 14}, {100, 87, 60}, Surface::Steel),
		B::Upright({100, -86, 14}, {175, 86, 77}, Surface::Steel),
		B::Upright({175, -80, 12}, {216, 80, 72}, Surface::Steel),
		B::Leaning({-30, -4, 66}, {305, 375, 30}, {-5, 4, 11})}, 143.7, -117.7, 32.3, 86),
	{}, 0.0, {}, "Street/WreckCrushed:Slab"};

/** A piece of floor leans on it, one end on the road: one can crawl under the high side. */
inline const VehicleSpec WreckTaxiCrushed{"Street/WreckTaxiCrushed", nullptr, nullptr, "Street/WreckTaxiCrushed:Lamps",
	{-248, -90, 0}, {245, 90, 140}, 150.7, -128.1, 33.5, {230, -52, 60}, {-235, -69, 77},
	Parts({
		B::Upright({-246, -83, 20}, {-166, 83, 92}, Surface::Steel),
		B::Upright({-166, -89, 16}, {100, 89, 74}, Surface::Steel),
		B::Upright({-166, -80, 74}, {100, -22, 94}, Surface::Steel),
		B::Upright({100, -88, 15}, {172, 88, 87}, Surface::Steel),
		B::Upright({172, -84, 15}, {242, 84, 76}, Surface::Steel),
		B::Upright({-184, -74, 92}, {-138, 74, 105}, Surface::White), // the rear window
		B::Leaning({-8, 6, 80}, {218, 410, 26}, {-17, -3, -7})}, 150.7, -128.1, 33.5, 86),
	{}, 0.0, {}, "Street/WreckTaxiCrushed:Slab"};

/** A lump of concrete sits where the back seats were. */
inline const VehicleSpec WreckRoofIn{"Street/WreckRoofIn", nullptr, nullptr, "Street/WreckRoofIn:Lamps",
	{-222, -88, 0}, {222, 88, 160}, 143.7, -117.7, 32.3, {190, -69, 59}, {-208, -63, 75},
	Parts({
		B::Upright({-220, -82, 20}, {-162, 82, 78}, Surface::Steel),
		B::Upright({-162, -87, 14}, {-90, 87, 84}, Surface::Steel),
		B::Upright({-90, -87, 14}, {90, 87, 88}, Surface::Steel),
		B::Upright({90, -86, 14}, {162, 86, 85}, Surface::Steel),
		B::Upright({162, -82, 12}, {216, 82, 76}, Surface::Steel),
		B::Upright({-62, -58, 126}, {24, 58, 134}, Surface::Steel), // what is left of the roof
		B::Upright({-40, -66, 88}, {-28, 66, 112}, Surface::Fabric), // seats
		B::Across(93, 88, 32, 125, 65, Surface::White),
		B::Along(-22, 60, -76, 88, -62, 127),
		B::Leaning({-128, -10, 84}, {128, 188, 60}, {-6, -16, -12})}, 143.7, -117.7, 32.3, 86),
	{}, 0.0, {}, "Street/WreckRoofIn:Slab"};

/** Thrown on the driver's side: the underside looks towards y positive, the roof with the advert towards y negative. */
inline const VehicleSpec WreckTaxiSide{"Street/WreckTaxiSide", "Street/WreckTaxiSide:Windows", nullptr, "Street/WreckTaxiSide:Lamps",
	{-248, -91, 0}, {245, 91, 177}, 150.7, -128.1, 33.5, {238, 14, 88}, {-242, -4, 88},
	{
		B::Upright({-246, -8, 12}, {-190, 62, 162}, Surface::Steel),
		B::Upright({-190, -8, 3}, {190, 65, 173}, Surface::Steel),
		B::Upright({190, 4, 12}, {240, 62, 162}, Surface::Steel),
		B::Upright({-112, -57, 12}, {38, -49, 164}, Surface::Steel), // roof
		B::Upright({-104, -91, 78}, {20, -57, 108}, Surface::White), // the advert
		B::Between(104, -9, 38, -53, 10, 166, Surface::White), B::Between(-166, -10, -112, -52, 10, 166, Surface::White),
		{B::Along(-132, 65, -47, 151, -4, 169)},
		B::Upright({119, 58, 146}, {182, 91, 174}, Surface::Asphalt), B::Upright({-160, 58, 146}, {-97, 91, 174}, Surface::Asphalt), // tyres
		B::Upright({119, 58, 3}, {182, 91, 28}, Surface::Asphalt), B::Upright({-160, 58, 3}, {-97, 91, 28}, Surface::Asphalt)}};

/** Its driver opened the bonnet, which hides more than the car does. No windscreen. */
inline const VehicleSpec WreckBonnetUp{"Street/WreckBonnetUp", "Street/WreckBonnetUp:Windows", "Street/WreckBonnetUp:Door", "Street/WreckBonnetUp:Lamps",
	{-222, -88, 0}, {222, 88, 175}, 143.7, -117.7, 32.3, {190, -69, 66}, {-208, -63, 82},
	Parts({
		B::Upright({-220, -83, 26}, {-162, 83, 102}, Surface::Steel), // boot
		B::Upright({-162, -87, 20}, {98, 87, 93}, Surface::Steel),
		B::Upright({98, -86, 20}, {190, 86, 75}, Surface::Steel), // engine
		B::Upright({190, -78, 18}, {216, 78, 74}, Surface::Steel),
		B::Across(100, 97, 183, 172, 74, Surface::Steel, 5), // bonnet
		B::Upright({-116, -58, 134}, {26, 58, 141}, Surface::Steel), // roof
		B::Upright({-40, -66, 93}, {-28, 66, 118}, Surface::Fabric), // seats
		B::Across(-172, 103, -110, 134, 62),
		B::Along(-135, 60, -76, 93, -61, 134), B::Along(-135, 60, 76, 93, 61, 134)}, 143.7, -117.7, 32.3, 86),
	CarSaloon.Hinge, CarSaloon.Opens, CarSaloon.DoorBoxes};

/** Burnt down to the rims: no glass, no tyres, no lamps. */
inline const VehicleSpec WreckBurntSaloon{"Street/WreckBurntSaloon", nullptr, nullptr, nullptr,
	{-225, -93, 0}, {225, 93, 126}, 139, -140, 28, {}, {},
	{
		B::Upright({-223, -80, 2}, {-165, 80, 86}, Surface::Steel), B::Upright({-165, -90, 4}, {85, 90, 84}, Surface::Steel),
		B::Upright({85, -84, 2}, {165, 84, 80}, Surface::Steel), B::Upright({165, -74, 2}, {222, 74, 66}, Surface::Steel),
		B::Upright({-92, -62, 113}, {22, 62, 125}, Surface::Steel)}};

inline const VehicleSpec WreckBurntWagon{"Street/WreckBurntWagon", nullptr, nullptr, nullptr,
	{-242, -99, 0}, {242, 99, 140}, 160, -170, 30, {}, {},
	{
		B::Upright({-240, -86, 0}, {-190, 86, 100}, Surface::Steel), B::Upright({-190, -96, 2}, {90, 96, 92}, Surface::Steel),
		B::Upright({90, -95, 0}, {165, 95, 88}, Surface::Steel), B::Upright({165, -90, 0}, {238, 90, 68}, Surface::Steel),
		B::Upright({-195, -62, 126}, {40, 62, 140}, Surface::Steel)}};

inline const VehicleSpec WreckBurntPolice{"Street/WreckBurntPolice", nullptr, nullptr, nullptr,
	{-247, -97, 0}, {247, 97, 131}, 150, -123, 31, {}, {},
	Parts({
		B::Upright({-245, -88, 22}, {-165, 88, 87}, Surface::Steel), B::Upright({-165, -93, 14}, {90, 93, 84}, Surface::Steel),
		B::Upright({90, -90, 16}, {172, 90, 85}, Surface::Steel), B::Upright({172, -86, 20}, {245, 86, 74}, Surface::Steel),
		B::Upright({-108, -64, 117}, {32, 64, 130}, Surface::Steel)}, 150, -123, 31, 90)};

/** On its roof with the nose down, one door hanging open: one can lie under the boot. */
inline const VehicleSpec WreckOnRoof{"Street/WreckOnRoof", nullptr, nullptr, nullptr,
	{-247, -100, 0}, {247, 97, 174}, 152, -140, 31, {}, {},
	{
		B::Across(243, 22, -245, 137, 90, Surface::Steel, 68),
		B::Upright({-95, -62, 0}, {35, 62, 9}, Surface::Steel), // roof
		B::Upright({-50, -88, 4}, {-38, -64, 80}, Surface::Steel), B::Upright({-50, 64, 4}, {-38, 88, 80}, Surface::Steel), // pillars
		B::Upright({-140, -82, 30}, {-108, -66, 95}, Surface::Steel), B::Upright({-140, 60, 30}, {-108, 76, 95}, Surface::Steel),
		B::Between(-34, 98, -96, 168, 60, 130, Surface::Steel, 8), // door
		B::Upright({120, -95, 45}, {182, -67, 108}, Surface::Asphalt), B::Upright({-146, -96, 110}, {-82, -68, 173}, Surface::Asphalt)}};

/** For whoever needs a burnt-out car and does not mind which. */
inline const VehicleSpec* const Burnt[] = {&WreckBurntSaloon, &WreckBurntWagon, &WreckBurntPolice};

/** What cars are painted with, in linear light: mostly nothing anybody would call a colour. */
inline Vec3 Paint(double luck)
{
	struct Tin
	{
		double Share;
		Vec3 Color;
	};
	static constexpr Tin Tins[] = {{0.21, {0.62, 0.62, 0.60}}, {0.41, {0.010, 0.010, 0.012}}, {0.57, {0.085, 0.090, 0.095}}, {0.73, {0.32, 0.33, 0.34}},
		{0.82, {0.012, 0.028, 0.085}}, {0.90, {0.17, 0.010, 0.012}}, {0.95, {0.24, 0.19, 0.13}}, {1.00, {0.012, 0.040, 0.030}}};
	for (const Tin& tin : Tins)
	{
		if (luck < tin.Share)
		{
			return tin.Color;
		}
	}
	return Tins[0].Color;
}
}

/** What stands in one place, seen from the other: the frame p in f. */
inline Frame Within(const Frame& f, const Frame& p)
{
	const auto turned = [&f](const Vec3& v) { return f.X * v.x + f.Y * v.y + f.Z * v.z; };
	return {f.ToWorld(p.Origin), turned(p.X), turned(p.Y), turned(p.Z)};
}

/** Where the driver's door is once it stands open. */
inline Frame OpenDoor(const VehicleSpec& v)
{
	Frame door;
	door.X = {Exact::Cos(v.Opens), Exact::Sin(v.Opens), 0};
	door.Y = {-Exact::Sin(v.Opens), Exact::Cos(v.Opens), 0};
	door.Origin = v.Hinge - door.X * v.Hinge.x - door.Y * v.Hinge.y;
	return door;
}

/** Puts the models of a vehicle down. The paint counts for those that have no livery; one without lamps has them switched off. */
inline void PlaceVehicle(const VehicleSpec& v, const Frame& at, const Vec3& paint, bool doorOpen, PlacedList& out, bool lampsOn = true)
{
	const Vec3 size{1, 1, 1};
	out.push_back({v.Body, at, size, paint});
	if (v.Windows)
	{
		out.push_back({v.Windows, at});
	}
	if (v.Door)
	{
		out.push_back({v.Door, doorOpen ? Within(at, OpenDoor(v)) : at, size, paint});
	}
	if (v.Lamps && lampsOn)
	{
		out.push_back({v.Lamps, at});
	}
	if (v.Slab)
	{
		out.push_back({v.Slab, at});
	}
}

/** Calls add(frame, half, material, breaks) for every box of a vehicle that stands here. */
template <class Add>
void EachVehicleBox(const VehicleSpec& v, const Frame& at, bool doorOpen, Add&& add)
{
	for (const VehicleBox& b : v.Boxes)
	{
		add(Within(at, b.Box), b.Half, b.Material, b.Breaks);
	}
	if (doorOpen && v.Door)
	{
		const Frame door = Within(at, OpenDoor(v));
		for (const VehicleBox& b : v.DoorBoxes)
		{
			add(Within(door, b.Box), b.Half, b.Material, b.Breaks);
		}
	}
}
}
