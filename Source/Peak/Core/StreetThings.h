// What stands on the pavements and in the court of a tower: lamps, hydrants, signs, trees, benches, low walls. Where it stands, what
// of it stops people and bullets, and where its light comes from.
//
//     const size_t from = Outdoor.size();
//     DressCourt(Plan, Outdoor);
//     EachSolid(Outdoor, from, [&](const Frame& at, const Vec3& low, const Vec3& high, Surface stuff) { Add(at, low, high, stuff); });
//
// The glowing lens of a lamp is a part of its own, "Street/LampCobra:Lamps". Where it is not placed with the lamp, the lamp is dark.
//
// Everything follows from the ground plan and from the place itself, so the city's own dice are not touched.
#pragma once

#include "Ballistics.h"
#include "GroundDress.h"

#include <algorithm>
#include <cstring>
#include <iterator>
#include <string_view>
#include <utility>
#include <vector>

namespace PeakCore
{
struct ThingSpec
{
	const char* Model;
	Vec3 Low, High; // what one runs into. A model with several boxes has several rows
	bool Solid;     // or only looked at
	Vec3 Lens;      // where its light comes from
	bool Lit;       // it has a part Lamps
	Surface Stuff;  // what a bullet meets
};

inline constexpr ThingSpec StreetThingTable[] = {
	// The table begins, written by Tools/assets/street/furniture_table.py
	{"Street/AlderDoor", {0, -1, 0}, {35, 22, 335}, true, {200, 145, 290}, true, Surface::Concrete},
	{"Street/AlderDoor", {365, -1, 0}, {400, 22, 335}, true, {200, 145, 290}, true, Surface::Concrete},
	{"Street/AlderDoor", {35, -2, 0}, {110, 0, 335}, true, {200, 145, 290}, true, Surface::Glass},
	{"Street/AlderDoor", {290, -2, 0}, {365, 0, 335}, true, {200, 145, 290}, true, Surface::Glass},
	{"Street/AlderDoor", {110, -2, 240}, {290, 0, 335}, true, {200, 145, 290}, true, Surface::Glass},
	{"Street/AlderDoor", {101, 5, 0}, {105, 92, 236}, true, {200, 145, 290}, true, Surface::Glass},
	{"Street/AlderDoor", {0, 1, 296}, {400, 285, 321}, true, {200, 145, 290}, true, Surface::Steel},
	{"Street/AlderDoor", {292, 5, 0}, {304, 38, 13}, true, {200, 145, 290}, true, Surface::Steel},
	{"Street/AlderDoor", {302, 36, 0}, {316, 70, 13}, true, {200, 145, 290}, true, Surface::Steel},
	{"Street/AlderDoor", {292, 5, 102}, {304, 38, 108}, true, {200, 145, 290}, true, Surface::Steel},
	{"Street/AlderDoor", {302, 36, 102}, {316, 70, 108}, true, {200, 145, 290}, true, Surface::Steel},
	{"Street/AlderDoor", {318, 80, 0}, {326, 88, 230}, true, {200, 145, 290}, true, Surface::Steel},
	{"Street/AlderDoorTerrace", {0, -20, 0}, {103, 0, 90}, true, {0, 0, 0}, false, Surface::Steel},
	{"Street/AlderDoorTerrace", {297, -20, 0}, {400, 0, 90}, true, {0, 0, 0}, false, Surface::Steel},
	{"Street/AlderDoorTerrace", {103, -10, 0}, {110, 9, 335}, true, {0, 0, 0}, false, Surface::Steel},
	{"Street/AlderDoorTerrace", {290, -10, 0}, {297, 9, 335}, true, {0, 0, 0}, false, Surface::Steel},
	{"Street/AlderDoorTerrace", {110, -10, 240}, {290, 7, 248}, true, {0, 0, 0}, false, Surface::Steel},
	{"Street/AlderDoorTerrace", {0, -4, 90}, {103, -2, 335}, true, {0, 0, 0}, false, Surface::Glass},
	{"Street/AlderDoorTerrace", {297, -4, 90}, {400, -2, 335}, true, {0, 0, 0}, false, Surface::Glass},
	{"Street/AlderDoorTerrace", {110, -4, 248}, {290, -2, 335}, true, {0, 0, 0}, false, Surface::Glass},
	{"Street/AlderEdge", {0, -1.9, -26}, {400, 27.1, 334.7}, false, {200, 13, -29}, true, Surface::Steel},
	{"Street/AlderEdgeCornerLeft", {-27, -1.9, -26}, {400, 27.1, 334.7}, false, {200, 13, -29}, true, Surface::Steel},
	{"Street/AlderEdgeCornerRight", {0, -1.9, -26}, {427, 27.1, 334.7}, false, {200, 13, -29}, true, Surface::Steel},
	{"Street/AlderFoot", {0, -1, 0}, {35, 22, 335}, true, {0, 0, 0}, false, Surface::Concrete},
	{"Street/AlderFoot", {365, -1, 0}, {400, 22, 335}, true, {0, 0, 0}, false, Surface::Concrete},
	{"Street/AlderFootCornerLeft", {-22, -1, 0}, {35, 22, 335}, true, {0, 0, 0}, false, Surface::Concrete},
	{"Street/AlderFootCornerLeft", {365, -1, 0}, {400, 22, 335}, true, {0, 0, 0}, false, Surface::Concrete},
	{"Street/AlderFootCornerRight", {0, -1, 0}, {35, 22, 335}, true, {0, 0, 0}, false, Surface::Concrete},
	{"Street/AlderFootCornerRight", {365, -1, 0}, {422, 22, 335}, true, {0, 0, 0}, false, Surface::Concrete},
	{"Street/AlderShut", {0, -1, 0}, {35, 22, 335}, true, {200, 145, 290}, true, Surface::Concrete},
	{"Street/AlderShut", {365, -1, 0}, {400, 22, 335}, true, {200, 145, 290}, true, Surface::Concrete},
	{"Street/AlderShut", {108, -69, 0}, {111, 63, 232}, true, {200, 145, 290}, true, Surface::Glass},
	{"Street/AlderShut", {289, -69, 0}, {292, 63, 232}, true, {200, 145, 290}, true, Surface::Glass},
	{"Street/AlderShut", {198, -87, 0}, {201, 81, 228}, true, {200, 145, 290}, true, Surface::Glass},
	{"Street/AlderShut", {107, -96, 232}, {293, 90, 253}, true, {200, 145, 290}, true, Surface::Steel},
	{"Street/AlderShut", {0, 1, 296}, {400, 285, 321}, true, {200, 145, 290}, true, Surface::Steel},
	{"Street/Barrel", {-24, -24, 0}, {24, 24, 97}, true, {0, 0, 0}, false, Surface::White},
	{"Street/BarrierJersey", {-150, -30, 0}, {150, 30, 10}, true, {0, 0, 0}, false, Surface::Concrete},
	{"Street/BarrierJersey", {-150, -20, 10}, {150, 20, 33}, true, {0, 0, 0}, false, Surface::Concrete},
	{"Street/BarrierJersey", {-150, -10, 33}, {150, 10, 81}, true, {0, 0, 0}, false, Surface::Steel},
	{"Street/BarrierPolice", {-122, -3, 82}, {122, 3, 104}, true, {0, 0, 0}, false, Surface::Wood},
	{"Street/BarrierPolice", {-93, -26, 0}, {-83, 26, 60}, true, {0, 0, 0}, false, Surface::Wood},
	{"Street/BarrierPolice", {83, -26, 0}, {93, 26, 60}, true, {0, 0, 0}, false, Surface::Wood},
	{"Street/BarrierSteel", {-116, -3, 0}, {116, 3, 60}, true, {0, 0, 0}, false, Surface::Fabric},
	{"Street/BasketFallen", {-40, -40, 0}, {60, 40, 58}, true, {0, 0, 0}, false, Surface::White},
	{"Street/BasketFull", {-28, -28, 0}, {28, 28, 92}, true, {0, 0, 0}, false, Surface::White},
	{"Street/Bench", {-96, -37, 0}, {96, 30, 86.7}, true, {0, 0, 0}, false, Surface::Wood},
	{"Street/BikeRack", {-45, -5, 0}, {45, 14, 92}, true, {0, 0, 0}, false, Surface::Steel},
	{"Street/BirchDoor", {35, -25, 0}, {108, 0, 335}, true, {0, 0, 0}, false, Surface::Concrete},
	{"Street/BirchDoor", {292, -25, 0}, {365, 0, 335}, true, {0, 0, 0}, false, Surface::Concrete},
	{"Street/BirchDoor", {108, -25, 243}, {292, 0, 335}, true, {0, 0, 0}, false, Surface::Concrete},
	{"Street/BirchDoor", {88, 0, 0}, {108, 24, 262}, true, {0, 0, 0}, false, Surface::Concrete},
	{"Street/BirchDoor", {292, 0, 0}, {312, 24, 262}, true, {0, 0, 0}, false, Surface::Concrete},
	{"Street/Bollard", {-13, -13, 0}, {13, 13, 99.6}, true, {0, 0, 0}, false, Surface::Steel},
	{"Street/BusShelter", {-155, -5, 232}, {155, 125, 242}, true, {-60, 60, 130}, true, Surface::Steel},
	{"Street/BusShelter", {-150, -2, 0}, {-144, 4, 232}, true, {-60, 60, 130}, true, Surface::Steel},
	{"Street/BusShelter", {-3, -2, 0}, {3, 4, 232}, true, {-60, 60, 130}, true, Surface::Steel},
	{"Street/BusShelter", {144, -2, 0}, {150, 4, 232}, true, {-60, 60, 130}, true, Surface::Steel},
	{"Street/BusShelter", {-147, -1, 26}, {147, 3, 31}, true, {-60, 60, 130}, true, Surface::Steel},
	{"Street/BusShelter", {-147, -1, 206}, {147, 3, 211}, true, {-60, 60, 130}, true, Surface::Steel},
	{"Street/BusShelter", {-154, 4, 20}, {-140, 118, 34}, true, {-60, 60, 130}, true, Surface::Steel},
	{"Street/BusShelter", {-154, 4, 206}, {-140, 118, 220}, true, {-60, 60, 130}, true, Surface::Steel},
	{"Street/BusShelter", {-154, 110, 0}, {-140, 118, 232}, true, {-60, 60, 130}, true, Surface::Steel},
	{"Street/BusShelter", {-154, 4, 20}, {-140, 12, 220}, true, {-60, 60, 130}, true, Surface::Steel},
	{"Street/BusShelter", {-90, 14, 42}, {125, 48, 47}, true, {-60, 60, 130}, true, Surface::Wood},
	{"Street/BusShelter", {-70, 20, 0}, {-65, 42, 42}, true, {-60, 60, 130}, true, Surface::Steel},
	{"Street/BusShelter", {100, 20, 0}, {105, 42, 42}, true, {-60, 60, 130}, true, Surface::Steel},
	{"Street/BusShelter", {-144, 0, 31}, {147, 2, 206}, true, {-60, 60, 130}, true, Surface::Glass},
	{"Street/BusShelter", {-149, 12, 34}, {-145, 110, 206}, true, {-60, 60, 130}, true, Surface::Light},
	{"Street/BusShelter", {-60, 48, 226}, {60, 76, 231}, true, {-60, 60, 130}, true, Surface::Light},
	{"Street/BusShelterBroken", {-155, -5, 232}, {155, 125, 242}, true, {0, 0, 0}, false, Surface::Steel},
	{"Street/BusShelterBroken", {-150, -2, 0}, {-144, 4, 232}, true, {0, 0, 0}, false, Surface::Steel},
	{"Street/BusShelterBroken", {-3, -2, 0}, {3, 4, 232}, true, {0, 0, 0}, false, Surface::Steel},
	{"Street/BusShelterBroken", {144, -2, 0}, {150, 4, 232}, true, {0, 0, 0}, false, Surface::Steel},
	{"Street/BusShelterBroken", {-147, -1, 26}, {147, 3, 31}, true, {0, 0, 0}, false, Surface::Steel},
	{"Street/BusShelterBroken", {-147, -1, 206}, {147, 3, 211}, true, {0, 0, 0}, false, Surface::Steel},
	{"Street/BusShelterBroken", {-154, 4, 20}, {-140, 118, 34}, true, {0, 0, 0}, false, Surface::Steel},
	{"Street/BusShelterBroken", {-154, 4, 206}, {-140, 118, 220}, true, {0, 0, 0}, false, Surface::Steel},
	{"Street/BusShelterBroken", {-154, 110, 0}, {-140, 118, 232}, true, {0, 0, 0}, false, Surface::Steel},
	{"Street/BusShelterBroken", {-154, 4, 20}, {-140, 12, 220}, true, {0, 0, 0}, false, Surface::Steel},
	{"Street/BusShelterBroken", {-90, 14, 42}, {125, 48, 47}, true, {0, 0, 0}, false, Surface::Wood},
	{"Street/BusShelterBroken", {-70, 20, 0}, {-65, 42, 42}, true, {0, 0, 0}, false, Surface::Steel},
	{"Street/BusShelterBroken", {100, 20, 0}, {105, 42, 42}, true, {0, 0, 0}, false, Surface::Steel},
	{"Street/BusShelterBroken", {-149, 12, 34}, {-145, 110, 206}, true, {0, 0, 0}, false, Surface::White},
	{"Street/BusStop", {-11, -11, 0}, {11, 11, 12}, true, {0, 0, 0}, false, Surface::Steel},
	{"Street/BusStop", {-5, -5, 0}, {5, 5, 312}, true, {0, 0, 0}, false, Surface::Steel},
	{"Street/CafeChair", {-28.7, -33.1, 0}, {28.7, 33.1, 85.9}, true, {0, 0, 0}, false, Surface::Steel},
	{"Street/CafeChairFallen", {-33.5, -52.8, 0}, {33.5, 52.8, 61.7}, true, {0, 0, 0}, false, Surface::Steel},
	{"Street/CafeTable", {-34.6, -34.6, 0}, {34.6, 34.6, 72.6}, true, {0, 0, 0}, false, Surface::Steel},
	{"Street/CafeUmbrella", {-112, -90, 0}, {112, -5, 235}, true, {0, 0, 0}, false, Surface::Fabric},
	{"Street/CafeUmbrellaUp", {-24, -24, 0}, {24, 24, 8}, true, {0, 0, 0}, false, Surface::Steel},
	{"Street/CafeUmbrellaUp", {-3, -3, 0}, {3, 3, 240}, true, {0, 0, 0}, false, Surface::Steel},
	{"Street/Cone", {-18.5, -18.5, 0}, {18.5, 18.5, 71.4}, false, {0, 0, 0}, false, Surface::Steel},
	{"Street/CourtBand", {-150, -14, 0}, {150, 14, 1.4}, false, {0, 0, 0}, false, Surface::Steel},
	{"Street/CourtBed", {-150, -70, 0}, {150, 70, 48}, true, {0, 0, 0}, false, Surface::Concrete},
	{"Street/CourtBedTree", {-160, -160, 0}, {160, 160, 48}, true, {0, 0, 0}, false, Surface::Concrete},
	{"Street/CourtBench", {-110, -24, 0}, {110, 24, 45}, true, {0, 0, 0}, false, Surface::Wood},
	{"Street/CourtBollard", {-7, -7, 0}, {7, 7, 95}, true, {0, 0, 79}, true, Surface::Steel},
	{"Street/CourtFlagpole", {-40, -40, 0}, {40, 40, 12}, true, {0, 0, 0}, false, Surface::Concrete},
	{"Street/CourtFlagpole", {-8, -8, 0}, {8, 8, 1050}, true, {0, 0, 0}, false, Surface::Steel},
	{"Street/CourtGrate", {-86, -86, 0}, {86, 86, 1.9}, false, {0, 0, 0}, false, Surface::Steel},
	{"Street/CourtLight", {-9, -9, 0}, {9, 9, 410}, true, {0, 0, 350}, true, Surface::Steel},
	{"Street/CourtLightFallen", {-13, -13, 0}, {13, 13, 12}, true, {0, 0, 0}, false, Surface::Steel},
	{"Street/CourtLightFallen", {24, 2, 0}, {225, 48, 20}, true, {0, 0, 0}, false, Surface::Steel},
	{"Street/CourtLightFallen", {225, 26, 0}, {420, 70, 20}, true, {0, 0, 0}, false, Surface::Steel},
	{"Street/CourtPaverA", {-149.7, -149.7, 0}, {149.7, 149.7, 1.3}, false, {0, 0, 0}, false, Surface::Steel},
	{"Street/CourtPaverB", {-149.7, -149.7, 0}, {149.7, 149.7, 1.3}, false, {0, 0, 0}, false, Surface::Steel},
	{"Street/CourtSculpture", {-197, 11, 116}, {-149, 78, 255}, true, {0, 0, 0}, false, Surface::Steel},
	{"Street/CourtSculpture", {-187, 35, 60}, {-120, 81, 154}, true, {0, 0, 0}, false, Surface::Steel},
	{"Street/CourtSculpture", {-158, -2, 26}, {-70, 73, 98}, true, {0, 0, 0}, false, Surface::Steel},
	{"Street/CourtSculpture", {-108, -49, 15}, {19, 36, 64}, true, {0, 0, 0}, false, Surface::Steel},
	{"Street/CourtSculpture", {-19, -78, 15}, {108, -11, 64}, true, {0, 0, 0}, false, Surface::Steel},
	{"Street/CourtSculpture", {70, -81, 26}, {158, -35, 98}, true, {0, 0, 0}, false, Surface::Steel},
	{"Street/CourtSculpture", {120, -73, 60}, {187, 2, 154}, true, {0, 0, 0}, false, Surface::Steel},
	{"Street/CourtSculpture", {149, -36, 116}, {197, 49, 255}, true, {0, 0, 0}, false, Surface::Steel},
	{"Street/CourtSign", {-140, -24, 0}, {140, 24, 9}, true, {0, 0, 0}, false, Surface::Concrete},
	{"Street/CourtSign", {-130, -15, 0}, {130, 15, 104}, true, {0, 0, 0}, false, Surface::Concrete},
	{"Street/CourtStage", {-356, -286, 0}, {356, 286, 14}, true, {0, 0, 0}, false, Surface::Concrete},
	{"Street/CourtStage", {-318, -248, 14}, {318, 248, 28}, true, {0, 0, 0}, false, Surface::Concrete},
	{"Street/CourtStage", {-280, -210, 28}, {280, 210, 42}, true, {0, 0, 0}, false, Surface::Concrete},
	{"Street/CourtWall", {-120, -23, 0}, {120, 23, 46}, true, {0, 0, 0}, false, Surface::Concrete},
	{"Street/CourtWallBroken", {-120, -23, 0}, {-14, 23, 46}, true, {0, 0, 0}, false, Surface::Concrete},
	{"Street/CourtWallBroken", {24, -36, 0}, {122, 22, 33}, true, {0, 0, 0}, false, Surface::Concrete},
	{"Street/CourtWallHigh", {-120, -19, 0}, {120, 19, 98}, true, {0, 0, 0}, false, Surface::Concrete},
	{"Street/FenceChain", {-160, -34, 0}, {-136, 34, 14}, true, {0, 0, 0}, false, Surface::Concrete},
	{"Street/FenceChain", {136, -34, 0}, {160, 34, 14}, true, {0, 0, 0}, false, Surface::Concrete},
	{"Street/FenceChain", {-150, -3, 14}, {0, 4, 200}, true, {0, 0, 0}, false, Surface::Fabric},
	{"Street/FenceChain", {0, -3, 14}, {150, 4, 60}, true, {0, 0, 0}, false, Surface::Fabric},
	{"Street/FoodCart", {-97, -48, 0}, {97, 48, 100}, true, {0, 0, 0}, false, Surface::White},
	{"Street/FoodCart", {-36, -32, 100}, {-32, -28, 250}, true, {0, 0, 0}, false, Surface::White},
	{"Street/Hydrant", {-16, -14, 0}, {16, 19, 80}, true, {0, 0, 0}, false, Surface::Steel},
	{"Street/Hydrant", {-58, 0, 0}, {-46, 12, 94}, true, {0, 0, 0}, false, Surface::Steel},
	{"Street/Hydrant", {48, -2, 0}, {60, 10, 91}, true, {0, 0, 0}, false, Surface::Steel},
	{"Street/HydrantAlone", {-24, -24, 0}, {24, 24, 79.9}, true, {0, 0, 0}, false, Surface::Steel},
	{"Street/HydrantTorn", {-16, -16, 0}, {16, 16, 9}, true, {0, 0, 0}, false, Surface::Steel},
	{"Street/HydrantTorn", {0, 20, 0}, {70, 85, 30}, true, {0, 0, 0}, false, Surface::Steel},
	{"Street/HydrantTorn", {-62, -6, 0}, {-40, 30, 94}, true, {0, 0, 0}, false, Surface::Steel},
	{"Street/LampBent", {-17, -17, 0}, {17, 17, 5}, true, {31.9, 348.2, 292.9}, false, Surface::Steel},
	{"Street/LampBent", {-10, -10, 0}, {10, 10, 216}, true, {31.9, 348.2, 292.9}, false, Surface::Steel},
	{"Street/LampBent", {-8, 0, 205}, {30, 160, 330}, true, {31.9, 348.2, 292.9}, false, Surface::Steel},
	{"Street/LampCobra", {-17, -17, 0}, {17, 17, 5}, true, {0, 115, 550}, true, Surface::Steel},
	{"Street/LampCobra", {-10, -10, 0}, {10, 10, 561}, true, {0, 115, 550}, true, Surface::Steel},
	{"Street/LampCobraTall", {-17, -17, 0}, {17, 17, 5}, true, {0, 215, 849}, true, Surface::Steel},
	{"Street/LampCobraTall", {-10, -10, 0}, {10, 10, 860}, true, {0, 215, 849}, true, Surface::Steel},
	{"Street/LampCrook", {-25, -25, 0}, {25, 25, 60}, true, {0, 120, 434}, true, Surface::Steel},
	{"Street/LampCrook", {-12, -12, 0}, {12, 12, 560}, true, {0, 120, 434}, true, Surface::Steel},
	{"Street/LinkKiosk", {-20, -50, 0}, {20, 50, 292}, true, {0, 0, 0}, false, Surface::White},
	{"Street/LinkKioskDark", {-20, -50, 0}, {20, 50, 292}, true, {0, 0, 0}, false, Surface::White},
	{"Street/MailBox", {-27, -25, 0}, {27, 28.6, 122.8}, true, {0, 0, 0}, false, Surface::White},
	{"Street/MuniMeter", {-20, -16.3, 0}, {20, 16.7, 211.8}, true, {0, 0, 0}, false, Surface::White},
	{"Street/NewsBoxes", {-69.2, -24.4, 0}, {70.3, 82.1, 121}, true, {0, 0, 0}, false, Surface::White},
	{"Street/ParkingMeter", {-5, -5, 0}, {5, 5, 137}, true, {0, 0, 0}, false, Surface::Steel},
	{"Street/Planter", {-62, -25, 0}, {62, 25, 56}, true, {0, 0, 0}, false, Surface::Concrete},
	{"Street/RelayBox", {-27, -25, 0}, {27, 26.4, 122.8}, true, {0, 0, 0}, false, Surface::White},
	{"Street/RoadPlate", {-145.4, -97.9, 0}, {144.5, 101.9, 1.9}, false, {0, 0, 0}, false, Surface::Steel},
	{"Street/ScaffoldBay", {-120, -58, 0}, {120, 60, 5}, true, {0, 0, 0}, false, Surface::Steel},
	{"Street/ScaffoldBay", {-120, 54, 5}, {120, 60, 108}, true, {0, 0, 0}, false, Surface::Steel},
	{"Street/ScaffoldBayTorn", {-120, -58, 0}, {120, 14, 5}, true, {0, 0, 0}, false, Surface::Steel},
	{"Street/ScaffoldBayTorn", {-120, 54, 5}, {120, 60, 108}, true, {0, 0, 0}, false, Surface::Steel},
	{"Street/ScaffoldFrame", {-3, -62, 0}, {3, -32, 200}, true, {0, 0, 0}, false, Surface::Steel},
	{"Street/ScaffoldFrame", {-3, 32, 0}, {3, 62, 200}, true, {0, 0, 0}, false, Surface::Steel},
	{"Street/ShedBay", {-120, -131, 262}, {120, 127, 284}, true, {0, 0, 248}, true, Surface::Wood},
	{"Street/ShedBay", {-120, 121, 262}, {120, 127, 374}, true, {0, 0, 248}, true, Surface::Wood},
	{"Street/ShedBayBills", {-120, -131, 262}, {120, 127, 284}, true, {0, 0, 248}, true, Surface::Wood},
	{"Street/ShedBayBills", {-120, 121, 262}, {120, 127, 374}, true, {0, 0, 248}, true, Surface::Wood},
	{"Street/ShedBrace", {-120, 3, 0}, {120, 11, 60}, true, {0, 0, 0}, false, Surface::Fabric},
	{"Street/ShedEnd", {-5, -131, 262}, {2, 127, 374}, true, {0, 0, 0}, false, Surface::Wood},
	{"Street/ShedFallen", {-120, 40, 0}, {120, 130, 80}, true, {0, 0, 0}, false, Surface::Wood},
	{"Street/ShedFallen", {-120, -30, 0}, {120, 40, 140}, true, {0, 0, 0}, false, Surface::Wood},
	{"Street/ShedFallen", {-124, -120, 0}, {-108, -96, 200}, true, {0, 0, 0}, false, Surface::Steel},
	{"Street/ShedFallen", {108, -120, 0}, {124, -96, 200}, true, {0, 0, 0}, false, Surface::Steel},
	{"Street/ShedFallen", {-120, -120, 150}, {120, -30, 225}, true, {0, 0, 0}, false, Surface::Wood},
	{"Street/ShedPosts", {-6, -118, 0}, {6, -106, 262}, true, {0, 0, 0}, false, Surface::Steel},
	{"Street/ShedPosts", {-6, 106, 0}, {6, 118, 262}, true, {0, 0, 0}, false, Surface::Steel},
	{"Street/SignBent", {-6, -5, 0}, {6, 60, 90}, true, {0, 0, 0}, false, Surface::Steel},
	{"Street/SignBent", {-14, 40, 40}, {34, 240, 140}, true, {0, 0, 0}, false, Surface::Steel},
	{"Street/SignLoading", {-5, -5, 0}, {5, 5, 230}, true, {0, 0, 0}, false, Surface::Steel},
	{"Street/SignNoStanding", {-5, -5, 0}, {5, 5, 230}, true, {0, 0, 0}, false, Surface::Steel},
	{"Street/SignOneWay", {-5, -5, 0}, {5, 5, 230}, true, {0, 0, 0}, false, Surface::Steel},
	{"Street/SignParking", {-5, -5, 0}, {5, 5, 230}, true, {0, 0, 0}, false, Surface::Steel},
	{"Street/SignStop", {-5, -5, 0}, {5, 5, 230}, true, {0, 0, 0}, false, Surface::Steel},
	{"Street/SignStreetNames", {-5, -5, 0}, {5, 5, 334}, true, {0, 0, 0}, false, Surface::Steel},
	{"Street/SignalCabinet", {-46, -29, 0}, {46, 29, 178.2}, true, {0, 0, 0}, false, Surface::White},
	{"Street/SignalHanging", {-39.7, -16.3, -216.9}, {36.6, 35.9, 0.2}, false, {0, 0, 0}, false, Surface::Steel},
	{"Street/SignalMast", {-22, -22, 0}, {22, 22, 8}, true, {0, 0, 0}, false, Surface::Steel},
	{"Street/SignalMast", {-13, -13, 0}, {13, 13, 690}, true, {0, 0, 0}, false, Surface::Steel},
	{"Street/SignalPole", {-19, -19, 0}, {19, 19, 38}, true, {0, 0, 0}, false, Surface::Steel},
	{"Street/SignalPole", {-7, -7, 0}, {7, 7, 352}, true, {0, 0, 0}, false, Surface::Steel},
	{"Street/SteamStack", {-32, -32, 0}, {32, 32, 240}, true, {0, 0, 0}, false, Surface::Steel},
	{"Street/SubwayEntrance", {-76, -88, 0}, {192, -74, 120}, true, {182, 81, 224}, true, Surface::Steel},
	{"Street/SubwayEntrance", {-76, 74, 0}, {192, 88, 120}, true, {182, 81, 224}, true, Surface::Steel},
	{"Street/SubwayEntrance", {-76, -74, 0}, {-62, 74, 120}, true, {182, 81, 224}, true, Surface::Steel},
	{"Street/SubwayEntrance", {-24, -74, -102}, {-15, 74, 8}, true, {182, 81, 224}, true, Surface::Steel},
	{"Street/TreePearA", {-14, -14, 0}, {14, 14, 205}, true, {0, 0, 0}, false, Surface::Wood},
	{"Street/TreePearB", {-10, -10, 0}, {10, 10, 195}, true, {0, 0, 0}, false, Surface::Wood},
	{"Street/TreePlaneA", {-19, -19, 0}, {19, 19, 270}, true, {0, 0, 0}, false, Surface::Wood},
	{"Street/UtilityBox", {-31, -26, 0}, {31, 27, 117}, true, {0, 0, 0}, false, Surface::White},
	// The table ends
};

/** The rows of a model, from the first to the one behind the last. */
inline std::pair<const ThingSpec*, const ThingSpec*> SpecsOf(std::string_view model)
{
	const ThingSpec* first = std::lower_bound(std::begin(StreetThingTable), std::end(StreetThingTable), model, [](const ThingSpec& row, std::string_view id) { return std::string_view(row.Model) < id; });
	const ThingSpec* last = first;
	while (last != std::end(StreetThingTable) && last->Model == model)
	{
		++last;
	}
	return {first, last};
}

/** Calls `set(frame, low, high, stuff)` for each box of the placed models, from the one with this number on. */
template <class Set>
void EachSolid(const PlacedList& placed, size_t from, const Set& set)
{
	for (size_t i = from; i < placed.size(); ++i)
	{
		const auto rows = SpecsOf(placed[i].Model);
		for (const ThingSpec* row = rows.first; row != rows.second; ++row)
		{
			if (row->Solid)
			{
				const Vec3& by = placed[i].Scale;
				set(placed[i].At, Vec3{row->Low.x * by.x, row->Low.y * by.y, row->Low.z * by.z}, Vec3{row->High.x * by.x, row->High.y * by.y, row->High.z * by.z}, row->Stuff);
			}
		}
	}
}

/** Calls `set(where, piece)` for each lamp that burns: each part Lamps that was placed. */
template <class Set>
void EachLight(const PlacedList& placed, size_t from, const Set& set)
{
	for (size_t i = from; i < placed.size(); ++i)
	{
		const std::string_view model = placed[i].Model;
		const size_t part = model.rfind(":Lamps");
		const auto rows = SpecsOf(model.substr(0, part));
		if (part != std::string_view::npos && rows.first != rows.second && rows.first->Lit)
		{
			const Vec3 &lens = rows.first->Lens, &by = placed[i].Scale;
			set(placed[i].At.ToWorld({lens.x * by.x, lens.y * by.y, lens.z * by.z}), placed[i]);
		}
	}
}

/** Whether a piece stands this far from everything placed since `from`, seen from above. What stands on another thing is no trouble. */
inline bool HasRoom(const Placed& piece, const PlacedList& placed, size_t from, double apart)
{
	struct Spot
	{
		Vec3 Middle, X, Y;
		double Low, High;
	};
	const auto spot = [](const Frame& at, const Vec3& low, const Vec3& high)
	{
		const Vec3 middle = at.ToWorld((low + high) * 0.5);
		return Spot{middle, at.X * ((high.x - low.x) * 0.5), at.Y * ((high.y - low.y) * 0.5), middle.z + (low.z - high.z) * 0.5, middle.z + (high.z - low.z) * 0.5};
	};
	const auto gap = [](const Spot& a, const Spot& b)
	{
		double best = -1e30;
		for (const Vec3& side : {a.X, a.Y, b.X, b.Y})
		{
			const Vec3 axis = Normalized(side);
			const double reach = std::fabs(Dot(a.X, axis)) + std::fabs(Dot(a.Y, axis)) + std::fabs(Dot(b.X, axis)) + std::fabs(Dot(b.Y, axis));
			best = std::max(best, std::fabs(Dot(b.Middle - a.Middle, axis)) - reach);
		}
		return best;
	};
	std::vector<Spot> own;
	EachSolid({piece}, 0, [&](const Frame& at, const Vec3& low, const Vec3& high, Surface) { own.push_back(spot(at, low, high)); });
	bool room = true;
	EachSolid(placed, from, [&](const Frame& at, const Vec3& low, const Vec3& high, Surface)
	{
		const Spot other = spot(at, low, high);
		room = room && std::none_of(own.begin(), own.end(), [&](const Spot& mine) { return mine.Low < other.High - 1.0 && mine.High > other.Low + 1.0 && gap(mine, other) < apart; });
	});
	return room;
}

/** The court between the two wings of a tower. The way leads from the door in its inner corner to the corner of the street. To the
 *  left the view stays open to the fallen tower: low walls, a platform with a sculpture. To the right stand trees and tables. */
struct Court
{
	static constexpr double Way = 200.0;    // free on both sides of the line from the door to the street
	static constexpr double Strip = 300.0;  // free along both wings
	static constexpr double Paved = 1.0;    // above the pavement: things stand in the stone, not on it
	static constexpr double Paver = 300.0;

	enum class Fate { Stays, Slides, Breaks, Falls }; // what the wreck does to a piece that it reaches

	struct Piece
	{
		const char* Model;
		double X, Y, Turn; // along the way, to its right, degrees
		Fate When = Fate::Stays;
		double Up = 0.0, Size = 1.0;
	};

	Frame Door;                     // on the paving: x the way to the street, y to its right
	Frame Left;                     // on the paving at the door: x along the left wing, y along the right one
	double Wide = 0.0, Deep = 0.0;  // lengths of the left and the right wing

	/** Looks for a tower whose base has an inner corner at a paved block. */
	static bool Find(const StreetPlan& plan, Court& court)
	{
		for (const Footprint& base : plan.Towers)
		{
			double area = 0.0;
			for (size_t i = 0; i < base.size(); ++i)
			{
				const Vec3 &a = base[i], &b = base[(i + 1) % base.size()];
				area += a.x * b.y - a.y * b.x;
			}
			for (size_t i = 0; i < base.size(); ++i)
			{
				const Vec3 &at = base[i], before = base[(i + base.size() - 1) % base.size()] - at, after = base[(i + 1) % base.size()] - at;
				if ((after.x * before.y - after.y * before.x) * area > 0.0 || std::fabs(Dot(Normalized(before), Normalized(after))) > 0.05)
				{
					continue;
				}
				const Vec3 origin{at.x, at.y, StreetPlan::Pavement + Paved}, up{0, 0, 1};
				const Vec3 x = Normalized(Normalized(before) + Normalized(after)), y = Cross(up, x);
				const bool afterIsLeft = Dot(after, y) < 0.0;
				const Vec3 &left = afterIsLeft ? after : before, &right = afterIsLeft ? before : after;
				court.Door = {origin, x, y, up};
				court.Left = {origin, Normalized(left), Cross(up, Normalized(left)), up};
				court.Wide = Length(left);
				court.Deep = Length(right);
				return true;
			}
		}
		return false;
	}

	/** How badly the fallen tower hit this place: 0 not at all, 1 at its foot, above 1 nothing is left. */
	static double Hit(const StreetPlan& plan, const Vec3& at)
	{
		constexpr double Reach = 1400.0;
		constexpr int Steps = 14;
		for (int n = 0; n < Steps; ++n)
		{
			if (plan.InWreckage(at, Reach * n / Steps))
			{
				return n == 0 ? 2.0 : 1.0 - static_cast<double>(n) / Steps;
			}
		}
		return 0.0;
	}

	/** Away from the middle of what fell. */
	static Vec3 AwayFrom(const StreetPlan& plan, const Vec3& at)
	{
		Vec3 away{0, 0, 0};
		double nearest = 1e30;
		for (const Footprint& area : plan.Fallen)
		{
			Vec3 middle{0, 0, 0};
			for (const Vec3& p : area)
			{
				middle = middle + p * (1.0 / static_cast<double>(area.size()));
			}
			const Vec3 from{at.x - middle.x, at.y - middle.y, 0};
			if (Length(from) < nearest)
			{
				nearest = Length(from);
				away = Normalized(from, {1, 0, 0});
			}
		}
		return away;
	}

	void Pave(const StreetPlan& plan, PlacedList& out) const
	{
		const int columns = std::max(static_cast<int>(std::lround(Wide / Paver)), 1), rows = std::max(static_cast<int>(std::lround(Deep / Paver)), 1);
		const double sx = Wide / columns, sy = Deep / rows;
		for (int i = 0; i < columns; ++i)
		{
			for (int k = 0; k < rows; ++k)
			{
				Frame at = GroundDress::On(Left, {(i + 0.5) * sx, (k + 0.5) * sy, -Paved});
				const double hit = Hit(plan, at.Origin);
				if (hit > 1.0)
				{
					continue;
				}
				GroundDress::Dice dice(at.Origin, 51);
				const bool other = (i + k) % 2 != 0;
				if (hit > 0.45) // the ground jumped here
				{
					const double lean = 0.007 * hit * dice.Next(), where = dice.Range(0.0, 2.0 * Pi);
					at = Leaning(at, at.X * Exact::Cos(where) + at.Y * Exact::Sin(where), lean);
					at.Origin.z += lean * Paver * 0.5;
				}
				if (dice.Next() < 0.5)
				{
					at = GroundDress::On(at, {0, 0, 0}, Pi);
				}
				out.push_back({other ? "Street/CourtPaverB" : "Street/CourtPaverA", at, {sx / Paver, sy / Paver, 1}, GroundDress::Grey(0.9 + 0.1 * GroundDress::Slowly(at.Origin, 640.0, 52) + dice.Range(-0.03, 0.04), 0.004), dice.Next()});
			}
		}
		for (const double side : {-1.0, 1.0}) // two bands show the way
		{
			for (double x = 470.0; x + 150.0 < (Wide + Deep) * 0.5 * 1.4142 - Way; x += 300.0)
			{
				out.push_back({"Street/CourtBand", GroundDress::On(Door, {x, side * (Way + 6.0), 0.1 - Paved}), {1, 1, 1}, {1, 1, 1}, 0.5});
			}
		}
	}

	static Frame Leaning(const Frame& f, const Vec3& to, double angle)
	{
		const Vec3 axis = Normalized(Cross(f.Z, to), f.X);
		return {f.Origin, RotateAround(f.X, axis, angle), RotateAround(f.Y, axis, angle), RotateAround(f.Z, axis, angle)};
	}

	/** False where a piece of this reach would stand in the wreck, in a strip along the wings or on the street. */
	bool Fits(const StreetPlan& plan, const Vec3& world, double reach) const
	{
		const Vec3 at = Left.ToLocal(world);
		return at.x > Strip + reach && at.y > Strip + reach && at.x < Wide - reach && at.y < Deep - reach && !plan.InWreckage(world, reach);
	}

	void Set(const StreetPlan& plan, const Piece& piece, PlacedList& out) const
	{
		Frame at = GroundDress::On(Door, {piece.X, piece.Y, piece.Up}, piece.Turn * DegToRad);
		if (!Fits(plan, at.Origin, 5.0))
		{
			return;
		}
		GroundDress::Dice dice(at.Origin, 53);
		const double hit = Hit(plan, at.Origin);
		const Vec3 away = AwayFrom(plan, at.Origin);
		const char* model = piece.Model;
		if (hit > 0.0 && piece.When != Fate::Stays)
		{
			if (piece.When == Fate::Falls)
			{
				const Vec3 along = RotateAround(away, {0, 0, 1}, dice.Range(-0.12, 0.12));
				at = {at.Origin, along, Cross({0, 0, 1}, along), {0, 0, 1}};
				model = "Street/CourtLightFallen";
			}
			else
			{
				model = piece.When == Fate::Breaks ? "Street/CourtWallBroken" : model;
				at = GroundDress::On(at, {0, 0, 0}, hit * dice.Range(-0.2, 0.2));
				at.Origin = at.Origin + away * (hit * dice.Range(10.0, 45.0));
			}
		}
		const double warm = dice.Range(-0.006, 0.01), light = dice.Range(0.93, 1.04);
		out.push_back({model, at, Vec3{1, 1, 1} * piece.Size, GroundDress::Grey(light, warm), dice.Next()});
		if (piece.When == Fate::Falls && hit == 0.0)
		{
			out.push_back({"Street/CourtLight:Lamps", at});
		}
	}

	/** Four tables of a café that everybody left at once. */
	void SetTables(const StreetPlan& plan, size_t from, PlacedList& out) const
	{
		static constexpr struct { double X, Y, Turn; int Chairs; bool Shade; } Tables[] = {{475, 1575, 20, 3, true}, {470, 1850, -35, 2, false}, {500, 2120, 5, 3, true}, {760, 2130, 50, 2, false}};
		const auto set = [&](const char* model, const Frame& at, GroundDress::Dice& dice)
		{
			const Placed piece{model, at, {1, 1, 1}, {1, 1, 1}, dice.Next()};
			const bool room = HasRoom(piece, out, from, 1.0);
			if (room)
			{
				out.push_back(piece);
			}
			return room;
		};
		const Frame blown = GroundDress::On(Left, {935, 2262, 0}, 0.1);
		if (Fits(plan, blown.Origin, 100.0))
		{
			GroundDress::Dice dice(blown.Origin, 56);
			set("Street/CafeUmbrella", blown, dice);
		}
		for (const auto& table : Tables)
		{
			const Frame at = GroundDress::On(Left, {table.X, table.Y, 0}, table.Turn * DegToRad);
			if (!Fits(plan, at.Origin, 60.0))
			{
				continue;
			}
			GroundDress::Dice dice(at.Origin, 54);
			set("Street/CafeTable", at, dice);
			if (table.Shade)
			{
				set("Street/CafeUmbrellaUp", GroundDress::On(at, {0, 66, 0}), dice);
			}
			for (int n = 0; n < table.Chairs; ++n)
			{
				for (int attempt = 0; attempt < 6; ++attempt)
				{
					// Not where the umbrella stands. A chair looks to its +y, so to the table
					const double around = -Pi * 0.5 + (n - (table.Chairs - 1) * 0.5) * 1.75 + dice.Range(-0.3, 0.3), reach = dice.Range(72.0, 90.0);
					const bool fell = dice.Next() < 0.35;
					const Vec3 way{Exact::Cos(around), Exact::Sin(around), 0};
					if (set(fell ? "Street/CafeChairFallen" : "Street/CafeChair", GroundDress::On(at, way * (fell ? reach + 32.0 : reach), around + Pi * 0.5 + (fell ? dice.Range(-1.2, 1.2) : dice.Range(-0.3, 0.3))), dice))
					{
						break;
					}
				}
			}
		}
	}

	/** They keep cars out along both streets. The corner stays open for people. */
	void SetBollards(const StreetPlan& plan, size_t from, PlacedList& out) const
	{
		constexpr double Apart = 164.0, Edge = 16.0;
		for (const bool left : {true, false})
		{
			const double length = left ? Deep : Wide, across = (left ? Wide : Deep) - Edge;
			for (double s = Strip + 34.0; s < length; s += Apart)
			{
				Frame at = GroundDress::On(Left, left ? Vec3{across, s, 0} : Vec3{s, across, 0});
				const double hit = Hit(plan, at.Origin);
				if (hit > 0.72 || std::fabs(Door.ToLocal(at.Origin).y) < Way + 40.0 || !HasRoom({"Street/CourtBollard", at}, out, from, 34.0))
				{
					continue;
				}
				GroundDress::Dice dice(at.Origin, 55);
				if (hit > 0.4 && dice.Next() < 0.6) // something heavy hit it
				{
					at = Leaning(at, AwayFrom(plan, at.Origin), dice.Range(0.12, 0.5));
				}
				out.push_back({"Street/CourtBollard", at, {1, 1, 1}, {1, 1, 1}, dice.Next()});
				if (dice.Next() > hit)
				{
					out.push_back({"Street/CourtBollard:Lamps", at});
				}
			}
		}
	}
};

/** Everything that stands in the court of a tower with two wings. Nothing where the plan has none. */
inline void DressCourt(const StreetPlan& plan, PlacedList& out)
{
	using Fate = Court::Fate;
	static constexpr Court::Piece Pieces[] = {
		// Left of the way
		{"Street/CourtWallHigh", 1020, -420, -28},
		{"Street/CourtBed", 1259, -693, -45, Fate::Slides},
		{"Street/CourtWall", 1290, -334, 62},
		{"Street/CourtLight", 1452, -234, 0, Fate::Falls},
		{"Street/CourtStage", 1900, -570, 0},
		{"Street/CourtSculpture", 1900, -570, 66, Fate::Stays, 42},
		{"Street/CourtBed", 1746, -1152, -45, Fate::Slides},
		{"Street/CourtWall", 2010, -1060, -35, Fate::Breaks},
		{"Street/CourtLight", 2465, -650, 0, Fate::Falls},
		{"Street/CourtBed", 2750, -410, -12, Fate::Slides},
		{"Street/CourtFlagpole", 2960, -300, 0},
		// Right of the way
		{"Street/CourtLight", 840, 238, 0, Fate::Falls},
		{"Street/CourtBedTree", 1240, 480, 12},
		{"Street/TreePlaneA", 1240, 480, 40, Fate::Stays, 40},
		{"Street/CourtLight", 1480, 238, 0, Fate::Falls},
		{"Street/CourtBench", 1600, 440, 4},
		{"Street/CourtWallHigh", 1600, 690, 3},
		{"Street/CourtBedTree", 1960, 560, -8},
		{"Street/TreePlaneA", 1960, 560, 190, Fate::Stays, 40, 0.86},
		{"Street/CourtLight", 2120, 238, 0, Fate::Falls},
		{"Street/CourtWallHigh", 2270, 334, 84},
		{"Street/CourtGrate", 2298, 714, 0},
		{"Street/TreePearA", 2298, 714, 75},
		{"Street/CourtBed", 2560, 450, 90},
		{"Street/CourtLight", 2700, 238, 0, Fate::Falls},
		{"Street/CourtSign", 2800, 372, -90},
	};
	Court court;
	if (!Court::Find(plan, court))
	{
		return;
	}
	const size_t from = out.size();
	court.Pave(plan, out);
	for (const Court::Piece& piece : Pieces)
	{
		court.Set(plan, piece, out);
	}
	court.SetTables(plan, from, out);
	court.SetBollards(plan, from, out);
}
}
