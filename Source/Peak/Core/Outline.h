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
		{Head, {-4.8, 0, 168.2}, Head, {-4.8, 0, 168.2}, 8.9, Zone::Head, false},
		{Head, {9.1, -0.4, 167.3}, Head, {9.1, 0.4, 167.3}, 6.2, Zone::Head, false},
		{Head, {-2, -0.4, 161.9}, Head, {-2, 0.4, 161.9}, 8.3, Zone::Head, false},
		{Head, {6.9, 0, 158.5}, Head, {6.9, 0, 158.5}, 5.8, Zone::Head, false},
		{Head, {0.2, -1.4, 171.4}, Head, {0.2, 1.4, 171.4}, 6.4, Zone::Head, false},
		{Neck, {2.8, -2, 148.5}, Neck, {2.8, 2, 148.5}, 8.6, Zone::Neck, false},
		{Torso, {0.6, -1.1, 151.8}, Torso, {0.6, 1.1, 151.8}, 7.3, Zone::Neck, false},
		{Torso, {9.9, -13.9, 139.2}, Torso, {9.9, 13.9, 139.2}, 6.1, Zone::Thorax, false},
		{Torso, {7.8, -5.2, 141.4}, Torso, {7.8, 5.2, 141.4}, 10.7, Zone::Thorax, false},
		{Torso, {-4.5, -8.1, 133.6}, Torso, {-4.5, 8.1, 133.6}, 8.3, Zone::Thorax, false},
		{Torso, {9.2, -6.8, 129.2}, Torso, {9.2, 6.8, 129.2}, 12.7, Zone::Thorax, false},
		{Torso, {-4.2, -8.9, 127.5}, Torso, {-4.2, 8.9, 127.5}, 9.1, Zone::Thorax, false},
		{Torso, {-3.2, -9.9, 117.7}, Torso, {-3.2, 9.9, 117.7}, 10.7, Zone::Thorax, false},
		{Torso, {9.2, -9.5, 113.8}, Torso, {9.2, 9.5, 113.8}, 14.2, Zone::Thorax, false},
		{Torso, {-7, -9.9, 110.5}, Torso, {-7, 9.9, 110.5}, 6.8, Zone::Abdomen, false},
		{Belly, {-1.2, -10.5, 114.1}, Belly, {-1.2, 10.5, 114.1}, 11.2, Zone::Abdomen, false},
		{Belly, {9, -4.5, 102.3}, Belly, {9, 4.5, 102.3}, 8.2, Zone::Abdomen, false},
		{Belly, {-6.2, -8, 97.1}, Belly, {-6.2, 8, 97.1}, 10.3, Zone::Abdomen, false},
		{RightClavicle, {-5.5, 4.4, 140.9}, RightClavicle, {0, 13.5, 145.6}, 6.6, Zone::Thorax, true},
		{Torso, {-5.1, 2.8, 142.8}, R(UpperArm), {-0.8, 19.8, 141.7}, 6.0, Zone::Thorax, true},
		{R(UpperArm), {0.5, 24, 138.5}, R(UpperArmTwist), {-0.2, 30.1, 128.9}, 7.8, Zone::RightArm, true},
		{R(UpperArmTwist), {-2.2, 36.8, 123.5}, R(Elbow), {0.1, 38.7, 119.4}, 5.1, Zone::RightArm, true},
		{R(Elbow), {-4.7, 35.8, 122.8}, R(Forearm), {7.7, 39.6, 115.4}, 4.8, Zone::RightArm, true},
		{R(Forearm), {1.9, 39.9, 120.9}, R(ForearmTwist), {13.1, 46.8, 112}, 5.3, Zone::RightArm, true},
		{R(ForearmTwist), {15.4, 47.5, 112.9}, R(Hand), {19.9, 50.9, 107.4}, 4.1, Zone::RightArm, true},
		{R(Hand), {19.1, 48, 110.4}, R(Hand), {27.2, 53.4, 105.1}, 2.5, Zone::RightArm, true},
		{R(Index1), {31.6, 53.7, 103.7}, R(Index2), {34.2, 53.1, 101.3}, 1.0, Zone::RightArm, true},
		{R(Index2), {30.1, 53.1, 105.2}, R(Index3), {32.3, 53.4, 103.6}, 1.0, Zone::RightArm, true},
		{R(Middle1), {28.9, 53.8, 104.3}, R(Middle2), {29.4, 55.2, 100.7}, 2.1, Zone::RightArm, true},
		{R(Pinky1), {23.5, 54.1, 102.3}, R(Pinky2), {24.4, 54.6, 101.4}, 2.6, Zone::RightArm, true},
		{R(Ring2), {26.5, 56.4, 98.6}, R(Ring3), {30.7, 56.8, 99.2}, 1.6, Zone::RightArm, true},
		{R(Thumb2), {24.3, 48.7, 109.7}, R(Thumb3), {30.2, 46.5, 105.5}, 1.3, Zone::RightArm, true},
		{Hips, {-1, 7.6, 94.5}, R(Thigh), {1.4, 11.1, 66.6}, 10.1, Zone::RightLeg, true},
		{R(Thigh), {-1.9, 10.6, 70.2}, R(Thigh), {2.3, 11.5, 59.1}, 8.8, Zone::RightLeg, true},
		{R(Thigh), {4.9, 9.9, 65.2}, R(Knee), {1.2, 9.4, 51.4}, 7.1, Zone::RightLeg, true},
		{R(Knee), {6.3, 9.6, 50.9}, R(Knee), {2.6, 8.9, 47.8}, 5.8, Zone::RightLeg, true},
		{Belly, {6.1, 17.8, 107.2}, Hips, {-1.9, 13.7, 92.1}, 6.3, Zone::Pelvis, true},
		{Hips, {4, -13.5, 90.2}, R(Thigh), {-6.1, 7.6, 78.5}, 5.4, Zone::RightLeg, true},
		{R(Thigh), {6.8, -3.4, 89.8}, R(Thigh), {-7, 9.2, 81.5}, 6.1, Zone::RightLeg, true},
		{R(Thigh), {-5.3, 9.5, 90.6}, R(Thigh), {-3.6, 10.8, 70.6}, 7.4, Zone::RightLeg, true},
		{R(Thigh), {5.1, 8, 94.5}, R(Thigh), {4.6, 16.1, 66.4}, 5.7, Zone::RightLeg, true},
		{R(Thigh), {2.4, 6.9, 62.3}, R(Shin), {2.3, 9.9, 45.4}, 6.1, Zone::RightLeg, true},
		{R(Knee), {-1, 7.6, 50.9}, R(Shin), {1.7, 9.1, 21.7}, 5.3, Zone::RightLeg, true},
		{R(Shin), {-1.5, 9.7, 36.7}, R(Shin), {-3.5, 10, 15.6}, 7.3, Zone::RightLeg, true},
		{R(Shin), {0.9, 11.7, 16.5}, R(Foot), {-2.6, 9.2, 6.6}, 5.0, Zone::RightLeg, true},
		{R(Foot), {-5.6, 8, 2.6}, RightToes, {11.8, 8.2, 3.1}, 3.3, Zone::RightLeg, true},
		{R(Foot), {-6, 11.4, 2.2}, RightToes, {10.6, 13.9, 2.7}, 3.0, Zone::RightLeg, true},
		{RightToes, {14.9, 6.9, 2.1}, RightToes, {20.1, 10.6, 2.8}, 2.7, Zone::RightLeg, true},
		{RightToes, {10.9, 13.9, 2.4}, RightToes, {17.1, 13.1, 2.3}, 3.0, Zone::RightLeg, true},
		{R(Foot), {1.6, 9.8, 14.2}, R(Foot), {6.6, 10.8, 4.5}, 3.6, Zone::RightLeg, true},
	};
	return Parts;
}

inline const std::vector<OutlinePart>& CrewDark()
{
	static const std::vector<OutlinePart> Parts = {
		{Head, {-2.3, -2.6, 168.3}, Head, {-2.3, 2.6, 168.3}, 9.2, Zone::Head, false},
		{Head, {4.4, -0.7, 171.3}, Head, {4.4, 0.7, 171.3}, 9.1, Zone::Head, false},
		{Head, {-0.8, -0.7, 153.9}, Head, {-0.8, 0.7, 153.9}, 11.3, Zone::Head, false},
		{Head, {3.8, 0, 162.5}, Head, {3.8, 0, 162.5}, 8.4, Zone::Head, false},
		{Head, {0.2, -1.7, 170.6}, Head, {0.2, 1.7, 170.6}, 10.2, Zone::Head, false},
		{Head, {-1.2, -7.1, 163.8}, Head, {-1.2, 7.1, 163.8}, 4.7, Zone::Head, false},
		{Neck, {-1.1, -5.3, 149.1}, Neck, {-1.1, 5.3, 149.1}, 11.8, Zone::Neck, false},
		{Torso, {1.2, -11.5, 148.4}, Torso, {1.2, 11.5, 148.4}, 9.3, Zone::Neck, false},
		{Torso, {-7.4, -7.8, 142.8}, Torso, {-7.4, 7.8, 142.8}, 8.5, Zone::Thorax, false},
		{Torso, {9.5, -11, 146.7}, Torso, {9.5, 11, 146.7}, 9.0, Zone::Thorax, false},
		{Torso, {-5.9, -6.2, 135.9}, Torso, {-5.9, 6.2, 135.9}, 11.4, Zone::Thorax, false},
		{Torso, {4.7, -4.6, 134.1}, Torso, {4.7, 4.6, 134.1}, 14.3, Zone::Thorax, false},
		{Torso, {-0.8, -11.2, 127.7}, Torso, {-0.8, 11.2, 127.7}, 6.8, Zone::Thorax, false},
		{Torso, {9.7, -6.4, 120.8}, Torso, {9.7, 6.4, 120.8}, 8.5, Zone::Thorax, false},
		{Torso, {-7.9, -10.2, 116.8}, Torso, {-7.9, 10.2, 116.8}, 10.3, Zone::Thorax, false},
		{Torso, {-8.8, -10.9, 111.6}, Torso, {-8.8, 10.9, 111.6}, 8.9, Zone::Abdomen, false},
		{Torso, {6.8, -3.7, 111.7}, Torso, {6.8, 3.7, 111.7}, 11.6, Zone::Abdomen, false},
		{Belly, {-12.3, -10.7, 109.3}, Belly, {-12.3, 10.7, 109.3}, 8.3, Zone::Abdomen, false},
		{Belly, {8.2, -2.4, 103.8}, Belly, {8.2, 2.4, 103.8}, 11.1, Zone::Abdomen, false},
		{Belly, {-7.6, -5.3, 100.6}, Belly, {-7.6, 5.3, 100.6}, 9.6, Zone::Abdomen, false},
		{Belly, {4.3, -11.5, 106.1}, Belly, {4.3, 11.5, 106.1}, 8.4, Zone::Abdomen, false},
		{Hips, {-6.7, -6.5, 97}, Hips, {-6.7, 6.5, 97}, 9.3, Zone::Pelvis, false},
		{RightClavicle, {-6.3, 8.7, 151.2}, RightClavicle, {-0.5, 19.6, 142.8}, 6.5, Zone::Thorax, true},
		{Torso, {-0.8, 16.6, 146.6}, R(UpperArm), {-1.5, 25, 142.5}, 5.9, Zone::Thorax, true},
		{R(UpperArm), {-4.8, 18.2, 138.7}, R(UpperArmTwist), {-0.7, 35.7, 122}, 6.2, Zone::RightArm, true},
		{R(UpperArmTwist), {-2.5, 27.6, 141.2}, R(Elbow), {-2.2, 37.9, 124.6}, 4.4, Zone::RightArm, true},
		{R(Elbow), {1.8, 40, 120.8}, R(Forearm), {2.6, 40.3, 116.1}, 6.3, Zone::RightArm, true},
		{R(Forearm), {1, 41.9, 121.4}, R(ForearmTwist), {12.7, 48.3, 111.2}, 4.5, Zone::RightArm, true},
		{R(ForearmTwist), {16.3, 48.9, 111.6}, R(Hand), {23.6, 53.2, 106.2}, 3.6, Zone::RightArm, true},
		{R(Hand), {18.3, 47.9, 111}, R(Hand), {26.6, 53.2, 107.4}, 2.0, Zone::RightArm, true},
		{R(Index1), {28.2, 53.1, 106.5}, R(Index2), {30.7, 53.4, 104.8}, 1.2, Zone::RightArm, true},
		{R(Index2), {31.7, 53.7, 104.5}, R(Index3), {34, 53.6, 101.8}, 1.1, Zone::RightArm, true},
		{R(Middle1), {27.6, 54.7, 104.3}, R(Middle2), {30, 55.6, 100.8}, 1.9, Zone::RightArm, true},
		{R(Middle2), {29.4, 56.3, 97.5}, R(Middle3), {32.4, 56.1, 99}, 1.1, Zone::RightArm, true},
		{R(Pinky1), {23.4, 55.2, 102.7}, R(Pinky2), {25.4, 56.9, 99.7}, 2.1, Zone::RightArm, true},
		{R(Thumb1), {19.9, 51.8, 104.3}, R(Thumb2), {25.7, 48.1, 108.4}, 1.8, Zone::RightArm, true},
		{R(Thumb2), {23.9, 47.8, 110.1}, R(Thumb3), {30.9, 46, 106.3}, 1.2, Zone::RightArm, true},
		{Hips, {-6, -0.2, 96.9}, R(Thigh), {2.2, 13.5, 77.5}, 9.6, Zone::RightLeg, true},
		{R(Thigh), {2.3, 10, 89.8}, R(Thigh), {4.5, 9.2, 61.6}, 8.4, Zone::RightLeg, true},
		{R(Thigh), {-0.2, 7.1, 68.6}, R(Knee), {2.3, 8.8, 52.1}, 7.1, Zone::RightLeg, true},
		{R(Knee), {-4.3, 9.3, 61.5}, R(Knee), {-2, 11.1, 49.1}, 5.3, Zone::RightLeg, true},
		{Belly, {5.1, 12.1, 100.9}, Hips, {8.2, 9.9, 101.6}, 7.5, Zone::Pelvis, true},
		{Belly, {-0.9, 11.3, 93.9}, R(Thigh), {-2.1, 6.9, 79.5}, 7.2, Zone::RightLeg, true},
		{Hips, {-9.7, 9.4, 92.8}, R(Thigh), {-5.6, 10.5, 86.4}, 4.7, Zone::RightLeg, true},
		{R(Thigh), {4, 5.1, 79.8}, R(Thigh), {1.7, 6.2, 66.2}, 5.4, Zone::RightLeg, true},
		{R(Thigh), {-1.7, 15.4, 85}, R(Thigh), {-2.3, 5.6, 72.9}, 5.4, Zone::RightLeg, true},
		{R(Thigh), {-5.5, 8.3, 84.2}, R(Thigh), {-0.1, 13, 57}, 5.4, Zone::RightLeg, true},
		{R(Thigh), {7.9, 10, 53.7}, R(Shin), {4.8, 11.9, 42.7}, 4.9, Zone::RightLeg, true},
		{R(Knee), {2.5, 10.1, 50.9}, R(Shin), {-1.1, 10.7, 26.2}, 7.9, Zone::RightLeg, true},
		{R(Shin), {-2.4, 10.1, 35.7}, R(Shin), {-2, 10.5, 16.2}, 7.4, Zone::RightLeg, true},
		{R(Shin), {2, 11.3, 21.7}, R(Foot), {-4.1, 9.8, 7.2}, 4.8, Zone::RightLeg, true},
		{R(Foot), {-6.9, 8, 2.1}, RightToes, {10.8, 9.7, 3.5}, 2.8, Zone::RightLeg, true},
		{R(Foot), {-6.8, 11.7, 2}, RightToes, {10.7, 14.8, 2.7}, 2.4, Zone::RightLeg, true},
		{RightToes, {10.6, 7.7, 2.3}, RightToes, {17.5, 10.6, 3.2}, 2.1, Zone::RightLeg, true},
		{RightToes, {13.6, 10.2, 3.1}, RightToes, {14.7, 13.6, 2.8}, 2.4, Zone::RightLeg, true},
		{R(Foot), {-4, 8.5, 14.8}, R(Foot), {5.1, 11.6, 4.1}, 3.3, Zone::RightLeg, true},
	};
	return Parts;
}

inline const std::vector<OutlinePart>& CrewCamo()
{
	static const std::vector<OutlinePart> Parts = {
		{Head, {-1.4, 0, 169.6}, Head, {-1.4, 0, 169.6}, 10.6, Zone::Head, false},
		{Head, {5.9, -0.8, 170.5}, Head, {5.9, 0.8, 170.5}, 10.3, Zone::Head, false},
		{Head, {2.4, -3.6, 166.5}, Head, {2.4, 3.6, 166.5}, 9.2, Zone::Head, false},
		{Head, {5, 0, 162.5}, Head, {5, 0, 162.5}, 8.6, Zone::Head, false},
		{Head, {1.9, -1.4, 171.8}, Head, {1.9, 1.4, 171.8}, 9.6, Zone::Head, false},
		{Head, {-3.5, -7.9, 168.6}, Head, {-3.5, 7.9, 168.6}, 4.5, Zone::Head, false},
		{Neck, {1.6, -2, 151.8}, Neck, {1.6, 2, 151.8}, 9.3, Zone::Neck, false},
		{Torso, {-4.5, -11.3, 136.1}, Torso, {-4.5, 11.3, 136.1}, 5.5, Zone::Neck, false},
		{Torso, {6.5, -10.2, 147.3}, Torso, {6.5, 10.2, 147.3}, 7.0, Zone::Thorax, false},
		{Torso, {7.1, -5, 137.6}, Torso, {7.1, 5, 137.6}, 13.7, Zone::Thorax, false},
		{Torso, {-8.4, -3, 117.5}, Torso, {-8.4, 3, 117.5}, 10.4, Zone::Thorax, false},
		{Torso, {9.5, -3.7, 119.3}, Torso, {9.5, 3.7, 119.3}, 15.0, Zone::Thorax, false},
		{Torso, {-2.6, -7.1, 131.1}, Torso, {-2.6, 7.1, 131.1}, 9.5, Zone::Thorax, false},
		{Torso, {6.8, -13.8, 123}, Torso, {6.8, 13.8, 123}, 9.5, Zone::Thorax, false},
		{Torso, {-10.7, -4.6, 120.9}, Torso, {-10.7, 4.6, 120.9}, 8.1, Zone::Thorax, false},
		{Torso, {-8.3, -5.6, 112.4}, Torso, {-8.3, 5.6, 112.4}, 9.0, Zone::Abdomen, false},
		{Torso, {5.3, -12.4, 116.9}, Torso, {5.3, 12.4, 116.9}, 10.9, Zone::Abdomen, false},
		{Belly, {-5.1, -8.3, 102.7}, Belly, {-5.1, 8.3, 102.7}, 9.9, Zone::Abdomen, false},
		{Belly, {4.5, -14.2, 111.5}, Belly, {4.5, 14.2, 111.5}, 8.5, Zone::Abdomen, false},
		{Belly, {5.3, -0.8, 104.4}, Belly, {5.3, 0.8, 104.4}, 9.4, Zone::Abdomen, false},
		{Hips, {0.8, -5.9, 103.3}, Hips, {0.8, 5.9, 103.3}, 10.8, Zone::Pelvis, false},
		{Hips, {-4.6, 0, 88.5}, Hips, {-4.6, 0, 88.5}, 5.5, Zone::Pelvis, false},
		{RightClavicle, {-0.5, 9, 149.1}, RightClavicle, {0.6, 16.4, 143.7}, 7.8, Zone::Thorax, true},
		{Torso, {-2.6, 8.8, 142.6}, R(UpperArm), {-1.6, 21.8, 136.3}, 7.4, Zone::Thorax, true},
		{R(UpperArm), {2.1, 19.8, 139.9}, R(UpperArmTwist), {-0.3, 30.7, 127.7}, 7.8, Zone::RightArm, true},
		{R(UpperArmTwist), {-2.5, 30.4, 127.7}, R(Elbow), {-1.3, 36.2, 121.2}, 5.7, Zone::RightArm, true},
		{R(Elbow), {0.2, 38.4, 122.7}, R(Forearm), {5.5, 42.7, 117.7}, 5.2, Zone::RightArm, true},
		{R(Forearm), {4.7, 39.5, 118.7}, R(ForearmTwist), {18.9, 50.8, 109.7}, 4.6, Zone::RightArm, true},
		{R(ForearmTwist), {1.2, 40.7, 119.2}, R(Hand), {16.8, 50.7, 111.1}, 5.0, Zone::RightArm, true},
		{R(Hand), {15.5, 51.6, 108.3}, R(Hand), {26.2, 53.9, 104.4}, 2.8, Zone::RightArm, true},
		{R(Index1), {26.5, 52.2, 105.2}, R(Index2), {29.9, 53.1, 104.5}, 1.6, Zone::RightArm, true},
		{R(Index2), {31.3, 53.8, 104.4}, R(Index3), {34.3, 53.4, 101.3}, 1.1, Zone::RightArm, true},
		{R(Middle1), {29.3, 55.6, 102.4}, R(Middle2), {31.9, 55.6, 98.5}, 1.1, Zone::RightArm, true},
		{R(Pinky1), {22.1, 53.3, 102.1}, R(Pinky2), {23.2, 54.8, 101.8}, 1.6, Zone::RightArm, true},
		{R(Ring2), {28.7, 56.5, 98.8}, R(Ring3), {25.2, 55, 98.9}, 1.8, Zone::RightArm, true},
		{R(Thumb1), {17, 48.8, 108.6}, R(Thumb2), {24.4, 49.3, 107.8}, 2.8, Zone::RightArm, true},
		{R(Thumb2), {23.4, 48.1, 110.8}, R(Thumb3), {30.7, 46.3, 105.4}, 1.0, Zone::RightArm, true},
		{Hips, {-8.1, 4.8, 100.2}, R(Thigh), {-4.9, 8.6, 84.8}, 10.2, Zone::RightLeg, true},
		{R(Thigh), {4.8, 10.1, 66.4}, R(Thigh), {7.4, 8.8, 42.3}, 5.4, Zone::RightLeg, true},
		{R(Thigh), {-7, 11.2, 68}, R(Knee), {4, 9.1, 49.1}, 5.1, Zone::RightLeg, true},
		{R(Knee), {4.7, 14.1, 53.8}, R(Knee), {0.6, 4, 46.3}, 4.0, Zone::RightLeg, true},
		{Belly, {-8.8, 8.7, 99.6}, Hips, {-2, 9.8, 92.8}, 7.6, Zone::Pelvis, true},
		{Belly, {6.3, 5.3, 92.1}, R(Thigh), {-1.5, 3.4, 76}, 6.8, Zone::RightLeg, true},
		{Hips, {-9.9, 5.7, 98.8}, R(Thigh), {-5.9, 8.7, 74}, 7.8, Zone::RightLeg, true},
		{R(Thigh), {2.6, 10.6, 87.8}, R(Thigh), {3.9, 10.1, 65.2}, 6.8, Zone::RightLeg, true},
		{R(Thigh), {-4.6, 11.5, 91}, R(Thigh), {-4.1, 6.7, 67.9}, 6.7, Zone::RightLeg, true},
		{R(Thigh), {1.4, 12.3, 85.6}, R(Thigh), {0.9, 10.9, 56.4}, 6.2, Zone::RightLeg, true},
		{R(Thigh), {1.2, 6.8, 64.4}, R(Shin), {2.2, 11.3, 45.6}, 7.1, Zone::RightLeg, true},
		{R(Knee), {2.1, 8.3, 53.4}, R(Shin), {-3.6, 10.9, 27.4}, 8.5, Zone::RightLeg, true},
		{R(Shin), {-6.3, 9.7, 18.3}, R(Shin), {-3.6, 8.9, 7.4}, 6.0, Zone::RightLeg, true},
		{R(Shin), {1, 11.8, 19.5}, R(Foot), {1.8, 9.7, 8.1}, 6.0, Zone::RightLeg, true},
		{R(Foot), {-5.8, 6.8, 2.9}, RightToes, {12.1, 9.6, 3.7}, 3.5, Zone::RightLeg, true},
		{R(Foot), {-4.8, 10.7, 2.6}, RightToes, {12.3, 16.8, 3.1}, 3.0, Zone::RightLeg, true},
		{RightToes, {9.8, 13.7, 6}, RightToes, {17.9, 10.6, 2.7}, 2.9, Zone::RightLeg, true},
		{RightToes, {17, 16.9, 2.9}, RightToes, {21.3, 13.6, 2.9}, 2.8, Zone::RightLeg, true},
		{R(Foot), {2.4, 10.7, 10.9}, R(Foot), {7.9, 11.8, 5.9}, 4.1, Zone::RightLeg, true},
	};
	return Parts;
}

inline const std::vector<OutlinePart>& CrewHeavy()
{
	static const std::vector<OutlinePart> Parts = {
		{Head, {0.8, -0.3, 170.1}, Head, {0.8, 0.3, 170.1}, 11.1, Zone::Head, false},
		{Head, {5.3, -0.8, 171.6}, Head, {5.3, 0.8, 171.6}, 8.3, Zone::Head, false},
		{Head, {-2, -2.2, 167.6}, Head, {-2, 2.2, 167.6}, 9.5, Zone::Head, false},
		{Head, {5.6, 0, 160.9}, Head, {5.6, 0, 160.9}, 6.8, Zone::Head, false},
		{Head, {-0.9, -4.4, 171}, Head, {-0.9, 4.4, 171}, 7.9, Zone::Head, false},
		{Head, {-0.2, -7, 164}, Head, {-0.2, 7, 164}, 4.7, Zone::Head, false},
		{Neck, {2.4, -1.6, 149.1}, Neck, {2.4, 1.6, 149.1}, 8.9, Zone::Neck, false},
		{Torso, {-1.7, -1.6, 154.8}, Torso, {-1.7, 1.6, 154.8}, 5.3, Zone::Neck, false},
		{Torso, {-2.8, -3.8, 140.1}, Torso, {-2.8, 3.8, 140.1}, 9.6, Zone::Thorax, false},
		{Torso, {6.8, -5.5, 138.8}, Torso, {6.8, 5.5, 138.8}, 13.7, Zone::Thorax, false},
		{Torso, {-5.7, -10.1, 123.5}, Torso, {-5.7, 10.1, 123.5}, 8.6, Zone::Thorax, false},
		{Torso, {12.2, -9.8, 129.3}, Torso, {12.2, 9.8, 129.3}, 9.9, Zone::Thorax, false},
		{Torso, {-5.2, -9.7, 129.4}, Torso, {-5.2, 9.7, 129.4}, 8.5, Zone::Thorax, false},
		{Torso, {-0.1, -14.7, 113.7}, Torso, {-0.1, 14.7, 113.7}, 9.1, Zone::Thorax, false},
		{Torso, {-3.8, -10.9, 117.1}, Torso, {-3.8, 10.9, 117.1}, 10.6, Zone::Thorax, false},
		{Torso, {9.1, -8.1, 114.6}, Torso, {9.1, 8.1, 114.6}, 15.6, Zone::Thorax, false},
		{Torso, {-7.5, -12.8, 111.1}, Torso, {-7.5, 12.8, 111.1}, 6.3, Zone::Abdomen, false},
		{Belly, {-7.6, -6.1, 110.9}, Belly, {-7.6, 6.1, 110.9}, 7.3, Zone::Abdomen, false},
		{Belly, {1.2, -11.5, 101}, Belly, {1.2, 11.5, 101}, 11.6, Zone::Abdomen, false},
		{Hips, {-4.8, -11.1, 98.1}, Hips, {-4.8, 11.1, 98.1}, 10.5, Zone::Pelvis, false},
		{Hips, {8.4, -2.2, 90.2}, Hips, {8.4, 2.2, 90.2}, 7.8, Zone::Pelvis, false},
		{RightClavicle, {-0.3, 14, 145.4}, RightClavicle, {-7.7, 5.2, 133.5}, 6.7, Zone::Thorax, true},
		{Torso, {-4.4, 7.9, 134.7}, R(UpperArm), {0.4, 23.8, 138.1}, 8.2, Zone::Thorax, true},
		{R(UpperArm), {0, 20.2, 140.7}, R(UpperArmTwist), {0.3, 28.9, 133.1}, 7.4, Zone::RightArm, true},
		{R(UpperArmTwist), {-2, 27.2, 132.9}, R(Elbow), {0.9, 35.6, 123.1}, 6.4, Zone::RightArm, true},
		{R(Elbow), {0.1, 37.9, 124}, R(Forearm), {7.8, 44.4, 118.9}, 3.4, Zone::RightArm, true},
		{R(Forearm), {0, 36.8, 121.4}, R(ForearmTwist), {11.7, 46, 113.2}, 5.5, Zone::RightArm, true},
		{R(ForearmTwist), {12.1, 46.1, 113.9}, R(Hand), {18.3, 49.9, 109}, 4.5, Zone::RightArm, true},
		{R(Hand), {15.5, 49.2, 113}, R(Hand), {25, 53.7, 103.8}, 3.2, Zone::RightArm, true},
		{R(Index1), {28.5, 53.4, 104.7}, R(Index2), {26.6, 48.5, 101.2}, 2.2, Zone::RightArm, true},
		{R(Index2), {30.5, 53.6, 104.8}, R(Index3), {34.3, 53.4, 101.3}, 1.1, Zone::RightArm, true},
		{R(Middle1), {22.5, 53.7, 101.8}, R(Middle2), {30.2, 55.4, 99.1}, 2.1, Zone::RightArm, true},
		{R(Middle2), {31.3, 54.3, 104}, R(Middle3), {28.2, 55.6, 96.5}, 1.0, Zone::RightArm, true},
		{R(Pinky1), {25.3, 56, 100}, R(Pinky2), {23.2, 54.7, 101.5}, 1.8, Zone::RightArm, true},
		{R(Thumb2), {23, 49.4, 110.4}, R(Thumb3), {30.1, 46.6, 105.6}, 1.4, Zone::RightArm, true},
		{Hips, {0, 7, 94.3}, R(Thigh), {1.5, 10.8, 69.5}, 10.0, Zone::RightLeg, true},
		{R(Thigh), {2.7, 12.4, 67.4}, R(Thigh), {2.1, 11.1, 60}, 9.4, Zone::RightLeg, true},
		{R(Thigh), {-4.4, 11.2, 70.1}, R(Knee), {2, 9.5, 51.3}, 6.6, Zone::RightLeg, true},
		{Belly, {3.3, 13.1, 92.5}, Hips, {-1.3, 13.4, 92.2}, 6.6, Zone::Pelvis, true},
		{Belly, {15.6, -7.4, 103.7}, R(Thigh), {-2.6, 2.5, 83.3}, 3.4, Zone::RightLeg, true},
		{Hips, {3.4, -12.3, 85.3}, R(Thigh), {-8, 5.6, 76.7}, 2.5, Zone::RightLeg, true},
		{R(Thigh), {-5.2, 9.5, 90.6}, R(Thigh), {-5, 10, 78.1}, 7.5, Zone::RightLeg, true},
		{R(Thigh), {-2.3, 13.7, 86.4}, R(Thigh), {0.2, 6.8, 63.7}, 6.0, Zone::RightLeg, true},
		{R(Thigh), {6.1, 8.5, 52.6}, R(Shin), {0.5, 12.4, 39.3}, 3.8, Zone::RightLeg, true},
		{R(Knee), {2.1, 9, 48.7}, R(Shin), {-3.4, 8.8, 33.6}, 6.2, Zone::RightLeg, true},
		{R(Shin), {-1.1, 9.5, 35.1}, R(Shin), {-3.6, 10.1, 16.1}, 7.4, Zone::RightLeg, true},
		{R(Shin), {1.9, 9.3, 23.4}, R(Foot), {-2, 9.6, 7.3}, 5.4, Zone::RightLeg, true},
		{R(Foot), {-5.3, 8.4, 3}, RightToes, {10.5, 10.5, 3.7}, 3.8, Zone::RightLeg, true},
		{R(Foot), {-6.3, 12.8, 1.8}, RightToes, {15.6, 15.2, 1.9}, 1.9, Zone::RightLeg, true},
		{RightToes, {11.1, 6.7, 2.6}, RightToes, {19.5, 8.8, 2.7}, 2.7, Zone::RightLeg, true},
		{RightToes, {9.6, 14.2, 2.6}, RightToes, {19.8, 11.9, 2.5}, 2.5, Zone::RightLeg, true},
		{R(Foot), {2, 10.9, 13.7}, R(Foot), {6.8, 8.5, 3.2}, 3.5, Zone::RightLeg, true},
	};
	return Parts;
}

inline const std::vector<OutlinePart>& CrewBrown()
{
	static const std::vector<OutlinePart> Parts = {
		{Head, {-4.8, -0.1, 167.8}, Head, {-4.8, 0.1, 167.8}, 8.7, Zone::Head, false},
		{Head, {10.4, -1.3, 168}, Head, {10.4, 1.3, 168}, 5.0, Zone::Head, false},
		{Head, {-1.6, 0, 161.9}, Head, {-1.6, 0, 161.9}, 8.5, Zone::Head, false},
		{Head, {6.3, 0, 159}, Head, {6.3, 0, 159}, 6.3, Zone::Head, false},
		{Head, {0.9, -1.1, 170.8}, Head, {0.9, 1.1, 170.8}, 6.5, Zone::Head, false},
		{Head, {-1.9, -0.9, 170.2}, Head, {-1.9, 0.9, 170.2}, 7.4, Zone::Head, false},
		{Neck, {2.5, -2.7, 150}, Neck, {2.5, 2.7, 150}, 7.2, Zone::Neck, false},
		{Torso, {-1.3, -1.1, 151.9}, Torso, {-1.3, 1.1, 151.9}, 5.5, Zone::Neck, false},
		{Torso, {-3.9, -3.8, 141.9}, Torso, {-3.9, 3.8, 141.9}, 7.2, Zone::Thorax, false},
		{Torso, {6.4, -2.7, 141.4}, Torso, {6.4, 2.7, 141.4}, 11.6, Zone::Thorax, false},
		{Torso, {-4.9, -7.2, 136}, Torso, {-4.9, 7.2, 136}, 7.0, Zone::Thorax, false},
		{Torso, {8.5, -6.5, 129.6}, Torso, {8.5, 6.5, 129.6}, 12.4, Zone::Thorax, false},
		{Torso, {-4.6, -8.8, 130.1}, Torso, {-4.6, 8.8, 130.1}, 7.9, Zone::Thorax, false},
		{Torso, {-5.9, -9.7, 124.7}, Torso, {-5.9, 9.7, 124.7}, 7.0, Zone::Thorax, false},
		{Torso, {-2.9, -9.5, 117.3}, Torso, {-2.9, 9.5, 117.3}, 10.4, Zone::Thorax, false},
		{Torso, {8.6, -6, 115.1}, Torso, {8.6, 6, 115.1}, 15.2, Zone::Thorax, false},
		{Torso, {-4.9, -10.6, 111.6}, Torso, {-4.9, 10.6, 111.6}, 8.2, Zone::Abdomen, false},
		{Torso, {6.1, -14.3, 112.3}, Torso, {6.1, 14.3, 112.3}, 10.0, Zone::Abdomen, false},
		{Belly, {3, -4.1, 107.4}, Belly, {3, 4.1, 107.4}, 15.1, Zone::Abdomen, false},
		{Hips, {-0.8, -14.8, 96.6}, Hips, {-0.8, 14.8, 96.6}, 8.5, Zone::Pelvis, false},
		{Hips, {-6.6, -6.3, 97.4}, Hips, {-6.6, 6.3, 97.4}, 9.6, Zone::Pelvis, false},
		{RightClavicle, {-0.8, 13.1, 146.6}, RightClavicle, {5.3, 18.9, 141.7}, 5.5, Zone::Thorax, true},
		{Torso, {4.2, 11.1, 142.6}, R(UpperArm), {-0.2, 19.7, 139.5}, 7.9, Zone::Thorax, true},
		{R(UpperArm), {0.3, 24.8, 138.1}, R(UpperArmTwist), {-0.3, 30.7, 128.1}, 7.6, Zone::RightArm, true},
		{R(UpperArmTwist), {-1.9, 20.1, 134.8}, R(Elbow), {0.9, 38.9, 119.6}, 5.2, Zone::RightArm, true},
		{R(Elbow), {-3, 35.6, 122.6}, R(Forearm), {6.6, 41.8, 117.5}, 6.0, Zone::RightArm, true},
		{R(Forearm), {2.3, 37.7, 118.7}, R(ForearmTwist), {14.3, 47.5, 111.9}, 5.3, Zone::RightArm, true},
		{R(ForearmTwist), {16.4, 48.5, 112.9}, R(Hand), {18.7, 50.8, 107.6}, 3.6, Zone::RightArm, true},
		{R(Hand), {18.9, 48.6, 110}, R(Hand), {26.4, 53.4, 104.7}, 3.1, Zone::RightArm, true},
		{R(Index2), {31.5, 53.7, 104.2}, R(Index3), {34.2, 53.4, 101.4}, 1.1, Zone::RightArm, true},
		{R(Middle1), {28.8, 55.2, 100.9}, R(Middle2), {29.8, 52.9, 103.4}, 1.8, Zone::RightArm, true},
		{R(Middle2), {27.8, 55.2, 97.7}, R(Middle3), {31.6, 55.6, 99}, 1.5, Zone::RightArm, true},
		{R(Pinky1), {20.4, 51.6, 101.5}, R(Pinky2), {23.4, 55.2, 102.1}, 1.5, Zone::RightArm, true},
		{R(Ring2), {24.8, 55.8, 100.2}, R(Ring3), {28.9, 56.8, 98}, 1.5, Zone::RightArm, true},
		{R(Thumb2), {23.9, 48.9, 110.1}, R(Thumb3), {30.2, 46.4, 105.6}, 1.3, Zone::RightArm, true},
		{Hips, {5.5, -2.8, 92.1}, R(Thigh), {-2.8, 11, 73.8}, 8.5, Zone::RightLeg, true},
		{R(Thigh), {1.7, 9.9, 77.7}, R(Thigh), {1.7, 10.9, 62.2}, 9.9, Zone::RightLeg, true},
		{R(Thigh), {4.3, 16, 67.3}, R(Knee), {4.5, 9.7, 49.8}, 6.1, Zone::RightLeg, true},
		{R(Knee), {6.8, 9.6, 50.7}, R(Knee), {-1.8, 8.1, 49.6}, 5.4, Zone::RightLeg, true},
		{Belly, {3.1, 14.5, 93.5}, R(Thigh), {4, 14.4, 85.9}, 3.7, Zone::RightLeg, true},
		{Hips, {-4.6, -15.5, 90.1}, R(Thigh), {-10.1, 9.1, 81.7}, 3.2, Zone::RightLeg, true},
		{R(Thigh), {-4.8, 9.2, 90.2}, R(Thigh), {-4.7, 9.6, 79.9}, 7.9, Zone::RightLeg, true},
		{R(Thigh), {-3, 14.5, 86.8}, R(Thigh), {-5.2, 11.2, 67.4}, 5.2, Zone::RightLeg, true},
		{R(Thigh), {4.5, 6.2, 55.4}, R(Shin), {1.9, 8.4, 27.5}, 4.3, Zone::RightLeg, true},
		{R(Knee), {2.7, 9.3, 48.7}, R(Shin), {-3.1, 9, 33.2}, 6.5, Zone::RightLeg, true},
		{R(Shin), {-1.5, 9.6, 35.8}, R(Shin), {-3.4, 10.2, 16}, 7.4, Zone::RightLeg, true},
		{R(Shin), {1.9, 9.6, 23.4}, R(Foot), {-2.2, 9.5, 6.7}, 5.3, Zone::RightLeg, true},
		{R(Foot), {-5.7, 8.1, 2.5}, RightToes, {10.3, 8.6, 3.4}, 3.4, Zone::RightLeg, true},
		{R(Foot), {-6.4, 12.2, 1.8}, RightToes, {14.2, 15.1, 1.7}, 2.2, Zone::RightLeg, true},
		{RightToes, {11.7, 6.5, 2}, RightToes, {19.9, 9.6, 2.7}, 2.7, Zone::RightLeg, true},
		{RightToes, {7.4, 12.5, 4.1}, RightToes, {18.4, 12.8, 2.3}, 2.6, Zone::RightLeg, true},
		{R(Foot), {1.6, 10.1, 14.9}, R(Foot), {7.1, 10.4, 3.3}, 3.4, Zone::RightLeg, true},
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
