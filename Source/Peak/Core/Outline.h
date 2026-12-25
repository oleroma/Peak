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
		{Head, {-4.7, 0, 168.2}, Head, {-4.7, 0, 168.2}, 8.9, Zone::Head, false},
		{Head, {11.1, -2.2, 168.4}, Head, {11.1, 2.2, 168.4}, 4.1, Zone::Head, false},
		{Head, {-0.6, 0, 161.8}, Head, {-0.6, 0, 161.8}, 9.4, Zone::Head, false},
		{Head, {0, -0.9, 170.4}, Head, {0, 0.9, 170.4}, 7.4, Zone::Head, false},
		{Head, {5.2, 0, 159.4}, Head, {5.2, 0, 159.4}, 7.5, Zone::Head, false},
		{Neck, {2.4, -0.6, 149}, Neck, {2.4, 0.6, 149}, 9.7, Zone::Neck, false},
		{Torso, {-7, -3.7, 143.3}, Torso, {-7, 3.7, 143.3}, 4.3, Zone::Neck, false},
		{Torso, {1.4, -12.6, 144.1}, Torso, {1.4, 12.6, 144.1}, 7.9, Zone::Thorax, false},
		{Torso, {6.5, -5, 138.3}, Torso, {6.5, 5, 138.3}, 13.5, Zone::Thorax, false},
		{Torso, {-3.2, -7.7, 134.2}, Torso, {-3.2, 7.7, 134.2}, 9.4, Zone::Thorax, false},
		{Torso, {8.9, -6.9, 127.7}, Torso, {8.9, 6.9, 127.7}, 12.9, Zone::Thorax, false},
		{Torso, {-5.3, -9.6, 129.9}, Torso, {-5.3, 9.6, 129.9}, 7.7, Zone::Thorax, false},
		{Torso, {-3.9, -8.5, 124.2}, Torso, {-3.9, 8.5, 124.2}, 9.8, Zone::Thorax, false},
		{Torso, {-4.1, -10.7, 117.5}, Torso, {-4.1, 10.7, 117.5}, 9.6, Zone::Thorax, false},
		{Torso, {9.1, -11.4, 113}, Torso, {9.1, 11.4, 113}, 13.0, Zone::Thorax, false},
		{Torso, {-2.7, -11.9, 113.4}, Torso, {-2.7, 11.9, 113.4}, 9.4, Zone::Abdomen, false},
		{Torso, {-5.6, -9.4, 111.1}, Torso, {-5.6, 9.4, 111.1}, 8.3, Zone::Abdomen, false},
		{Torso, {6.2, -12.7, 107.4}, Torso, {6.2, 12.7, 107.4}, 11.3, Zone::Abdomen, false},
		{Torso, {-5.3, -5.9, 102.1}, Torso, {-5.3, 5.9, 102.1}, 5.8, Zone::Abdomen, false},
		{Hips, {-3.6, -10.9, 97.2}, Hips, {-3.6, 10.9, 97.2}, 10.7, Zone::Pelvis, false},
		{Torso, {-5.2, 7.2, 139.1}, R(UpperArm), {2.9, 14.2, 138.4}, 6.7, Zone::Thorax, true},
		{R(UpperArm), {0, 21.1, 138.6}, R(UpperArmTwist), {-0.1, 27.5, 133.1}, 8.4, Zone::RightArm, true},
		{R(UpperArmTwist), {2.1, 25.6, 139.2}, R(Elbow), {-3, 35.5, 122.4}, 6.0, Zone::RightArm, true},
		{R(Elbow), {-2.3, 29.2, 124.6}, R(Forearm), {10.8, 40.5, 114}, 2.9, Zone::RightArm, true},
		{R(Forearm), {-1, 38.4, 122}, R(ForearmTwist), {13.4, 46.8, 112.2}, 5.3, Zone::RightArm, true},
		{R(ForearmTwist), {12.8, 46.4, 114.1}, R(Hand), {17.7, 49.6, 109.6}, 4.4, Zone::RightArm, true},
		{R(Hand), {19.4, 51.4, 107.3}, R(Hand), {26.2, 53.4, 104.2}, 3.4, Zone::RightArm, true},
		{R(Index2), {31, 53.6, 104.7}, R(Index3), {34.2, 53.4, 101.5}, 1.2, Zone::RightArm, true},
		{R(Middle2), {29.9, 52.5, 104}, R(Middle3), {31.9, 55.9, 98.8}, 1.1, Zone::RightArm, true},
		{R(Ring2), {23.8, 54.7, 100.4}, R(Ring3), {28.1, 56.5, 98.1}, 1.9, Zone::RightArm, true},
		{R(Thumb1), {22.7, 49.8, 110}, R(Thumb2), {26.5, 48.3, 107.7}, 1.6, Zone::RightArm, true},
		{R(Thumb2), {24.3, 48.3, 110.4}, R(Thumb3), {30.6, 46.2, 105.4}, 1.0, Zone::RightArm, true},
		{Hips, {3.6, -6.1, 93.2}, R(Thigh), {-2.2, 9.4, 80.2}, 10.0, Zone::RightLeg, true},
		{R(Thigh), {-2.8, 8.8, 88.9}, R(Thigh), {1.8, 11, 63.1}, 10.0, Zone::RightLeg, true},
		{R(Thigh), {2.7, 13.2, 58.3}, R(Knee), {4.6, 9.4, 50.7}, 6.9, Zone::RightLeg, true},
		{R(Knee), {-8.5, 10.6, 63.7}, R(Knee), {1.5, 10.6, 47.7}, 4.4, Zone::RightLeg, true},
		{Torso, {3.7, 10.9, 96.2}, Hips, {3.8, 12.1, 91.1}, 7.1, Zone::Pelvis, true},
		{Torso, {20.2, 5, 117.6}, R(Thigh), {0.1, 6.9, 88.1}, 5.2, Zone::RightLeg, true},
		{R(Thigh), {4.5, 6.2, 93.1}, R(Thigh), {4.1, 14.6, 66.6}, 7.1, Zone::RightLeg, true},
		{R(Thigh), {-9.4, 9.2, 83.8}, R(Thigh), {-6.6, 11.3, 68}, 4.1, Zone::RightLeg, true},
		{R(Thigh), {3.5, 4.4, 58.9}, R(Shin), {-3.6, 6.7, 47.5}, 3.2, Zone::RightLeg, true},
		{R(Knee), {2.7, 9.4, 48.5}, R(Shin), {-3.3, 8.8, 34.7}, 6.5, Zone::RightLeg, true},
		{R(Shin), {-1.3, 9.7, 34.7}, R(Shin), {-3.3, 10.1, 16}, 7.5, Zone::RightLeg, true},
		{R(Shin), {1.6, 9.4, 25.7}, R(Foot), {1.4, 10, 8.9}, 5.1, Zone::RightLeg, true},
		{R(Foot), {-5.9, 8.1, 2.4}, R(Foot), {14.7, 7.5, 3.2}, 3.1, Zone::RightLeg, true},
		{R(Foot), {-5.2, 11.1, 2.9}, R(Foot), {10.6, 13, 3.2}, 3.7, Zone::RightLeg, true},
		{R(Foot), {14.2, 15, 2.7}, R(Foot), {17.7, 9.8, 3.7}, 2.6, Zone::RightLeg, true},
		{R(Foot), {-3.7, 8.8, 7.5}, R(Foot), {4.8, 10.2, 7.3}, 3.9, Zone::RightLeg, true},
	};
	return Parts;
}

inline const std::vector<OutlinePart>& CrewDark()
{
	static const std::vector<OutlinePart> Parts = {
		{Head, {0.1, 0, 162.2}, Head, {0.1, 0, 162.2}, 11.3, Zone::Head, false},
		{Head, {3.8, -0.5, 170.9}, Head, {3.8, 0.5, 170.9}, 9.8, Zone::Head, false},
		{Head, {-1.7, -3, 169.6}, Head, {-1.7, 3, 169.6}, 9.3, Zone::Head, false},
		{Head, {0.1, -0.7, 171.6}, Head, {0.1, 0.7, 171.6}, 9.6, Zone::Head, false},
		{Neck, {-2.4, -7.1, 149.8}, Neck, {-2.4, 7.1, 149.8}, 10.4, Zone::Neck, false},
		{Torso, {-8.8, -9.2, 143.6}, Torso, {-8.8, 9.2, 143.6}, 6.9, Zone::Neck, false},
		{Torso, {-1.7, -11.2, 138.1}, Torso, {-1.7, 11.2, 138.1}, 10.0, Zone::Thorax, false},
		{Torso, {4.6, -8.2, 145.5}, Torso, {4.6, 8.2, 145.5}, 13.7, Zone::Thorax, false},
		{Torso, {-7.9, -7.4, 136.9}, Torso, {-7.9, 7.4, 136.9}, 9.5, Zone::Thorax, false},
		{Torso, {9.6, -8.1, 134.6}, Torso, {9.6, 8.1, 134.6}, 9.2, Zone::Thorax, false},
		{Torso, {-3.7, -7, 130.7}, Torso, {-3.7, 7, 130.7}, 10.4, Zone::Thorax, false},
		{Torso, {8.3, -5.4, 122.4}, Torso, {8.3, 5.4, 122.4}, 10.2, Zone::Thorax, false},
		{Torso, {-15.8, -2.1, 111.2}, Torso, {-15.8, 2.1, 111.2}, 13.0, Zone::Thorax, false},
		{Torso, {4.5, -2.5, 114.1}, Torso, {4.5, 2.5, 114.1}, 13.7, Zone::Thorax, false},
		{Torso, {-7.8, -12.3, 117.7}, Torso, {-7.8, 12.3, 117.7}, 8.4, Zone::Abdomen, false},
		{Torso, {-8.2, -12.1, 112.1}, Torso, {-8.2, 12.1, 112.1}, 8.2, Zone::Abdomen, false},
		{Torso, {-11.9, -11.2, 106.7}, Torso, {-11.9, 11.2, 106.7}, 7.7, Zone::Abdomen, false},
		{Torso, {9.4, -4.3, 105.3}, Torso, {9.4, 4.3, 105.3}, 10.4, Zone::Abdomen, false},
		{Torso, {-11.4, -5.4, 96.3}, Torso, {-11.4, 5.4, 96.3}, 4.6, Zone::Abdomen, false},
		{Hips, {-7.2, -8.1, 95.5}, Hips, {-7.2, 8.1, 95.5}, 8.0, Zone::Pelvis, false},
		{Hips, {5.1, -6.7, 103.6}, Hips, {5.1, 6.7, 103.6}, 12.5, Zone::Pelvis, false},
		{Hips, {-21.7, -4, 111.8}, Hips, {-21.7, 4, 111.8}, 6.3, Zone::Pelvis, false},
		{Torso, {-1.3, 15, 147.7}, R(UpperArm), {-0.6, 25.2, 139.6}, 7.8, Zone::Thorax, true},
		{R(UpperArm), {0.4, 19.7, 139.9}, R(UpperArmTwist), {-1.9, 23.4, 132.5}, 8.8, Zone::RightArm, true},
		{R(UpperArmTwist), {-2.6, 30, 132}, R(Elbow), {-1.2, 32.4, 124.5}, 6.9, Zone::RightArm, true},
		{R(Elbow), {0.7, 39.1, 121.4}, R(Forearm), {4.1, 41.4, 115.2}, 6.4, Zone::RightArm, true},
		{R(Forearm), {0.7, 38.9, 125.2}, R(ForearmTwist), {8.6, 47.2, 113}, 4.9, Zone::RightArm, true},
		{R(ForearmTwist), {13.4, 46.7, 112.9}, R(Hand), {19, 49.6, 110.3}, 3.6, Zone::RightArm, true},
		{R(Hand), {13, 51.2, 110.6}, R(Hand), {24.9, 53.1, 106.8}, 3.0, Zone::RightArm, true},
		{R(Index1), {29.1, 53.4, 105.8}, R(Index2), {26.4, 50, 104.1}, 1.5, Zone::RightArm, true},
		{R(Index2), {31, 53.6, 104.9}, R(Index3), {33.7, 53.6, 102}, 1.2, Zone::RightArm, true},
		{R(Middle1), {21.9, 53.7, 102.7}, R(Middle2), {29.1, 55.5, 98.4}, 2.2, Zone::RightArm, true},
		{R(Middle2), {27.2, 53.8, 101.9}, R(Middle3), {29.5, 54.4, 100.1}, 2.3, Zone::RightArm, true},
		{R(Pinky1), {22.3, 55.9, 102.9}, R(Pinky2), {24.3, 57.5, 99.9}, 1.1, Zone::RightArm, true},
		{R(Ring2), {30.9, 56.7, 99}, R(Ring3), {28, 55.9, 100.7}, 1.7, Zone::RightArm, true},
		{R(Thumb1), {23.7, 51.8, 106.2}, R(Thumb2), {25.4, 48.7, 108.3}, 1.9, Zone::RightArm, true},
		{R(Thumb2), {23.9, 48.5, 110.1}, R(Thumb3), {30.7, 46, 106.3}, 1.2, Zone::RightArm, true},
		{Hips, {-5.9, 3.6, 97.8}, R(Thigh), {0.5, 10.4, 83}, 10.8, Zone::RightLeg, true},
		{R(Thigh), {1.4, 8.3, 80.8}, R(Thigh), {2, 9.6, 57.6}, 8.8, Zone::RightLeg, true},
		{R(Thigh), {6.3, 8.9, 70}, R(Knee), {3.8, 9.7, 51.7}, 7.1, Zone::RightLeg, true},
		{Torso, {0.2, 10.9, 115.2}, Hips, {-0.8, 11.1, 93.9}, 7.9, Zone::Pelvis, true},
		{R(Thigh), {-2.4, 7.2, 88.8}, R(Thigh), {-0.8, 7, 70.6}, 7.1, Zone::RightLeg, true},
		{R(Thigh), {-3.3, 10, 76.4}, R(Thigh), {-0.8, 10.3, 60.5}, 6.2, Zone::RightLeg, true},
		{R(Thigh), {6.2, 16.8, 76.5}, R(Thigh), {-0.2, 17.3, 76.3}, 5.4, Zone::RightLeg, true},
		{R(Thigh), {1.1, 6.6, 50}, R(Shin), {-4.1, 7.8, 21.7}, 4.8, Zone::RightLeg, true},
		{R(Knee), {0.2, 10.7, 48.8}, R(Shin), {-2.7, 10.4, 26.1}, 7.6, Zone::RightLeg, true},
		{R(Shin), {3, 11.1, 46.7}, R(Shin), {-3.2, 10.6, 16.5}, 7.0, Zone::RightLeg, true},
		{R(Shin), {3.1, 11.6, 37.3}, R(Foot), {-0.8, 10.2, 11.5}, 5.6, Zone::RightLeg, true},
		{R(Foot), {-6.4, 9.8, 2.8}, R(Foot), {5.7, 13.1, 3.3}, 3.7, Zone::RightLeg, true},
		{R(Foot), {-5.7, 9, 8}, R(Foot), {11.5, 13.6, 2.7}, 3.1, Zone::RightLeg, true},
		{R(Foot), {9.5, 8.4, 2.8}, R(Foot), {15.7, 11.1, 3.6}, 2.8, Zone::RightLeg, true},
		{R(Foot), {-6.5, 6.4, 1}, R(Foot), {9.1, 8.4, 2.4}, 1.4, Zone::RightLeg, true},
	};
	return Parts;
}

inline const std::vector<OutlinePart>& CrewCamo()
{
	static const std::vector<OutlinePart> Parts = {
		{Head, {0.9, -0.3, 168.7}, Head, {0.9, 0.3, 168.7}, 12.5, Zone::Head, false},
		{Head, {5.5, -0.4, 170.1}, Head, {5.5, 0.4, 170.1}, 10.8, Zone::Head, false},
		{Head, {5.3, 0, 161.5}, Head, {5.3, 0, 161.5}, 8.1, Zone::Head, false},
		{Head, {2, -1.4, 174.3}, Head, {2, 1.4, 174.3}, 7.1, Zone::Head, false},
		{Neck, {0.9, -5.5, 151.5}, Neck, {0.9, 5.5, 151.5}, 7.8, Zone::Neck, false},
		{Torso, {-4, -10.3, 144.8}, Torso, {-4, 10.3, 144.8}, 5.9, Zone::Neck, false},
		{Torso, {1.6, -11.4, 147.5}, Torso, {1.6, 11.4, 147.5}, 8.8, Zone::Thorax, false},
		{Torso, {6.9, -4.1, 138.2}, Torso, {6.9, 4.1, 138.2}, 14.0, Zone::Thorax, false},
		{Torso, {-2.9, -7.7, 132.9}, Torso, {-2.9, 7.7, 132.9}, 8.9, Zone::Thorax, false},
		{Torso, {10.2, -4.7, 121.9}, Torso, {10.2, 4.7, 121.9}, 14.1, Zone::Thorax, false},
		{Torso, {-1, -8.9, 124.7}, Torso, {-1, 8.9, 124.7}, 9.9, Zone::Thorax, false},
		{Torso, {6.6, -13.7, 121.9}, Torso, {6.6, 13.7, 121.9}, 9.9, Zone::Thorax, false},
		{Torso, {-10.1, -4.1, 120.8}, Torso, {-10.1, 4.1, 120.8}, 9.5, Zone::Thorax, false},
		{Torso, {12.1, -5.9, 115.8}, Torso, {12.1, 5.9, 115.8}, 11.1, Zone::Thorax, false},
		{Torso, {4.5, -11.6, 112.7}, Torso, {4.5, 11.6, 112.7}, 11.1, Zone::Abdomen, false},
		{Torso, {-8.6, -4.1, 113.9}, Torso, {-8.6, 4.1, 113.9}, 10.3, Zone::Abdomen, false},
		{Torso, {1.3, -10.7, 103.1}, Torso, {1.3, 10.7, 103.1}, 8.1, Zone::Abdomen, false},
		{Torso, {-8.5, -5, 102.2}, Torso, {-8.5, 5, 102.2}, 6.2, Zone::Abdomen, false},
		{Torso, {7, -1.7, 101.6}, Torso, {7, 1.7, 101.6}, 8.3, Zone::Abdomen, false},
		{Hips, {3.4, -7.8, 93.1}, Hips, {3.4, 7.8, 93.1}, 8.2, Zone::Pelvis, false},
		{Torso, {-4.7, 10, 139.1}, R(UpperArm), {2.4, 20.3, 141.6}, 6.0, Zone::Thorax, true},
		{R(UpperArm), {0.5, 18.2, 140.1}, R(UpperArmTwist), {-1.6, 24.9, 131.4}, 7.3, Zone::RightArm, true},
		{R(UpperArmTwist), {0.3, 24.7, 135.8}, R(Elbow), {-0.2, 35, 122.4}, 7.2, Zone::RightArm, true},
		{R(Elbow), {0.2, 38.3, 122.1}, R(Forearm), {6.5, 43.4, 116.3}, 5.5, Zone::RightArm, true},
		{R(Forearm), {2.7, 38.2, 119.2}, R(ForearmTwist), {17.5, 50.4, 110.3}, 5.1, Zone::RightArm, true},
		{R(ForearmTwist), {8, 48.2, 115.1}, R(Hand), {21.4, 49.1, 109.5}, 2.8, Zone::RightArm, true},
		{R(Hand), {14.4, 50.9, 111.8}, R(Hand), {21.1, 52.8, 106.9}, 3.2, Zone::RightArm, true},
		{R(Index1), {29.1, 53.6, 104.7}, R(Index2), {26.1, 48.7, 101.3}, 2.1, Zone::RightArm, true},
		{R(Index2), {31.2, 53.8, 104.5}, R(Index3), {34.2, 53.5, 101.5}, 1.2, Zone::RightArm, true},
		{R(Middle1), {30.1, 53.9, 99.2}, R(Middle2), {30, 55.5, 98.3}, 1.5, Zone::RightArm, true},
		{R(Middle2), {23.4, 43.3, 97.7}, R(Middle3), {34.8, 52.1, 95.5}, 1.2, Zone::RightArm, true},
		{R(Pinky1), {24.2, 54.5, 102.2}, R(Pinky2), {26.8, 55.6, 100.2}, 3.1, Zone::RightArm, true},
		{R(Thumb1), {19.6, 49.1, 104}, R(Thumb2), {26.8, 48.1, 107.6}, 1.6, Zone::RightArm, true},
		{R(Thumb2), {21.7, 51.4, 111.5}, R(Thumb3), {30.6, 46.3, 105.4}, 1.0, Zone::RightArm, true},
		{Hips, {-8.4, 4.6, 100.8}, R(Thigh), {-5.6, 10.5, 82.6}, 9.9, Zone::RightLeg, true},
		{R(Thigh), {-5, 10, 78}, R(Thigh), {-0.2, 9.3, 64.7}, 9.9, Zone::RightLeg, true},
		{R(Thigh), {4.6, 8.2, 56.1}, R(Knee), {7.5, 7.7, 48.8}, 7.3, Zone::RightLeg, true},
		{R(Knee), {2.7, 12.1, 52.9}, R(Knee), {-0.2, 6.8, 46.9}, 6.3, Zone::RightLeg, true},
		{Torso, {-1, 13.3, 109.4}, Hips, {-7.4, 11.7, 100.9}, 5.9, Zone::Pelvis, true},
		{Torso, {1.7, -3.1, 95.9}, R(Thigh), {-2.9, 6.6, 81.1}, 10.7, Zone::RightLeg, true},
		{Hips, {-4.6, 11.3, 92.8}, R(Thigh), {-5.8, 15.5, 84.8}, 5.8, Zone::RightLeg, true},
		{R(Thigh), {3.1, 14.9, 85.5}, R(Thigh), {5.9, 11.1, 67.1}, 5.4, Zone::RightLeg, true},
		{R(Thigh), {-3.3, 5.3, 93.5}, R(Thigh), {-4.8, 10.4, 68.2}, 7.3, Zone::RightLeg, true},
		{R(Thigh), {-1.1, 16.1, 85.6}, R(Thigh), {0.1, 14.6, 72.5}, 5.9, Zone::RightLeg, true},
		{R(Thigh), {1.6, 8.3, 53.1}, R(Shin), {-4.9, 10, 28.4}, 7.4, Zone::RightLeg, true},
		{R(Knee), {7.8, 9.5, 49.1}, R(Shin), {-3.5, 11.7, 33.6}, 7.0, Zone::RightLeg, true},
		{R(Shin), {-1.7, 11.8, 29.2}, R(Shin), {-4.7, 9.8, 14.9}, 7.4, Zone::RightLeg, true},
		{R(Shin), {1.7, 11.2, 17.1}, R(Foot), {-2.3, 9.5, 5.2}, 6.0, Zone::RightLeg, true},
		{R(Foot), {-5.6, 6.8, 3}, R(Foot), {7.9, 8.6, 4.2}, 3.7, Zone::RightLeg, true},
		{R(Foot), {-5.6, 8.2, 6.3}, R(Foot), {11.4, 14.9, 3.7}, 4.3, Zone::RightLeg, true},
		{R(Foot), {16.3, 15.6, 4.2}, R(Foot), {16.7, 11.4, 4.3}, 3.5, Zone::RightLeg, true},
		{R(Foot), {2.9, 12, 11.8}, R(Foot), {12.5, 9.5, 3}, 3.3, Zone::RightLeg, true},
	};
	return Parts;
}

inline const std::vector<OutlinePart>& CrewHeavy()
{
	static const std::vector<OutlinePart> Parts = {
		{Head, {-0.5, -0.2, 166.5}, Head, {-0.5, 0.2, 166.5}, 11.0, Zone::Head, false},
		{Head, {3.2, 0, 170.9}, Head, {3.2, 0, 170.9}, 10.3, Zone::Head, false},
		{Head, {-3.4, -4.1, 168.8}, Head, {-3.4, 4.1, 168.8}, 7.5, Zone::Head, false},
		{Head, {5.9, 0, 161}, Head, {5.9, 0, 161}, 6.6, Zone::Head, false},
		{Head, {-0.6, -3, 171.1}, Head, {-0.6, 3, 171.1}, 9.0, Zone::Head, false},
		{Head, {-0.7, -7, 164}, Head, {-0.7, 7, 164}, 4.7, Zone::Head, false},
		{Neck, {1.9, -0.1, 150.8}, Neck, {1.9, 0.1, 150.8}, 9.2, Zone::Neck, false},
		{Torso, {0.6, -13.5, 144.8}, Torso, {0.6, 13.5, 144.8}, 7.2, Zone::Thorax, false},
		{Torso, {6.4, -5.3, 138.9}, Torso, {6.4, 5.3, 138.9}, 13.9, Zone::Thorax, false},
		{Torso, {-4.5, -8.9, 132.7}, Torso, {-4.5, 8.9, 132.7}, 9.2, Zone::Thorax, false},
		{Torso, {10.4, -7.9, 130.4}, Torso, {10.4, 7.9, 130.4}, 11.9, Zone::Thorax, false},
		{Torso, {10.1, -9.3, 123.6}, Torso, {10.1, 9.3, 123.6}, 11.5, Zone::Thorax, false},
		{Torso, {-5.3, -9.6, 125.8}, Torso, {-5.3, 9.6, 125.8}, 9.0, Zone::Thorax, false},
		{Torso, {7.2, -12.2, 111.6}, Torso, {7.2, 12.2, 111.6}, 13.9, Zone::Thorax, false},
		{Torso, {-4.9, -11.6, 117.6}, Torso, {-4.9, 11.6, 117.6}, 9.5, Zone::Abdomen, false},
		{Torso, {-6.1, -14.7, 112}, Torso, {-6.1, 14.7, 112}, 6.1, Zone::Abdomen, false},
		{Torso, {-8, -10.4, 110.3}, Torso, {-8, 10.4, 110.3}, 6.5, Zone::Abdomen, false},
		{Torso, {4.5, -9, 98.3}, Torso, {4.5, 9, 98.3}, 10.2, Zone::Abdomen, false},
		{Hips, {-1.7, -11.4, 98.1}, Hips, {-1.7, 11.4, 98.1}, 11.4, Zone::Pelvis, false},
		{Torso, {-5.4, 5.8, 140.8}, R(UpperArm), {2.4, 16.1, 138.9}, 7.2, Zone::Thorax, true},
		{R(UpperArm), {0.1, 22.3, 139.4}, R(UpperArmTwist), {-0.6, 29.2, 130.3}, 7.9, Zone::RightArm, true},
		{R(UpperArmTwist), {2.4, 26, 139.5}, R(Elbow), {-0.4, 35.4, 123.3}, 5.6, Zone::RightArm, true},
		{R(Elbow), {1.7, 37.5, 121.5}, R(Forearm), {7.7, 41.6, 115.4}, 5.6, Zone::RightArm, true},
		{R(Forearm), {5.1, 41.1, 119.6}, R(ForearmTwist), {13.5, 47.2, 111.9}, 5.1, Zone::RightArm, true},
		{R(ForearmTwist), {16.2, 48.4, 112.7}, R(Hand), {19.3, 49.2, 108.9}, 3.7, Zone::RightArm, true},
		{R(Hand), {15.7, 49.9, 109}, R(Hand), {25.5, 53.9, 104.1}, 3.3, Zone::RightArm, true},
		{R(Index1), {29.5, 53.5, 105.2}, R(Index2), {24.4, 46.3, 100.6}, 1.6, Zone::RightArm, true},
		{R(Index2), {31, 53.8, 104.2}, R(Index3), {34, 53.6, 101.5}, 1.4, Zone::RightArm, true},
		{R(Middle2), {29.8, 55.7, 101.1}, R(Middle3), {31.7, 55.7, 98.8}, 1.4, Zone::RightArm, true},
		{R(Pinky1), {23.3, 54.9, 102.1}, R(Pinky2), {26.6, 56.4, 99}, 2.2, Zone::RightArm, true},
		{R(Thumb1), {24.2, 51, 108.2}, R(Thumb2), {27.8, 47.3, 107.3}, 1.4, Zone::RightArm, true},
		{R(Thumb2), {23.4, 48.9, 110.8}, R(Thumb3), {30.5, 46.2, 105.5}, 1.0, Zone::RightArm, true},
		{Hips, {-7.9, 7.4, 97.8}, R(Thigh), {2.5, 9.1, 72.5}, 8.8, Zone::RightLeg, true},
		{R(Thigh), {-2.8, 9, 89.4}, R(Thigh), {2, 10.9, 61.7}, 9.8, Zone::RightLeg, true},
		{R(Thigh), {4.1, 15.3, 67.2}, R(Knee), {1.1, 9.6, 52.4}, 6.8, Zone::RightLeg, true},
		{R(Knee), {-1.2, 15.9, 55.9}, R(Knee), {4.6, 8.8, 50.2}, 4.0, Zone::RightLeg, true},
		{Torso, {-2.7, 4.6, 103.8}, Hips, {6.6, -2.2, 92}, 9.4, Zone::Pelvis, true},
		{Torso, {21.9, 4, 115.8}, R(Thigh), {1.3, 7, 88.5}, 5.0, Zone::RightLeg, true},
		{Hips, {4.7, -13.3, 90.3}, R(Thigh), {-5.4, 7.1, 79}, 5.8, Zone::RightLeg, true},
		{R(Thigh), {1.2, 10.1, 88.8}, R(Thigh), {5.2, 11.9, 75.8}, 6.9, Zone::RightLeg, true},
		{R(Thigh), {-6.8, 9.2, 85.1}, R(Thigh), {-4.5, 10.9, 70.4}, 6.4, Zone::RightLeg, true},
		{R(Thigh), {0.6, 12.5, 90.1}, R(Thigh), {-2.5, 10.5, 65.6}, 7.1, Zone::RightLeg, true},
		{R(Thigh), {5.6, 8, 52.1}, R(Shin), {-1.6, 6.1, 35}, 4.1, Zone::RightLeg, true},
		{R(Knee), {2.2, 9, 48.7}, R(Shin), {-3.8, 9.7, 33.2}, 6.2, Zone::RightLeg, true},
		{R(Shin), {-1, 9.5, 35}, R(Shin), {-3.7, 10.2, 16.1}, 7.4, Zone::RightLeg, true},
		{R(Shin), {1.8, 9.4, 23.2}, R(Foot), {-2.2, 9.6, 6.8}, 5.4, Zone::RightLeg, true},
		{R(Foot), {-6.1, 7.9, 2.1}, R(Foot), {16.2, 7.6, 3.4}, 3.0, Zone::RightLeg, true},
		{R(Foot), {-4.7, 11.1, 3}, R(Foot), {8.7, 12.5, 3.4}, 3.8, Zone::RightLeg, true},
		{R(Foot), {11.1, 14.6, 2.3}, R(Foot), {17.2, 11.5, 3.6}, 2.9, Zone::RightLeg, true},
		{R(Foot), {1.7, 10.1, 14.4}, R(Foot), {6.9, 10, 3.9}, 3.4, Zone::RightLeg, true},
	};
	return Parts;
}

inline const std::vector<OutlinePart>& CrewBrown()
{
	static const std::vector<OutlinePart> Parts = {
		{Head, {-4.4, 0, 168}, Head, {-4.4, 0, 168}, 9.0, Zone::Head, false},
		{Head, {11.9, -2.2, 168.6}, Head, {11.9, 2.2, 168.6}, 3.8, Zone::Head, false},
		{Head, {-1.2, 0, 161.7}, Head, {-1.2, 0, 161.7}, 8.8, Zone::Head, false},
		{Head, {7.2, 0, 157.3}, Head, {7.2, 0, 157.3}, 5.2, Zone::Head, false},
		{Head, {0.1, -0.1, 169.6}, Head, {0.1, 0.1, 169.6}, 8.3, Zone::Head, false},
		{Head, {8.1, 0, 162.4}, Head, {8.1, 0, 162.4}, 4.4, Zone::Head, false},
		{Neck, {3.1, -2.7, 144.4}, Neck, {3.1, 2.7, 144.4}, 11.6, Zone::Neck, false},
		{Torso, {-0.2, -7.8, 151}, Torso, {-0.2, 7.8, 151}, 4.0, Zone::Neck, false},
		{Torso, {1, -11.7, 145.9}, Torso, {1, 11.7, 145.9}, 7.2, Zone::Thorax, false},
		{Torso, {7, -5.5, 137.5}, Torso, {7, 5.5, 137.5}, 12.7, Zone::Thorax, false},
		{Torso, {-4.4, -8.5, 134.8}, Torso, {-4.4, 8.5, 134.8}, 7.6, Zone::Thorax, false},
		{Torso, {-4.4, -8.6, 129}, Torso, {-4.4, 8.6, 129}, 8.4, Zone::Thorax, false},
		{Torso, {11, -9.2, 128.3}, Torso, {11, 9.2, 128.3}, 9.2, Zone::Thorax, false},
		{Torso, {-4.4, -9, 123}, Torso, {-4.4, 9, 123}, 8.6, Zone::Thorax, false},
		{Torso, {12.7, -13.5, 115.5}, Torso, {12.7, 13.5, 115.5}, 8.9, Zone::Thorax, false},
		{Torso, {-4.9, -10.9, 117.4}, Torso, {-4.9, 10.9, 117.4}, 8.1, Zone::Abdomen, false},
		{Torso, {0.5, -9.4, 114.1}, Torso, {0.5, 9.4, 114.1}, 12.3, Zone::Abdomen, false},
		{Torso, {-5, -9.1, 111}, Torso, {-5, 9.1, 111}, 8.3, Zone::Abdomen, false},
		{Torso, {5.8, -16.4, 104.8}, Torso, {5.8, 16.4, 104.8}, 6.4, Zone::Abdomen, false},
		{Hips, {-6.2, -5.9, 97.4}, Hips, {-6.2, 5.9, 97.4}, 9.9, Zone::Pelvis, false},
		{Torso, {-2.9, 4.8, 140.2}, R(UpperArm), {0.2, 19.9, 138.3}, 8.5, Zone::Thorax, true},
		{R(UpperArm), {0.4, 24.9, 139.9}, R(UpperArmTwist), {-2.6, 28.2, 134.4}, 5.9, Zone::RightArm, true},
		{R(UpperArmTwist), {2.3, 25.3, 137.7}, R(Elbow), {-2.2, 35.5, 122.5}, 6.5, Zone::RightArm, true},
		{R(Elbow), {1.3, 36.8, 121.5}, R(Forearm), {10.6, 43.9, 114.3}, 5.6, Zone::RightArm, true},
		{R(Forearm), {-2.5, 38, 122.2}, R(ForearmTwist), {15.4, 48, 111.2}, 4.9, Zone::RightArm, true},
		{R(ForearmTwist), {12.3, 47.7, 111.6}, R(Hand), {19, 49.3, 109.1}, 4.0, Zone::RightArm, true},
		{R(Hand), {16.1, 50.3, 108.7}, R(Hand), {26.5, 53.2, 104.7}, 3.2, Zone::RightArm, true},
		{R(Index2), {29.8, 53.3, 104.8}, R(Index3), {33.8, 53.6, 101.6}, 1.5, Zone::RightArm, true},
		{R(Middle2), {25.1, 55.1, 99.4}, R(Middle3), {31.9, 55.6, 99}, 1.4, Zone::RightArm, true},
		{R(Pinky1), {22.5, 53.1, 102.1}, R(Pinky2), {23.6, 54.6, 101.5}, 2.0, Zone::RightArm, true},
		{R(Ring2), {28.7, 56.5, 97.8}, R(Ring3), {26, 56.2, 98.3}, 1.3, Zone::RightArm, true},
		{R(Thumb2), {23.3, 49.7, 110.3}, R(Thumb3), {30.1, 46.5, 105.7}, 1.4, Zone::RightArm, true},
		{Hips, {3.6, -3.5, 94.1}, R(Thigh), {-0.6, 9.6, 78}, 10.0, Zone::RightLeg, true},
		{R(Thigh), {-2.9, 9, 89.3}, R(Thigh), {1.9, 11, 61.1}, 9.7, Zone::RightLeg, true},
		{R(Thigh), {3.9, 14.5, 67.1}, R(Knee), {1.4, 9.5, 51.5}, 7.4, Zone::RightLeg, true},
		{R(Knee), {6.6, 9.8, 51.2}, R(Knee), {4, 9.4, 48.1}, 5.4, Zone::RightLeg, true},
		{Torso, {-3.1, 3.7, 107.5}, Hips, {-0.4, 14.6, 96.8}, 8.6, Zone::Pelvis, true},
		{Torso, {16.2, -11.4, 111}, R(Thigh), {0, 0, 91.2}, 5.7, Zone::RightLeg, true},
		{Hips, {-3.7, -14, 93.8}, R(Thigh), {-6.7, 8.9, 82.1}, 6.5, Zone::RightLeg, true},
		{R(Thigh), {-0.4, 12.7, 89.5}, R(Thigh), {5.4, 12, 75.9}, 6.7, Zone::RightLeg, true},
		{R(Thigh), {-7.8, 10.1, 84.4}, R(Thigh), {-4.6, 11.4, 66.5}, 5.3, Zone::RightLeg, true},
		{R(Thigh), {5.1, 8.7, 68.1}, R(Shin), {2.7, 8.6, 50.1}, 6.5, Zone::RightLeg, true},
		{R(Knee), {2.6, 9.2, 48.9}, R(Shin), {-3.1, 9.2, 33.9}, 6.6, Zone::RightLeg, true},
		{R(Shin), {-1.2, 9.6, 34.2}, R(Shin), {-3.2, 10.1, 16.1}, 7.6, Zone::RightLeg, true},
		{R(Shin), {2, 9.4, 23}, R(Foot), {-2.2, 9.4, 6.9}, 5.3, Zone::RightLeg, true},
		{R(Foot), {-5.7, 7.7, 2.3}, R(Foot), {16.9, 8.5, 3.3}, 3.1, Zone::RightLeg, true},
		{R(Foot), {-5.7, 11.4, 2.3}, R(Foot), {10, 13.6, 3.2}, 3.2, Zone::RightLeg, true},
		{R(Foot), {12.4, 14.9, 2.6}, R(Foot), {17.5, 11.6, 3.7}, 2.7, Zone::RightLeg, true},
		{R(Foot), {1.4, 10.3, 13}, R(Foot), {5.2, 10, 5.1}, 4.2, Zone::RightLeg, true},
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
