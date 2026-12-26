// The outline of the people as they are drawn, for bullets: what you see is what you can hit. Capsules laid into the skin of
// the models in Assets/Built/People, each end on one of the bones that carry the skin. A shot has to meet one of them. What it
// does inside is still up to the zones and organs of Anatomy.h; where it only meets cloth, helmet or skin beside them, it grazes.
// The tables were fitted by Tools/assets/outline/run.py. After a change of a model run it again; Tests/OutlineTests.cpp tells.
#pragma once

#include "PersonRig.h"

namespace PeakCore
{
/** Places in the bind pose of PersonData.h. With both sides set it is given for the right and mirrored for the left. */
struct OutlinePart
{
	int BoneA;
	Vec3 A;
	int BoneB;
	Vec3 B;
	double Radius;
	Zone Id;
	bool BothSides;
};

namespace OutlineData
{
using namespace PersonBones;
constexpr int R(SideBone bone) { return Of(bone, 1); }

inline const std::vector<OutlinePart>& Player()
{
	static const std::vector<OutlinePart> Parts = {
		{Head, {-1.3, 0, 164.5}, Head, {-1.3, 0, 164.5}, 8.5, Zone::Head, false},
		{Head, {1.4, -0.4, 170.9}, Head, {1.4, 0.4, 170.9}, 8.2, Zone::Head, false},
		{Head, {-0.5, 0, 154}, Head, {-0.5, 0, 154}, 5.7, Zone::Head, false},
		{Head, {4.4, -0.5, 158.9}, Head, {4.4, 0.5, 158.9}, 4.8, Zone::Head, false},
		{Head, {-2.9, -0.4, 171}, Head, {-2.9, 0.4, 171}, 7.9, Zone::Head, false},
		{Head, {5.2, 0, 163.4}, Head, {5.2, 0, 163.4}, 5.1, Zone::Head, false},
		{Neck, {1.3, -2.8, 146.3}, Neck, {1.3, 2.8, 146.3}, 5.9, Zone::Neck, false},
		{Torso, {-3.7, -3, 147.3}, Torso, {-3.7, 3, 147.3}, 5.4, Zone::Neck, false},
		{Torso, {-0.3, -6.3, 138.4}, Torso, {-0.3, 6.3, 138.4}, 11.3, Zone::Thorax, false},
		{Torso, {-2.3, -12.6, 135}, Torso, {-2.3, 12.6, 135}, 6.8, Zone::Thorax, false},
		{Torso, {0.4, -7, 130.8}, Torso, {0.4, 7, 130.8}, 12.0, Zone::Thorax, false},
		{Torso, {0.2, -7.4, 124}, Torso, {0.2, 7.4, 124}, 10.8, Zone::Thorax, false},
		{Torso, {1.6, -9.8, 117.9}, Torso, {1.6, 9.8, 117.9}, 7.5, Zone::Thorax, false},
		{Torso, {-1.7, -5, 118.7}, Torso, {-1.7, 5, 118.7}, 9.3, Zone::Thorax, false},
		{Torso, {4.1, -2.8, 123}, Torso, {4.1, 2.8, 123}, 8.6, Zone::Thorax, false},
		{Torso, {-0.8, -9.4, 117.3}, Torso, {-0.8, 9.4, 117.3}, 7.9, Zone::Abdomen, false},
		{Torso, {2.9, -2.3, 115.6}, Torso, {2.9, 2.3, 115.6}, 9.2, Zone::Abdomen, false},
		{Torso, {0.1, -6.7, 110.7}, Torso, {0.1, 6.7, 110.7}, 10.5, Zone::Abdomen, false},
		{Torso, {1.1, -9.5, 104}, Torso, {1.1, 9.5, 104}, 8.9, Zone::Abdomen, false},
		{Torso, {-4, -8.8, 101.9}, Torso, {-4, 8.8, 101.9}, 8.3, Zone::Abdomen, false},
		{Hips, {0.6, -0.3, 105.7}, Hips, {0.6, 0.3, 105.7}, 12.7, Zone::Pelvis, false},
		{Hips, {5.4, -3.4, 96.5}, Hips, {5.4, 3.4, 96.5}, 8.3, Zone::Pelvis, false},
		{R(UpperArm), {0, 20, 142}, R(UpperArmTwist), {0.1, 28.1, 132.4}, 6.3, Zone::RightArm, true},
		{R(UpperArmTwist), {-1, 29.9, 130.9}, R(Elbow), {1.3, 36.2, 123.2}, 5.3, Zone::RightArm, true},
		{R(Elbow), {1.3, 37.8, 121.6}, R(Forearm), {7.9, 43.7, 116.1}, 4.6, Zone::RightArm, true},
		{R(Forearm), {8.5, 43.6, 116.4}, R(ForearmTwist), {13.8, 47.5, 112.3}, 4.1, Zone::RightArm, true},
		{R(ForearmTwist), {15.6, 47.3, 112.4}, R(Hand), {20.2, 50.9, 109}, 3.0, Zone::RightArm, true},
		{R(Hand), {18.3, 51.8, 108.4}, R(Hand), {24.7, 54.2, 104.6}, 2.7, Zone::RightArm, true},
		{R(Index1), {28.5, 53.4, 105.2}, R(Index2), {25.8, 54.9, 99.3}, 1.7, Zone::RightArm, true},
		{R(Index2), {30.4, 53.3, 104.7}, R(Index3), {34, 53.5, 101.5}, 1.3, Zone::RightArm, true},
		{R(Middle1), {26.7, 51.3, 104.3}, R(Middle2), {29.2, 55, 101.4}, 1.9, Zone::RightArm, true},
		{R(Middle2), {26.8, 52.9, 103.2}, R(Middle3), {32, 55.9, 98.8}, 1.1, Zone::RightArm, true},
		{R(Pinky1), {22.4, 53.8, 102.2}, R(Pinky2), {24.8, 55.8, 100.1}, 1.9, Zone::RightArm, true},
		{R(Ring2), {27.3, 57, 100.6}, R(Ring3), {28.9, 57.1, 97.7}, 1.1, Zone::RightArm, true},
		{R(Thumb1), {23.2, 49.5, 109.6}, R(Thumb2), {28.2, 47.5, 106.8}, 1.6, Zone::RightArm, true},
		{R(Thumb2), {23.4, 51.5, 108.6}, R(Thumb3), {30.4, 46.3, 105.6}, 1.0, Zone::RightArm, true},
		{Hips, {-7, 5.1, 101.9}, R(Thigh), {-6.6, 6.1, 85.2}, 6.7, Zone::RightLeg, true},
		{R(Thigh), {-2.7, 9, 89}, R(Thigh), {2, 10.9, 62.4}, 9.8, Zone::RightLeg, true},
		{R(Thigh), {4.8, 13.9, 61.1}, R(Knee), {2.2, 9.1, 50.1}, 6.2, Zone::RightLeg, true},
		{R(Knee), {-1.4, 15.9, 56.9}, R(Knee), {2.8, 8.1, 46.6}, 4.0, Zone::RightLeg, true},
		{Torso, {0.2, 12.4, 99.8}, Hips, {0.1, 12.5, 91.5}, 6.6, Zone::Pelvis, true},
		{Torso, {7, -11.5, 99.5}, R(Thigh), {-3.9, 2.7, 79.4}, 4.5, Zone::RightLeg, true},
		{Hips, {9, 4, 87}, R(Thigh), {-8.3, 9.4, 80.7}, 4.8, Zone::RightLeg, true},
		{R(Thigh), {1.9, -4, 92}, R(Thigh), {6.6, 11.7, 76.5}, 5.3, Zone::RightLeg, true},
		{R(Thigh), {-5.1, 10.2, 76.7}, R(Thigh), {-2.8, 11.2, 64.5}, 6.6, Zone::RightLeg, true},
		{R(Thigh), {4.7, 10.7, 91.1}, R(Thigh), {5, 16.3, 65.7}, 4.9, Zone::RightLeg, true},
		{R(Thigh), {5, 7.1, 54.4}, R(Shin), {-1.9, 13.3, 33.9}, 4.7, Zone::RightLeg, true},
		{R(Knee), {-0.5, 8.9, 50.6}, R(Shin), {0.2, 6.9, 25}, 5.4, Zone::RightLeg, true},
		{R(Shin), {-1.7, 9, 34}, R(Shin), {-2.4, 10, 21.1}, 7.5, Zone::RightLeg, true},
		{R(Shin), {-2.4, 13.6, 29.2}, R(Foot), {0.9, 9.2, 11.2}, 5.3, Zone::RightLeg, true},
		{R(Foot), {-5.7, 7.7, 2.6}, R(Foot), {17.6, 8.2, 2.4}, 3.1, Zone::RightLeg, true},
		{R(Foot), {-5.7, 11.3, 2.5}, R(Foot), {9.8, 13.3, 2.8}, 3.4, Zone::RightLeg, true},
		{R(Foot), {12.2, 14.7, 2}, R(Foot), {19.7, 11.2, 2.5}, 2.8, Zone::RightLeg, true},
		{R(Foot), {-3, 9.3, 9.3}, R(Foot), {4.6, 10.1, 5.9}, 4.7, Zone::RightLeg, true},
	};
	return Parts;
}

inline const std::vector<OutlinePart>& Guest()
{
	static const std::vector<OutlinePart> Parts = {
		{Head, {-1.2, 0, 167}, Head, {-1.2, 0, 167}, 8.8, Zone::Head, false},
		{Head, {3.2, -0.1, 170.8}, Head, {3.2, 0.1, 170.8}, 7.8, Zone::Head, false},
		{Head, {-0.3, 0, 162.2}, Head, {-0.3, 0, 162.2}, 7.2, Zone::Head, false},
		{Head, {6.1, 0, 158.2}, Head, {6.1, 0, 158.2}, 4.6, Zone::Head, false},
		{Head, {-2.3, -0.9, 171.3}, Head, {-2.3, 0.9, 171.3}, 7.4, Zone::Head, false},
		{Head, {7, 0, 162.5}, Head, {7, 0, 162.5}, 4.6, Zone::Head, false},
		{Neck, {-2.1, -0.2, 152.5}, Neck, {-2.1, 0.2, 152.5}, 6.7, Zone::Neck, false},
		{Torso, {-2.8, -3, 147}, Torso, {-2.8, 3, 147}, 8.0, Zone::Neck, false},
		{Torso, {-4.5, -12, 139.5}, Torso, {-4.5, 12, 139.5}, 7.9, Zone::Thorax, false},
		{Torso, {0.7, -15.3, 142.1}, Torso, {0.7, 15.3, 142.1}, 6.8, Zone::Thorax, false},
		{Torso, {-5.4, -7.7, 132.5}, Torso, {-5.4, 7.7, 132.5}, 8.4, Zone::Thorax, false},
		{Torso, {4.4, -7.2, 131.8}, Torso, {4.4, 7.2, 131.8}, 9.3, Zone::Thorax, false},
		{Torso, {-0.6, -4.6, 123.3}, Torso, {-0.6, 4.6, 123.3}, 12.4, Zone::Thorax, false},
		{Torso, {5.4, -5.3, 125.9}, Torso, {5.4, 5.3, 125.9}, 8.8, Zone::Thorax, false},
		{Torso, {-4.6, -5.6, 125.6}, Torso, {-4.6, 5.6, 125.6}, 9.7, Zone::Thorax, false},
		{Torso, {2.1, -3, 118.6}, Torso, {2.1, 3, 118.6}, 11.7, Zone::Thorax, false},
		{Torso, {-3.8, -4.8, 115.2}, Torso, {-3.8, 4.8, 115.2}, 10.1, Zone::Abdomen, false},
		{Torso, {0.3, -8.5, 113.2}, Torso, {0.3, 8.5, 113.2}, 7.8, Zone::Abdomen, false},
		{Torso, {-3.6, -4, 107.3}, Torso, {-3.6, 4, 107.3}, 10.4, Zone::Abdomen, false},
		{Torso, {4.3, -3.7, 110}, Torso, {4.3, 3.7, 110}, 9.4, Zone::Abdomen, false},
		{Torso, {-0.2, -4.8, 105.1}, Torso, {-0.2, 4.8, 105.1}, 11.6, Zone::Abdomen, false},
		{Torso, {6.8, -4.3, 101.4}, Torso, {6.8, 4.3, 101.4}, 7.4, Zone::Abdomen, false},
		{Hips, {-3.1, -0.1, 88.4}, Hips, {-3.1, 0.1, 88.4}, 5.9, Zone::Pelvis, false},
		{Torso, {-5, 9.2, 145.2}, R(UpperArm), {-1.7, 18.4, 141.3}, 6.1, Zone::Thorax, true},
		{R(UpperArm), {-0.3, 20.8, 139.4}, R(UpperArmTwist), {-0.4, 27, 131}, 6.7, Zone::RightArm, true},
		{R(UpperArmTwist), {-4, 18.8, 140.1}, R(Elbow), {1.5, 35.8, 123.3}, 5.2, Zone::RightArm, true},
		{R(Elbow), {1.6, 37.1, 122.9}, R(Forearm), {8.4, 42.4, 117.1}, 4.3, Zone::RightArm, true},
		{R(Forearm), {3.1, 39.5, 120.1}, R(ForearmTwist), {12.1, 45.7, 113.4}, 4.1, Zone::RightArm, true},
		{R(ForearmTwist), {13.3, 47.1, 112}, R(Hand), {21.3, 50.8, 107.7}, 3.8, Zone::RightArm, true},
		{R(Hand), {15.7, 47, 112}, R(Hand), {20.6, 48.7, 110.9}, 1.9, Zone::RightArm, true},
		{R(Index1), {28.1, 52.6, 104.7}, R(Index2), {26.6, 54, 99.4}, 1.9, Zone::RightArm, true},
		{R(Index2), {30.9, 53.3, 104.2}, R(Index3), {34.3, 53.3, 101}, 1.0, Zone::RightArm, true},
		{R(Middle1), {26.2, 55.1, 98.8}, R(Middle2), {29.6, 55.6, 97.6}, 1.1, Zone::RightArm, true},
		{R(Middle2), {29.9, 52.3, 103.3}, R(Middle3), {32.4, 56, 98.1}, 1.0, Zone::RightArm, true},
		{R(Pinky1), {22.1, 51.2, 101.8}, R(Pinky2), {24.7, 54.5, 101.2}, 1.9, Zone::RightArm, true},
		{R(Ring2), {25.7, 55.7, 99.6}, R(Ring3), {29.2, 55.1, 100.6}, 1.8, Zone::RightArm, true},
		{R(Thumb1), {23.5, 51.7, 105.6}, R(Thumb2), {25.7, 50.7, 107.3}, 2.2, Zone::RightArm, true},
		{R(Thumb2), {23.5, 48.5, 109.6}, R(Thumb3), {30.6, 46.3, 105.7}, 1.0, Zone::RightArm, true},
		{Hips, {-5.6, 0.1, 98.6}, R(Thigh), {2.4, 4.2, 85.1}, 10.0, Zone::RightLeg, true},
		{R(Thigh), {0.8, 5.7, 86.3}, R(Thigh), {0.4, 8.5, 60.6}, 7.5, Zone::RightLeg, true},
		{R(Thigh), {4.6, 9.8, 68.4}, R(Knee), {1.8, 10.1, 51.1}, 7.0, Zone::RightLeg, true},
		{Torso, {-4, 7.1, 102}, Hips, {-0.9, 7.9, 92.6}, 7.9, Zone::Pelvis, true},
		{Torso, {7.7, -2.7, 95.1}, R(Thigh), {4.3, 10.5, 72.8}, 6.7, Zone::RightLeg, true},
		{Hips, {-8.9, 2.2, 95.7}, R(Thigh), {-4.3, 8, 85.3}, 6.0, Zone::RightLeg, true},
		{R(Thigh), {4, 8, 92.3}, R(Thigh), {3.2, 10.4, 78.7}, 7.2, Zone::RightLeg, true},
		{R(Thigh), {-5, 0.6, 87.1}, R(Thigh), {-2.1, 7.2, 80.6}, 6.5, Zone::RightLeg, true},
		{R(Thigh), {-5, 8.9, 81.8}, R(Thigh), {0.6, 11.8, 90.2}, 4.6, Zone::RightLeg, true},
		{R(Thigh), {-0.4, 8.7, 54.7}, R(Shin), {1.7, 10.8, 45.5}, 6.6, Zone::RightLeg, true},
		{R(Knee), {0.3, 8.8, 50.8}, R(Shin), {-2, 10.8, 26.1}, 5.9, Zone::RightLeg, true},
		{R(Shin), {1.7, 11.4, 40}, R(Shin), {-3.4, 10.9, 13.4}, 5.7, Zone::RightLeg, true},
		{R(Shin), {0.8, 11.5, 22.3}, R(Foot), {-4.1, 10.4, 8.4}, 5.4, Zone::RightLeg, true},
		{R(Foot), {-6.3, 8.8, 3.6}, R(Foot), {14.2, 8.5, 2.5}, 3.1, Zone::RightLeg, true},
		{R(Foot), {-6.2, 12, 2.9}, R(Foot), {11.8, 13.6, 2.1}, 2.6, Zone::RightLeg, true},
		{R(Foot), {1.7, 12.2, 5.8}, R(Foot), {14.9, 11.5, 2.3}, 2.7, Zone::RightLeg, true},
		{R(Foot), {1.3, 11.9, 14.1}, R(Foot), {5.2, 10.9, 4.6}, 3.1, Zone::RightLeg, true},
	};
	return Parts;
}

inline const std::vector<OutlinePart>& GuestLongHair()
{
	static const std::vector<OutlinePart> Parts = {
		{Head, {-1.7, -0.6, 165.2}, Head, {-1.7, 0.6, 165.2}, 7.6, Zone::Head, false},
		{Head, {0.3, 0, 171}, Head, {0.3, 0, 171}, 7.4, Zone::Head, false},
		{Head, {-1.5, -0.7, 160.1}, Head, {-1.5, 0.7, 160.1}, 5.1, Zone::Head, false},
		{Head, {4.6, -0.4, 159.4}, Head, {4.6, 0.4, 159.4}, 4.5, Zone::Head, false},
		{Head, {-3.5, -0.1, 170.5}, Head, {-3.5, 0.1, 170.5}, 7.2, Zone::Head, false},
		{Head, {4.3, 0, 164}, Head, {4.3, 0, 164}, 5.5, Zone::Head, false},
		{Neck, {-1.8, -0.3, 152.8}, Neck, {-1.8, 0.3, 152.8}, 5.2, Zone::Neck, false},
		{Torso, {-11, -0.1, 153.4}, Torso, {-11, 0.1, 153.4}, 2.3, Zone::Neck, false},
		{Torso, {-4.3, -3.2, 145.6}, Torso, {-4.3, 3.2, 145.6}, 6.9, Zone::Thorax, false},
		{Torso, {-1, -10.1, 137.8}, Torso, {-1, 10.1, 137.8}, 8.6, Zone::Thorax, false},
		{Torso, {-1.1, -15.1, 141.5}, Torso, {-1.1, 15.1, 141.5}, 6.4, Zone::Thorax, false},
		{Torso, {5.4, -8.6, 129.7}, Torso, {5.4, 8.6, 129.7}, 10.1, Zone::Thorax, false},
		{Torso, {-0.5, -9.1, 130}, Torso, {-0.5, 9.1, 130}, 8.8, Zone::Thorax, false},
		{Torso, {7.6, -10.3, 121.6}, Torso, {7.6, 10.3, 121.6}, 6.8, Zone::Thorax, false},
		{Torso, {-2.2, -8.5, 122.7}, Torso, {-2.2, 8.5, 122.7}, 7.9, Zone::Thorax, false},
		{Torso, {4, -12.3, 120.3}, Torso, {4, 12.3, 120.3}, 5.9, Zone::Thorax, false},
		{Torso, {-1.8, -6.3, 115.1}, Torso, {-1.8, 6.3, 115.1}, 8.9, Zone::Abdomen, false},
		{Torso, {-0.6, -8.2, 107.8}, Torso, {-0.6, 8.2, 107.8}, 8.4, Zone::Abdomen, false},
		{Torso, {-4, -4.1, 109.1}, Torso, {-4, 4.1, 109.1}, 7.2, Zone::Abdomen, false},
		{Torso, {2.1, -6.8, 112.7}, Torso, {2.1, 6.8, 112.7}, 9.2, Zone::Abdomen, false},
		{Torso, {-1.6, -4.7, 102.8}, Torso, {-1.6, 4.7, 102.8}, 9.7, Zone::Abdomen, false},
		{Torso, {3.1, -8.4, 105.1}, Torso, {3.1, 8.4, 105.1}, 8.2, Zone::Abdomen, false},
		{Hips, {-3.4, -3.3, 97.7}, Hips, {-3.4, 3.3, 97.7}, 9.6, Zone::Pelvis, false},
		{Hips, {4.7, -6.6, 92}, Hips, {4.7, 6.6, 92}, 8.1, Zone::Pelvis, false},
		{Torso, {-5.5, 9.2, 145.1}, R(UpperArm), {-2.5, 18.7, 141.9}, 4.7, Zone::Thorax, true},
		{R(UpperArm), {-1.4, 21.6, 140.8}, R(UpperArmTwist), {0.3, 31.5, 126}, 5.1, Zone::RightArm, true},
		{R(UpperArmTwist), {0.1, 25.3, 139.8}, R(Elbow), {-1.7, 33.9, 121.8}, 2.4, Zone::RightArm, true},
		{R(Elbow), {1.6, 36, 122.9}, R(Forearm), {3.9, 35.7, 117.6}, 3.9, Zone::RightArm, true},
		{R(Forearm), {5.6, 37.4, 118.2}, R(ForearmTwist), {15.1, 43.8, 109.6}, 2.3, Zone::RightArm, true},
		{R(ForearmTwist), {16.7, 43.8, 109.6}, R(Hand), {18.4, 47.9, 106.6}, 1.8, Zone::RightArm, true},
		{R(Hand), {17.3, 48.9, 105.8}, R(Hand), {23.5, 49.6, 104.9}, 1.5, Zone::RightArm, true},
		{R(Index1), {26, 50.5, 102.8}, R(Index2), {28.7, 52.2, 100.7}, 1.0, Zone::RightArm, true},
		{R(Middle1), {22.5, 54.8, 99.7}, R(Middle2), {27.1, 55.1, 98.4}, 1.0, Zone::RightArm, true},
		{R(Middle2), {26.4, 53.1, 98.9}, R(Middle3), {28.9, 50.7, 95.6}, 1.1, Zone::RightArm, true},
		{R(Pinky1), {20.7, 48.5, 98.3}, R(Pinky2), {21.9, 55.5, 98.6}, 1.2, Zone::RightArm, true},
		{R(Ring2), {27.1, 49.6, 95.2}, R(Ring3), {25, 56.1, 96.5}, 1.0, Zone::RightArm, true},
		{R(Thumb1), {22.9, 46.9, 105.6}, R(Thumb2), {22.1, 49.1, 102.2}, 1.7, Zone::RightArm, true},
		{R(Thumb2), {19.1, 44.7, 108.9}, R(Thumb3), {26.8, 45.4, 103.9}, 1.0, Zone::RightArm, true},
		{Hips, {16.2, -0.4, 86.2}, R(Thigh), {8.2, 5.3, 62.4}, 7.4, Zone::RightLeg, true},
		{R(Thigh), {2.4, 6.8, 81.8}, R(Thigh), {-2.1, 4.2, 63.3}, 9.7, Zone::RightLeg, true},
		{R(Thigh), {2, 9.3, 65.8}, R(Knee), {0.6, 9.3, 54.8}, 7.7, Zone::RightLeg, true},
		{R(Knee), {-11.5, 5.2, 57.4}, R(Knee), {2.4, 9.1, 47.7}, 3.0, Zone::RightLeg, true},
		{Torso, {-0.8, 10.3, 102.1}, Hips, {0.9, 11.8, 92.6}, 7.4, Zone::Pelvis, true},
		{Torso, {7.3, -2.8, 96.2}, R(Thigh), {-7.2, 6.8, 81.2}, 6.1, Zone::RightLeg, true},
		{Hips, {-7.4, 11, 94.3}, R(Thigh), {-7.6, 7.8, 74.4}, 3.5, Zone::RightLeg, true},
		{R(Thigh), {1.6, 8.2, 79.4}, R(Thigh), {2, 7.2, 66.4}, 9.5, Zone::RightLeg, true},
		{R(Thigh), {-8.5, 3.1, 69.1}, R(Thigh), {-9.7, 4.3, 65.3}, 5.7, Zone::RightLeg, true},
		{R(Thigh), {-0.5, 13.5, 89.3}, R(Thigh), {2, 11.7, 78.7}, 6.2, Zone::RightLeg, true},
		{R(Thigh), {9.2, 7.4, 57}, R(Shin), {-2.5, 11.8, 37.1}, 5.3, Zone::RightLeg, true},
		{R(Knee), {-2.1, 10, 46.7}, R(Shin), {-4.7, 12.4, 30.8}, 4.9, Zone::RightLeg, true},
		{R(Shin), {-0.9, 9.3, 35.7}, R(Shin), {-2.8, 11.3, 21}, 3.8, Zone::RightLeg, true},
		{R(Shin), {1.5, 12.7, 39.1}, R(Foot), {-2.9, 10.5, 8.8}, 2.8, Zone::RightLeg, true},
		{R(Foot), {-4.1, 11.1, 1}, R(Foot), {6.6, 13.3, 1.8}, 2.7, Zone::RightLeg, true},
		{R(Foot), {-3.2, 11, 4.1}, R(Foot), {9.9, 8.7, 1.1}, 3.0, Zone::RightLeg, true},
		{R(Foot), {10.5, 12.9, 0.7}, R(Foot), {13.6, 8.8, 0.7}, 2.6, Zone::RightLeg, true},
		{R(Foot), {-1.7, 10.4, 10.8}, R(Foot), {6, 10.1, 2.4}, 2.2, Zone::RightLeg, true},
	};
	return Parts;
}

inline const std::vector<OutlinePart>& Soldier()
{
	static const std::vector<OutlinePart> Parts = {
		{Head, {-4.2, -4.8, 165.7}, Head, {-4.2, 4.8, 165.7}, 10.9, Zone::Head, false},
		{Head, {1.5, -1, 168.9}, Head, {1.5, 1, 168.9}, 11.4, Zone::Head, false},
		{Head, {-10.3, -2.9, 166.8}, Head, {-10.3, 2.9, 166.8}, 8.5, Zone::Head, false},
		{Head, {6.5, 0, 162}, Head, {6.5, 0, 162}, 6.8, Zone::Head, false},
		{Head, {-4.7, -2.7, 172.7}, Head, {-4.7, 2.7, 172.7}, 7.7, Zone::Head, false},
		{Head, {5.5, -0.1, 156.5}, Head, {5.5, 0.1, 156.5}, 6.3, Zone::Head, false},
		{Neck, {-1.9, -3, 143.9}, Neck, {-1.9, 3, 143.9}, 11.9, Zone::Neck, false},
		{Torso, {-7.5, -9.5, 146.2}, Torso, {-7.5, 9.5, 146.2}, 7.7, Zone::Neck, false},
		{Spine3, {-7.4, -7, 138.9}, Spine3, {-7.4, 7, 138.9}, 12.9, Zone::Thorax, false},
		{Spine3, {8, -7.6, 123.5}, Spine3, {8, 7.6, 123.5}, 12.5, Zone::Thorax, false},
		{Spine3, {-10.5, -8.7, 123.4}, Spine3, {-10.5, 8.7, 123.4}, 9.6, Zone::Thorax, false},
		{Spine3, {7.4, -11, 134.7}, Spine3, {7.4, 11, 134.7}, 9.4, Zone::Thorax, false},
		{Spine3, {-9.1, -7.4, 131.6}, Spine3, {-9.1, 7.4, 131.6}, 11.4, Zone::Thorax, false},
		{Spine2, {8.5, -11.6, 113.5}, Spine2, {8.5, 11.6, 113.5}, 12.7, Zone::Thorax, false},
		{Spine2, {-10.3, -0.2, 108.8}, Spine2, {-10.3, 0.2, 108.8}, 7.3, Zone::Abdomen, false},
		{Spine2, {-7.3, -8, 117.2}, Spine2, {-7.3, 8, 117.2}, 12.2, Zone::Abdomen, false},
		{Spine1, {5.3, -9.7, 99.2}, Spine1, {5.3, 9.7, 99.2}, 10.0, Zone::Abdomen, false},
		{Spine1, {-3.1, -7.2, 99}, Spine1, {-3.1, 7.2, 99}, 12.7, Zone::Abdomen, false},
		{Hips, {-11.7, -8.4, 94.7}, Hips, {-11.7, 8.4, 94.7}, 9.5, Zone::Pelvis, false},
		{RightClavicle, {-5.3, 14.7, 145.2}, RightClavicle, {-3.1, 21.1, 140.2}, 6.6, Zone::Thorax, true},
		{Torso, {-3.1, 15, 139.3}, R(UpperArm), {-5, 21.3, 138.1}, 7.5, Zone::Thorax, true},
		{R(UpperArm), {-5, 20, 139.1}, R(UpperArmTwist), {-3.9, 28.4, 126.2}, 7.1, Zone::RightArm, true},
		{R(UpperArmTwist), {-8.3, 21.6, 132.8}, R(Elbow), {1.6, 38.6, 116.3}, 4.1, Zone::RightArm, true},
		{R(Elbow), {-1.4, 31.3, 123.2}, R(Forearm), {-3.8, 33.1, 119.5}, 6.3, Zone::RightArm, true},
		{R(Forearm), {-3.1, 36.6, 117.2}, R(ForearmTwist), {5.1, 46.5, 102.8}, 5.4, Zone::RightArm, true},
		{R(ForearmTwist), {-0.8, 43, 107.9}, R(Hand), {6.5, 50.7, 95.1}, 2.4, Zone::RightArm, true},
		{R(Hand), {8.3, 49.1, 99.5}, R(Hand), {7.9, 53.1, 92.2}, 3.3, Zone::RightArm, true},
		{R(Index1), {12.9, 54.2, 92.6}, R(Index2), {16.2, 55, 86.6}, 1.7, Zone::RightArm, true},
		{R(Middle1), {13.8, 52.4, 92.1}, R(Middle2), {13.4, 55.5, 87.4}, 1.9, Zone::RightArm, true},
		{R(Middle2), {12.8, 56, 84.4}, R(Middle3), {14.9, 57.2, 84.8}, 1.5, Zone::RightArm, true},
		{R(Pinky1), {11.4, 54.5, 92.6}, R(Pinky2), {8.5, 56.2, 86.1}, 1.8, Zone::RightArm, true},
		{R(Ring2), {13.9, 50.2, 88.3}, R(Ring3), {10.1, 54.1, 84.8}, 2.0, Zone::RightArm, true},
		{R(Thumb1), {5.9, 49.2, 100.9}, R(Thumb2), {15.6, 51.4, 94}, 1.6, Zone::RightArm, true},
		{R(Thumb2), {17.3, 52.1, 92.9}, R(Thumb3), {19, 52.5, 91.4}, 1.0, Zone::RightArm, true},
		{Hips, {1.7, 9.4, 92.1}, R(Thigh), {-0.3, 11.8, 65.2}, 10.7, Zone::RightLeg, true},
		{R(Thigh), {4.1, 14.5, 76.2}, R(Thigh), {4.2, 12.9, 61.4}, 8.1, Zone::RightLeg, true},
		{R(Thigh), {-3.5, 13.7, 58.3}, R(Knee), {-5.1, 11.3, 54.1}, 7.4, Zone::RightLeg, true},
		{R(Knee), {-4.3, 16.1, 53.5}, R(Knee), {-6.4, 7.8, 57.8}, 5.0, Zone::RightLeg, true},
		{Spine1, {-14.1, 7.1, 99.1}, R(Thigh), {4.8, 17.3, 82.3}, 5.8, Zone::RightLeg, true},
		{Hips, {-12.3, 9.7, 87.6}, R(Thigh), {-9.2, 12.2, 77.3}, 3.6, Zone::RightLeg, true},
		{R(Thigh), {1.3, 3.4, 87.9}, R(Thigh), {1.8, 12.5, 57}, 8.3, Zone::RightLeg, true},
		{R(Thigh), {-4.9, 6.7, 82.2}, R(Thigh), {-3.5, 11.7, 64.1}, 8.1, Zone::RightLeg, true},
		{R(Thigh), {0.5, 15.8, 84.2}, R(Thigh), {2, 15.4, 61.4}, 7.7, Zone::RightLeg, true},
		{R(Thigh), {0.4, 13.1, 51.3}, R(Shin), {-6.4, 14.1, 34.9}, 7.4, Zone::RightLeg, true},
		{R(Knee), {-1.4, 12.8, 46.3}, R(Shin), {-5.1, 16.3, 30.6}, 7.0, Zone::RightLeg, true},
		{R(Shin), {-5.6, 15.2, 30.7}, R(Shin), {-5.8, 16.2, 18.8}, 8.8, Zone::RightLeg, true},
		{R(Shin), {-8.7, 17.2, 8.5}, R(Foot), {-9.6, 17, 4.6}, 5.4, Zone::RightLeg, true},
		{R(Foot), {-10.7, 16.1, 12.9}, RightToes, {9.4, 14.3, 2.7}, 2.5, Zone::RightLeg, true},
		{R(Foot), {-8.2, 17.8, 4.9}, RightToes, {10.8, 20, 5}, 4.9, Zone::RightLeg, true},
		{RightToes, {13.8, 21.3, 3.9}, RightToes, {16.7, 18.8, 5.3}, 3.2, Zone::RightLeg, true},
		{RightToes, {9.6, 21.8, 3.8}, RightToes, {14, 16.2, 4.4}, 3.5, Zone::RightLeg, true},
		{R(Foot), {-6.5, 16.6, 14.3}, R(Foot), {8, 18.3, 5.7}, 5.1, Zone::RightLeg, true},
	};
	return Parts;
}

inline const std::vector<OutlinePart>& SoldierBareHead()
{
	static const std::vector<OutlinePart> Parts = {
		{Head, {-3.6, -0.3, 169.1}, Head, {-3.6, 0.3, 169.1}, 9.4, Zone::Head, false},
		{Head, {2, 0, 168.7}, Head, {2, 0, 168.7}, 9.0, Zone::Head, false},
		{Head, {-3.2, -0.4, 162.9}, Head, {-3.2, 0.4, 162.9}, 9.3, Zone::Head, false},
		{Head, {5.2, 0, 159.2}, Head, {5.2, 0, 159.2}, 7.8, Zone::Head, false},
		{Head, {-0.7, -1.5, 171.9}, Head, {-0.7, 1.5, 171.9}, 6.8, Zone::Head, false},
		{Neck, {-2.5, -1.9, 148}, Neck, {-2.5, 1.9, 148}, 8.9, Zone::Neck, false},
		{Spine3, {-8, -6.9, 139}, Spine3, {-8, 6.9, 139}, 12.4, Zone::Thorax, false},
		{Spine3, {9.1, -9.5, 125.7}, Spine3, {9.1, 9.5, 125.7}, 10.6, Zone::Thorax, false},
		{Spine3, {-9.8, -8.3, 124.2}, Spine3, {-9.8, 8.3, 124.2}, 10.4, Zone::Thorax, false},
		{Spine3, {-10.1, -7.9, 132}, Spine3, {-10.1, 7.9, 132}, 10.5, Zone::Thorax, false},
		{Spine3, {5.6, -10.4, 134.8}, Spine3, {5.6, 10.4, 134.8}, 10.8, Zone::Thorax, false},
		{Spine2, {-6.3, -7.5, 117.5}, Spine2, {-6.3, 7.5, 117.5}, 13.3, Zone::Thorax, false},
		{Spine2, {8.9, -12, 113.9}, Spine2, {8.9, 12, 113.9}, 12.5, Zone::Thorax, false},
		{Spine1, {-9.9, 0, 111.1}, Spine1, {-9.9, 0, 111.1}, 8.0, Zone::Abdomen, false},
		{Spine1, {-4.4, -8.6, 99.7}, Spine1, {-4.4, 8.6, 99.7}, 10.9, Zone::Abdomen, false},
		{Hips, {3.2, -8.9, 99.5}, Hips, {3.2, 8.9, 99.5}, 12.0, Zone::Pelvis, false},
		{RightClavicle, {3.5, 12.5, 143.9}, RightClavicle, {-8, 19.6, 141.5}, 5.4, Zone::Thorax, true},
		{Torso, {-7.2, 10, 146.1}, R(UpperArm), {-3.8, 19.9, 139.3}, 7.7, Zone::Thorax, true},
		{R(UpperArm), {-5, 21.3, 138.3}, R(UpperArmTwist), {-4.2, 27.3, 127.7}, 7.2, Zone::RightArm, true},
		{R(UpperArmTwist), {-4, 28.5, 127.4}, R(Elbow), {-2.1, 35.5, 118.1}, 6.2, Zone::RightArm, true},
		{R(Elbow), {-0.8, 29, 124.9}, R(Forearm), {-5.3, 32.3, 120.2}, 5.2, Zone::RightArm, true},
		{R(Forearm), {-3, 36.7, 116}, R(ForearmTwist), {1.3, 41.7, 109.7}, 5.6, Zone::RightArm, true},
		{R(ForearmTwist), {2.6, 44, 106.6}, R(Hand), {6, 49.5, 100.1}, 4.8, Zone::RightArm, true},
		{R(Hand), {3.4, 47, 102.1}, R(Hand), {8, 53.5, 91.7}, 3.0, Zone::RightArm, true},
		{R(Index1), {12.7, 53.1, 93.7}, R(Index2), {14.8, 54.6, 89.1}, 1.7, Zone::RightArm, true},
		{R(Index2), {17.1, 55, 85.7}, R(Index3), {16.4, 54.4, 87.8}, 1.0, Zone::RightArm, true},
		{R(Middle1), {10.4, 51.6, 93.5}, R(Middle2), {13.7, 55.9, 87.4}, 1.7, Zone::RightArm, true},
		{R(Middle2), {11.5, 55.6, 85.1}, R(Middle3), {14.7, 57.3, 84.9}, 1.7, Zone::RightArm, true},
		{R(Pinky1), {11.3, 54.7, 92}, R(Pinky2), {8.5, 56.1, 86.9}, 2.1, Zone::RightArm, true},
		{R(Thumb1), {9.4, 49.4, 97.6}, R(Thumb2), {13.1, 50.4, 94.3}, 2.7, Zone::RightArm, true},
		{R(Thumb2), {15.7, 52.1, 94}, R(Thumb3), {18.8, 52.4, 91.6}, 1.2, Zone::RightArm, true},
		{Hips, {-2.4, 9.2, 93.6}, R(Thigh), {-0.8, 12.3, 60.1}, 10.2, Zone::RightLeg, true},
		{R(Thigh), {3.9, 15, 81}, R(Thigh), {4.1, 12.5, 62.4}, 8.1, Zone::RightLeg, true},
		{R(Thigh), {3.5, 12.8, 59.8}, R(Knee), {-2.5, 12.3, 46.9}, 8.1, Zone::RightLeg, true},
		{R(Knee), {-8.8, 9.9, 54.1}, R(Knee), {-4.9, 17.1, 53.5}, 4.2, Zone::RightLeg, true},
		{Spine1, {-12.8, -2.6, 98.1}, Hips, {-9, 6, 89}, 6.5, Zone::Pelvis, true},
		{Spine1, {4, 14, 106.1}, R(Thigh), {6.1, 14.7, 88.8}, 4.4, Zone::RightLeg, true},
		{Hips, {7.5, 3.7, 90.2}, R(Thigh), {5, 16.2, 69.8}, 6.3, Zone::RightLeg, true},
		{R(Thigh), {0.2, 1.5, 86.3}, R(Thigh), {2.4, 8.7, 69}, 7.5, Zone::RightLeg, true},
		{R(Thigh), {-4.6, 8.6, 85.6}, R(Thigh), {-2.2, 11.3, 64.2}, 9.2, Zone::RightLeg, true},
		{R(Thigh), {-0.8, 15.3, 83.5}, R(Thigh), {2.8, 15.4, 62.5}, 7.8, Zone::RightLeg, true},
		{R(Thigh), {2, 12.5, 65.4}, R(Shin), {-0.7, 15.5, 30.3}, 4.4, Zone::RightLeg, true},
		{R(Knee), {-2.5, 12.3, 46.9}, R(Shin), {-6.2, 15.3, 32}, 8.1, Zone::RightLeg, true},
		{R(Shin), {-5.7, 15.2, 30.9}, R(Shin), {-6.1, 16.4, 18.6}, 8.8, Zone::RightLeg, true},
		{R(Shin), {-9, 17.3, 8.1}, R(Foot), {-9.7, 16.6, 4.6}, 5.2, Zone::RightLeg, true},
		{R(Foot), {-8.8, 16.6, 12.2}, RightToes, {12.7, 19.9, 4.7}, 4.5, Zone::RightLeg, true},
		{R(Foot), {-11.5, 18.6, 3.1}, RightToes, {10.3, 22.2, 3.4}, 3.1, Zone::RightLeg, true},
		{RightToes, {8.2, 14, 2.9}, RightToes, {14.8, 15.5, 3.5}, 2.4, Zone::RightLeg, true},
		{RightToes, {7.2, 15.5, 6.7}, RightToes, {16.7, 18.6, 5}, 3.3, Zone::RightLeg, true},
		{R(Foot), {-0.9, 17.6, 14}, R(Foot), {2.5, 17.1, 5.6}, 5.6, Zone::RightLeg, true},
	};
	return Parts;
}

inline const std::vector<OutlinePart>& ManTan()
{
	static const std::vector<OutlinePart> Parts = {
		{Head, {-3, 0, 170.8}, Head, {-3, 0, 170.8}, 10.7, Zone::Head, false},
		{Head, {1.4, -0.5, 171.6}, Head, {1.4, 0.5, 171.6}, 9.2, Zone::Head, false},
		{Head, {1, 0, 161.3}, Head, {1, 0, 161.3}, 8.6, Zone::Head, false},
		{Head, {6.2, -1, 170}, Head, {6.2, 1, 170}, 5.8, Zone::Head, false},
		{Head, {-4.4, -5.5, 166.2}, Head, {-4.4, 5.5, 166.2}, 6.7, Zone::Head, false},
		{Head, {-6.9, -1.6, 166.4}, Head, {-6.9, 1.6, 166.4}, 7.8, Zone::Head, false},
		{Neck, {2.7, -0.7, 148.6}, Neck, {2.7, 0.7, 148.6}, 10.3, Zone::Neck, false},
		{Torso, {-4.7, -7.4, 145.8}, Torso, {-4.7, 7.4, 145.8}, 6.9, Zone::Neck, false},
		{Spine3, {2.3, -5.6, 142.4}, Spine3, {2.3, 5.6, 142.4}, 12.5, Zone::Thorax, false},
		{Spine3, {-9.5, -0.6, 132.3}, Spine3, {-9.5, 0.6, 132.3}, 11.6, Zone::Thorax, false},
		{Spine3, {5.6, -5.7, 125.7}, Spine3, {5.6, 5.7, 125.7}, 12.6, Zone::Thorax, false},
		{Spine3, {-4.1, -8.3, 126.6}, Spine3, {-4.1, 8.3, 126.6}, 9.3, Zone::Thorax, false},
		{Spine2, {-7.7, 0, 125.4}, Spine2, {-7.7, 0, 125.4}, 12.0, Zone::Thorax, false},
		{Spine2, {4.3, -8.4, 119.2}, Spine2, {4.3, 8.4, 119.2}, 12.3, Zone::Thorax, false},
		{Spine2, {-9.3, 0, 118.2}, Spine2, {-9.3, 0, 118.2}, 9.2, Zone::Abdomen, false},
		{Spine2, {9.1, -2.8, 109}, Spine2, {9.1, 2.8, 109}, 10.6, Zone::Abdomen, false},
		{Spine1, {-7.9, -12, 110.4}, Spine1, {-7.9, 12, 110.4}, 8.1, Zone::Abdomen, false},
		{Spine1, {2.7, -9.4, 106}, Spine1, {2.7, 9.4, 106}, 9.8, Zone::Abdomen, false},
		{Spine1, {5.8, -0.3, 101.1}, Spine1, {5.8, 0.3, 101.1}, 11.2, Zone::Abdomen, false},
		{Hips, {1.7, -7.5, 96.5}, Hips, {1.7, 7.5, 96.5}, 10.8, Zone::Pelvis, false},
		{Hips, {6.7, -9.2, 89.8}, Hips, {6.7, 9.2, 89.8}, 6.6, Zone::Pelvis, false},
		{RightClavicle, {-2.1, 13.8, 144.4}, RightClavicle, {-5.7, 11.5, 135.3}, 6.8, Zone::Thorax, true},
		{Torso, {-6.9, 3.8, 141.1}, R(UpperArm), {3.3, 14.2, 138}, 9.5, Zone::Thorax, true},
		{R(UpperArm), {-0.3, 18.7, 140.7}, R(UpperArmTwist), {0.2, 32.2, 124.7}, 6.7, Zone::RightArm, true},
		{R(UpperArmTwist), {-2, 23.4, 131.3}, R(Elbow), {0.5, 34.4, 123.1}, 5.7, Zone::RightArm, true},
		{R(Elbow), {4.2, 38.8, 119.7}, R(Forearm), {7.6, 42.4, 116.4}, 3.7, Zone::RightArm, true},
		{R(Forearm), {-0.9, 38, 120.3}, R(ForearmTwist), {10.7, 45.2, 114.4}, 3.3, Zone::RightArm, true},
		{R(ForearmTwist), {12, 46.2, 113.6}, R(Hand), {17.7, 49.7, 110.7}, 3.0, Zone::RightArm, true},
		{R(Hand), {16.3, 50.4, 110.4}, R(Hand), {22.6, 53.8, 105}, 2.9, Zone::RightArm, true},
		{R(Index1), {28, 53.1, 105.5}, R(Index2), {26.2, 50.2, 105.1}, 1.8, Zone::RightArm, true},
		{R(Index2), {29.9, 53.4, 104.8}, R(Index3), {32.2, 53.7, 102.1}, 1.1, Zone::RightArm, true},
		{R(Middle1), {26.8, 54.3, 103.2}, R(Middle2), {28.9, 54.4, 102.4}, 2.1, Zone::RightArm, true},
		{R(Middle2), {30.8, 54.7, 99.7}, R(Middle3), {27.6, 55.6, 98.7}, 1.3, Zone::RightArm, true},
		{R(Pinky1), {25.1, 51.8, 107.1}, R(Pinky2), {23.8, 54.9, 101.9}, 1.8, Zone::RightArm, true},
		{R(Thumb1), {22, 49, 109.2}, R(Thumb2), {24, 49.4, 108.6}, 2.2, Zone::RightArm, true},
		{R(Thumb2), {24.4, 47.6, 108.7}, R(Thumb3), {28.6, 47.2, 105.3}, 1.3, Zone::RightArm, true},
		{Hips, {-2.1, 3.4, 92.6}, R(Thigh), {2.1, 9.8, 70.7}, 9.8, Zone::RightLeg, true},
		{R(Thigh), {4.1, 9.7, 70.8}, R(Thigh), {3.3, 9.1, 60.7}, 8.9, Zone::RightLeg, true},
		{R(Thigh), {-0.7, 8.7, 64.2}, R(Knee), {2.8, 10.2, 52.4}, 7.4, Zone::RightLeg, true},
		{R(Knee), {4.4, 10.4, 49.9}, R(Knee), {4, 10.7, 48.7}, 7.7, Zone::RightLeg, true},
		{Spine1, {5.7, 11.3, 107.8}, Hips, {1.5, 13.6, 89}, 5.4, Zone::Pelvis, true},
		{Spine1, {-2.5, 3.9, 100.6}, R(Thigh), {3.7, 10.6, 87.8}, 6.8, Zone::RightLeg, true},
		{Hips, {-5.9, 8.4, 89.1}, R(Thigh), {-3.2, 14.1, 76.5}, 5.0, Zone::RightLeg, true},
		{R(Thigh), {2, 9.3, 82.2}, R(Thigh), {1.5, 12.7, 73.2}, 7.8, Zone::RightLeg, true},
		{R(Thigh), {-4.2, 4.3, 86.3}, R(Thigh), {-0.8, 8, 72.3}, 7.7, Zone::RightLeg, true},
		{R(Thigh), {-0.5, 12.3, 84.4}, R(Thigh), {2.8, 13.2, 62.2}, 6.4, Zone::RightLeg, true},
		{R(Thigh), {7.6, 6.6, 54}, R(Shin), {7.9, 11.9, 43.4}, 3.6, Zone::RightLeg, true},
		{R(Knee), {2.3, 10.3, 49.4}, R(Shin), {-2.4, 10.2, 26.2}, 7.9, Zone::RightLeg, true},
		{R(Shin), {0.6, 10.5, 28.5}, R(Shin), {-2.8, 10.6, 17.6}, 7.0, Zone::RightLeg, true},
		{R(Shin), {0.9, 11.6, 18.9}, R(Foot), {-3.8, 10, 6.8}, 4.8, Zone::RightLeg, true},
		{R(Foot), {-6.3, 9, 2.6}, RightToes, {10.5, 9, 2.7}, 3.2, Zone::RightLeg, true},
		{R(Foot), {-7, 13.1, 1.7}, RightToes, {11.1, 16, 1.5}, 1.8, Zone::RightLeg, true},
		{RightToes, {11.2, 7.5, 1.9}, RightToes, {16.1, 10.1, 2.1}, 2.3, Zone::RightLeg, true},
		{RightToes, {7.9, 13.7, 4.1}, RightToes, {14.7, 13.5, 2.1}, 2.4, Zone::RightLeg, true},
		{R(Foot), {-2.3, 9.8, 11}, R(Foot), {5.9, 11.5, 3.7}, 4.1, Zone::RightLeg, true},
	};
	return Parts;
}

inline const std::vector<OutlinePart>& ManBlack()
{
	static const std::vector<OutlinePart> Parts = {
		{Head, {-3.6, -0.2, 169.1}, Head, {-3.6, 0.2, 169.1}, 10.3, Zone::Head, false},
		{Head, {3.8, -0.7, 171.5}, Head, {3.8, 0.7, 171.5}, 9.0, Zone::Head, false},
		{Head, {-1.9, -0.1, 162.4}, Head, {-1.9, 0.1, 162.4}, 8.8, Zone::Head, false},
		{Head, {3.4, 0, 159}, Head, {3.4, 0, 159}, 7.3, Zone::Head, false},
		{Head, {-3.7, -0.7, 172.4}, Head, {-3.7, 0.7, 172.4}, 8.3, Zone::Head, false},
		{Head, {-4.6, -6.8, 165.4}, Head, {-4.6, 6.8, 165.4}, 4.6, Zone::Head, false},
		{Neck, {2.6, -0.1, 148}, Neck, {2.6, 0.1, 148}, 10.7, Zone::Neck, false},
		{Torso, {-7.6, -6.6, 144.9}, Torso, {-7.6, 6.6, 144.9}, 6.3, Zone::Neck, false},
		{Spine3, {-4.1, -10.5, 132.6}, Spine3, {-4.1, 10.5, 132.6}, 7.7, Zone::Thorax, false},
		{Spine3, {2.6, -7.4, 140.7}, Spine3, {2.6, 7.4, 140.7}, 11.9, Zone::Thorax, false},
		{Spine3, {-10.6, -0.1, 130.8}, Spine3, {-10.6, 0.1, 130.8}, 11.1, Zone::Thorax, false},
		{Spine3, {5.4, 0, 127.6}, Spine3, {5.4, 0, 127.6}, 13.9, Zone::Thorax, false},
		{Spine3, {-5, -6.7, 125.8}, Spine3, {-5, 6.7, 125.8}, 10.1, Zone::Thorax, false},
		{Spine3, {5.2, -11, 127.8}, Spine3, {5.2, 11, 127.8}, 7.1, Zone::Thorax, false},
		{Spine2, {-6.7, 0, 120.8}, Spine2, {-6.7, 0, 120.8}, 12.4, Zone::Thorax, false},
		{Spine2, {2.2, -2.6, 122.3}, Spine2, {2.2, 2.6, 122.3}, 15.8, Zone::Thorax, false},
		{Spine2, {-4.1, -8.4, 118.6}, Spine2, {-4.1, 8.4, 118.6}, 8.7, Zone::Abdomen, false},
		{Spine2, {2.6, -8.8, 111.8}, Spine2, {2.6, 8.8, 111.8}, 9.5, Zone::Abdomen, false},
		{Spine1, {-7, -11.6, 108.3}, Spine1, {-7, 11.6, 108.3}, 8.3, Zone::Abdomen, false},
		{Spine1, {8.4, -4.7, 108.7}, Spine1, {8.4, 4.7, 108.7}, 9.8, Zone::Abdomen, false},
		{Spine1, {2, -12.2, 104.3}, Spine1, {2, 12.2, 104.3}, 7.2, Zone::Abdomen, false},
		{Spine1, {6.2, -0.1, 101.6}, Spine1, {6.2, 0.1, 101.6}, 11.3, Zone::Abdomen, false},
		{Hips, {1.5, -5.2, 95.5}, Hips, {1.5, 5.2, 95.5}, 12.5, Zone::Pelvis, false},
		{Hips, {-3.7, -11.6, 88.8}, Hips, {-3.7, 11.6, 88.8}, 4.8, Zone::Pelvis, false},
		{RightClavicle, {-3.9, 7.7, 148.6}, RightClavicle, {-1.6, 16.9, 143.7}, 5.5, Zone::Thorax, true},
		{Torso, {-8.2, 2.7, 138.1}, R(UpperArm), {2.7, 15.2, 136.6}, 9.9, Zone::Thorax, true},
		{R(UpperArm), {-0.1, 18.9, 140.1}, R(UpperArmTwist), {-0.2, 31.2, 126.2}, 7.5, Zone::RightArm, true},
		{R(UpperArmTwist), {-0.5, 31, 131.3}, R(Elbow), {4.1, 37.1, 118.2}, 5.5, Zone::RightArm, true},
		{R(Elbow), {-0.5, 31.9, 122}, R(Forearm), {-1.6, 35, 118.5}, 4.1, Zone::RightArm, true},
		{R(Forearm), {-0.7, 37.5, 121.6}, R(ForearmTwist), {11.3, 45.7, 113}, 5.1, Zone::RightArm, true},
		{R(ForearmTwist), {14.6, 45.7, 112.1}, R(Hand), {20.4, 51.4, 107.6}, 4.2, Zone::RightArm, true},
		{R(Hand), {18.2, 48.3, 111.2}, R(Hand), {26, 52.7, 106.3}, 2.5, Zone::RightArm, true},
		{R(Index1), {27.8, 52.9, 106.5}, R(Index2), {30.1, 53.5, 104.5}, 1.2, Zone::RightArm, true},
		{R(Index2), {30.8, 53.6, 103.7}, R(Index3), {32.1, 53.7, 102}, 1.1, Zone::RightArm, true},
		{R(Middle1), {23.2, 54.7, 102.8}, R(Middle2), {28.6, 54.4, 102}, 2.3, Zone::RightArm, true},
		{R(Middle2), {30.9, 54.7, 99.9}, R(Middle3), {27.4, 55.5, 98.6}, 1.3, Zone::RightArm, true},
		{R(Thumb1), {20.3, 48.4, 109.7}, R(Thumb2), {24.1, 48.6, 108.1}, 2.3, Zone::RightArm, true},
		{R(Thumb2), {25.9, 47.5, 107.7}, R(Thumb3), {28.6, 47.1, 105.2}, 1.3, Zone::RightArm, true},
		{Hips, {0.6, 11.9, 89.5}, R(Thigh), {5.3, 12.2, 70.1}, 6.6, Zone::RightLeg, true},
		{R(Thigh), {4.1, 7.3, 74.1}, R(Thigh), {4.6, 9.1, 58.1}, 7.8, Zone::RightLeg, true},
		{R(Thigh), {2.8, 11.3, 65.3}, R(Knee), {-0.1, 9.4, 54.4}, 7.6, Zone::RightLeg, true},
		{R(Knee), {3.7, 10.2, 51.5}, R(Knee), {3.7, 10.3, 50.2}, 7.9, Zone::RightLeg, true},
		{Spine1, {-0.1, 10.8, 104.6}, Hips, {3.3, 12.3, 90}, 6.6, Zone::Pelvis, true},
		{Hips, {-5.6, 5.2, 89.8}, R(Thigh), {-2.3, 13, 77}, 6.3, Zone::RightLeg, true},
		{R(Thigh), {3.2, 0.3, 85.7}, R(Thigh), {2.1, 14, 73.7}, 6.7, Zone::RightLeg, true},
		{R(Thigh), {-4.7, 4.4, 85.6}, R(Thigh), {-0.4, 8.3, 69.2}, 7.2, Zone::RightLeg, true},
		{R(Thigh), {-0.4, 12, 72.7}, R(Thigh), {-0.8, 8.3, 62}, 6.9, Zone::RightLeg, true},
		{R(Thigh), {-2.1, 8.5, 51.3}, R(Shin), {-2.2, 6.9, 35.7}, 5.1, Zone::RightLeg, true},
		{R(Knee), {4, 9.9, 49.6}, R(Shin), {-2.2, 10.6, 26.7}, 7.8, Zone::RightLeg, true},
		{R(Shin), {0.1, 10, 29.9}, R(Shin), {-2.1, 10.1, 20.1}, 7.3, Zone::RightLeg, true},
		{R(Shin), {-5.1, 11.7, 20.4}, R(Foot), {-2.3, 9.9, 8}, 4.8, Zone::RightLeg, true},
		{R(Foot), {-6.1, 9.5, 3.4}, RightToes, {9.6, 9.8, 3.2}, 3.7, Zone::RightLeg, true},
		{R(Foot), {-6.9, 13, 1.6}, RightToes, {11.1, 16.1, 1.5}, 1.8, Zone::RightLeg, true},
		{RightToes, {11.3, 7.6, 1.8}, RightToes, {16.1, 10, 2.2}, 2.3, Zone::RightLeg, true},
		{RightToes, {6.9, 13.6, 4.4}, RightToes, {14.8, 13.4, 2.1}, 2.4, Zone::RightLeg, true},
		{R(Foot), {0.4, 10.7, 12.3}, R(Foot), {5.7, 11.8, 4.3}, 3.2, Zone::RightLeg, true},
	};
	return Parts;
}

inline const std::vector<OutlinePart>& ManGreen()
{
	static const std::vector<OutlinePart> Parts = {
		{Head, {-2.8, 0, 170.8}, Head, {-2.8, 0, 170.8}, 10.5, Zone::Head, false},
		{Head, {14, 0, 166.3}, Head, {14, 0, 166.3}, 4.7, Zone::Head, false},
		{Head, {-3.9, -0.6, 167.3}, Head, {-3.9, 0.6, 167.3}, 10.2, Zone::Head, false},
		{Head, {2.8, 0, 160.6}, Head, {2.8, 0, 160.6}, 7.7, Zone::Head, false},
		{Head, {1.4, 0, 171.1}, Head, {1.4, 0, 171.1}, 9.6, Zone::Head, false},
		{Head, {-2, -7, 167.1}, Head, {-2, 7, 167.1}, 4.9, Zone::Head, false},
		{Neck, {1.4, -0.5, 153.4}, Neck, {1.4, 0.5, 153.4}, 7.3, Zone::Neck, false},
		{Torso, {-7.9, -5.2, 142.7}, Torso, {-7.9, 5.2, 142.7}, 7.6, Zone::Neck, false},
		{Spine3, {-3.2, -8.2, 132.7}, Spine3, {-3.2, 8.2, 132.7}, 10.2, Zone::Thorax, false},
		{Spine3, {2.8, -7.5, 140.9}, Spine3, {2.8, 7.5, 140.9}, 11.6, Zone::Thorax, false},
		{Spine3, {-9, -0.3, 132.5}, Spine3, {-9, 0.3, 132.5}, 12.0, Zone::Thorax, false},
		{Spine3, {4, -4, 129.1}, Spine3, {4, 4, 129.1}, 14.3, Zone::Thorax, false},
		{Spine3, {-6.2, -7.9, 126.3}, Spine3, {-6.2, 7.9, 126.3}, 8.6, Zone::Thorax, false},
		{Spine2, {-9.9, 0, 125.1}, Spine2, {-9.9, 0, 125.1}, 9.9, Zone::Thorax, false},
		{Spine2, {0.8, -2, 119.2}, Spine2, {0.8, 2, 119.2}, 16.4, Zone::Thorax, false},
		{Spine2, {-10.2, 0, 117.1}, Spine2, {-10.2, 0, 117.1}, 8.0, Zone::Abdomen, false},
		{Spine1, {2, -7.7, 112.2}, Spine1, {2, 7.7, 112.2}, 10.6, Zone::Abdomen, false},
		{Spine1, {4.8, -1.8, 106}, Spine1, {4.8, 1.8, 106}, 13.9, Zone::Abdomen, false},
		{Spine1, {-8.7, -13.6, 108.9}, Spine1, {-8.7, 13.6, 108.9}, 6.5, Zone::Abdomen, false},
		{Spine1, {1.1, -8.6, 104.8}, Spine1, {1.1, 8.6, 104.8}, 10.6, Zone::Abdomen, false},
		{Hips, {4.2, -7.8, 93.1}, Hips, {4.2, 7.8, 93.1}, 9.2, Zone::Pelvis, false},
		{Hips, {-3.9, -9.4, 90.2}, Hips, {-3.9, 9.4, 90.2}, 6.3, Zone::Pelvis, false},
		{RightClavicle, {-4.5, 5.6, 148.7}, RightClavicle, {-2.4, 15.5, 144.3}, 5.6, Zone::Thorax, true},
		{Torso, {7.2, 3.3, 148.5}, R(UpperArm), {7.7, 13.2, 139.4}, 6.5, Zone::Thorax, true},
		{R(UpperArm), {0.2, 18.6, 140.7}, R(UpperArmTwist), {-0.7, 27.4, 128.9}, 7.5, Zone::RightArm, true},
		{R(UpperArmTwist), {-0.4, 24.7, 136.1}, R(Elbow), {0.7, 35.8, 121.7}, 6.7, Zone::RightArm, true},
		{R(Elbow), {1.3, 32.5, 120.9}, R(Forearm), {3.3, 38.6, 120.2}, 5.6, Zone::RightArm, true},
		{R(Forearm), {0.1, 37.8, 119.4}, R(ForearmTwist), {11.5, 45.7, 113.1}, 5.1, Zone::RightArm, true},
		{R(ForearmTwist), {14.4, 45.6, 112.3}, R(Hand), {21.4, 51.8, 107}, 4.1, Zone::RightArm, true},
		{R(Hand), {22.5, 49.7, 108.2}, R(Hand), {17.9, 48.9, 110.2}, 3.5, Zone::RightArm, true},
		{R(Index1), {29.7, 53.4, 104.9}, R(Index2), {31.8, 53.1, 102.1}, 1.1, Zone::RightArm, true},
		{R(Middle1), {25.7, 54.8, 101}, R(Middle2), {28.9, 54.5, 102.7}, 1.7, Zone::RightArm, true},
		{R(Middle2), {27.8, 55.7, 98.9}, R(Middle3), {31.6, 55.1, 99.9}, 1.1, Zone::RightArm, true},
		{R(Pinky1), {22.1, 54.4, 103.9}, R(Pinky2), {24, 54.7, 102}, 2.0, Zone::RightArm, true},
		{R(Ring2), {27.1, 51.5, 104.8}, R(Ring3), {27.7, 54.7, 102.1}, 2.0, Zone::RightArm, true},
		{R(Thumb2), {24.7, 47.7, 108.6}, R(Thumb3), {28.5, 47.1, 105.3}, 1.4, Zone::RightArm, true},
		{Hips, {-1.4, 6.1, 92.9}, R(Thigh), {2, 9.9, 72.7}, 9.7, Zone::RightLeg, true},
		{R(Thigh), {3.9, 9.8, 71.9}, R(Thigh), {3.5, 9.3, 60.7}, 8.8, Zone::RightLeg, true},
		{R(Thigh), {-1.8, 7.7, 74.2}, R(Knee), {-1.2, 9, 49.9}, 6.1, Zone::RightLeg, true},
		{R(Knee), {0.7, 9, 54.4}, R(Knee), {3.7, 11, 51.4}, 7.2, Zone::RightLeg, true},
		{Spine1, {-0.1, 10.5, 105.3}, Hips, {2.1, 11.9, 90.4}, 7.0, Zone::Pelvis, true},
		{Spine1, {-4.9, 0.3, 104}, R(Thigh), {1.7, 10.9, 84.9}, 7.8, Zone::RightLeg, true},
		{Hips, {-6.9, -4.5, 89.5}, R(Thigh), {-6.4, 4.5, 79.9}, 4.9, Zone::RightLeg, true},
		{R(Thigh), {3.2, 0.4, 86.1}, R(Thigh), {1.8, 13.6, 73.6}, 7.1, Zone::RightLeg, true},
		{R(Thigh), {-3.4, 9.3, 86.9}, R(Thigh), {-1.2, 7.5, 73.1}, 7.6, Zone::RightLeg, true},
		{R(Thigh), {-1.5, 12.5, 77.7}, R(Thigh), {0.7, 11.1, 62.5}, 6.9, Zone::RightLeg, true},
		{R(Thigh), {6.7, 10.2, 53.5}, R(Shin), {-1.9, 8.3, 44.8}, 5.6, Zone::RightLeg, true},
		{R(Knee), {3.7, 9.9, 50.2}, R(Shin), {-1.9, 10.6, 28.4}, 8.1, Zone::RightLeg, true},
		{R(Shin), {-0.7, 8.9, 39.8}, R(Shin), {-2.8, 10.4, 19.2}, 7.2, Zone::RightLeg, true},
		{R(Shin), {2.9, 10.6, 28.4}, R(Foot), {-3.6, 10.1, 7.8}, 4.9, Zone::RightLeg, true},
		{R(Foot), {-6.1, 9.3, 3}, RightToes, {10, 9.4, 3}, 3.5, Zone::RightLeg, true},
		{R(Foot), {-6.8, 13, 1.7}, RightToes, {11.3, 16.1, 1.6}, 1.9, Zone::RightLeg, true},
		{RightToes, {11.5, 7.3, 1.8}, RightToes, {16.4, 9.9, 2.3}, 2.1, Zone::RightLeg, true},
		{RightToes, {8.1, 14.1, 3.4}, RightToes, {15.1, 13, 2.1}, 2.5, Zone::RightLeg, true},
		{R(Foot), {0.6, 11.5, 10.1}, R(Foot), {7.8, 12.2, 3.2}, 3.1, Zone::RightLeg, true},
	};
	return Parts;
}

inline const std::vector<OutlinePart>& ManGrey()
{
	static const std::vector<OutlinePart> Parts = {
		{Head, {-3.1, 0, 170.1}, Head, {-3.1, 0, 170.1}, 10.8, Zone::Head, false},
		{Head, {4.1, -2.1, 172}, Head, {4.1, 2.1, 172}, 7.7, Zone::Head, false},
		{Head, {-3.2, -1.8, 166.3}, Head, {-3.2, 1.8, 166.3}, 9.9, Zone::Head, false},
		{Head, {3.9, 0, 159.6}, Head, {3.9, 0, 159.6}, 6.6, Zone::Head, false},
		{Neck, {3.5, -2.1, 147}, Neck, {3.5, 2.1, 147}, 9.4, Zone::Neck, false},
		{Torso, {0.2, -2.3, 153.7}, Torso, {0.2, 2.3, 153.7}, 5.6, Zone::Neck, false},
		{Spine3, {-8.6, -3.1, 138.3}, Spine3, {-8.6, 3.1, 138.3}, 9.3, Zone::Thorax, false},
		{Spine3, {3.1, -9.3, 138.6}, Spine3, {3.1, 9.3, 138.6}, 11.0, Zone::Thorax, false},
		{Spine3, {-10.2, -0.6, 131.8}, Spine3, {-10.2, 0.6, 131.8}, 10.9, Zone::Thorax, false},
		{Spine3, {1.9, -4, 130.2}, Spine3, {1.9, 4, 130.2}, 14.7, Zone::Thorax, false},
		{Spine3, {-4.2, -6.2, 128.7}, Spine3, {-4.2, 6.2, 128.7}, 11.5, Zone::Thorax, false},
		{Spine2, {-10.7, -0.1, 125.1}, Spine2, {-10.7, 0.1, 125.1}, 9.0, Zone::Thorax, false},
		{Spine2, {2.6, -2.9, 119.2}, Spine2, {2.6, 2.9, 119.2}, 14.8, Zone::Thorax, false},
		{Spine2, {-8.8, 0, 118.7}, Spine2, {-8.8, 0, 118.7}, 9.8, Zone::Abdomen, false},
		{Spine2, {-2.6, -7.8, 120.1}, Spine2, {-2.6, 7.8, 120.1}, 10.0, Zone::Abdomen, false},
		{Spine1, {-2.1, -7.7, 110.6}, Spine1, {-2.1, 7.7, 110.6}, 11.3, Zone::Abdomen, false},
		{Spine1, {2.6, -2.6, 109}, Spine1, {2.6, 2.6, 109}, 14.9, Zone::Abdomen, false},
		{Spine1, {-4.1, -3.1, 96.2}, Spine1, {-4.1, 3.1, 96.2}, 5.9, Zone::Abdomen, false},
		{Spine1, {2.3, -9.6, 105.2}, Spine1, {2.3, 9.6, 105.2}, 9.5, Zone::Abdomen, false},
		{Hips, {1.8, -7.9, 93.3}, Hips, {1.8, 7.9, 93.3}, 10.8, Zone::Pelvis, false},
		{Hips, {9.1, -1, 97.3}, Hips, {9.1, 1, 97.3}, 7.1, Zone::Pelvis, false},
		{Hips, {8.3, -10, 88.5}, Hips, {8.3, 10, 88.5}, 5.1, Zone::Pelvis, false},
		{RightClavicle, {-7.9, 1.6, 144.4}, RightClavicle, {-1.1, 13, 145.6}, 6.9, Zone::Thorax, true},
		{Torso, {-4.1, 8.4, 148.6}, R(UpperArm), {-0.5, 24.1, 139.6}, 4.6, Zone::Thorax, true},
		{R(UpperArm), {0.4, 18.3, 140.7}, R(UpperArmTwist), {-0.7, 26.1, 130.2}, 7.7, Zone::RightArm, true},
		{R(UpperArmTwist), {-0.8, 26.7, 133.4}, R(Elbow), {0.7, 35.7, 121.7}, 6.8, Zone::RightArm, true},
		{R(Elbow), {1.3, 32.2, 122.1}, R(Forearm), {3.1, 38.8, 119.6}, 5.8, Zone::RightArm, true},
		{R(Forearm), {0.4, 38, 118.9}, R(ForearmTwist), {12.6, 46, 112.5}, 5.1, Zone::RightArm, true},
		{R(ForearmTwist), {16, 47, 111.2}, R(Hand), {19.9, 51.2, 108.1}, 4.1, Zone::RightArm, true},
		{R(Hand), {19.7, 48.8, 110.7}, R(Hand), {26.2, 52.8, 106}, 2.6, Zone::RightArm, true},
		{R(Index1), {21, 53.7, 102.6}, R(Index2), {29.2, 53.2, 104.7}, 1.7, Zone::RightArm, true},
		{R(Index2), {30.8, 53.5, 104}, R(Index3), {32.2, 53.7, 101.9}, 1.0, Zone::RightArm, true},
		{R(Middle2), {27.6, 55.9, 98.9}, R(Middle3), {31.7, 55.2, 99.8}, 1.0, Zone::RightArm, true},
		{R(Pinky1), {22.1, 54.8, 103.7}, R(Pinky2), {24.7, 55.2, 101.1}, 1.7, Zone::RightArm, true},
		{R(Ring2), {27.8, 55.2, 103.4}, R(Ring3), {29, 55.4, 101.2}, 1.7, Zone::RightArm, true},
		{R(Thumb1), {18.5, 47.8, 109.1}, R(Thumb2), {23.6, 48.4, 108.2}, 2.2, Zone::RightArm, true},
		{R(Thumb2), {25.6, 47.6, 107.9}, R(Thumb3), {28.5, 47.1, 105.3}, 1.3, Zone::RightArm, true},
		{Hips, {-1.9, 7.1, 91.7}, R(Thigh), {3.3, 8.8, 69.7}, 9.1, Zone::RightLeg, true},
		{R(Thigh), {1.2, 11.2, 74.7}, R(Thigh), {3.4, 10.1, 60.9}, 9.4, Zone::RightLeg, true},
		{R(Thigh), {4.6, 11.6, 63}, R(Knee), {3.2, 9.4, 51.4}, 8.2, Zone::RightLeg, true},
		{R(Knee), {6.8, 6.6, 50.9}, R(Knee), {5.9, 7.9, 47.6}, 4.0, Zone::RightLeg, true},
		{Spine1, {-8.6, 0.2, 115.5}, Hips, {0.9, 10.2, 100.1}, 7.8, Zone::Pelvis, true},
		{Hips, {-5.6, 3.9, 89.8}, R(Thigh), {-2.2, 8.6, 68.8}, 6.5, Zone::RightLeg, true},
		{R(Thigh), {2.9, 10.2, 90.7}, R(Thigh), {-0.1, 9, 61.9}, 7.7, Zone::RightLeg, true},
		{R(Thigh), {-4.7, 4.2, 84.6}, R(Thigh), {-2.5, 8, 74.1}, 7.3, Zone::RightLeg, true},
		{R(Thigh), {-0.7, 12.6, 84.5}, R(Thigh), {-4.1, 11.3, 85.7}, 6.2, Zone::RightLeg, true},
		{R(Thigh), {-0.7, 8.7, 57.3}, R(Shin), {4.1, 9.3, 44.7}, 7.2, Zone::RightLeg, true},
		{R(Knee), {1.5, 9.5, 48.7}, R(Shin), {-2.2, 10.1, 22.8}, 8.0, Zone::RightLeg, true},
		{R(Shin), {-2, 8.9, 38.8}, R(Shin), {-2.6, 10.9, 23.6}, 7.0, Zone::RightLeg, true},
		{R(Shin), {-0.6, 10.8, 24.9}, R(Foot), {-2.6, 10.1, 8.5}, 4.9, Zone::RightLeg, true},
		{R(Foot), {-5.5, 9.2, 5}, RightToes, {8.9, 9.8, 3.6}, 3.6, Zone::RightLeg, true},
		{R(Foot), {-6.8, 13.6, 1.7}, RightToes, {12.1, 16.1, 1.7}, 1.6, Zone::RightLeg, true},
		{RightToes, {9.9, 7.1, 2.1}, RightToes, {16.4, 10.2, 2.2}, 2.1, Zone::RightLeg, true},
		{RightToes, {6.7, 13.9, 4.3}, RightToes, {15.1, 13.2, 2.3}, 2.3, Zone::RightLeg, true},
		{R(Foot), {-5.5, 9.7, 3.4}, R(Foot), {3, 11.4, 6.5}, 4.1, Zone::RightLeg, true},
	};
	return Parts;
}

inline const std::vector<OutlinePart>& ManCap()
{
	static const std::vector<OutlinePart> Parts = {
		{Head, {-3.6, -0.1, 169.1}, Head, {-3.6, 0.1, 169.1}, 8.6, Zone::Head, false},
		{Head, {1.7, -1.1, 170.6}, Head, {1.7, 1.1, 170.6}, 6.8, Zone::Head, false},
		{Head, {-2.2, -0.9, 164}, Head, {-2.2, 0.9, 164}, 8.2, Zone::Head, false},
		{Head, {4.3, 0, 158.7}, Head, {4.3, 0, 158.7}, 5.8, Zone::Head, false},
		{Head, {-5.3, -2.3, 171.5}, Head, {-5.3, 2.3, 171.5}, 6.0, Zone::Head, false},
		{Head, {7.1, -0.5, 165.8}, Head, {7.1, 0.5, 165.8}, 5.0, Zone::Head, false},
		{Neck, {1.4, -0.4, 151.8}, Neck, {1.4, 0.4, 151.8}, 7.9, Zone::Neck, false},
		{Torso, {-5.5, -8.1, 146.7}, Torso, {-5.5, 8.1, 146.7}, 5.7, Zone::Neck, false},
		{Spine3, {-3.6, -10.3, 134.6}, Spine3, {-3.6, 10.3, 134.6}, 7.8, Zone::Thorax, false},
		{Spine3, {2.8, -4.1, 143.6}, Spine3, {2.8, 4.1, 143.6}, 12.2, Zone::Thorax, false},
		{Spine3, {-9.7, -0.7, 132.3}, Spine3, {-9.7, 0.7, 132.3}, 11.3, Zone::Thorax, false},
		{Spine3, {5.7, -5.6, 126.2}, Spine3, {5.7, 5.6, 126.2}, 12.7, Zone::Thorax, false},
		{Spine3, {-5, -7.5, 127.9}, Spine3, {-5, 7.5, 127.9}, 9.6, Zone::Thorax, false},
		{Spine3, {-3.8, -7.1, 120.4}, Spine3, {-3.8, 7.1, 120.4}, 10.0, Zone::Thorax, false},
		{Spine2, {-10, -0.1, 125.4}, Spine2, {-10, 0.1, 125.4}, 9.8, Zone::Thorax, false},
		{Spine2, {4.3, -9.6, 119}, Spine2, {4.3, 9.6, 119}, 11.2, Zone::Thorax, false},
		{Spine2, {-10.7, 0, 118}, Spine2, {-10.7, 0, 118}, 7.9, Zone::Abdomen, false},
		{Spine2, {7, -1.6, 109.9}, Spine2, {7, 1.6, 109.9}, 12.8, Zone::Abdomen, false},
		{Spine1, {-8.1, -12.1, 110.2}, Spine1, {-8.1, 12.1, 110.2}, 8.0, Zone::Abdomen, false},
		{Spine1, {2.6, -9.5, 106.1}, Spine1, {2.6, 9.5, 106.1}, 9.8, Zone::Abdomen, false},
		{Spine1, {6.9, -0.6, 101.1}, Spine1, {6.9, 0.6, 101.1}, 10.1, Zone::Abdomen, false},
		{Hips, {-1.2, -8.1, 97.2}, Hips, {-1.2, 8.1, 97.2}, 8.7, Zone::Pelvis, false},
		{Hips, {3.6, -7.2, 93.3}, Hips, {3.6, 7.2, 93.3}, 10.0, Zone::Pelvis, false},
		{Hips, {-2.6, -2.6, 92.6}, Hips, {-2.6, 2.6, 92.6}, 9.7, Zone::Pelvis, false},
		{RightClavicle, {-0.1, 12.3, 146.2}, RightClavicle, {-2.7, 13.6, 144.1}, 6.8, Zone::Thorax, true},
		{Torso, {-7, 4.2, 141.1}, R(UpperArm), {1.7, 15.8, 139}, 9.3, Zone::Thorax, true},
		{R(UpperArm), {-0.7, 18.5, 140.7}, R(UpperArmTwist), {0.1, 27.5, 130.3}, 6.8, Zone::RightArm, true},
		{R(UpperArmTwist), {-1.8, 23.7, 132}, R(Elbow), {0.8, 33.7, 123.5}, 6.3, Zone::RightArm, true},
		{R(Elbow), {4.6, 39, 119.6}, R(Forearm), {7.2, 42.1, 116.8}, 3.7, Zone::RightArm, true},
		{R(Forearm), {-0.8, 38, 120.2}, R(ForearmTwist), {10.3, 44.7, 114.6}, 3.3, Zone::RightArm, true},
		{R(ForearmTwist), {12.8, 46.4, 113.6}, R(Hand), {24.5, 52.1, 107}, 2.8, Zone::RightArm, true},
		{R(Hand), {15.8, 49.9, 111.2}, R(Hand), {22.5, 53.8, 104.7}, 2.8, Zone::RightArm, true},
		{R(Index1), {29.6, 53.4, 105.1}, R(Index2), {31.9, 53.3, 102.1}, 1.1, Zone::RightArm, true},
		{R(Middle1), {27.9, 54.2, 103.2}, R(Middle2), {29.2, 54.5, 101.9}, 2.0, Zone::RightArm, true},
		{R(Middle2), {31.2, 54.6, 100}, R(Middle3), {28.2, 55.8, 98.3}, 1.1, Zone::RightArm, true},
		{R(Pinky1), {22.9, 55.1, 103.1}, R(Pinky2), {25.2, 54.8, 100.6}, 1.7, Zone::RightArm, true},
		{R(Ring2), {27.4, 51.9, 104.8}, R(Ring3), {27.2, 53.7, 102.6}, 1.9, Zone::RightArm, true},
		{R(Thumb1), {16.3, 48.9, 109.9}, R(Thumb2), {24.5, 48.7, 108.6}, 2.0, Zone::RightArm, true},
		{R(Thumb2), {24.4, 47.5, 108.7}, R(Thumb3), {28.7, 47.2, 105.2}, 1.3, Zone::RightArm, true},
		{Hips, {2.9, -0.4, 91.3}, R(Thigh), {1.5, 11.8, 73.4}, 8.8, Zone::RightLeg, true},
		{R(Thigh), {2.3, 5.2, 81.6}, R(Thigh), {5.5, 9.2, 63.7}, 7.6, Zone::RightLeg, true},
		{R(Thigh), {-0.2, 8.1, 65.9}, R(Knee), {3.9, 10.2, 50.7}, 7.9, Zone::RightLeg, true},
		{R(Knee), {4.3, 10.1, 49.3}, R(Knee), {3.9, 10.8, 48.9}, 7.7, Zone::RightLeg, true},
		{Spine1, {2.2, 13.2, 106.5}, Hips, {2.6, 15.1, 87.9}, 4.2, Zone::Pelvis, true},
		{Spine1, {3.7, 0.4, 101.8}, R(Thigh), {3.2, 11.2, 85.4}, 6.4, Zone::RightLeg, true},
		{Hips, {-4.8, 9.3, 89.4}, R(Thigh), {-1.6, 14.3, 76.1}, 5.7, Zone::RightLeg, true},
		{R(Thigh), {2, 11.4, 82.3}, R(Thigh), {6, 12.2, 71.4}, 6.3, Zone::RightLeg, true},
		{R(Thigh), {-4.9, 4.5, 85.7}, R(Thigh), {-0.7, 7.7, 72.1}, 7.3, Zone::RightLeg, true},
		{R(Thigh), {-1.9, 12.7, 77}, R(Thigh), {3.1, 12.9, 61.9}, 6.7, Zone::RightLeg, true},
		{R(Thigh), {7.7, 6.4, 56.7}, R(Shin), {7.8, 12.1, 43.9}, 3.8, Zone::RightLeg, true},
		{R(Knee), {2.7, 10.1, 50.1}, R(Shin), {-2, 10, 26.2}, 8.0, Zone::RightLeg, true},
		{R(Shin), {0.5, 10.3, 28.4}, R(Shin), {-2.8, 10.6, 17.8}, 7.1, Zone::RightLeg, true},
		{R(Shin), {1.3, 11.6, 23.3}, R(Foot), {-2.1, 10.2, 8.9}, 5.0, Zone::RightLeg, true},
		{R(Foot), {-5.8, 9.3, 6.5}, RightToes, {10.2, 8.6, 2.6}, 3.1, Zone::RightLeg, true},
		{R(Foot), {-7.3, 12.9, 1.8}, RightToes, {10.7, 16.2, 1.8}, 1.8, Zone::RightLeg, true},
		{RightToes, {13.3, 8, 2}, RightToes, {16.2, 10.6, 2.3}, 2.3, Zone::RightLeg, true},
		{RightToes, {7.4, 12.9, 4.8}, RightToes, {14.4, 13.7, 2}, 2.5, Zone::RightLeg, true},
		{R(Foot), {-5.3, 9.3, 3.4}, R(Foot), {3.6, 11.1, 5.5}, 4.2, Zone::RightLeg, true},
	};
	return Parts;
}

inline const std::vector<OutlinePart>& Crew()
{
	static const std::vector<OutlinePart> Parts = {
		{Head, {-4.8, 0, 168.2}, Head, {-4.8, 0, 168.2}, 8.8, Zone::Head, false},
		{Head, {11.6, -2.3, 168.4}, Head, {11.6, 2.3, 168.4}, 3.9, Zone::Head, false},
		{Head, {-2.1, -0.1, 162.4}, Head, {-2.1, 0.1, 162.4}, 8.5, Zone::Head, false},
		{Head, {5.8, 0, 159.7}, Head, {5.8, 0, 159.7}, 7.1, Zone::Head, false},
		{Head, {-0.2, -0.4, 169.4}, Head, {-0.2, 0.4, 169.4}, 8.4, Zone::Head, false},
		{Neck, {2, -1.7, 150.2}, Neck, {2, 1.7, 150.2}, 8.3, Zone::Neck, false},
		{Torso, {-3.3, -5.3, 142.1}, Torso, {-3.3, 5.3, 142.1}, 7.8, Zone::Thorax, false},
		{Torso, {6.1, -6.1, 140.7}, Torso, {6.1, 6.1, 140.7}, 12.7, Zone::Thorax, false},
		{Torso, {-4.1, -8.1, 128.8}, Torso, {-4.1, 8.1, 128.8}, 9.2, Zone::Thorax, false},
		{Torso, {9.6, -7.4, 131.3}, Torso, {9.6, 7.4, 131.3}, 11.9, Zone::Thorax, false},
		{Torso, {-5.9, -9.9, 123.3}, Torso, {-5.9, 9.9, 123.3}, 7.8, Zone::Thorax, false},
		{Torso, {11.4, -10, 121.1}, Torso, {11.4, 10, 121.1}, 9.9, Zone::Thorax, false},
		{Torso, {-4.7, -11.3, 117.3}, Torso, {-4.7, 11.3, 117.3}, 8.8, Zone::Thorax, false},
		{Torso, {-3.1, -10.7, 112.3}, Torso, {-3.1, 10.7, 112.3}, 10.1, Zone::Abdomen, false},
		{Torso, {7, -9.9, 111.8}, Torso, {7, 9.9, 111.8}, 14.6, Zone::Abdomen, false},
		{Belly, {-5.6, -9.8, 111.4}, Belly, {-5.6, 9.8, 111.4}, 8.2, Zone::Abdomen, false},
		{Belly, {2.1, -3.9, 105.1}, Belly, {2.1, 3.9, 105.1}, 15.7, Zone::Abdomen, false},
		{RightClavicle, {-5, 6.5, 135.8}, RightClavicle, {3.9, 16.8, 139.8}, 8.6, Zone::Thorax, true},
		{Torso, {1, 11.2, 146.8}, R(UpperArm), {-1, 24.7, 138.6}, 6.6, Zone::Thorax, true},
		{R(UpperArm), {0.8, 18, 140.7}, R(UpperArmTwist), {-0.2, 29.4, 130.1}, 7.8, Zone::RightArm, true},
		{R(UpperArmTwist), {2.4, 29.3, 136.7}, R(Elbow), {-3.4, 35.5, 123.3}, 4.6, Zone::RightArm, true},
		{R(Elbow), {-0.2, 38.8, 119.5}, R(Forearm), {2.1, 41, 118.6}, 4.7, Zone::RightArm, true},
		{R(Forearm), {-3.1, 35.4, 123.5}, R(ForearmTwist), {12.1, 46.2, 112.6}, 5.8, Zone::RightArm, true},
		{R(ForearmTwist), {15.1, 47.6, 112.7}, R(Hand), {19.3, 50.5, 107.9}, 4.2, Zone::RightArm, true},
		{R(Hand), {19.8, 48.4, 109.9}, R(Hand), {26.6, 53.9, 104.7}, 2.6, Zone::RightArm, true},
		{R(Index1), {27.7, 52.7, 105}, R(Index2), {29.7, 53, 104.5}, 1.7, Zone::RightArm, true},
		{R(Index2), {31.8, 53.7, 104}, R(Index3), {34.2, 53.5, 101.4}, 1.2, Zone::RightArm, true},
		{R(Middle1), {23.5, 56.4, 102.5}, R(Middle2), {31.8, 55.5, 98.8}, 1.2, Zone::RightArm, true},
		{R(Pinky1), {22, 53, 101.8}, R(Pinky2), {23.5, 54.8, 101.3}, 2.1, Zone::RightArm, true},
		{R(Ring2), {28.5, 55.4, 100.8}, R(Ring3), {27.7, 55.7, 98.7}, 2.6, Zone::RightArm, true},
		{R(Thumb1), {26.3, 48, 107.7}, R(Thumb2), {24.1, 48.9, 109.7}, 1.7, Zone::RightArm, true},
		{R(Thumb2), {24.8, 47.6, 109.6}, R(Thumb3), {30.6, 46.3, 105.5}, 1.0, Zone::RightArm, true},
		{Hips, {-1.2, -11.3, 97}, R(Thigh), {-1.4, 8.6, 83.4}, 11.4, Zone::RightLeg, true},
		{R(Thigh), {2.2, 8.7, 76.5}, R(Thigh), {2.1, 11, 59.2}, 9.2, Zone::RightLeg, true},
		{R(Thigh), {-2.9, 10.6, 67.9}, R(Knee), {2.9, 9.4, 50.8}, 7.3, Zone::RightLeg, true},
		{R(Knee), {4.2, 9.3, 47.4}, R(Knee), {7.7, 10.1, 51}, 4.7, Zone::RightLeg, true},
		{R(Thigh), {-4.9, 11.4, 92.3}, R(Thigh), {0.1, 15.6, 68.1}, 5.5, Zone::RightLeg, true},
		{R(Thigh), {-6.2, 9.1, 90.7}, R(Thigh), {-4.5, 10.8, 71}, 6.6, Zone::RightLeg, true},
		{R(Thigh), {5.2, 8.1, 94.1}, R(Thigh), {4.6, 15.9, 66.3}, 5.9, Zone::RightLeg, true},
		{R(Thigh), {5.5, 14.3, 60.2}, R(Shin), {3.6, 9.7, 46}, 5.4, Zone::RightLeg, true},
		{R(Knee), {0.4, 9, 50.8}, R(Shin), {-0.4, 9.1, 28.1}, 6.4, Zone::RightLeg, true},
		{R(Shin), {-2, 9.7, 35.9}, R(Shin), {-3.5, 10.2, 15.4}, 7.2, Zone::RightLeg, true},
		{R(Shin), {1.8, 9.7, 24}, R(Foot), {-2.1, 9.6, 6.5}, 5.5, Zone::RightLeg, true},
		{R(Foot), {-5.6, 8.3, 2.8}, RightToes, {10.6, 8.8, 3.4}, 3.6, Zone::RightLeg, true},
		{R(Foot), {-6.1, 11.7, 2.4}, RightToes, {14.2, 14.5, 2.1}, 2.9, Zone::RightLeg, true},
		{RightToes, {11.3, 6.3, 2.2}, RightToes, {19.9, 9, 2.4}, 2.4, Zone::RightLeg, true},
		{RightToes, {8.7, 13.5, 3.3}, RightToes, {19.8, 11.5, 2.5}, 2.6, Zone::RightLeg, true},
		{R(Foot), {1.5, 9.6, 14.1}, R(Foot), {6.5, 10.9, 3.3}, 3.8, Zone::RightLeg, true},
	};
	return Parts;
}

inline const std::vector<OutlinePart>& CrewDark()
{
	static const std::vector<OutlinePart> Parts = {
		{Head, {-1.7, -2.2, 168}, Head, {-1.7, 2.2, 168}, 10.0, Zone::Head, false},
		{Head, {5, -1.1, 171.6}, Head, {5, 1.1, 171.6}, 8.5, Zone::Head, false},
		{Head, {1.7, 0, 163.1}, Head, {1.7, 0, 163.1}, 10.2, Zone::Head, false},
		{Head, {3.8, 0, 156.9}, Head, {3.8, 0, 156.9}, 7.1, Zone::Head, false},
		{Head, {-0.3, -1.2, 172.9}, Head, {-0.3, 1.2, 172.9}, 8.1, Zone::Head, false},
		{Head, {-0.7, -8.4, 172.8}, Head, {-0.7, 8.4, 172.8}, 4.2, Zone::Head, false},
		{Neck, {5.8, -7.3, 144.3}, Neck, {5.8, 7.3, 144.3}, 9.0, Zone::Neck, false},
		{Torso, {-5.7, -9.1, 148.1}, Torso, {-5.7, 9.1, 148.1}, 7.3, Zone::Neck, false},
		{Torso, {0.4, -10, 143.6}, Torso, {0.4, 10, 143.6}, 10.9, Zone::Thorax, false},
		{Torso, {9.3, -6.8, 140.3}, Torso, {9.3, 6.8, 140.3}, 9.5, Zone::Thorax, false},
		{Torso, {-3.9, -6.3, 137.9}, Torso, {-3.9, 6.3, 137.9}, 13.0, Zone::Thorax, false},
		{Torso, {8.5, -5.6, 130.6}, Torso, {8.5, 5.6, 130.6}, 10.3, Zone::Thorax, false},
		{Torso, {-3.3, -6, 132.6}, Torso, {-3.3, 6, 132.6}, 11.9, Zone::Thorax, false},
		{Torso, {6.8, -4.3, 120.8}, Torso, {6.8, 4.3, 120.8}, 11.6, Zone::Thorax, false},
		{Torso, {-10.5, -8.7, 116}, Torso, {-10.5, 8.7, 116}, 9.7, Zone::Thorax, false},
		{Torso, {-8, -13.7, 118.2}, Torso, {-8, 13.7, 118.2}, 7.1, Zone::Thorax, false},
		{Torso, {-7.6, -10.3, 111.2}, Torso, {-7.6, 10.3, 111.2}, 10.0, Zone::Abdomen, false},
		{Torso, {6.5, -3.4, 111.7}, Torso, {6.5, 3.4, 111.7}, 12.0, Zone::Abdomen, false},
		{Belly, {-12, -8.8, 110.1}, Belly, {-12, 8.8, 110.1}, 9.8, Zone::Abdomen, false},
		{Belly, {4, -8.8, 104.3}, Belly, {4, 8.8, 104.3}, 11.3, Zone::Abdomen, false},
		{Belly, {-7.4, -5.6, 99.5}, Belly, {-7.4, 5.6, 99.5}, 9.7, Zone::Abdomen, false},
		{Belly, {9.8, -2.7, 103.6}, Belly, {9.8, 2.7, 103.6}, 9.5, Zone::Abdomen, false},
		{Hips, {-6, -9.4, 95.8}, Hips, {-6, 9.4, 95.8}, 7.5, Zone::Pelvis, false},
		{Hips, {-8.8, -6.5, 95.6}, Hips, {-8.8, 6.5, 95.6}, 7.1, Zone::Pelvis, false},
		{RightClavicle, {-1.3, 2, 148.1}, RightClavicle, {1.1, 16.6, 140.9}, 9.3, Zone::Thorax, true},
		{Torso, {-1.1, 17.5, 141.6}, R(UpperArm), {-2.7, 26.9, 140.2}, 5.1, Zone::Thorax, true},
		{R(UpperArm), {-2.1, 23.2, 134.8}, R(UpperArmTwist), {-1.4, 34.4, 123.9}, 6.6, Zone::RightArm, true},
		{R(UpperArmTwist), {-3.2, 29.6, 132.9}, R(Elbow), {0.8, 38.6, 120.3}, 6.1, Zone::RightArm, true},
		{R(Elbow), {0.4, 39.4, 123.4}, R(Forearm), {4.7, 42.4, 115.7}, 5.8, Zone::RightArm, true},
		{R(Forearm), {2.9, 43.1, 120.9}, R(ForearmTwist), {12.1, 47.6, 112.1}, 3.9, Zone::RightArm, true},
		{R(ForearmTwist), {14.8, 47.8, 112.1}, R(Hand), {22.5, 52.8, 106.7}, 3.7, Zone::RightArm, true},
		{R(Hand), {24.6, 54.1, 103.5}, R(Hand), {23.8, 51.9, 107}, 3.6, Zone::RightArm, true},
		{R(Index1), {26.7, 52.8, 106.8}, R(Index2), {31.7, 53.7, 104.4}, 1.2, Zone::RightArm, true},
		{R(Index2), {33, 53.7, 103.5}, R(Index3), {34.1, 53.4, 101.7}, 1.0, Zone::RightArm, true},
		{R(Middle1), {29.3, 53.4, 105.5}, R(Middle2), {31.6, 55.9, 99}, 1.4, Zone::RightArm, true},
		{R(Middle2), {23, 52.7, 99.2}, R(Middle3), {29.8, 55, 100.8}, 1.4, Zone::RightArm, true},
		{R(Ring2), {25, 56.8, 99.1}, R(Ring3), {28.5, 57.5, 98.2}, 1.3, Zone::RightArm, true},
		{R(Thumb2), {20.3, 49.6, 112.4}, R(Thumb3), {30.6, 45.9, 106.2}, 1.3, Zone::RightArm, true},
		{Hips, {0, -0.7, 97.1}, R(Thigh), {1.3, 13.6, 77.7}, 9.1, Zone::RightLeg, true},
		{R(Thigh), {2.2, 8.2, 83.3}, R(Thigh), {3.8, 9.4, 56.3}, 8.6, Zone::RightLeg, true},
		{R(Thigh), {-0.6, 9.9, 69.7}, R(Knee), {1.4, 10.9, 50.6}, 7.5, Zone::RightLeg, true},
		{R(Knee), {-3.6, 5.6, 60.6}, R(Knee), {2, 6.2, 48.7}, 4.3, Zone::RightLeg, true},
		{Belly, {2.8, 13.7, 98.7}, Hips, {-0.8, 13.5, 91.9}, 5.3, Zone::Pelvis, true},
		{Belly, {5.5, 9.5, 93.9}, R(Thigh), {-1.1, 13.2, 86.2}, 6.9, Zone::RightLeg, true},
		{Hips, {-10.6, 9.3, 92.5}, R(Thigh), {-6.9, 9.8, 87}, 3.6, Zone::RightLeg, true},
		{R(Thigh), {2.4, 10.9, 89.7}, R(Thigh), {6, 8.4, 65.4}, 7.3, Zone::RightLeg, true},
		{R(Thigh), {-3.9, 7.4, 85.1}, R(Thigh), {-0.1, 7.2, 66.7}, 7.0, Zone::RightLeg, true},
		{R(Thigh), {4.3, 14.8, 81.9}, R(Thigh), {5.7, 15.9, 75.9}, 6.3, Zone::RightLeg, true},
		{R(Thigh), {0.6, 9.3, 50.4}, R(Shin), {-3.3, 9.3, 25.9}, 6.7, Zone::RightLeg, true},
		{R(Knee), {3.9, 10.2, 51.3}, R(Shin), {-0.6, 11.2, 24.3}, 7.2, Zone::RightLeg, true},
		{R(Shin), {-2.7, 11.2, 36.4}, R(Shin), {-3.4, 10.4, 15.5}, 6.9, Zone::RightLeg, true},
		{R(Shin), {0.7, 11.8, 19.8}, R(Foot), {-3.2, 9.9, 8.5}, 5.2, Zone::RightLeg, true},
		{R(Foot), {-7, 8.2, 2.6}, RightToes, {11.7, 10.2, 3.3}, 3.0, Zone::RightLeg, true},
		{R(Foot), {-7, 11.8, 2}, RightToes, {10, 14.8, 2.7}, 2.5, Zone::RightLeg, true},
		{RightToes, {10.5, 7.9, 2.5}, RightToes, {17.1, 10.7, 3.2}, 2.2, Zone::RightLeg, true},
		{RightToes, {12, 15.3, 2.2}, RightToes, {17.1, 13, 2.7}, 1.8, Zone::RightLeg, true},
		{R(Foot), {1.3, 8.7, 19.4}, R(Foot), {2.7, 12.1, 4.3}, 2.8, Zone::RightLeg, true},
	};
	return Parts;
}

inline const std::vector<OutlinePart>& CrewCamo()
{
	static const std::vector<OutlinePart> Parts = {
		{Head, {5.2, -0.1, 169.8}, Head, {5.2, 0.1, 169.8}, 11.4, Zone::Head, false},
		{Head, {1.7, 0, 168.7}, Head, {1.7, 0, 168.7}, 12.8, Zone::Head, false},
		{Head, {7.2, -0.1, 158.4}, Head, {7.2, 0.1, 158.4}, 5.4, Zone::Head, false},
		{Head, {-4, -0.5, 170.7}, Head, {-4, 0.5, 170.7}, 8.1, Zone::Head, false},
		{Head, {1.4, -0.6, 156.4}, Head, {1.4, 0.6, 156.4}, 7.9, Zone::Head, false},
		{Torso, {0.5, -3.1, 151.7}, Torso, {0.5, 3.1, 151.7}, 6.3, Zone::Neck, false},
		{Torso, {7.5, -11.2, 146.9}, Torso, {7.5, 11.2, 146.9}, 6.4, Zone::Thorax, false},
		{Torso, {8.2, -7.2, 137.9}, Torso, {8.2, 7.2, 137.9}, 12.1, Zone::Thorax, false},
		{Torso, {-2.4, -9.9, 135.7}, Torso, {-2.4, 9.9, 135.7}, 7.8, Zone::Thorax, false},
		{Torso, {11.7, -4.8, 122}, Torso, {11.7, 4.8, 122}, 12.9, Zone::Thorax, false},
		{Torso, {5.3, -12.8, 116.2}, Torso, {5.3, 12.8, 116.2}, 10.6, Zone::Thorax, false},
		{Torso, {-1.1, -6, 129.2}, Torso, {-1.1, 6, 129.2}, 11.4, Zone::Thorax, false},
		{Torso, {-10.7, -5.6, 121.2}, Torso, {-10.7, 5.6, 121.2}, 7.3, Zone::Thorax, false},
		{Torso, {6.7, -11.6, 122.5}, Torso, {6.7, 11.6, 122.5}, 11.5, Zone::Thorax, false},
		{Torso, {-8.5, -4.2, 115.3}, Torso, {-8.5, 4.2, 115.3}, 10.4, Zone::Abdomen, false},
		{Torso, {-0.1, -4.3, 106.8}, Torso, {-0.1, 4.3, 106.8}, 14.0, Zone::Abdomen, false},
		{Belly, {4.3, -14.5, 111.7}, Belly, {4.3, 14.5, 111.7}, 8.4, Zone::Abdomen, false},
		{Belly, {13.4, -5.8, 115.1}, Belly, {13.4, 5.8, 115.1}, 10.0, Zone::Abdomen, false},
		{Belly, {-9.7, -4.9, 101.3}, Belly, {-9.7, 4.9, 101.3}, 7.8, Zone::Abdomen, false},
		{Belly, {5.4, -1.8, 103.7}, Belly, {5.4, 1.8, 103.7}, 9.0, Zone::Abdomen, false},
		{Hips, {5.9, -1.4, 91.1}, Hips, {5.9, 1.4, 91.1}, 8.1, Zone::Pelvis, false},
		{RightClavicle, {-0.6, 9.7, 148.8}, RightClavicle, {0.4, 16.6, 143.6}, 7.7, Zone::Thorax, true},
		{Torso, {-2.6, 8, 142}, R(UpperArm), {-0.8, 28.6, 127.8}, 7.1, Zone::Thorax, true},
		{R(UpperArm), {-0.2, 24.5, 136.8}, R(UpperArmTwist), {-0.6, 36.4, 121.9}, 6.5, Zone::RightArm, true},
		{R(UpperArmTwist), {6.3, 20, 137.4}, R(Elbow), {-0.2, 39.1, 121.6}, 4.6, Zone::RightArm, true},
		{R(Elbow), {0.9, 37.9, 120.4}, R(Forearm), {5.8, 42.4, 116.7}, 5.8, Zone::RightArm, true},
		{R(Forearm), {0.6, 36.5, 121}, R(ForearmTwist), {17.3, 50.1, 110.5}, 5.1, Zone::RightArm, true},
		{R(ForearmTwist), {2.8, 43.5, 121.8}, R(Hand), {18.3, 52.3, 107.8}, 3.5, Zone::RightArm, true},
		{R(Hand), {20.3, 49.8, 111.2}, R(Hand), {23.4, 54.8, 103.3}, 2.7, Zone::RightArm, true},
		{R(Index2), {31.5, 53.8, 104.5}, R(Index3), {34.1, 53.5, 101.4}, 1.2, Zone::RightArm, true},
		{R(Middle1), {27.5, 52.2, 105.1}, R(Middle2), {31.4, 55.7, 99.3}, 1.4, Zone::RightArm, true},
		{R(Middle2), {29.4, 53, 102.9}, R(Middle3), {29.1, 54.8, 98.8}, 2.4, Zone::RightArm, true},
		{R(Pinky1), {24.5, 55.6, 99.1}, R(Pinky2), {27, 51.3, 102.3}, 1.3, Zone::RightArm, true},
		{R(Thumb1), {23.1, 48.5, 110.1}, R(Thumb2), {24.1, 50.4, 106.8}, 2.6, Zone::RightArm, true},
		{R(Thumb2), {23.7, 49.3, 110.2}, R(Thumb3), {30.1, 46.4, 105.6}, 1.3, Zone::RightArm, true},
		{Hips, {-0.9, 9.9, 92.3}, R(Thigh), {-0.4, 9.2, 61.5}, 8.2, Zone::RightLeg, true},
		{R(Thigh), {-2, 1.4, 94.2}, R(Thigh), {-2.6, 9, 66.7}, 9.0, Zone::RightLeg, true},
		{R(Thigh), {2.5, 9.9, 68}, R(Knee), {6.4, 7.1, 49.6}, 7.3, Zone::RightLeg, true},
		{R(Knee), {3.3, 11.1, 52.7}, R(Knee), {0.1, 11.2, 47.6}, 7.0, Zone::RightLeg, true},
		{Belly, {-2.2, 9.8, 101.4}, Hips, {-6.1, 8.9, 102.5}, 8.5, Zone::Pelvis, true},
		{Belly, {5.6, 6.5, 94.5}, R(Thigh), {1.1, 13.1, 83.3}, 5.9, Zone::RightLeg, true},
		{Hips, {-11.9, 7.1, 100.7}, R(Thigh), {-8.5, 10.9, 86}, 6.1, Zone::RightLeg, true},
		{R(Thigh), {4, 10.3, 88.3}, R(Thigh), {5.1, 10.5, 66.7}, 5.9, Zone::RightLeg, true},
		{R(Thigh), {-5, 7.8, 86.2}, R(Thigh), {-3.7, 8.9, 70.8}, 9.4, Zone::RightLeg, true},
		{R(Thigh), {1.1, 8.3, 50.2}, R(Shin), {-4.6, 10.1, 31.8}, 7.8, Zone::RightLeg, true},
		{R(Knee), {11.8, 9.1, 47.1}, R(Shin), {-4.2, 15.6, 27.7}, 3.9, Zone::RightLeg, true},
		{R(Shin), {-1.1, 11.2, 38.9}, R(Shin), {-4.2, 10.2, 15.1}, 7.6, Zone::RightLeg, true},
		{R(Shin), {2.2, 11.3, 17}, R(Foot), {-3.9, 8.7, 6.5}, 5.7, Zone::RightLeg, true},
		{R(Foot), {-6.1, 5.8, 2.2}, RightToes, {10.8, 8.4, 3.3}, 2.7, Zone::RightLeg, true},
		{R(Foot), {2, 11.1, 11.4}, RightToes, {14.3, 12.8, 3.4}, 3.2, Zone::RightLeg, true},
		{RightToes, {13, 8.3, 2.4}, RightToes, {21.8, 12.8, 2.8}, 2.3, Zone::RightLeg, true},
		{RightToes, {10.2, 16.9, 2.9}, RightToes, {20.3, 15.8, 3}, 2.7, Zone::RightLeg, true},
		{R(Foot), {-6, 9.1, 3.2}, R(Foot), {6.6, 14.6, 4}, 3.8, Zone::RightLeg, true},
	};
	return Parts;
}

inline const std::vector<OutlinePart>& CrewHeavy()
{
	static const std::vector<OutlinePart> Parts = {
		{Head, {-1.7, -2.3, 167.6}, Head, {-1.7, 2.3, 167.6}, 9.8, Zone::Head, false},
		{Head, {4.7, -0.7, 171.4}, Head, {4.7, 0.7, 171.4}, 8.9, Zone::Head, false},
		{Head, {-2.6, 0, 157.4}, Head, {-2.6, 0, 157.4}, 6.7, Zone::Head, false},
		{Head, {3.9, 0, 160.5}, Head, {3.9, 0, 160.5}, 8.4, Zone::Head, false},
		{Head, {-0.4, -1.2, 172.6}, Head, {-0.4, 1.2, 172.6}, 8.4, Zone::Head, false},
		{Head, {-0.8, -7.4, 172.3}, Head, {-0.8, 7.4, 172.3}, 5.1, Zone::Head, false},
		{Neck, {2, -1.6, 150}, Neck, {2, 1.6, 150}, 8.7, Zone::Neck, false},
		{Torso, {-3.3, -5.9, 140.4}, Torso, {-3.3, 5.9, 140.4}, 8.8, Zone::Thorax, false},
		{Torso, {6.5, -6.2, 141}, Torso, {6.5, 6.2, 141}, 12.8, Zone::Thorax, false},
		{Torso, {-1.8, -6.7, 130.4}, Torso, {-1.8, 6.7, 130.4}, 12.1, Zone::Thorax, false},
		{Torso, {10.6, -7.9, 130}, Torso, {10.6, 7.9, 130}, 12.3, Zone::Thorax, false},
		{Torso, {-5.3, -9.7, 124.3}, Torso, {-5.3, 9.7, 124.3}, 8.9, Zone::Thorax, false},
		{Torso, {-5.6, -11.9, 117.7}, Torso, {-5.6, 11.9, 117.7}, 8.6, Zone::Thorax, false},
		{Torso, {-1.1, -15.7, 116.6}, Torso, {-1.1, 15.7, 116.6}, 7.3, Zone::Thorax, false},
		{Torso, {-3.1, -11, 112.9}, Torso, {-3.1, 11, 112.9}, 10.7, Zone::Abdomen, false},
		{Torso, {10.5, -10.5, 113.7}, Torso, {10.5, 10.5, 113.7}, 13.8, Zone::Abdomen, false},
		{Belly, {-5.1, -9.3, 111.3}, Belly, {-5.1, 9.3, 111.3}, 9.6, Zone::Abdomen, false},
		{Belly, {6.8, -7.9, 107.6}, Belly, {6.8, 7.9, 107.6}, 12.4, Zone::Abdomen, false},
		{Hips, {6.2, -1.1, 90.9}, Hips, {6.2, 1.1, 90.9}, 8.1, Zone::Pelvis, false},
		{RightClavicle, {-1.1, 10.7, 147.6}, RightClavicle, {2.4, 17.3, 141.5}, 7.3, Zone::Thorax, true},
		{Torso, {8.8, -8.2, 143}, R(UpperArm), {0.5, 25.7, 138}, 6.8, Zone::Thorax, true},
		{R(UpperArm), {-0.1, 19.2, 140.3}, R(UpperArmTwist), {0, 29.3, 130.8}, 8.0, Zone::RightArm, true},
		{R(UpperArmTwist), {-2.2, 30.4, 126}, R(Elbow), {1.2, 38.4, 120.4}, 4.5, Zone::RightArm, true},
		{R(Elbow), {-0.6, 36.1, 122.8}, R(Forearm), {7.5, 40.8, 115.6}, 5.3, Zone::RightArm, true},
		{R(Forearm), {4.7, 40.5, 119.9}, R(ForearmTwist), {14.8, 47.9, 111.5}, 5.0, Zone::RightArm, true},
		{R(ForearmTwist), {3.7, 42.7, 118.4}, R(Hand), {19, 50.5, 108.3}, 4.1, Zone::RightArm, true},
		{R(Hand), {18, 48.4, 110.7}, R(Hand), {26.7, 53.3, 104.6}, 3.0, Zone::RightArm, true},
		{R(Index1), {29.7, 53.6, 105.6}, R(Index2), {30.5, 53.3, 104.2}, 1.3, Zone::RightArm, true},
		{R(Index2), {31.3, 53.8, 104.4}, R(Index3), {34.3, 53.4, 101.5}, 1.2, Zone::RightArm, true},
		{R(Middle1), {29.2, 55.6, 101.7}, R(Middle2), {31.6, 55.4, 98.9}, 1.4, Zone::RightArm, true},
		{R(Pinky1), {20.7, 51.4, 101.6}, R(Pinky2), {23.2, 55, 102}, 1.6, Zone::RightArm, true},
		{R(Ring2), {25.3, 56, 99.7}, R(Ring3), {28.6, 56.7, 98.1}, 1.7, Zone::RightArm, true},
		{R(Thumb2), {24, 48.8, 110.3}, R(Thumb3), {30.5, 46.3, 105.4}, 1.1, Zone::RightArm, true},
		{Hips, {-5.7, 5.5, 99.2}, R(Thigh), {1.4, 9.6, 75.8}, 10.1, Zone::RightLeg, true},
		{R(Thigh), {-0.1, 9.4, 88}, R(Thigh), {1.4, 10.9, 62.9}, 9.8, Zone::RightLeg, true},
		{R(Thigh), {4.1, 7.6, 66.5}, R(Knee), {2.6, 8.8, 50.6}, 6.1, Zone::RightLeg, true},
		{R(Knee), {-1.9, 15.3, 56.2}, R(Knee), {3.8, 9.5, 50.5}, 4.6, Zone::RightLeg, true},
		{Belly, {-2.4, 16.8, 113.6}, Hips, {3.8, 13.9, 91.1}, 6.0, Zone::Pelvis, true},
		{Belly, {9, 4.7, 98.2}, R(Thigh), {-0.4, 2.5, 82.6}, 7.1, Zone::RightLeg, true},
		{Hips, {-4, 14.8, 97.9}, R(Thigh), {-4.6, 8.9, 90.2}, 8.2, Zone::RightLeg, true},
		{R(Thigh), {-5.2, 4.9, 81.9}, R(Thigh), {5.5, 11, 65.9}, 6.6, Zone::RightLeg, true},
		{R(Thigh), {-6.8, 8.8, 84.5}, R(Thigh), {-3.6, 11.3, 68}, 6.6, Zone::RightLeg, true},
		{R(Thigh), {6.8, 12.2, 77.7}, R(Thigh), {4.2, 16.9, 66.6}, 5.2, Zone::RightLeg, true},
		{R(Thigh), {5.1, 14.2, 60.9}, R(Shin), {3, 8.8, 47.7}, 5.8, Zone::RightLeg, true},
		{R(Knee), {1.3, 9.2, 51.5}, R(Shin), {-0.4, 8.8, 20.3}, 6.1, Zone::RightLeg, true},
		{R(Shin), {-1.4, 9.5, 37.1}, R(Shin), {-3.5, 10.3, 15.9}, 7.4, Zone::RightLeg, true},
		{R(Shin), {1.8, 9.8, 23.2}, R(Foot), {-2.4, 9.6, 6.4}, 5.3, Zone::RightLeg, true},
		{R(Foot), {-5.7, 8.4, 2.9}, RightToes, {12, 8.9, 3.2}, 3.6, Zone::RightLeg, true},
		{R(Foot), {-5.5, 12, 2.6}, RightToes, {10.8, 13.6, 2.5}, 3.1, Zone::RightLeg, true},
		{RightToes, {11.6, 6.8, 2.3}, RightToes, {19.8, 10.1, 2.5}, 2.9, Zone::RightLeg, true},
		{RightToes, {11.3, 15, 1.6}, RightToes, {18.4, 13.1, 2.2}, 2.4, Zone::RightLeg, true},
		{R(Foot), {2.1, 10.1, 14.2}, R(Foot), {6, 10.7, 5.2}, 3.5, Zone::RightLeg, true},
	};
	return Parts;
}

inline const std::vector<OutlinePart>& CrewBrown()
{
	static const std::vector<OutlinePart> Parts = {
		{Head, {-4.3, 0, 168}, Head, {-4.3, 0, 168}, 9.0, Zone::Head, false},
		{Head, {12.1, -2.2, 168.5}, Head, {12.1, 2.2, 168.5}, 3.8, Zone::Head, false},
		{Head, {-1.4, 0, 161.6}, Head, {-1.4, 0, 161.6}, 8.5, Zone::Head, false},
		{Head, {7.7, 0, 161.7}, Head, {7.7, 0, 161.7}, 5.1, Zone::Head, false},
		{Head, {0.2, -0.1, 169.4}, Head, {0.2, 0.1, 169.4}, 8.4, Zone::Head, false},
		{Head, {8, 0, 156.4}, Head, {8, 0, 156.4}, 3.9, Zone::Head, false},
		{Neck, {1.9, -0.5, 149.3}, Neck, {1.9, 0.5, 149.3}, 8.8, Zone::Neck, false},
		{Torso, {0.3, -7.1, 153}, Torso, {0.3, 7.1, 153}, 2.6, Zone::Neck, false},
		{Torso, {-2.7, -5.3, 139}, Torso, {-2.7, 5.3, 139}, 8.5, Zone::Thorax, false},
		{Torso, {7.5, -6.6, 143.6}, Torso, {7.5, 6.6, 143.6}, 9.2, Zone::Thorax, false},
		{Torso, {-5.3, -7.8, 132}, Torso, {-5.3, 7.8, 132}, 7.2, Zone::Thorax, false},
		{Torso, {8.2, -7, 135.5}, Torso, {8.2, 7, 135.5}, 12.0, Zone::Thorax, false},
		{Torso, {-5.2, -8.7, 126.8}, Torso, {-5.2, 8.7, 126.8}, 7.7, Zone::Thorax, false},
		{Torso, {9.1, -7.1, 125.6}, Torso, {9.1, 7.1, 125.6}, 11.5, Zone::Thorax, false},
		{Torso, {-5.1, -9.7, 119.9}, Torso, {-5.1, 9.7, 119.9}, 8.3, Zone::Thorax, false},
		{Torso, {-2.5, -9.5, 116.2}, Torso, {-2.5, 9.5, 116.2}, 10.7, Zone::Abdomen, false},
		{Torso, {7.6, -9.9, 111.8}, Torso, {7.6, 9.9, 111.8}, 13.8, Zone::Abdomen, false},
		{Belly, {-2.6, -9.2, 112.3}, Belly, {-2.6, 9.2, 112.3}, 10.6, Zone::Abdomen, false},
		{Belly, {4.5, -8.4, 102.5}, Belly, {4.5, 8.4, 102.5}, 10.5, Zone::Abdomen, false},
		{Hips, {4.6, -1, 91.6}, Hips, {4.6, 1, 91.6}, 9.1, Zone::Pelvis, false},
		{RightClavicle, {-3.7, 6.8, 143.9}, RightClavicle, {4.5, 16.2, 142.1}, 7.1, Zone::Thorax, true},
		{Torso, {1.7, 11.7, 148.4}, R(UpperArm), {-0.4, 18.8, 142.7}, 5.4, Zone::Thorax, true},
		{R(UpperArm), {-1, 23.4, 138.9}, R(UpperArmTwist), {-0.2, 36.1, 121.5}, 7.0, Zone::RightArm, true},
		{R(UpperArmTwist), {2.1, 28.1, 138.5}, R(Elbow), {1.2, 39.3, 118.6}, 4.5, Zone::RightArm, true},
		{R(Elbow), {-4.5, 36, 122.6}, R(Forearm), {7, 39.6, 115.5}, 4.8, Zone::RightArm, true},
		{R(Forearm), {4.1, 40.9, 119.9}, R(ForearmTwist), {14.6, 47.9, 111.5}, 5.1, Zone::RightArm, true},
		{R(ForearmTwist), {8, 44.4, 113.1}, R(Hand), {18.1, 49.6, 109.5}, 4.2, Zone::RightArm, true},
		{R(Hand), {19.8, 52.6, 106.1}, R(Hand), {26.7, 53.3, 105}, 2.8, Zone::RightArm, true},
		{R(Index1), {29.5, 53.5, 105.3}, R(Index2), {31.2, 53.5, 104.1}, 1.5, Zone::RightArm, true},
		{R(Index2), {32.6, 53.8, 103.1}, R(Index3), {34.3, 53.4, 101.3}, 1.1, Zone::RightArm, true},
		{R(Middle2), {29.3, 53.8, 103.1}, R(Middle3), {31.8, 55.8, 98.9}, 1.3, Zone::RightArm, true},
		{R(Pinky1), {26.3, 53.6, 103.1}, R(Pinky2), {23.5, 54.5, 101.5}, 2.1, Zone::RightArm, true},
		{R(Ring2), {25.7, 55.3, 100.1}, R(Ring3), {27.9, 56, 98.7}, 2.3, Zone::RightArm, true},
		{R(Thumb1), {24.7, 49.6, 107.9}, R(Thumb2), {19.9, 49.1, 109.1}, 2.7, Zone::RightArm, true},
		{R(Thumb2), {23.6, 48.3, 110.6}, R(Thumb3), {30.6, 46.3, 105.5}, 1.0, Zone::RightArm, true},
		{Hips, {-2.9, 9.8, 97.9}, R(Thigh), {-2.2, 8.1, 82.4}, 10.7, Zone::RightLeg, true},
		{R(Thigh), {1.3, 10, 75.8}, R(Thigh), {1.5, 10.7, 63.1}, 10.0, Zone::RightLeg, true},
		{R(Thigh), {3.9, 15.4, 68.1}, R(Knee), {-0.3, 8.9, 53.4}, 6.6, Zone::RightLeg, true},
		{R(Knee), {5.1, 7.3, 51.7}, R(Knee), {7.2, 10.3, 50.7}, 4.9, Zone::RightLeg, true},
		{Belly, {-0.2, 11.4, 90.3}, R(Thigh), {6.2, 12.3, 76.3}, 5.8, Zone::RightLeg, true},
		{Hips, {-3.5, 0.6, 106.6}, R(Thigh), {1.4, 2.4, 84.9}, 8.2, Zone::RightLeg, true},
		{R(Thigh), {3.1, 11, 92.3}, R(Thigh), {-1.5, 13, 72.1}, 7.3, Zone::RightLeg, true},
		{R(Thigh), {-5.8, 9.5, 86.9}, R(Thigh), {-3.3, 10.9, 68.8}, 7.2, Zone::RightLeg, true},
		{R(Thigh), {-6.5, 9.8, 92.1}, R(Thigh), {2.1, 14.5, 57}, 5.5, Zone::RightLeg, true},
		{R(Thigh), {4.6, 13.6, 59.7}, R(Shin), {3.5, 9.1, 48.2}, 6.3, Zone::RightLeg, true},
		{R(Knee), {1.4, 9.2, 51.8}, R(Shin), {-0.6, 9, 28.1}, 6.4, Zone::RightLeg, true},
		{R(Shin), {-1.8, 9.5, 36.1}, R(Shin), {-3.4, 10.2, 15.8}, 7.4, Zone::RightLeg, true},
		{R(Shin), {2.2, 9.4, 23.6}, R(Foot), {-2.8, 9.5, 6.2}, 5.1, Zone::RightLeg, true},
		{R(Foot), {-6.2, 8.2, 2.4}, RightToes, {11.4, 8.1, 3.2}, 3.1, Zone::RightLeg, true},
		{R(Foot), {-6.3, 11.8, 2.3}, RightToes, {11.9, 14.7, 2}, 2.6, Zone::RightLeg, true},
		{RightToes, {12.7, 6.9, 2.3}, RightToes, {19.8, 10.4, 2.5}, 2.9, Zone::RightLeg, true},
		{RightToes, {8.4, 11.6, 4.6}, RightToes, {16.9, 14.1, 1.8}, 2.4, Zone::RightLeg, true},
		{R(Foot), {1.7, 9.4, 13.9}, R(Foot), {5.5, 10.8, 5.1}, 3.9, Zone::RightLeg, true},
	};
	return Parts;
}

/** The guards are five different people, in the order of PeakPerson.cpp. After them come the five men before them, which -PeakOldGuards brings back, and the five before those. */
inline constexpr int GuardLooks = 5;

inline const std::vector<OutlinePart>& Guard(int look)
{
	switch (look)
	{
	case 1: return Soldier();
	case 2: return Soldier();
	case 3: return SoldierBareHead();
	case 4: return Soldier();
	case 5: return ManTan();
	case 6: return ManBlack();
	case 7: return ManGreen();
	case 8: return ManGrey();
	case 9: return ManCap();
	case 10: return Crew();
	case 11: return CrewDark();
	case 12: return CrewCamo();
	case 13: return CrewHeavy();
	case 14: return CrewBrown();
	default: return Soldier();
	}
}

inline const std::vector<OutlinePart>& Of(Attire outfit, int look)
{
	switch (outfit)
	{
	case Attire::Player: return Player();
	case Attire::GuestLongHair: return GuestLongHair();
	case Attire::Crew: return Guard(look);
	default: return Guest();
	}
}
}

/** Whether a guard is the soldier with his own rig, see SoldierHands.h. */
inline bool IsSoldier(Attire outfit, int look) { return outfit == Attire::Crew && look < OutlineData::GuardLooks; }

/** Whether a guard's hands are those of his mesh: the soldier's, or those of the men before him, see GuardHands.h. */
inline bool IsMan(Attire outfit, int look) { return outfit == Attire::Crew && look < 2 * OutlineData::GuardLooks; }

/** Where the bones of somebody's mesh are at rest. */
inline const std::array<ShapeFrame, PersonBones::Count>& RestOf(Attire outfit, int look)
{
	return IsSoldier(outfit, look) ? SoldierBind() : IsMan(outfit, look) ? ManBind() : PersonData::Bind();
}

/** The outline in the body frame, for bones that PosePerson has placed for this pose. look says which of the guards it is. */
inline std::vector<BodyCapsule<Zone>> BodyOutline(Attire outfit, const PersonPose& person, const BodyPose& pose, int look = 0)
{
	using namespace PersonBones;
	const std::vector<OutlinePart>& parts = OutlineData::Of(outfit, look);
	const auto& bind = RestOf(outfit, look);
	std::vector<BodyCapsule<Zone>> out;
	out.reserve(parts.size() * 2);
	// The player's model has no head. Their shadow shows a generated one, which does not come over to the stock.
	PersonBone head = person[Head];
	if (outfit == Attire::Player && pose.Bones.Body)
	{
		head.At = {pose.Bones.Head.Origin, pose.Bones.Head.X, pose.Bones.Head.Y, pose.Bones.Head.Z};
	}
	const auto carried = [&](int bone, const Vec3& p)
	{
		const ShapeFrame& rest = bind[static_cast<size_t>(bone)];
		const PersonBone& now = bone == Head ? head : person[static_cast<size_t>(bone)];
		const Vec3 d = p - rest.Origin;
		return now.At.Point({Dot(d, rest.X), Dot(d, rest.Y), Dot(d, rest.Z) * now.Stretch}); // as the skin is
	};
	const auto left = [](const Vec3& p) { return Vec3{p.x, -p.y, p.z}; };
	const auto leftBone = [](int bone) { return bone == RightClavicle || bone == RightToes ? bone - 1 : bone >= FirstSide && bone < Belly ? bone - PerSide : bone; };
	for (const OutlinePart& part : parts)
	{
		out.push_back({carried(part.BoneA, part.A), carried(part.BoneB, part.B), part.Radius, part.Id});
		if (part.BothSides)
		{
			const Zone other = part.Id == Zone::RightArm ? Zone::LeftArm : part.Id == Zone::RightLeg ? Zone::LeftLeg : part.Id;
			out.push_back({carried(leftBone(part.BoneA), left(part.A)), carried(leftBone(part.BoneB), left(part.B)), part.Radius, other});
		}
	}
	return out;
}

/** What a shot finds in the outline beside the zones is a shallow wound, however thick the helmet or the boot is there. */
inline constexpr double GrazeCm = 4.0;

/**
 * TraceBody for somebody who is drawn with a real model. Whatever passes the outline misses, and whatever meets the zones inside
 * it does there exactly what TraceBody says.
 */
inline TissueTrack TraceOutlined(const BodyPose& pose, const std::vector<BodyCapsule<Zone>>& outline, const Vec3& origin, const Vec3& dir,
	double maxDistance, const Cartridge& round, double speed)
{
	const bool drawn = std::any_of(outline.begin(), outline.end(), [&](const BodyCapsule<Zone>& part)
	{
		const Interval span = IntersectCapsule(origin, dir, part.A, part.B, part.Radius);
		return span.Valid() && span.Exit > 0.0 && span.Enter < maxDistance;
	});
	if (!drawn)
	{
		return {};
	}
	const TissueTrack inside = TraceBody(pose, origin, dir, maxDistance, round, speed);
	return inside.Hit ? inside : TraceZones(outline, pose, origin, dir, maxDistance, round, speed, GrazeCm);
}
}
