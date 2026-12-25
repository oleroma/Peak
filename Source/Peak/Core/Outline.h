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

inline const std::vector<OutlinePart>& Crew()
{
	static const std::vector<OutlinePart> Parts = {
		{Head, {-4.8, 0, 168.3}, Head, {-4.8, 0, 168.3}, 8.9, Zone::Head, false},
		{Head, {12, -2.7, 168.5}, Head, {12, 2.7, 168.5}, 3.7, Zone::Head, false},
		{Head, {3.5, 0, 160.6}, Head, {3.5, 0, 160.6}, 8.9, Zone::Head, false},
		{Head, {0.2, -0.5, 169.7}, Head, {0.2, 0.5, 169.7}, 8.1, Zone::Head, false},
		{Head, {-5.4, -4.4, 160.2}, Head, {-5.4, 4.4, 160.2}, 4.2, Zone::Head, false},
		{Neck, {2.4, -0.3, 151.4}, Neck, {2.4, 0.3, 151.4}, 8.9, Zone::Neck, false},
		{Torso, {2.6, -14.5, 145.7}, Torso, {2.6, 14.5, 145.7}, 4.8, Zone::Thorax, false},
		{Torso, {4.2, -2.7, 137.2}, Torso, {4.2, 2.7, 137.2}, 16.4, Zone::Thorax, false},
		{Torso, {12.9, -10, 131.3}, Torso, {12.9, 10, 131.3}, 7.9, Zone::Thorax, false},
		{Torso, {-4.1, -8.5, 130.2}, Torso, {-4.1, 8.5, 130.2}, 9.2, Zone::Thorax, false},
		{Torso, {11.5, -9.5, 126.3}, Torso, {11.5, 9.5, 126.3}, 9.2, Zone::Thorax, false},
		{Torso, {-5.2, -9.5, 123.8}, Torso, {-5.2, 9.5, 123.8}, 8.3, Zone::Thorax, false},
		{Torso, {8.5, -10.2, 112.9}, Torso, {8.5, 10.2, 112.9}, 14.0, Zone::Thorax, false},
		{Torso, {-4.8, -11, 117.7}, Torso, {-4.8, 11, 117.7}, 8.8, Zone::Abdomen, false},
		{Torso, {-1.3, -8.8, 112.9}, Torso, {-1.3, 8.8, 112.9}, 12.6, Zone::Abdomen, false},
		{Torso, {8.1, -7.8, 100.6}, Torso, {8.1, 7.8, 100.6}, 9.0, Zone::Abdomen, false},
		{Hips, {-0.9, -11.3, 97.5}, Hips, {-0.9, 11.3, 97.5}, 11.5, Zone::Pelvis, false},
		{Torso, {-5.5, 3.8, 142.3}, R(UpperArm), {3.1, 15.4, 141.1}, 6.0, Zone::Thorax, true},
		{R(UpperArm), {0.5, 23.2, 138.3}, R(UpperArmTwist), {0.1, 28.2, 131.8}, 8.3, Zone::RightArm, true},
		{R(UpperArmTwist), {-0.4, 19.5, 141.6}, R(Elbow), {-2.6, 35.9, 122.4}, 6.2, Zone::RightArm, true},
		{R(Elbow), {1.1, 38, 120.2}, R(Forearm), {6.1, 41.2, 117.7}, 6.1, Zone::RightArm, true},
		{R(Forearm), {3.1, 38.2, 120.7}, R(ForearmTwist), {16, 48.4, 111.1}, 4.9, Zone::RightArm, true},
		{R(ForearmTwist), {8.5, 46.1, 114.1}, R(Hand), {19.1, 49.7, 108.7}, 4.1, Zone::RightArm, true},
		{R(Hand), {18.4, 51.1, 107.4}, R(Hand), {25.9, 53.6, 104.4}, 3.1, Zone::RightArm, true},
		{R(Index1), {29.3, 53.3, 105.8}, R(Index2), {24.8, 46.5, 101.4}, 1.0, Zone::RightArm, true},
		{R(Index2), {31.3, 53.7, 104.2}, R(Index3), {34, 53.4, 101.4}, 1.3, Zone::RightArm, true},
		{R(Middle1), {30.4, 54, 105}, R(Middle2), {30, 55.6, 97.5}, 1.1, Zone::RightArm, true},
		{R(Pinky1), {23.4, 55, 102.1}, R(Pinky2), {27.9, 55, 101.7}, 2.3, Zone::RightArm, true},
		{R(Ring2), {26.2, 55.8, 99.3}, R(Ring3), {30.3, 56.5, 99.4}, 2.0, Zone::RightArm, true},
		{R(Thumb1), {20.4, 49.5, 104.5}, R(Thumb2), {25.3, 48.9, 108}, 2.2, Zone::RightArm, true},
		{R(Thumb2), {24.1, 48.6, 110.3}, R(Thumb3), {30.6, 46.3, 105.4}, 1.1, Zone::RightArm, true},
		{Hips, {2.7, -8.4, 93.3}, R(Thigh), {-2.7, 9.3, 80.9}, 9.9, Zone::RightLeg, true},
		{R(Thigh), {0, 8.9, 88.2}, R(Thigh), {1.5, 10.9, 63.3}, 10.0, Zone::RightLeg, true},
		{R(Thigh), {3.5, 14.6, 66.7}, R(Knee), {1.4, 9.5, 51.7}, 7.7, Zone::RightLeg, true},
		{R(Knee), {7.4, 10.1, 51.2}, R(Knee), {3.1, 9.2, 46.8}, 4.9, Zone::RightLeg, true},
		{Torso, {1, 9.7, 110.5}, Hips, {-7.5, 4.7, 97.3}, 8.9, Zone::Pelvis, true},
		{R(Thigh), {-4.2, 6.2, 91.9}, R(Thigh), {5, 11.9, 76.1}, 7.0, Zone::RightLeg, true},
		{R(Thigh), {-6.8, 9.7, 91.1}, R(Thigh), {-6.1, 10.7, 75.9}, 6.0, Zone::RightLeg, true},
		{R(Thigh), {-5.4, 13.1, 92.2}, R(Thigh), {-6.5, 11.2, 68.7}, 4.4, Zone::RightLeg, true},
		{R(Thigh), {4.8, 8.7, 50.3}, R(Shin), {-0.8, 10.6, 36.4}, 6.0, Zone::RightLeg, true},
		{R(Knee), {-1.3, 6.6, 45.9}, R(Shin), {-5.1, 10.1, 34.7}, 4.6, Zone::RightLeg, true},
		{R(Shin), {-1.2, 9.5, 36}, R(Shin), {-3.4, 10.1, 16}, 7.4, Zone::RightLeg, true},
		{R(Shin), {1.3, 9.3, 26.9}, R(Foot), {1.4, 10.1, 8.9}, 5.3, Zone::RightLeg, true},
		{R(Foot), {-5.7, 8, 2.3}, R(Foot), {16, 7.9, 3.6}, 3.2, Zone::RightLeg, true},
		{R(Foot), {-5.5, 11.1, 2.6}, R(Foot), {9.4, 13.1, 3.2}, 3.5, Zone::RightLeg, true},
		{R(Foot), {13.3, 14.4, 2.6}, R(Foot), {17.5, 11, 3.9}, 2.9, Zone::RightLeg, true},
		{R(Foot), {-3.6, 9, 7.3}, R(Foot), {4.7, 10, 6.9}, 4.1, Zone::RightLeg, true},
	};
	return Parts;
}

inline const std::vector<OutlinePart>& CrewDark()
{
	static const std::vector<OutlinePart> Parts = {
		{Head, {-0.8, -0.9, 165.7}, Head, {-0.8, 0.9, 165.7}, 10.8, Zone::Head, false},
		{Head, {3.9, -0.4, 170.9}, Head, {3.9, 0.4, 170.9}, 9.7, Zone::Head, false},
		{Head, {-1.4, -2.8, 169.8}, Head, {-1.4, 2.8, 169.8}, 9.4, Zone::Head, false},
		{Head, {8.8, -0.4, 162.2}, Head, {8.8, 0.4, 162.2}, 4.0, Zone::Head, false},
		{Head, {0.3, -0.5, 171.3}, Head, {0.3, 0.5, 171.3}, 9.9, Zone::Head, false},
		{Head, {7, -1.9, 157.7}, Head, {7, 1.9, 157.7}, 3.9, Zone::Head, false},
		{Neck, {-3.3, -5.4, 150.5}, Neck, {-3.3, 5.4, 150.5}, 9.6, Zone::Neck, false},
		{Torso, {-9.1, -8.6, 144.2}, Torso, {-9.1, 8.6, 144.2}, 6.3, Zone::Neck, false},
		{Torso, {-1.1, -9.4, 149.9}, Torso, {-1.1, 9.4, 149.9}, 9.1, Zone::Thorax, false},
		{Torso, {4.1, -8.2, 143.6}, Torso, {4.1, 8.2, 143.6}, 14.9, Zone::Thorax, false},
		{Torso, {-1.7, -5.4, 132.7}, Torso, {-1.7, 5.4, 132.7}, 13.1, Zone::Thorax, false},
		{Torso, {5.7, -4.2, 131}, Torso, {5.7, 4.2, 131}, 13.0, Zone::Thorax, false},
		{Torso, {-8.4, -7, 136.3}, Torso, {-8.4, 7, 136.3}, 9.1, Zone::Thorax, false},
		{Torso, {-7.7, -7, 114.1}, Torso, {-7.7, 7, 114.1}, 13.2, Zone::Thorax, false},
		{Torso, {-16.5, -2.7, 110.3}, Torso, {-16.5, 2.7, 110.3}, 12.7, Zone::Thorax, false},
		{Torso, {6.3, -3.9, 120.4}, Torso, {6.3, 3.9, 120.4}, 12.3, Zone::Thorax, false},
		{Torso, {-8.1, -14.4, 118.9}, Torso, {-8.1, 14.4, 118.9}, 6.3, Zone::Abdomen, false},
		{Torso, {4.5, -12.3, 110.4}, Torso, {4.5, 12.3, 110.4}, 6.2, Zone::Abdomen, false},
		{Torso, {-11.5, -11, 107.3}, Torso, {-11.5, 11, 107.3}, 8.4, Zone::Abdomen, false},
		{Torso, {5.1, -1.4, 109.6}, Torso, {5.1, 1.4, 109.6}, 13.9, Zone::Abdomen, false},
		{Torso, {-11.1, -5.9, 97.1}, Torso, {-11.1, 5.9, 97.1}, 5.0, Zone::Abdomen, false},
		{Torso, {6.8, -9.2, 102.5}, Torso, {6.8, 9.2, 102.5}, 8.9, Zone::Abdomen, false},
		{Hips, {4.6, -6.7, 103.6}, Hips, {4.6, 6.7, 103.6}, 12.7, Zone::Pelvis, false},
		{Torso, {-0.8, 14, 147.2}, R(UpperArm), {-0.5, 23.1, 141.5}, 7.9, Zone::Thorax, true},
		{R(UpperArm), {-1.7, 14.1, 141.5}, R(UpperArmTwist), {-2.2, 30.8, 128.1}, 7.3, Zone::RightArm, true},
		{R(UpperArmTwist), {-2.3, 27, 139.1}, R(Elbow), {-1.2, 35.6, 123.3}, 6.1, Zone::RightArm, true},
		{R(Elbow), {0.8, 39.8, 122.4}, R(Forearm), {3.7, 41.7, 116}, 6.1, Zone::RightArm, true},
		{R(Forearm), {1.4, 44.6, 117.9}, R(ForearmTwist), {15.1, 51, 108.6}, 2.7, Zone::RightArm, true},
		{R(ForearmTwist), {6, 43, 116.6}, R(Hand), {18, 49.6, 110.5}, 3.8, Zone::RightArm, true},
		{R(Hand), {20.7, 53.2, 107.3}, R(Hand), {26, 53.6, 104.4}, 3.2, Zone::RightArm, true},
		{R(Index1), {27.6, 53.1, 105.2}, R(Index2), {24.9, 48.6, 101.3}, 2.5, Zone::RightArm, true},
		{R(Index2), {31.3, 53.7, 104.9}, R(Index3), {34.2, 53.6, 101.8}, 1.0, Zone::RightArm, true},
		{R(Middle1), {23, 55.2, 102.7}, R(Middle2), {29.7, 55.5, 100.8}, 2.1, Zone::RightArm, true},
		{R(Middle2), {29.8, 52.6, 104.4}, R(Middle3), {32.3, 56.3, 98.7}, 1.2, Zone::RightArm, true},
		{R(Ring2), {24.1, 56.6, 100.1}, R(Ring3), {28.5, 57.7, 97.8}, 1.1, Zone::RightArm, true},
		{R(Thumb1), {21.1, 49.8, 110.4}, R(Thumb2), {25.6, 49.5, 107.8}, 1.8, Zone::RightArm, true},
		{R(Thumb2), {22.7, 49, 110.6}, R(Thumb3), {30.7, 45.7, 106.4}, 1.2, Zone::RightArm, true},
		{Hips, {-6, 5.7, 96.9}, R(Thigh), {0.4, 10.3, 84.9}, 10.3, Zone::RightLeg, true},
		{R(Thigh), {-0.7, 8.6, 76.6}, R(Thigh), {3.5, 9.2, 60}, 9.0, Zone::RightLeg, true},
		{R(Thigh), {0.9, 9.3, 63.9}, R(Knee), {2, 10, 50.9}, 8.2, Zone::RightLeg, true},
		{Torso, {13.5, 2.3, 104.2}, Hips, {-1.8, 11.8, 93.3}, 6.8, Zone::Pelvis, true},
		{Torso, {-5.3, -4.1, 102.2}, R(Thigh), {1.1, 15.2, 76.4}, 7.4, Zone::RightLeg, true},
		{Hips, {-0.1, 2, 96.9}, R(Thigh), {0.8, 3.7, 80.5}, 4.9, Zone::RightLeg, true},
		{R(Thigh), {0.8, 6.9, 91.3}, R(Thigh), {6.5, 8.9, 66.2}, 6.9, Zone::RightLeg, true},
		{R(Thigh), {-3, 8.2, 83.8}, R(Thigh), {0.4, 10.5, 61.4}, 7.6, Zone::RightLeg, true},
		{R(Thigh), {5.2, 15.3, 76.4}, R(Thigh), {-0.3, 15.4, 80.1}, 7.0, Zone::RightLeg, true},
		{R(Thigh), {5, 9.6, 52.9}, R(Shin), {2.5, 11.1, 44}, 7.2, Zone::RightLeg, true},
		{R(Knee), {0.1, 9.6, 48.2}, R(Shin), {-3.2, 10, 28.5}, 7.2, Zone::RightLeg, true},
		{R(Shin), {0, 11.4, 41.1}, R(Shin), {-3.1, 10.4, 16.8}, 7.1, Zone::RightLeg, true},
		{R(Shin), {3.2, 11.8, 37.9}, R(Foot), {-0.9, 9.9, 11.5}, 5.7, Zone::RightLeg, true},
		{R(Foot), {-7, 8.2, 2.1}, R(Foot), {14.7, 9.4, 3.3}, 2.8, Zone::RightLeg, true},
		{R(Foot), {-6.3, 11.5, 2.4}, R(Foot), {12.2, 13.9, 3.1}, 3.0, Zone::RightLeg, true},
		{R(Foot), {6.4, 14.5, 2.1}, R(Foot), {15.2, 12, 3.7}, 2.5, Zone::RightLeg, true},
		{R(Foot), {-6, 9.1, 6.7}, R(Foot), {4.4, 11.4, 5.6}, 3.2, Zone::RightLeg, true},
	};
	return Parts;
}

inline const std::vector<OutlinePart>& CrewCamo()
{
	static const std::vector<OutlinePart> Parts = {
		{Head, {1.6, 0, 168.8}, Head, {1.6, 0, 168.8}, 12.6, Zone::Head, false},
		{Head, {4.7, -0.9, 170.3}, Head, {4.7, 0.9, 170.3}, 10.9, Zone::Head, false},
		{Head, {6.5, 0, 159.5}, Head, {6.5, 0, 159.5}, 6.0, Zone::Head, false},
		{Head, {12.9, -2.2, 171.9}, Head, {12.9, 2.2, 171.9}, 4.2, Zone::Head, false},
		{Head, {-5.1, -1, 171.2}, Head, {-5.1, 1, 171.2}, 6.9, Zone::Head, false},
		{Head, {8, -1.2, 165}, Head, {8, 1.2, 165}, 6.6, Zone::Head, false},
		{Neck, {1.5, -1.1, 152.3}, Neck, {1.5, 1.1, 152.3}, 8.9, Zone::Neck, false},
		{Torso, {-3.8, -9.7, 143.6}, Torso, {-3.8, 9.7, 143.6}, 5.8, Zone::Neck, false},
		{Torso, {1.7, -6.1, 148.9}, Torso, {1.7, 6.1, 148.9}, 9.4, Zone::Thorax, false},
		{Torso, {5.9, -5.6, 139}, Torso, {5.9, 5.6, 139}, 14.2, Zone::Thorax, false},
		{Torso, {-11.5, -7.9, 124}, Torso, {-11.5, 7.9, 124}, 5.0, Zone::Thorax, false},
		{Torso, {-0.3, -7, 133.4}, Torso, {-0.3, 7, 133.4}, 11.3, Zone::Thorax, false},
		{Torso, {6.8, -13.6, 123.1}, Torso, {6.8, 13.6, 123.1}, 9.7, Zone::Thorax, false},
		{Torso, {5.2, -15.6, 116.9}, Torso, {5.2, 15.6, 116.9}, 8.0, Zone::Thorax, false},
		{Torso, {-9.1, -3.9, 115.6}, Torso, {-9.1, 3.9, 115.6}, 10.2, Zone::Thorax, false},
		{Torso, {9.6, -4.1, 119}, Torso, {9.6, 4.1, 119}, 14.8, Zone::Thorax, false},
		{Torso, {-12.5, -5.1, 121.5}, Torso, {-12.5, 5.1, 121.5}, 7.0, Zone::Abdomen, false},
		{Torso, {4.5, -10.6, 112.4}, Torso, {4.5, 10.6, 112.4}, 11.7, Zone::Abdomen, false},
		{Torso, {-7.6, -5.3, 111.4}, Torso, {-7.6, 5.3, 111.4}, 9.5, Zone::Abdomen, false},
		{Hips, {1.4, -2.1, 105.7}, Hips, {1.4, 2.1, 105.7}, 13.6, Zone::Pelvis, false},
		{Torso, {1.2, 9.3, 148.2}, R(UpperArm), {2.2, 18.8, 140.9}, 8.3, Zone::Thorax, true},
		{R(UpperArm), {-1.3, 19.8, 137.1}, R(UpperArmTwist), {-0.1, 30.4, 128}, 7.6, Zone::RightArm, true},
		{R(UpperArmTwist), {0.4, 26.1, 135.9}, R(Elbow), {-1, 35.8, 122.2}, 6.2, Zone::RightArm, true},
		{R(Elbow), {0.3, 38, 121.4}, R(Forearm), {8, 43.1, 115.2}, 5.9, Zone::RightArm, true},
		{R(Forearm), {0.1, 39.6, 122.4}, R(ForearmTwist), {16, 50, 110.2}, 4.8, Zone::RightArm, true},
		{R(ForearmTwist), {15, 46.7, 112.7}, R(Hand), {21.6, 50.3, 108.1}, 4.1, Zone::RightArm, true},
		{R(Hand), {14.4, 49.2, 109.6}, R(Hand), {23.5, 55, 103.5}, 2.5, Zone::RightArm, true},
		{R(Index1), {29.6, 53.6, 105.2}, R(Index2), {25.4, 47.4, 101.5}, 1.5, Zone::RightArm, true},
		{R(Index2), {30.8, 53.8, 104.5}, R(Index3), {34.1, 53.4, 101.5}, 1.2, Zone::RightArm, true},
		{R(Middle1), {26.5, 54.7, 104.5}, R(Middle2), {30.8, 55.5, 99.6}, 1.8, Zone::RightArm, true},
		{R(Pinky1), {26.2, 56.7, 99.5}, R(Pinky2), {27.7, 50.4, 100.3}, 1.3, Zone::RightArm, true},
		{R(Ring2), {24.7, 56.4, 99.3}, R(Ring3), {29, 57.3, 97.6}, 1.0, Zone::RightArm, true},
		{R(Thumb1), {18.1, 50.2, 113.6}, R(Thumb2), {27, 48.3, 107.4}, 1.6, Zone::RightArm, true},
		{R(Thumb2), {27.9, 47, 107.5}, R(Thumb3), {30.5, 46.4, 105.4}, 1.0, Zone::RightArm, true},
		{Hips, {-7.9, 4.9, 101}, R(Thigh), {-4.5, 9.6, 86.7}, 10.4, Zone::RightLeg, true},
		{R(Thigh), {0.2, 11.6, 84.3}, R(Thigh), {0.8, 9.1, 63.6}, 9.5, Zone::RightLeg, true},
		{R(Thigh), {4.3, 8.5, 63.2}, R(Knee), {8.7, 6.3, 48.3}, 6.1, Zone::RightLeg, true},
		{R(Knee), {3.9, 11.5, 53.6}, R(Knee), {-2, 8.1, 54.7}, 6.5, Zone::RightLeg, true},
		{Torso, {-0.7, 12.4, 104.3}, Hips, {-7.3, 10.2, 101}, 7.1, Zone::Pelvis, true},
		{Torso, {1, 0.8, 89.9}, R(Thigh), {-4.8, 16.2, 83.7}, 5.4, Zone::RightLeg, true},
		{Hips, {-3.3, -1.5, 89}, R(Thigh), {-6.3, 5.1, 72.6}, 5.6, Zone::RightLeg, true},
		{R(Thigh), {4.1, 8.2, 92.9}, R(Thigh), {4.2, 11.8, 66.4}, 6.1, Zone::RightLeg, true},
		{R(Thigh), {-6.7, 11.9, 81.6}, R(Thigh), {-3.4, 9.6, 66.8}, 8.4, Zone::RightLeg, true},
		{R(Thigh), {-0.2, 16.5, 85.5}, R(Thigh), {-0.2, 15.1, 73}, 5.5, Zone::RightLeg, true},
		{R(Thigh), {2.2, 9.5, 49.9}, R(Shin), {-4.1, 10.1, 32.1}, 8.2, Zone::RightLeg, true},
		{R(Knee), {10.1, 10.4, 47.8}, R(Shin), {-7.2, 10.3, 25.7}, 4.9, Zone::RightLeg, true},
		{R(Shin), {-2.1, 11.9, 30.1}, R(Shin), {-4.3, 9.9, 15}, 7.6, Zone::RightLeg, true},
		{R(Shin), {2, 11.6, 18.5}, R(Foot), {3.2, 10.4, 8.1}, 5.2, Zone::RightLeg, true},
		{R(Foot), {-5.4, 6.7, 3}, R(Foot), {12, 9.9, 4.1}, 3.8, Zone::RightLeg, true},
		{R(Foot), {6.2, 14.6, 3.7}, R(Foot), {17.2, 13.8, 4.3}, 3.6, Zone::RightLeg, true},
		{R(Foot), {15.4, 10.6, 4}, R(Foot), {13.4, 16.6, 3.3}, 3.5, Zone::RightLeg, true},
		{R(Foot), {-3.7, 9, 5.3}, R(Foot), {5.3, 11.2, 5.8}, 6.0, Zone::RightLeg, true},
	};
	return Parts;
}

inline const std::vector<OutlinePart>& CrewHeavy()
{
	static const std::vector<OutlinePart> Parts = {
		{Head, {0.4, -1, 170.2}, Head, {0.4, 1, 170.2}, 10.8, Zone::Head, false},
		{Head, {4.2, -0.5, 171.1}, Head, {4.2, 0.5, 171.1}, 9.4, Zone::Head, false},
		{Head, {-1.4, 0, 159.2}, Head, {-1.4, 0, 159.2}, 7.4, Zone::Head, false},
		{Head, {6.7, -0.3, 160.5}, Head, {6.7, 0.3, 160.5}, 5.8, Zone::Head, false},
		{Head, {-2.4, -2.5, 167.9}, Head, {-2.4, 2.5, 167.9}, 9.2, Zone::Head, false},
		{Head, {-0.8, -6.9, 164.1}, Head, {-0.8, 6.9, 164.1}, 4.8, Zone::Head, false},
		{Neck, {1.7, -0.6, 151.8}, Neck, {1.7, 0.6, 151.8}, 8.4, Zone::Neck, false},
		{Torso, {-3.1, -3.8, 140.9}, Torso, {-3.1, 3.8, 140.9}, 9.1, Zone::Thorax, false},
		{Torso, {5, -7.1, 139.8}, Torso, {5, 7.1, 139.8}, 13.5, Zone::Thorax, false},
		{Torso, {-5.4, -9.7, 129.8}, Torso, {-5.4, 9.7, 129.8}, 8.4, Zone::Thorax, false},
		{Torso, {13.4, -9.2, 133.2}, Torso, {13.4, 9.2, 133.2}, 8.7, Zone::Thorax, false},
		{Torso, {-2.3, -9.9, 116.6}, Torso, {-2.3, 9.9, 116.6}, 12.3, Zone::Thorax, false},
		{Torso, {12.1, -10.4, 127.1}, Torso, {12.1, 10.4, 127.1}, 9.5, Zone::Thorax, false},
		{Torso, {-5.9, -10.4, 123.4}, Torso, {-5.9, 10.4, 123.4}, 8.3, Zone::Thorax, false},
		{Torso, {11.2, -9.4, 114.2}, Torso, {11.2, 9.4, 114.2}, 13.6, Zone::Thorax, false},
		{Torso, {-7.9, -10.6, 110.3}, Torso, {-7.9, 10.6, 110.3}, 6.7, Zone::Abdomen, false},
		{Torso, {6, -6.4, 101.7}, Torso, {6, 6.4, 101.7}, 12.3, Zone::Abdomen, false},
		{Torso, {7.2, -14.9, 111.9}, Torso, {7.2, 14.9, 111.9}, 11.4, Zone::Abdomen, false},
		{Hips, {-1.8, -12.1, 97.8}, Hips, {-1.8, 12.1, 97.8}, 10.9, Zone::Pelvis, false},
		{Torso, {-7.2, 8.1, 136.2}, R(UpperArm), {-0.9, 24.2, 140.9}, 5.7, Zone::Thorax, true},
		{R(UpperArm), {1.5, 17.7, 139.7}, R(UpperArmTwist), {0.2, 26.5, 133.9}, 8.9, Zone::RightArm, true},
		{R(UpperArmTwist), {-2.2, 27.8, 133.6}, R(Elbow), {0.8, 36.1, 122.2}, 6.2, Zone::RightArm, true},
		{R(Elbow), {-0.5, 35.6, 123.4}, R(Forearm), {9.1, 42.5, 115}, 5.4, Zone::RightArm, true},
		{R(Forearm), {1.5, 39.6, 120.2}, R(ForearmTwist), {12.6, 47.1, 111.8}, 4.7, Zone::RightArm, true},
		{R(ForearmTwist), {6, 40.5, 119.5}, R(Hand), {17.8, 49.8, 109.6}, 4.5, Zone::RightArm, true},
		{R(Hand), {13.2, 49.5, 110.7}, R(Hand), {22.7, 52.6, 105.5}, 3.3, Zone::RightArm, true},
		{R(Index1), {29.8, 53.7, 105.3}, R(Index2), {25.5, 49.8, 102}, 1.5, Zone::RightArm, true},
		{R(Index2), {31.1, 53.7, 104.3}, R(Index3), {34, 53.4, 101.4}, 1.4, Zone::RightArm, true},
		{R(Middle1), {26.3, 54.7, 103.3}, R(Middle2), {29.6, 55.3, 99.8}, 2.5, Zone::RightArm, true},
		{R(Pinky1), {23.3, 55.5, 102.4}, R(Pinky2), {27.6, 50.8, 100.9}, 1.8, Zone::RightArm, true},
		{R(Ring2), {22.6, 53, 99.3}, R(Ring3), {26.3, 56.5, 98.5}, 1.2, Zone::RightArm, true},
		{R(Thumb1), {23.3, 49.8, 109.7}, R(Thumb2), {26.2, 48.8, 107.6}, 1.7, Zone::RightArm, true},
		{R(Thumb2), {23.8, 47.9, 110.2}, R(Thumb3), {30.6, 46.4, 105.5}, 1.1, Zone::RightArm, true},
		{Hips, {1.8, -9.5, 92.9}, R(Thigh), {1.6, 10, 77.7}, 10.1, Zone::RightLeg, true},
		{R(Thigh), {-2.4, 9, 89.7}, R(Thigh), {1.8, 11, 63.3}, 10.0, Zone::RightLeg, true},
		{R(Thigh), {4.1, 15.2, 67.1}, R(Knee), {1.7, 9.6, 51.5}, 7.0, Zone::RightLeg, true},
		{R(Knee), {-8, 10.9, 63.6}, R(Knee), {1.2, 10.1, 49.6}, 5.0, Zone::RightLeg, true},
		{Torso, {-3.6, 14.5, 112.6}, Hips, {-5.8, 1.9, 101.6}, 7.6, Zone::Pelvis, true},
		{Hips, {-9, 7.8, 95.5}, R(Thigh), {-7.3, 10, 87}, 5.6, Zone::RightLeg, true},
		{R(Thigh), {-6.5, 8.8, 82.7}, R(Thigh), {-3.3, 11.4, 67.6}, 6.7, Zone::RightLeg, true},
		{R(Thigh), {4.7, 5.3, 58.8}, R(Shin), {3.7, 6.7, 45.4}, 3.7, Zone::RightLeg, true},
		{R(Knee), {2.2, 9, 48.7}, R(Shin), {-3.7, 9.4, 32.2}, 6.2, Zone::RightLeg, true},
		{R(Shin), {-1.2, 9.5, 36.4}, R(Shin), {-3.6, 10.2, 16}, 7.4, Zone::RightLeg, true},
		{R(Shin), {1.7, 9.3, 25}, R(Foot), {-1.7, 9.6, 7.4}, 5.4, Zone::RightLeg, true},
		{R(Foot), {-5.3, 7.9, 2.7}, R(Foot), {16.6, 8.8, 3.6}, 3.5, Zone::RightLeg, true},
		{R(Foot), {-5.6, 11.1, 2.6}, R(Foot), {5, 13, 3.1}, 3.4, Zone::RightLeg, true},
		{R(Foot), {3.4, 13.3, 2.7}, R(Foot), {15.4, 13.7, 3.2}, 3.1, Zone::RightLeg, true},
		{R(Foot), {5.7, 10.4, 5.1}, R(Foot), {1.4, 9.8, 13.8}, 3.9, Zone::RightLeg, true},
	};
	return Parts;
}

inline const std::vector<OutlinePart>& CrewBrown()
{
	static const std::vector<OutlinePart> Parts = {
		{Head, {-4.2, 0, 167.8}, Head, {-4.2, 0, 167.8}, 9.1, Zone::Head, false},
		{Head, {10.2, -1, 167.8}, Head, {10.2, 1, 167.8}, 5.2, Zone::Head, false},
		{Head, {-1.5, -0.2, 161.2}, Head, {-1.5, 0.2, 161.2}, 8.3, Zone::Head, false},
		{Head, {6.6, 0, 158.9}, Head, {6.6, 0, 158.9}, 6.0, Zone::Head, false},
		{Head, {0.4, -1.1, 171.2}, Head, {0.4, 1.1, 171.2}, 6.6, Zone::Head, false},
		{Neck, {2.3, -0.5, 149.6}, Neck, {2.3, 0.5, 149.6}, 9.1, Zone::Neck, false},
		{Torso, {3.3, -13.4, 145.2}, Torso, {3.3, 13.4, 145.2}, 5.4, Zone::Thorax, false},
		{Torso, {3.7, -1.7, 138}, Torso, {3.7, 1.7, 138}, 15.6, Zone::Thorax, false},
		{Torso, {-5.6, -8.4, 132.7}, Torso, {-5.6, 8.4, 132.7}, 6.8, Zone::Thorax, false},
		{Torso, {9.1, -7.4, 133.7}, Torso, {9.1, 7.4, 133.7}, 10.8, Zone::Thorax, false},
		{Torso, {-3.8, -8.2, 127.1}, Torso, {-3.8, 8.2, 127.1}, 9.1, Zone::Thorax, false},
		{Torso, {10.6, -8.9, 127.2}, Torso, {10.6, 8.9, 127.2}, 9.5, Zone::Thorax, false},
		{Torso, {-4.1, -9.9, 118.6}, Torso, {-4.1, 9.9, 118.6}, 9.1, Zone::Thorax, false},
		{Torso, {7.9, -9.6, 112.6}, Torso, {7.9, 9.6, 112.6}, 13.9, Zone::Thorax, false},
		{Torso, {-2.7, -11.5, 113.6}, Torso, {-2.7, 11.5, 113.6}, 9.0, Zone::Abdomen, false},
		{Torso, {-5, -9.5, 111.5}, Torso, {-5, 9.5, 111.5}, 8.4, Zone::Abdomen, false},
		{Torso, {7.5, -3.8, 99.9}, Torso, {7.5, 3.8, 99.9}, 9.6, Zone::Abdomen, false},
		{Hips, {-1.5, -13.9, 96.4}, Hips, {-1.5, 13.9, 96.4}, 9.1, Zone::Pelvis, false},
		{Torso, {1.7, 0.2, 146.7}, R(UpperArm), {0.6, 19.2, 138.2}, 9.4, Zone::Thorax, true},
		{R(UpperArm), {0.2, 24.4, 139.1}, R(UpperArmTwist), {-1.9, 27.8, 133.5}, 6.9, Zone::RightArm, true},
		{R(UpperArmTwist), {2.1, 26.4, 136.3}, R(Elbow), {-2.1, 35.5, 122.3}, 6.5, Zone::RightArm, true},
		{R(Elbow), {-0.7, 36.3, 122.8}, R(Forearm), {8.2, 42.6, 116.1}, 5.8, Zone::RightArm, true},
		{R(Forearm), {-2.6, 37.3, 121.8}, R(ForearmTwist), {13, 46.6, 112.3}, 5.4, Zone::RightArm, true},
		{R(ForearmTwist), {15.9, 48.1, 112.8}, R(Hand), {18.8, 49.2, 109}, 3.9, Zone::RightArm, true},
		{R(Hand), {15.4, 50.4, 109.1}, R(Hand), {26.3, 53.3, 104.6}, 3.2, Zone::RightArm, true},
		{R(Index1), {29.7, 53.6, 105.7}, R(Index2), {31, 53.2, 103.3}, 1.1, Zone::RightArm, true},
		{R(Index2), {31.2, 53.8, 104.7}, R(Index3), {34.2, 53.5, 101.4}, 1.2, Zone::RightArm, true},
		{R(Middle1), {22.1, 53.9, 101.4}, R(Middle2), {29.3, 55.4, 100.9}, 1.8, Zone::RightArm, true},
		{R(Middle2), {30.8, 56.2, 99.9}, R(Middle3), {32.3, 55.9, 98.4}, 1.0, Zone::RightArm, true},
		{R(Pinky1), {23.3, 55.5, 102.5}, R(Pinky2), {28.8, 52, 101.5}, 1.8, Zone::RightArm, true},
		{R(Ring2), {28.4, 56.4, 98.2}, R(Ring3), {25.5, 55.5, 98.7}, 1.6, Zone::RightArm, true},
		{R(Thumb2), {23.1, 49.9, 110.4}, R(Thumb3), {30.2, 46.4, 105.7}, 1.3, Zone::RightArm, true},
		{Hips, {2.5, -7.7, 92.9}, R(Thigh), {-2.7, 9.4, 79.3}, 9.2, Zone::RightLeg, true},
		{R(Thigh), {-2.7, 8.6, 89}, R(Thigh), {1.7, 11, 63.9}, 10.1, Zone::RightLeg, true},
		{R(Thigh), {1.2, 7.6, 70.8}, R(Knee), {1.2, 9.6, 51.9}, 7.3, Zone::RightLeg, true},
		{R(Knee), {6.9, 10.1, 51.1}, R(Knee), {3.1, 9.1, 47.1}, 5.3, Zone::RightLeg, true},
		{Torso, {-4.5, 2.7, 110}, Hips, {1.9, 12.2, 100.5}, 9.0, Zone::Pelvis, true},
		{Torso, {-3.7, 2.6, 96.9}, R(Thigh), {2.5, 12.9, 58.1}, 7.4, Zone::RightLeg, true},
		{Hips, {-8.3, 8.7, 96.1}, R(Thigh), {-6.9, 8.9, 80.9}, 6.2, Zone::RightLeg, true},
		{R(Thigh), {0.5, 11.8, 87.5}, R(Thigh), {4.2, 9.6, 75.8}, 7.7, Zone::RightLeg, true},
		{R(Thigh), {-6.3, 9.6, 85.2}, R(Thigh), {-3.7, 10.9, 68.5}, 6.7, Zone::RightLeg, true},
		{R(Thigh), {7.8, 13.5, 77.8}, R(Thigh), {4.9, 18.6, 66.1}, 3.6, Zone::RightLeg, true},
		{R(Thigh), {4.8, 9.7, 56.7}, R(Shin), {2.1, 10.1, 44.4}, 5.7, Zone::RightLeg, true},
		{R(Knee), {-1.5, 7.2, 46.1}, R(Shin), {-4.7, 10.2, 33.1}, 5.3, Zone::RightLeg, true},
		{R(Shin), {-1, 9.5, 36.3}, R(Shin), {-3.6, 10.1, 16}, 7.3, Zone::RightLeg, true},
		{R(Shin), {1.7, 9.6, 23.9}, R(Foot), {-2, 9.6, 6.6}, 5.5, Zone::RightLeg, true},
		{R(Foot), {-6.1, 8, 2.3}, R(Foot), {16.1, 7.6, 3.4}, 3.0, Zone::RightLeg, true},
		{R(Foot), {-6.5, 12.5, 1.8}, R(Foot), {15, 15.1, 2.4}, 2.1, Zone::RightLeg, true},
		{R(Foot), {6, 12.7, 3.5}, R(Foot), {16.8, 10.9, 3.6}, 3.3, Zone::RightLeg, true},
		{R(Foot), {1.5, 10.1, 14.5}, R(Foot), {7.1, 10.4, 3.6}, 3.4, Zone::RightLeg, true},
	};
	return Parts;
}

/** The guards are five different people. In the order of PeakPerson.cpp. */
inline constexpr int GuardLooks = 5;

inline const std::vector<OutlinePart>& Guard(int look)
{
	switch (look)
	{
	case 1: return CrewDark();
	case 2: return CrewCamo();
	case 3: return CrewHeavy();
	case 4: return CrewBrown();
	default: return Crew();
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

/** The outline in the body frame, for bones that PosePerson has placed for this pose. look says which of the guards it is. */
inline std::vector<BodyCapsule<Zone>> BodyOutline(Attire outfit, const PersonPose& person, const BodyPose& pose, int look = 0)
{
	using namespace PersonBones;
	const std::vector<OutlinePart>& parts = OutlineData::Of(outfit, look);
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
		const ShapeFrame& rest = PersonData::Bind()[static_cast<size_t>(bone)];
		const PersonBone& now = bone == Head ? head : person[static_cast<size_t>(bone)];
		const Vec3 d = p - rest.Origin;
		return now.At.Point({Dot(d, rest.X), Dot(d, rest.Y), Dot(d, rest.Z) * now.Stretch}); // as the skin is
	};
	const auto left = [](const Vec3& p) { return Vec3{p.x, -p.y, p.z}; };
	const auto leftBone = [](int bone) { return bone >= FirstSide ? bone - PerSide : bone; };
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
