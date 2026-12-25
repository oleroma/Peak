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
		{Head, {-5, -0.1, 168.3}, Head, {-5, 0.1, 168.3}, 8.7, Zone::Head, false},
		{Head, {10.1, -3.7, 168.3}, Head, {10.1, 3.7, 168.3}, 3.3, Zone::Head, false},
		{Head, {-2.1, -0.1, 162.4}, Head, {-2.1, 0.1, 162.4}, 8.5, Zone::Head, false},
		{Head, {5.7, 0, 159.8}, Head, {5.7, 0, 159.8}, 7.2, Zone::Head, false},
		{Head, {-0.3, -0.5, 169.6}, Head, {-0.3, 0.5, 169.6}, 8.2, Zone::Head, false},
		{Head, {14.3, -2.8, 169.1}, Head, {14.3, 2.8, 169.1}, 2.4, Zone::Head, false},
		{Neck, {1.6, -2, 150.4}, Neck, {1.6, 2, 150.4}, 7.9, Zone::Neck, false},
		{Torso, {-5.1, -6.2, 142.9}, Torso, {-5.1, 6.2, 142.9}, 6.1, Zone::Thorax, false},
		{Torso, {6.3, -6.3, 141.5}, Torso, {6.3, 6.3, 141.5}, 11.9, Zone::Thorax, false},
		{Torso, {-4.3, -8.6, 124.1}, Torso, {-4.3, 8.6, 124.1}, 9.4, Zone::Thorax, false},
		{Torso, {9.7, -7.6, 134.1}, Torso, {9.7, 7.6, 134.1}, 11.4, Zone::Thorax, false},
		{Torso, {-5.3, -8.8, 130.2}, Torso, {-5.3, 8.8, 130.2}, 7.8, Zone::Thorax, false},
		{Torso, {11.4, -9.5, 125.2}, Torso, {11.4, 9.5, 125.2}, 9.6, Zone::Thorax, false},
		{Torso, {-4.8, -11.1, 118}, Torso, {-4.8, 11.1, 118}, 8.8, Zone::Thorax, false},
		{Torso, {-4.2, -9.6, 111.5}, Torso, {-4.2, 9.6, 111.5}, 9.6, Zone::Abdomen, false},
		{Torso, {8.2, -10.1, 112.2}, Torso, {8.2, 10.1, 112.2}, 14.1, Zone::Abdomen, false},
		{Belly, {3, -4.1, 106.3}, Belly, {3, 4.1, 106.3}, 15.4, Zone::Abdomen, false},
		{Belly, {-0.4, -10, 115.5}, Belly, {-0.4, 10, 115.5}, 11.9, Zone::Abdomen, false},
		{Hips, {-1.9, -10.8, 97.5}, Hips, {-1.9, 10.8, 97.5}, 11.6, Zone::Pelvis, false},
		{RightClavicle, {-5.7, 5.7, 137.3}, RightClavicle, {0.7, 15, 142.7}, 8.1, Zone::Thorax, true},
		{Torso, {1, 11.4, 145.4}, R(UpperArm), {-1.5, 22, 140}, 6.4, Zone::Thorax, true},
		{R(UpperArm), {4.9, 14, 141.2}, R(UpperArmTwist), {0, 31.5, 127.4}, 7.5, Zone::RightArm, true},
		{R(UpperArmTwist), {0.7, 27.1, 139.5}, R(Elbow), {-4.4, 35.9, 122.3}, 4.9, Zone::RightArm, true},
		{R(Elbow), {-0.7, 39.4, 119.4}, R(Forearm), {5.6, 37.3, 116.7}, 4.3, Zone::RightArm, true},
		{R(Forearm), {3.1, 39.9, 120.8}, R(ForearmTwist), {14.8, 47.8, 111.3}, 5.1, Zone::RightArm, true},
		{R(ForearmTwist), {1.1, 41.4, 117.5}, R(Hand), {20.2, 50.2, 107.7}, 3.9, Zone::RightArm, true},
		{R(Hand), {18.5, 48.9, 110.1}, R(Hand), {22.2, 52.9, 105.7}, 3.5, Zone::RightArm, true},
		{R(Index1), {26.3, 52.2, 105.2}, R(Index2), {30.4, 53.3, 104.4}, 1.7, Zone::RightArm, true},
		{R(Index2), {31.9, 53.9, 103.7}, R(Index3), {34.4, 53.4, 101.3}, 1.1, Zone::RightArm, true},
		{R(Pinky1), {26.1, 54.4, 102.9}, R(Pinky2), {23.9, 54.6, 101.6}, 2.3, Zone::RightArm, true},
		{R(Ring2), {29.5, 56.1, 99.8}, R(Ring3), {26.4, 55.1, 98.9}, 2.4, Zone::RightArm, true},
		{R(Thumb1), {23.9, 51.5, 108.2}, R(Thumb2), {27.8, 47.3, 107.2}, 1.4, Zone::RightArm, true},
		{R(Thumb2), {23.9, 49.3, 110.5}, R(Thumb3), {30.6, 46.3, 105.4}, 1.0, Zone::RightArm, true},
		{Hips, {0.5, -10.3, 94.9}, R(Thigh), {-0.9, 9.1, 81.6}, 10.9, Zone::RightLeg, true},
		{R(Thigh), {-4.1, 9.4, 82.1}, R(Thigh), {2.7, 9.9, 62}, 8.9, Zone::RightLeg, true},
		{R(Thigh), {-2.3, 10.8, 67}, R(Knee), {2.6, 9.5, 51.2}, 7.4, Zone::RightLeg, true},
		{R(Knee), {4.5, 9, 48}, R(Knee), {7.6, 10.3, 51.1}, 4.8, Zone::RightLeg, true},
		{Belly, {-3, -3.7, 95.5}, R(Thigh), {5.7, 12, 76.2}, 6.4, Zone::RightLeg, true},
		{R(Thigh), {4.9, 6.4, 72.2}, R(Thigh), {-0.1, 15.4, 68.3}, 5.8, Zone::RightLeg, true},
		{R(Thigh), {-5.3, 9.4, 90.5}, R(Thigh), {-3.7, 10.8, 71}, 7.4, Zone::RightLeg, true},
		{R(Thigh), {3.8, 9.7, 91.3}, R(Thigh), {4.7, 15.6, 66.1}, 6.0, Zone::RightLeg, true},
		{R(Thigh), {3.9, 14.4, 59.9}, R(Shin), {3.3, 9.3, 47.4}, 6.1, Zone::RightLeg, true},
		{R(Knee), {0.5, 8.9, 51.2}, R(Shin), {-0.4, 9.6, 26.6}, 6.5, Zone::RightLeg, true},
		{R(Shin), {-2.1, 9.5, 36.2}, R(Shin), {-3.7, 10.2, 15.6}, 7.2, Zone::RightLeg, true},
		{R(Shin), {1.8, 9.8, 23.1}, R(Foot), {-2.1, 9.6, 7}, 5.4, Zone::RightLeg, true},
		{R(Foot), {-5.6, 8.3, 2.9}, RightToes, {11.4, 9, 3.2}, 3.7, Zone::RightLeg, true},
		{R(Foot), {-6, 11.7, 2.3}, RightToes, {10.5, 13.9, 2.6}, 3.0, Zone::RightLeg, true},
		{RightToes, {11.2, 6.5, 2.2}, RightToes, {19.7, 8.9, 2.6}, 2.6, Zone::RightLeg, true},
		{RightToes, {12.6, 14.6, 1.9}, RightToes, {19.8, 11.3, 2.6}, 2.7, Zone::RightLeg, true},
		{R(Foot), {1.7, 9.7, 13.8}, R(Foot), {5.3, 10.6, 5.6}, 3.9, Zone::RightLeg, true},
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
		{Head, {0.9, 0, 169}, Head, {0.9, 0, 169}, 12.3, Zone::Head, false},
		{Head, {6.8, -0.5, 170.6}, Head, {6.8, 0.5, 170.6}, 9.8, Zone::Head, false},
		{Head, {6.2, -0.2, 163.9}, Head, {6.2, 0.2, 163.9}, 7.8, Zone::Head, false},
		{Head, {2.4, 0, 157.2}, Head, {2.4, 0, 157.2}, 8.8, Zone::Head, false},
		{Head, {4.2, -2.1, 172.2}, Head, {4.2, 2.1, 172.2}, 8.9, Zone::Head, false},
		{Head, {3.4, -8, 165.5}, Head, {3.4, 8, 165.5}, 4.9, Zone::Head, false},
		{Neck, {2.5, -1.8, 149.6}, Neck, {2.5, 1.8, 149.6}, 8.8, Zone::Neck, false},
		{Torso, {6.8, -10.3, 145.5}, Torso, {6.8, 10.3, 145.5}, 7.7, Zone::Neck, false},
		{Torso, {-2.7, -9.4, 136.3}, Torso, {-2.7, 9.4, 136.3}, 7.4, Zone::Thorax, false},
		{Torso, {8.4, -6.4, 137.5}, Torso, {8.4, 6.4, 137.5}, 12.2, Zone::Thorax, false},
		{Torso, {-3.6, -7.8, 131.1}, Torso, {-3.6, 7.8, 131.1}, 8.2, Zone::Thorax, false},
		{Torso, {11.7, -5.1, 122.2}, Torso, {11.7, 5.1, 122.2}, 12.8, Zone::Thorax, false},
		{Torso, {-10.6, -7.9, 123.1}, Torso, {-10.6, 7.9, 123.1}, 6.2, Zone::Thorax, false},
		{Torso, {6.7, -12.7, 122.6}, Torso, {6.7, 12.7, 122.6}, 10.5, Zone::Thorax, false},
		{Torso, {-7.8, -2.9, 118.2}, Torso, {-7.8, 2.9, 118.2}, 11.8, Zone::Thorax, false},
		{Torso, {5.4, -14.3, 115.7}, Torso, {5.4, 14.3, 115.7}, 9.0, Zone::Thorax, false},
		{Torso, {-8.7, -6.5, 112.7}, Torso, {-8.7, 6.5, 112.7}, 8.4, Zone::Abdomen, false},
		{Torso, {11.2, -5, 116.6}, Torso, {11.2, 5, 116.6}, 12.3, Zone::Abdomen, false},
		{Belly, {-3.6, -6.2, 103.6}, Belly, {-3.6, 6.2, 103.6}, 12.0, Zone::Abdomen, false},
		{Belly, {4.4, -13.8, 112.3}, Belly, {4.4, 13.8, 112.3}, 9.0, Zone::Abdomen, false},
		{Belly, {-8.6, -4.4, 100.7}, Belly, {-8.6, 4.4, 100.7}, 9.1, Zone::Abdomen, false},
		{Belly, {7, -1.4, 103.3}, Belly, {7, 1.4, 103.3}, 7.6, Zone::Abdomen, false},
		{Hips, {5.4, 0, 91.1}, Hips, {5.4, 0, 91.1}, 8.5, Zone::Pelvis, false},
		{RightClavicle, {-0.8, 10, 149.6}, RightClavicle, {0.1, 16.9, 144.2}, 6.9, Zone::Thorax, true},
		{Torso, {-3.6, 8.7, 142.5}, R(UpperArm), {-0.2, 25.8, 136.2}, 6.0, Zone::Thorax, true},
		{R(UpperArm), {1.5, 18.3, 141.4}, R(UpperArmTwist), {-0.2, 30.2, 128.2}, 7.9, Zone::RightArm, true},
		{R(UpperArmTwist), {-2.6, 19.9, 133.8}, R(Elbow), {-2.1, 35.6, 122}, 5.1, Zone::RightArm, true},
		{R(Elbow), {0.1, 38.1, 123.7}, R(Forearm), {4.2, 42.7, 119.3}, 4.8, Zone::RightArm, true},
		{R(Forearm), {-1.6, 37.3, 121.4}, R(ForearmTwist), {11.8, 46.6, 113.3}, 5.5, Zone::RightArm, true},
		{R(ForearmTwist), {15.2, 48.5, 112.6}, R(Hand), {19.1, 50.5, 109.8}, 4.7, Zone::RightArm, true},
		{R(Hand), {14, 51.6, 109.4}, R(Hand), {26.4, 53.2, 104.7}, 3.2, Zone::RightArm, true},
		{R(Index2), {29.9, 53.2, 105.2}, R(Index3), {34.2, 53.7, 101.6}, 1.1, Zone::RightArm, true},
		{R(Middle2), {29.4, 55.8, 101.7}, R(Middle3), {32, 56, 98.7}, 1.1, Zone::RightArm, true},
		{R(Pinky1), {25.4, 50.6, 101.2}, R(Pinky2), {23.7, 54.3, 101.2}, 2.4, Zone::RightArm, true},
		{R(Ring2), {25.6, 55.2, 99.3}, R(Ring3), {28.4, 56, 98.6}, 2.3, Zone::RightArm, true},
		{R(Thumb1), {25.9, 48.6, 107.3}, R(Thumb2), {24, 48.3, 111.2}, 1.3, Zone::RightArm, true},
		{R(Thumb2), {22.9, 48.5, 110.8}, R(Thumb3), {30.6, 46.4, 105.5}, 1.1, Zone::RightArm, true},
		{Hips, {-1.8, 5.1, 95.8}, R(Thigh), {-2.9, 7.5, 79.9}, 11.3, Zone::RightLeg, true},
		{R(Thigh), {-3.6, 8.2, 71}, R(Thigh), {2, 8.8, 60.7}, 8.6, Zone::RightLeg, true},
		{R(Thigh), {-4.9, 10.6, 67.6}, R(Knee), {3.9, 6.6, 48.5}, 6.5, Zone::RightLeg, true},
		{R(Knee), {3.3, 6.8, 53.6}, R(Knee), {8.2, 8.1, 48.2}, 6.9, Zone::RightLeg, true},
		{Belly, {-8.9, 11, 99.2}, Hips, {-2.6, 11.3, 91.2}, 5.8, Zone::Pelvis, true},
		{Belly, {2.7, 10.2, 103.9}, R(Thigh), {4.9, 6.1, 92.9}, 6.6, Zone::RightLeg, true},
		{Hips, {-13.3, 7.1, 100.9}, R(Thigh), {-9.7, 11.6, 85.7}, 4.9, Zone::RightLeg, true},
		{R(Thigh), {1.8, 9.7, 86.5}, R(Thigh), {2.8, 9.1, 67}, 8.2, Zone::RightLeg, true},
		{R(Thigh), {-5.6, -1.7, 95.5}, R(Thigh), {-7.7, 11.4, 70.3}, 4.9, Zone::RightLeg, true},
		{R(Thigh), {-5.1, 10.9, 92}, R(Thigh), {-5.4, 10.9, 64.9}, 5.7, Zone::RightLeg, true},
		{R(Thigh), {4.5, 11.1, 52.5}, R(Shin), {-5.1, 8.9, 34.9}, 7.0, Zone::RightLeg, true},
		{R(Knee), {2.7, 9.2, 52.2}, R(Shin), {-3.4, 11.2, 25.9}, 8.1, Zone::RightLeg, true},
		{R(Shin), {-5.3, 11.6, 31.6}, R(Shin), {-5.8, 9.4, 13.7}, 6.2, Zone::RightLeg, true},
		{R(Shin), {1.7, 11.3, 17.6}, R(Foot), {-3.7, 8.9, 6.1}, 6.0, Zone::RightLeg, true},
		{R(Foot), {-6.3, 6.7, 2.8}, RightToes, {11.2, 9.2, 3.7}, 3.4, Zone::RightLeg, true},
		{R(Foot), {-4.4, 10.7, 3.4}, RightToes, {11.6, 14.2, 4.2}, 4.0, Zone::RightLeg, true},
		{RightToes, {14.1, 8.9, 2.8}, RightToes, {21.4, 13.5, 2.9}, 2.7, Zone::RightLeg, true},
		{RightToes, {10.8, 16.8, 3.1}, RightToes, {19.4, 15.9, 3.1}, 2.9, Zone::RightLeg, true},
		{R(Foot), {0.3, 7.8, 15.2}, R(Foot), {8.9, 13.2, 5}, 3.6, Zone::RightLeg, true},
	};
	return Parts;
}

inline const std::vector<OutlinePart>& CrewHeavy()
{
	static const std::vector<OutlinePart> Parts = {
		{Head, {-1.8, -2.2, 167.3}, Head, {-1.8, 2.2, 167.3}, 9.8, Zone::Head, false},
		{Head, {4.5, -0.8, 171.3}, Head, {4.5, 0.8, 171.3}, 9.0, Zone::Head, false},
		{Head, {-2.3, 0, 157.4}, Head, {-2.3, 0, 157.4}, 6.8, Zone::Head, false},
		{Head, {3.8, 0, 160.4}, Head, {3.8, 0, 160.4}, 8.5, Zone::Head, false},
		{Head, {-0.3, -1, 172}, Head, {-0.3, 1, 172}, 9.0, Zone::Head, false},
		{Head, {-0.8, -7.2, 172.3}, Head, {-0.8, 7.2, 172.3}, 5.3, Zone::Head, false},
		{Neck, {1.7, -2.1, 150.3}, Neck, {1.7, 2.1, 150.3}, 8.1, Zone::Neck, false},
		{Torso, {-4.4, -6, 140.9}, Torso, {-4.4, 6, 140.9}, 8.0, Zone::Thorax, false},
		{Torso, {7.9, -6.2, 140.3}, Torso, {7.9, 6.2, 140.3}, 12.1, Zone::Thorax, false},
		{Torso, {-4.6, -8.2, 132.9}, Torso, {-4.6, 8.2, 132.9}, 9.0, Zone::Thorax, false},
		{Torso, {11.4, -8.6, 132.3}, Torso, {11.4, 8.6, 132.3}, 10.9, Zone::Thorax, false},
		{Torso, {-5.1, -9.4, 125.5}, Torso, {-5.1, 9.4, 125.5}, 9.0, Zone::Thorax, false},
		{Torso, {11, -9.2, 125.5}, Torso, {11, 9.2, 125.5}, 10.9, Zone::Thorax, false},
		{Torso, {-5.5, -11.7, 117.9}, Torso, {-5.5, 11.7, 117.9}, 8.9, Zone::Thorax, false},
		{Torso, {0, -14.5, 115.3}, Torso, {0, 14.5, 115.3}, 9.1, Zone::Thorax, false},
		{Torso, {-4.4, -10.8, 112.1}, Torso, {-4.4, 10.8, 112.1}, 10.1, Zone::Abdomen, false},
		{Torso, {9.4, -11.1, 112.3}, Torso, {9.4, 11.1, 112.3}, 13.9, Zone::Abdomen, false},
		{Belly, {3, -5, 105.9}, Belly, {3, 5, 105.9}, 15.7, Zone::Abdomen, false},
		{RightClavicle, {-0.3, 11.4, 146.3}, RightClavicle, {3.3, 17.8, 139}, 8.2, Zone::Thorax, true},
		{Torso, {9.8, -6.5, 146.9}, R(UpperArm), {0.3, 25.9, 138.3}, 6.4, Zone::Thorax, true},
		{R(UpperArm), {0, 19.2, 140.6}, R(UpperArmTwist), {0.1, 29.4, 131}, 7.8, Zone::RightArm, true},
		{R(UpperArmTwist), {-2.3, 30.2, 127.4}, R(Elbow), {1.8, 38.3, 120.8}, 5.0, Zone::RightArm, true},
		{R(Elbow), {-0.4, 36.1, 122.7}, R(Forearm), {7, 40.5, 115.7}, 5.5, Zone::RightArm, true},
		{R(Forearm), {4.9, 40.9, 119.5}, R(ForearmTwist), {14.3, 47.8, 111.6}, 5.2, Zone::RightArm, true},
		{R(ForearmTwist), {17, 47.6, 110}, R(Hand), {20.7, 52.2, 106.3}, 3.3, Zone::RightArm, true},
		{R(Hand), {18.7, 48.6, 110}, R(Hand), {26.2, 53.3, 104.6}, 3.2, Zone::RightArm, true},
		{R(Index1), {28.8, 53.5, 105.7}, R(Index2), {34, 53.3, 101.5}, 1.1, Zone::RightArm, true},
		{R(Index2), {29.8, 53.2, 105.1}, R(Index3), {32.5, 53.5, 103.1}, 1.2, Zone::RightArm, true},
		{R(Middle1), {29.2, 55.7, 101.5}, R(Middle2), {31.6, 55.5, 98.9}, 1.3, Zone::RightArm, true},
		{R(Pinky1), {23.3, 55.6, 102.8}, R(Pinky2), {22.4, 53.5, 100.4}, 1.6, Zone::RightArm, true},
		{R(Ring2), {25.5, 55.3, 100.1}, R(Ring3), {28.1, 55.9, 98.5}, 2.3, Zone::RightArm, true},
		{R(Thumb2), {24.2, 48.8, 110}, R(Thumb3), {30.4, 46.2, 105.5}, 1.2, Zone::RightArm, true},
		{Hips, {-6.3, 5.3, 98.6}, R(Thigh), {1.5, 9.5, 76.1}, 10.2, Zone::RightLeg, true},
		{R(Thigh), {-0.3, 10.8, 69.6}, R(Thigh), {1.8, 10.9, 61.9}, 9.8, Zone::RightLeg, true},
		{R(Thigh), {5.1, 9.8, 67.4}, R(Knee), {1.8, 9.4, 50.7}, 6.8, Zone::RightLeg, true},
		{R(Knee), {3.4, 7.8, 47.7}, R(Knee), {0.5, 9, 46.5}, 4.6, Zone::RightLeg, true},
		{Belly, {2.9, 18.4, 99.2}, Hips, {-1.7, 13.9, 90.7}, 5.2, Zone::Pelvis, true},
		{Belly, {6.5, -8.8, 90.9}, R(Thigh), {-5.2, 6.6, 79.9}, 6.8, Zone::RightLeg, true},
		{Hips, {-6, 14.9, 98.8}, R(Thigh), {-6.9, 9.1, 81.2}, 6.3, Zone::RightLeg, true},
		{R(Thigh), {4.9, 12.9, 89.1}, R(Thigh), {-3.7, 14.1, 83.1}, 5.4, Zone::RightLeg, true},
		{R(Thigh), {-5.3, 9.1, 90.9}, R(Thigh), {-3.9, 10.7, 70.9}, 7.2, Zone::RightLeg, true},
		{R(Thigh), {6.7, 12, 78.8}, R(Thigh), {4.4, 16.7, 66.6}, 5.2, Zone::RightLeg, true},
		{R(Thigh), {3.4, 15.5, 56.4}, R(Shin), {-0.1, 6.7, 42.7}, 4.2, Zone::RightLeg, true},
		{R(Knee), {1, 9.8, 51.5}, R(Shin), {0.5, 8.6, 21}, 5.9, Zone::RightLeg, true},
		{R(Shin), {-1.8, 9.5, 36.4}, R(Shin), {-3.7, 10.1, 15.7}, 7.3, Zone::RightLeg, true},
		{R(Shin), {1.4, 10.8, 21.4}, R(Foot), {-2.2, 9.5, 6.8}, 5.3, Zone::RightLeg, true},
		{R(Foot), {-5.6, 8.2, 2.8}, RightToes, {11.8, 8.9, 3.2}, 3.6, Zone::RightLeg, true},
		{R(Foot), {-5.9, 11.7, 2.4}, RightToes, {10.9, 13.7, 2.6}, 3.0, Zone::RightLeg, true},
		{RightToes, {11.2, 6.7, 2.1}, RightToes, {19.9, 9.5, 2.6}, 2.7, Zone::RightLeg, true},
		{RightToes, {11.5, 14.9, 1.9}, RightToes, {18.9, 12.6, 2.4}, 2.5, Zone::RightLeg, true},
		{R(Foot), {2, 9.9, 13.1}, R(Foot), {6.3, 10.6, 3.8}, 3.9, Zone::RightLeg, true},
	};
	return Parts;
}

inline const std::vector<OutlinePart>& CrewBrown()
{
	static const std::vector<OutlinePart> Parts = {
		{Head, {-4.3, 0, 168}, Head, {-4.3, 0, 168}, 9.0, Zone::Head, false},
		{Head, {12.2, -2.4, 168.7}, Head, {12.2, 2.4, 168.7}, 3.6, Zone::Head, false},
		{Head, {-1.8, 0, 162}, Head, {-1.8, 0, 162}, 8.4, Zone::Head, false},
		{Head, {6.8, -0.1, 157.1}, Head, {6.8, 0.1, 157.1}, 5.0, Zone::Head, false},
		{Head, {0, -0.1, 169.2}, Head, {0, 0.1, 169.2}, 8.6, Zone::Head, false},
		{Head, {5.5, 0, 161.8}, Head, {5.5, 0, 161.8}, 6.8, Zone::Head, false},
		{Neck, {2.3, -3.7, 149.9}, Neck, {2.3, 3.7, 149.9}, 6.7, Zone::Neck, false},
		{Torso, {-1.3, -2.3, 151.4}, Torso, {-1.3, 2.3, 151.4}, 5.1, Zone::Neck, false},
		{Torso, {-7.4, -7.9, 137.4}, Torso, {-7.4, 7.9, 137.4}, 4.4, Zone::Thorax, false},
		{Torso, {5, -6.5, 141.8}, Torso, {5, 6.5, 141.8}, 11.8, Zone::Thorax, false},
		{Torso, {-5, -8.2, 131.9}, Torso, {-5, 8.2, 131.9}, 7.5, Zone::Thorax, false},
		{Torso, {8.8, -7.2, 134.8}, Torso, {8.8, 7.2, 134.8}, 11.5, Zone::Thorax, false},
		{Torso, {-6, -9.3, 126.7}, Torso, {-6, 9.3, 126.7}, 6.8, Zone::Thorax, false},
		{Torso, {9.2, -7.5, 126.7}, Torso, {9.2, 7.5, 126.7}, 11.2, Zone::Thorax, false},
		{Torso, {-4.9, -9.4, 120.2}, Torso, {-4.9, 9.4, 120.2}, 8.4, Zone::Thorax, false},
		{Torso, {-5.3, -12, 117.4}, Torso, {-5.3, 12, 117.4}, 7.1, Zone::Thorax, false},
		{Torso, {-3, -9.5, 112.4}, Torso, {-3, 9.5, 112.4}, 10.2, Zone::Abdomen, false},
		{Torso, {7.3, -8.8, 112.5}, Torso, {7.3, 8.8, 112.5}, 14.5, Zone::Abdomen, false},
		{Belly, {7.8, -4.6, 103.8}, Belly, {7.8, 4.6, 103.8}, 9.2, Zone::Abdomen, false},
		{Belly, {-1.1, -4.6, 110.1}, Belly, {-1.1, 4.6, 110.1}, 12.0, Zone::Abdomen, false},
		{Hips, {3.6, -0.6, 93.4}, Hips, {3.6, 0.6, 93.4}, 10.7, Zone::Pelvis, false},
		{RightClavicle, {-3.8, 4.4, 142.8}, RightClavicle, {0.2, 15.2, 142.4}, 7.8, Zone::Thorax, true},
		{Torso, {1.7, 11.3, 145.8}, R(UpperArm), {-1.3, 23.6, 139.7}, 6.2, Zone::Thorax, true},
		{R(UpperArm), {5.1, 14.3, 140.1}, R(UpperArmTwist), {0.2, 27.5, 132.9}, 8.4, Zone::RightArm, true},
		{R(UpperArmTwist), {-1.6, 32, 127.2}, R(Elbow), {1.5, 37.9, 120}, 6.3, Zone::RightArm, true},
		{R(Elbow), {-3.1, 35.9, 122.6}, R(Forearm), {7.6, 41.6, 115.8}, 5.8, Zone::RightArm, true},
		{R(Forearm), {3.6, 39.8, 121}, R(ForearmTwist), {15.6, 48.4, 110.9}, 4.9, Zone::RightArm, true},
		{R(ForearmTwist), {4.5, 43.8, 117.9}, R(Hand), {18.8, 50.9, 107.8}, 3.7, Zone::RightArm, true},
		{R(Hand), {18.3, 48.4, 110.9}, R(Hand), {27.1, 53.5, 104.6}, 2.7, Zone::RightArm, true},
		{R(Index1), {29.6, 53.5, 105.7}, R(Index2), {30.8, 52.9, 104}, 1.1, Zone::RightArm, true},
		{R(Index2), {31.2, 53.9, 104.3}, R(Index3), {34.3, 53.4, 101.4}, 1.1, Zone::RightArm, true},
		{R(Middle2), {27.7, 55.9, 97.5}, R(Middle3), {32.2, 55.8, 98.7}, 1.1, Zone::RightArm, true},
		{R(Pinky1), {22.7, 53.2, 101.9}, R(Pinky2), {23.5, 54.7, 101.6}, 2.1, Zone::RightArm, true},
		{R(Ring2), {29.3, 56.5, 101.3}, R(Ring3), {25.8, 55.6, 98.6}, 1.6, Zone::RightArm, true},
		{R(Thumb1), {20.3, 49.6, 104.1}, R(Thumb2), {25.5, 48.4, 107.9}, 2.0, Zone::RightArm, true},
		{R(Thumb2), {24.2, 47.9, 110.5}, R(Thumb3), {30.6, 46.4, 105.4}, 1.0, Zone::RightArm, true},
		{Hips, {-2.6, 9.7, 97.6}, R(Thigh), {-2, 7.7, 83}, 10.8, Zone::RightLeg, true},
		{R(Thigh), {0.9, 9.6, 79.8}, R(Thigh), {1.5, 10.9, 63.3}, 10.0, Zone::RightLeg, true},
		{R(Thigh), {3.9, 8.5, 62.4}, R(Knee), {3, 9.2, 49.2}, 6.8, Zone::RightLeg, true},
		{R(Knee), {2.9, 11.6, 51.8}, R(Knee), {6.7, 10, 50.9}, 5.4, Zone::RightLeg, true},
		{Belly, {4.5, 13.9, 110.2}, Hips, {1, 12.9, 90.8}, 6.5, Zone::Pelvis, true},
		{Belly, {-7.5, -7.1, 95.1}, R(Thigh), {3.7, 14.5, 67.7}, 7.5, Zone::RightLeg, true},
		{R(Thigh), {0.2, 13.7, 91.3}, R(Thigh), {6.4, 12.2, 75.6}, 5.7, Zone::RightLeg, true},
		{R(Thigh), {-6.2, 9.2, 86.3}, R(Thigh), {-3.3, 11, 68.7}, 7.1, Zone::RightLeg, true},
		{R(Thigh), {-7.3, 10, 92.8}, R(Thigh), {1.9, 15.3, 56.1}, 4.6, Zone::RightLeg, true},
		{R(Thigh), {6.3, 15.3, 60}, R(Shin), {4.5, 10.4, 45.2}, 4.2, Zone::RightLeg, true},
		{R(Knee), {0.3, 8.9, 50.9}, R(Shin), {-0.3, 9.1, 27.5}, 6.3, Zone::RightLeg, true},
		{R(Shin), {-1.9, 9.6, 36.2}, R(Shin), {-3.6, 10.2, 15.5}, 7.3, Zone::RightLeg, true},
		{R(Shin), {1.9, 9.8, 23.4}, R(Foot), {-2.3, 9.6, 6.6}, 5.3, Zone::RightLeg, true},
		{R(Foot), {-6.1, 8.3, 2.7}, RightToes, {12.1, 8.3, 2.9}, 3.4, Zone::RightLeg, true},
		{R(Foot), {-6.3, 11.7, 2.3}, RightToes, {12.5, 14.6, 1.9}, 2.7, Zone::RightLeg, true},
		{RightToes, {12.8, 6.4, 2.2}, RightToes, {20.2, 10.1, 2.6}, 2.6, Zone::RightLeg, true},
		{RightToes, {8.2, 8.4, 4.7}, RightToes, {17.6, 13.7, 2.1}, 2.4, Zone::RightLeg, true},
		{R(Foot), {1.9, 9.9, 13.1}, R(Foot), {5.6, 10.7, 5.1}, 3.9, Zone::RightLeg, true},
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
