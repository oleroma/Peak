// Vehicles that stand about: the models they are drawn with and the boxes that stop people and bullets.
// Everything is measured from the models of Tools/assets/street/build_vehicles.py, in cm. x points to the front, y negative is the
// driver's side, z counts from the road.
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
			{thick * 0.5, half, std::hypot(highX - lowX, highZ - lowZ) * 0.5}, s, s == Surface::Glass};
	}
	/** The same along one side, from the back to the front. */
	static VehicleBox Along(double backX, double frontX, double lowY, double lowZ, double highY, double highZ, Surface s = Surface::Glass, double thick = 1.0)
	{
		const Vec3 up = Normalized({0, highY - lowY, highZ - lowZ});
		return {{{(backX + frontX) * 0.5, (lowY + highY) * 0.5, (lowZ + highZ) * 0.5}, {1, 0, 0}, Cross(up, {1, 0, 0}), up},
			{(frontX - backX) * 0.5, thick * 0.5, std::hypot(highY - lowY, highZ - lowZ) * 0.5}, s, s == Surface::Glass};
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
	door.X = {std::cos(v.Opens), std::sin(v.Opens), 0};
	door.Y = {-std::sin(v.Opens), std::cos(v.Opens), 0};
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
