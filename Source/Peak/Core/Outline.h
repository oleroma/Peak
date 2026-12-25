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
		{Head, {-1.7, 0, 165.2}, Head, {-1.7, 0, 165.2}, 8.5, Zone::Head, false},
		{Head, {1.7, -0.7, 171.1}, Head, {1.7, 0.7, 171.1}, 7.8, Zone::Head, false},
		{Head, {-0.4, 0, 156}, Head, {-0.4, 0, 156}, 5.9, Zone::Head, false},
		{Head, {3.4, -0.1, 159.1}, Head, {3.4, 0.1, 159.1}, 5.7, Zone::Head, false},
		{Head, {-3.3, -0.8, 171.4}, Head, {-3.3, 0.8, 171.4}, 7.3, Zone::Head, false},
		{Head, {5.5, -0.1, 163.6}, Head, {5.5, 0.1, 163.6}, 4.9, Zone::Head, false},
		{Neck, {1.5, -1.8, 148.9}, Neck, {1.5, 1.8, 148.9}, 4.6, Zone::Neck, false},
		{Torso, {-3.6, -2.2, 147.9}, Torso, {-3.6, 2.2, 147.9}, 5.4, Zone::Neck, false},
		{Torso, {-2.8, -16.8, 141.8}, Torso, {-2.8, 16.8, 141.8}, 5.8, Zone::Thorax, false},
		{Torso, {-0.5, -4.7, 140}, Torso, {-0.5, 4.7, 140}, 10.9, Zone::Thorax, false},
		{Torso, {0.3, -7.8, 132.3}, Torso, {0.3, 7.8, 132.3}, 12.1, Zone::Thorax, false},
		{Torso, {-1, -5.8, 124.9}, Torso, {-1, 5.8, 124.9}, 10.4, Zone::Thorax, false},
		{Torso, {0.4, -6.6, 118.1}, Torso, {0.4, 6.6, 118.1}, 10.8, Zone::Thorax, false},
		{Torso, {5.2, -5.5, 122.9}, Torso, {5.2, 5.5, 122.9}, 7.3, Zone::Thorax, false},
		{Torso, {-0.1, -9.1, 124.2}, Torso, {-0.1, 9.1, 124.2}, 9.3, Zone::Abdomen, false},
		{Torso, {3.8, -0.6, 111.3}, Torso, {3.8, 0.6, 111.3}, 8.8, Zone::Abdomen, false},
		{Torso, {0.1, -6.6, 109.4}, Torso, {0.1, 6.6, 109.4}, 10.7, Zone::Abdomen, false},
		{Torso, {0.8, -8.5, 102.6}, Torso, {0.8, 8.5, 102.6}, 10.2, Zone::Abdomen, false},
		{Torso, {-5.5, -6.6, 101.4}, Torso, {-5.5, 6.6, 101.4}, 7.6, Zone::Abdomen, false},
		{Torso, {5.3, -5, 101.3}, Torso, {5.3, 5, 101.3}, 8.1, Zone::Abdomen, false},
		{Hips, {-0.3, -1.4, 93.5}, Hips, {-0.3, 1.4, 93.5}, 8.9, Zone::Pelvis, false},
		{Hips, {0.8, 0, 83.6}, Hips, {0.8, 0, 83.6}, 2.4, Zone::Pelvis, false},
		{Torso, {-3.5, 14, 139.5}, R(UpperArm), {-1.9, 21.8, 138.5}, 6.9, Zone::Thorax, true},
		{R(UpperArm), {-0.1, 19.7, 142.3}, R(UpperArmTwist), {-0.4, 30.7, 127.7}, 6.0, Zone::RightArm, true},
		{R(UpperArmTwist), {-3.5, 24.4, 133}, R(Elbow), {-0.2, 36.3, 122.7}, 5.7, Zone::RightArm, true},
		{R(Elbow), {0.9, 37.3, 122.3}, R(Forearm), {8.4, 43.1, 116.2}, 5.0, Zone::RightArm, true},
		{R(Forearm), {0.3, 40.3, 120.6}, R(ForearmTwist), {13, 46.8, 113.7}, 3.9, Zone::RightArm, true},
		{R(ForearmTwist), {15.3, 47.3, 112.9}, R(Hand), {19.8, 50.9, 108.8}, 3.0, Zone::RightArm, true},
		{R(Hand), {17, 50.3, 110.4}, R(Hand), {27.3, 52.7, 105.2}, 2.3, Zone::RightArm, true},
		{R(Index1), {29.1, 53.1, 105.8}, R(Index2), {32.5, 53.5, 102.7}, 1.0, Zone::RightArm, true},
		{R(Index2), {31.5, 53.3, 103.9}, R(Index3), {34.5, 53.3, 101}, 1.0, Zone::RightArm, true},
		{R(Middle1), {25.4, 54.7, 103.1}, R(Middle2), {29, 54.9, 100.1}, 2.2, Zone::RightArm, true},
		{R(Middle2), {29.5, 55.2, 101.8}, R(Middle3), {32.6, 56.1, 98}, 1.0, Zone::RightArm, true},
		{R(Pinky1), {21.6, 50.6, 101.9}, R(Pinky2), {23.9, 55, 101.1}, 1.7, Zone::RightArm, true},
		{R(Ring2), {24.7, 56.5, 99.2}, R(Ring3), {29.3, 57.5, 97}, 1.0, Zone::RightArm, true},
		{R(Thumb1), {25.8, 50.5, 107.7}, R(Thumb2), {23.1, 50.1, 109}, 1.8, Zone::RightArm, true},
		{R(Thumb2), {23.5, 48.5, 109.2}, R(Thumb3), {30.5, 46.5, 105.8}, 1.1, Zone::RightArm, true},
		{Hips, {-3.8, 4.3, 96.4}, R(Thigh), {-0.6, 6.8, 84}, 8.1, Zone::RightLeg, true},
		{R(Thigh), {-0.1, 5.7, 76.7}, R(Thigh), {1.8, 9.1, 55.9}, 8.2, Zone::RightLeg, true},
		{R(Thigh), {4.3, 10.6, 64}, R(Knee), {0.6, 11.2, 51.2}, 6.7, Zone::RightLeg, true},
		{R(Knee), {-4.2, 7.9, 58.3}, R(Knee), {-0.7, 6.8, 48.8}, 5.3, Zone::RightLeg, true},
		{Torso, {-2.3, 12.3, 100.7}, Hips, {3.4, 7.7, 93.3}, 6.5, Zone::Pelvis, true},
		{Torso, {5.1, 0.5, 92.9}, R(Thigh), {4.3, 2.4, 75.9}, 5.0, Zone::RightLeg, true},
		{Hips, {-3.2, 11.7, 92.3}, R(Thigh), {-4.2, 10.6, 88.1}, 3.6, Zone::RightLeg, true},
		{R(Thigh), {3, 8.9, 90}, R(Thigh), {3.8, 10, 73}, 7.2, Zone::RightLeg, true},
		{R(Thigh), {-0.5, 1.9, 85.2}, R(Thigh), {3.1, 9.2, 68.8}, 8.0, Zone::RightLeg, true},
		{R(Thigh), {4.5, 12.8, 80.8}, R(Thigh), {5.2, 13.2, 67.7}, 4.0, Zone::RightLeg, true},
		{R(Thigh), {2.1, 8.4, 50.4}, R(Shin), {-1.8, 10.2, 33.4}, 6.2, Zone::RightLeg, true},
		{R(Knee), {-0.1, 11, 49.8}, R(Shin), {-2, 10.7, 27.3}, 6.0, Zone::RightLeg, true},
		{R(Shin), {-0.6, 8.7, 38.7}, R(Shin), {-4.8, 10.1, 7.7}, 5.5, Zone::RightLeg, true},
		{R(Shin), {-2.2, 11.4, 25.5}, R(Foot), {0.6, 10, 8.6}, 5.4, Zone::RightLeg, true},
		{R(Foot), {-6.7, 8.7, 4}, R(Foot), {12, 8.9, 2.7}, 3.3, Zone::RightLeg, true},
		{R(Foot), {-6.1, 11.9, 3.1}, R(Foot), {7.7, 13.5, 2.4}, 2.7, Zone::RightLeg, true},
		{R(Foot), {11.9, 13, 2.5}, R(Foot), {15, 9.6, 2.6}, 2.9, Zone::RightLeg, true},
		{R(Foot), {1.8, 12, 10.4}, R(Foot), {6.3, 10.3, 4.7}, 3.3, Zone::RightLeg, true},
	};
	return Parts;
}

inline const std::vector<OutlinePart>& Guest()
{
	static const std::vector<OutlinePart> Parts = {
		{Head, {3.3, 0, 171}, Head, {3.3, 0, 171}, 7.7, Zone::Head, false},
		{Head, {-1.6, -0.2, 170.3}, Head, {-1.6, 0.2, 170.3}, 8.6, Zone::Head, false},
		{Head, {-1.5, -0.1, 164.9}, Head, {-1.5, 0.1, 164.9}, 7.7, Zone::Head, false},
		{Head, {4.8, 0, 159.2}, Head, {4.8, 0, 159.2}, 5.9, Zone::Head, false},
		{Head, {6.5, 0, 162.7}, Head, {6.5, 0, 162.7}, 4.8, Zone::Head, false},
		{Head, {-0.8, -4.2, 164.8}, Head, {-0.8, 4.2, 164.8}, 4.5, Zone::Head, false},
		{Neck, {-2, 0, 152.8}, Neck, {-2, 0, 152.8}, 6.7, Zone::Neck, false},
		{Torso, {-2.8, -2.4, 147.8}, Torso, {-2.8, 2.4, 147.8}, 7.7, Zone::Neck, false},
		{Torso, {1.2, -15.7, 143.2}, Torso, {1.2, 15.7, 143.2}, 5.4, Zone::Thorax, false},
		{Torso, {-1.9, -8.8, 140.1}, Torso, {-1.9, 8.8, 140.1}, 10.7, Zone::Thorax, false},
		{Torso, {-4.5, -6, 128.3}, Torso, {-4.5, 6, 128.3}, 9.7, Zone::Thorax, false},
		{Torso, {2.7, -5.5, 130.2}, Torso, {2.7, 5.5, 130.2}, 11.4, Zone::Thorax, false},
		{Torso, {-5.1, -9.3, 135.7}, Torso, {-5.1, 9.3, 135.7}, 8.2, Zone::Thorax, false},
		{Torso, {4.1, -3.9, 121.3}, Torso, {4.1, 3.9, 121.3}, 10.0, Zone::Thorax, false},
		{Torso, {-0.8, -3.4, 122.4}, Torso, {-0.8, 3.4, 122.4}, 13.4, Zone::Thorax, false},
		{Torso, {5.2, -4.1, 112.5}, Torso, {5.2, 4.1, 112.5}, 8.4, Zone::Thorax, false},
		{Torso, {-5.2, -5.4, 114.9}, Torso, {-5.2, 5.4, 114.9}, 8.6, Zone::Abdomen, false},
		{Torso, {-0.1, -6.8, 111.1}, Torso, {-0.1, 6.8, 111.1}, 9.5, Zone::Abdomen, false},
		{Torso, {-4.2, -4.8, 108.4}, Torso, {-4.2, 4.8, 108.4}, 9.6, Zone::Abdomen, false},
		{Torso, {3.5, -3.5, 105.4}, Torso, {3.5, 3.5, 105.4}, 10.2, Zone::Abdomen, false},
		{Torso, {-7.9, -3.4, 102.1}, Torso, {-7.9, 3.4, 102.1}, 6.1, Zone::Abdomen, false},
		{Torso, {7.9, -0.2, 97.1}, Torso, {7.9, 0.2, 97.1}, 7.4, Zone::Abdomen, false},
		{Hips, {-7.5, -0.1, 99.2}, Hips, {-7.5, 0.1, 99.2}, 7.9, Zone::Pelvis, false},
		{Hips, {-7.1, -1.6, 94.5}, Hips, {-7.1, 1.6, 94.5}, 7.0, Zone::Pelvis, false},
		{Torso, {-4.4, 7.2, 144.9}, R(UpperArm), {-2, 18.3, 140.6}, 6.9, Zone::Thorax, true},
		{R(UpperArm), {0.1, 20.6, 141.5}, R(UpperArmTwist), {0.4, 28.2, 131.3}, 5.6, Zone::RightArm, true},
		{R(UpperArmTwist), {-3.9, 21, 137.6}, R(Elbow), {1.3, 35.4, 123.5}, 5.3, Zone::RightArm, true},
		{R(Elbow), {1.8, 36.9, 122.4}, R(Forearm), {6.3, 41.4, 118.1}, 4.6, Zone::RightArm, true},
		{R(Forearm), {5.6, 40.9, 118.6}, R(ForearmTwist), {15, 47.9, 111.2}, 4.1, Zone::RightArm, true},
		{R(ForearmTwist), {15.3, 47.5, 111.8}, R(Hand), {17.4, 50.4, 109.4}, 3.8, Zone::RightArm, true},
		{R(Hand), {13.7, 50, 111.9}, R(Hand), {24.6, 54.4, 102.6}, 2.2, Zone::RightArm, true},
		{R(Index2), {31.2, 53.3, 103.9}, R(Index3), {34.5, 53.4, 101.2}, 1.0, Zone::RightArm, true},
		{R(Middle1), {26.5, 50.3, 104.4}, R(Middle2), {30.2, 52.4, 103.4}, 1.1, Zone::RightArm, true},
		{R(Middle2), {25.2, 54.1, 98.9}, R(Middle3), {31.7, 55.7, 98.3}, 1.5, Zone::RightArm, true},
		{R(Pinky1), {18.7, 48, 103.5}, R(Pinky2), {29.5, 53.5, 102.1}, 1.7, Zone::RightArm, true},
		{R(Ring2), {27.4, 55.7, 99}, R(Ring3), {28.8, 54.8, 99.6}, 2.5, Zone::RightArm, true},
		{R(Thumb1), {19, 47.6, 111.1}, R(Thumb2), {25.3, 50.6, 107.5}, 2.2, Zone::RightArm, true},
		{R(Thumb2), {24.7, 48.4, 109}, R(Thumb3), {30.5, 46.3, 105.6}, 1.0, Zone::RightArm, true},
		{Hips, {4.6, -2.1, 92.5}, R(Thigh), {2.2, 7.7, 79.3}, 9.4, Zone::RightLeg, true},
		{R(Thigh), {0.9, 6.3, 84.1}, R(Thigh), {0.4, 8.4, 61.7}, 7.5, Zone::RightLeg, true},
		{R(Thigh), {4.5, 10.1, 62.2}, R(Knee), {1.9, 10.4, 51}, 6.7, Zone::RightLeg, true},
		{R(Knee), {-3.7, 8.8, 56.6}, R(Knee), {-1.7, 8.4, 47.8}, 5.1, Zone::RightLeg, true},
		{Torso, {-4.3, 8.9, 102.3}, Hips, {-3.5, 8, 92.4}, 6.5, Zone::Pelvis, true},
		{Torso, {2.8, 11.3, 103.5}, R(Thigh), {5.8, 10, 89.9}, 4.6, Zone::RightLeg, true},
		{Hips, {-4.2, 0, 88.6}, R(Thigh), {-4, 8.1, 82.4}, 5.8, Zone::RightLeg, true},
		{R(Thigh), {3.4, 9.8, 85.7}, R(Thigh), {3.9, 9.8, 66.4}, 7.3, Zone::RightLeg, true},
		{R(Thigh), {-5, 0.1, 87}, R(Thigh), {-4.2, 4.8, 83.5}, 6.3, Zone::RightLeg, true},
		{R(Thigh), {-4.1, 9.3, 87.4}, R(Thigh), {0.4, 10.8, 90.9}, 5.5, Zone::RightLeg, true},
		{R(Thigh), {1.9, 7.1, 56.7}, R(Shin), {2.8, 11.3, 46.5}, 5.6, Zone::RightLeg, true},
		{R(Knee), {0.6, 9.3, 49.8}, R(Shin), {-1.1, 10.7, 32.2}, 6.3, Zone::RightLeg, true},
		{R(Shin), {1.8, 11.6, 44.4}, R(Shin), {-0.4, 11.3, 15.8}, 5.4, Zone::RightLeg, true},
		{R(Shin), {-2.6, 10.3, 27.7}, R(Foot), {-4.8, 10.6, 8.6}, 4.9, Zone::RightLeg, true},
		{R(Foot), {-6.1, 8.7, 3.5}, R(Foot), {12, 8.4, 2.7}, 3.2, Zone::RightLeg, true},
		{R(Foot), {-6.2, 12, 2.9}, R(Foot), {10.8, 13.7, 2.3}, 2.7, Zone::RightLeg, true},
		{R(Foot), {14.3, 12.4, 2.4}, R(Foot), {15.3, 8.7, 2.3}, 2.6, Zone::RightLeg, true},
		{R(Foot), {0.9, 11.8, 12.2}, R(Foot), {5.1, 10.4, 4}, 3.7, Zone::RightLeg, true},
	};
	return Parts;
}

inline const std::vector<OutlinePart>& GuestLongHair()
{
	static const std::vector<OutlinePart> Parts = {
		{Head, {-1.4, -0.1, 165.7}, Head, {-1.4, 0.1, 165.7}, 8.1, Zone::Head, false},
		{Head, {0.3, 0, 170.9}, Head, {0.3, 0, 170.9}, 7.5, Zone::Head, false},
		{Head, {-0.7, -0.1, 159.9}, Head, {-0.7, 0.1, 159.9}, 5.7, Zone::Head, false},
		{Head, {5, -0.1, 158.6}, Head, {5, 0.1, 158.6}, 4.1, Zone::Head, false},
		{Head, {-3.1, 0, 170.3}, Head, {-3.1, 0, 170.3}, 7.5, Zone::Head, false},
		{Head, {3.7, 0, 163.2}, Head, {3.7, 0, 163.2}, 6.1, Zone::Head, false},
		{Neck, {-2.4, -0.1, 153.5}, Neck, {-2.4, 0.1, 153.5}, 5.0, Zone::Neck, false},
		{Torso, {-4, -3, 147.3}, Torso, {-4, 3, 147.3}, 5.7, Zone::Neck, false},
		{Torso, {-5, -7.8, 144.6}, Torso, {-5, 7.8, 144.6}, 5.6, Zone::Thorax, false},
		{Torso, {5.2, -10.3, 132.2}, Torso, {5.2, 10.3, 132.2}, 7.5, Zone::Thorax, false},
		{Torso, {-1, -10.2, 138.5}, Torso, {-1, 10.2, 138.5}, 8.7, Zone::Thorax, false},
		{Torso, {8.5, -10.2, 128.5}, Torso, {8.5, 10.2, 128.5}, 7.4, Zone::Thorax, false},
		{Torso, {-0.8, -9.5, 130.9}, Torso, {-0.8, 9.5, 130.9}, 8.4, Zone::Thorax, false},
		{Torso, {0, -7.1, 123.9}, Torso, {0, 7.1, 123.9}, 10.1, Zone::Thorax, false},
		{Torso, {-1.4, -6.9, 118.5}, Torso, {-1.4, 6.9, 118.5}, 8.8, Zone::Thorax, false},
		{Torso, {9.9, -11.1, 123.8}, Torso, {9.9, 11.1, 123.8}, 5.6, Zone::Thorax, false},
		{Torso, {3, -8.2, 118.6}, Torso, {3, 8.2, 118.6}, 8.3, Zone::Abdomen, false},
		{Torso, {-0.4, -5.2, 112.4}, Torso, {-0.4, 5.2, 112.4}, 10.4, Zone::Abdomen, false},
		{Torso, {1.2, -5.7, 110.6}, Torso, {1.2, 5.7, 110.6}, 10.5, Zone::Abdomen, false},
		{Torso, {0.4, -5.7, 104.2}, Torso, {0.4, 5.7, 104.2}, 11.5, Zone::Abdomen, false},
		{Hips, {-3.2, -0.9, 99.5}, Hips, {-3.2, 0.9, 99.5}, 9.7, Zone::Pelvis, false},
		{Torso, {-3.6, 12.9, 143.5}, R(UpperArm), {-1.8, 20.1, 142.1}, 5.2, Zone::Thorax, true},
		{R(UpperArm), {-1.9, 22.6, 140.9}, R(UpperArmTwist), {0.4, 29.8, 129.7}, 4.3, Zone::RightArm, true},
		{R(UpperArmTwist), {0.2, 30.5, 129.7}, R(Elbow), {0.1, 35, 121.8}, 3.9, Zone::RightArm, true},
		{R(Elbow), {3.2, 37.8, 121.8}, R(Forearm), {7.7, 38.8, 116.9}, 2.9, Zone::RightArm, true},
		{R(Forearm), {3.3, 35, 117.9}, R(ForearmTwist), {15.9, 43.9, 109.7}, 2.1, Zone::RightArm, true},
		{R(ForearmTwist), {14.3, 44, 109}, R(Hand), {23.2, 49.1, 105.2}, 1.3, Zone::RightArm, true},
		{R(Hand), {15.2, 46.5, 108.3}, R(Hand), {22.8, 52.5, 102.4}, 1.6, Zone::RightArm, true},
		{R(Index1), {25.7, 50.1, 102.9}, R(Index2), {28.6, 52.2, 100.9}, 1.0, Zone::RightArm, true},
		{R(Middle2), {26.8, 54.9, 98.2}, R(Middle3), {26.9, 54.5, 95.7}, 1.3, Zone::RightArm, true},
		{R(Pinky1), {24.2, 53.4, 100.7}, R(Pinky2), {22.2, 54.8, 98.8}, 1.6, Zone::RightArm, true},
		{R(Ring2), {25.2, 46.7, 91.3}, R(Ring3), {24, 55.9, 95.6}, 1.0, Zone::RightArm, true},
		{R(Thumb1), {25.1, 48.8, 105.3}, R(Thumb2), {21.1, 44.5, 108.5}, 1.1, Zone::RightArm, true},
		{R(Thumb2), {18.3, 44.4, 109.1}, R(Thumb3), {26.8, 45.5, 103.9}, 1.0, Zone::RightArm, true},
		{Hips, {-1.1, 1, 92.3}, R(Thigh), {6.1, -6.3, 86.7}, 7.0, Zone::RightLeg, true},
		{R(Thigh), {6.1, 0, 83.7}, R(Thigh), {-1.2, 5.5, 62.6}, 10.7, Zone::RightLeg, true},
		{R(Thigh), {10.5, 3.1, 76.3}, R(Knee), {2.6, 8.7, 53.7}, 7.6, Zone::RightLeg, true},
		{R(Knee), {1, 14.4, 54.6}, R(Knee), {-3.4, 8.2, 43.9}, 2.9, Zone::RightLeg, true},
		{Torso, {-1.1, 10.7, 101.9}, Hips, {1, 12.3, 92.4}, 7.1, Zone::Pelvis, true},
		{Torso, {8.6, -2, 95.7}, R(Thigh), {-6.1, 9.1, 82.8}, 4.6, Zone::RightLeg, true},
		{Hips, {-7.2, 9.1, 96.1}, R(Thigh), {-5.8, 10.4, 87.3}, 4.4, Zone::RightLeg, true},
		{R(Thigh), {1.4, 12.7, 87.3}, R(Thigh), {11.4, 1.5, 80.1}, 6.6, Zone::RightLeg, true},
		{R(Thigh), {-8.8, 3.4, 76.5}, R(Thigh), {-8.7, 5.1, 65.2}, 6.2, Zone::RightLeg, true},
		{R(Thigh), {-0.9, 14.4, 90.5}, R(Thigh), {4.1, 11.3, 57.3}, 4.9, Zone::RightLeg, true},
		{R(Thigh), {4, 9.8, 64.8}, R(Shin), {-4.9, 12.2, 26.3}, 3.8, Zone::RightLeg, true},
		{R(Knee), {0.7, 10.3, 50}, R(Shin), {-2.1, 11.4, 32.3}, 5.3, Zone::RightLeg, true},
		{R(Shin), {0, 12.1, 36.1}, R(Shin), {-2.1, 11, 21.1}, 3.8, Zone::RightLeg, true},
		{R(Shin), {-3.7, 12.1, 28.8}, R(Foot), {-1.7, 10.4, 8.9}, 3.0, Zone::RightLeg, true},
		{R(Foot), {-3.8, 12.4, 0.9}, R(Foot), {12.8, 11.8, 0.9}, 2.2, Zone::RightLeg, true},
		{R(Foot), {-3.5, 11.1, 5.3}, R(Foot), {9.1, 13.2, 0.8}, 2.7, Zone::RightLeg, true},
		{R(Foot), {-4, 10.4, 1.6}, R(Foot), {13.3, 8.6, 0.9}, 2.5, Zone::RightLeg, true},
		{R(Foot), {0.1, 10.9, 7.8}, R(Foot), {9.6, 8, 0.6}, 2.3, Zone::RightLeg, true},
	};
	return Parts;
}

inline const std::vector<OutlinePart>& Crew()
{
	static const std::vector<OutlinePart> Parts = {
		{Head, {-2.2, -0.6, 170.4}, Head, {-2.2, 0.6, 170.4}, 10.1, Zone::Head, false},
		{Head, {1.1, -0.3, 169.9}, Head, {1.1, 0.3, 169.9}, 10.9, Zone::Head, false},
		{Head, {-1, 0, 161.5}, Head, {-1, 0, 161.5}, 6.5, Zone::Head, false},
		{Head, {4.5, 0, 161.5}, Head, {4.5, 0, 161.5}, 7.5, Zone::Head, false},
		{Head, {-0.7, -6.9, 162.9}, Head, {-0.7, 6.9, 162.9}, 4.0, Zone::Head, false},
		{Neck, {-3.5, -1.3, 150}, Neck, {-3.5, 1.3, 150}, 8.3, Zone::Neck, false},
		{Torso, {-0.2, 0, 148.3}, Torso, {-0.2, 0, 148.3}, 10.1, Zone::Neck, false},
		{Torso, {-2.7, -7.3, 142.8}, Torso, {-2.7, 7.3, 142.8}, 9.5, Zone::Thorax, false},
		{Torso, {-1.2, -7.3, 138.9}, Torso, {-1.2, 7.3, 138.9}, 11.7, Zone::Thorax, false},
		{Torso, {-4.5, -9.8, 134.6}, Torso, {-4.5, 9.8, 134.6}, 8.5, Zone::Thorax, false},
		{Torso, {0.8, -6.9, 129.8}, Torso, {0.8, 6.9, 129.8}, 12.2, Zone::Thorax, false},
		{Torso, {-2.9, -8.2, 127.6}, Torso, {-2.9, 8.2, 127.6}, 11.1, Zone::Thorax, false},
		{Torso, {-3.1, -7.6, 121.2}, Torso, {-3.1, 7.6, 121.2}, 11.0, Zone::Thorax, false},
		{Torso, {6.3, -11.1, 116.2}, Torso, {6.3, 11.1, 116.2}, 8.6, Zone::Thorax, false},
		{Torso, {-5, -6.4, 110.9}, Torso, {-5, 6.4, 110.9}, 8.9, Zone::Abdomen, false},
		{Torso, {-2.8, -7.6, 113.4}, Torso, {-2.8, 7.6, 113.4}, 10.9, Zone::Abdomen, false},
		{Torso, {-1.9, -9.5, 105.1}, Torso, {-1.9, 9.5, 105.1}, 9.4, Zone::Abdomen, false},
		{Torso, {-5.5, -2.5, 104}, Torso, {-5.5, 2.5, 104}, 8.2, Zone::Abdomen, false},
		{Torso, {6.5, -11.7, 103.7}, Torso, {6.5, 11.7, 103.7}, 7.5, Zone::Abdomen, false},
		{Hips, {2.7, -9.6, 94.6}, Hips, {2.7, 9.6, 94.6}, 7.3, Zone::Pelvis, false},
		{Hips, {1.1, 0, 83.8}, Hips, {1.1, 0, 83.8}, 2.6, Zone::Pelvis, false},
		{Torso, {-2.7, 13.7, 143.3}, R(UpperArm), {-2, 20.7, 138.9}, 7.3, Zone::Thorax, true},
		{R(UpperArm), {-1.7, 20.9, 140.5}, R(UpperArmTwist), {-1.3, 31.2, 126.5}, 6.6, Zone::RightArm, true},
		{R(UpperArmTwist), {0.6, 30.9, 129.6}, R(Elbow), {0, 36, 124.5}, 5.1, Zone::RightArm, true},
		{R(Elbow), {-1.5, 36.3, 123.2}, R(Forearm), {4.4, 41.2, 117.9}, 5.2, Zone::RightArm, true},
		{R(Forearm), {5.6, 39.9, 118.7}, R(ForearmTwist), {11.2, 45.6, 115.1}, 4.2, Zone::RightArm, true},
		{R(ForearmTwist), {10.6, 45.1, 115.5}, R(Hand), {17.3, 50.2, 110.6}, 3.3, Zone::RightArm, true},
		{R(Hand), {21.1, 52.2, 106.8}, R(Hand), {26.6, 52.8, 104.5}, 2.9, Zone::RightArm, true},
		{R(Index1), {28.8, 53, 105.7}, R(Index2), {32.6, 53.4, 102.7}, 1.1, Zone::RightArm, true},
		{R(Index2), {31.2, 53.2, 104.1}, R(Index3), {34.4, 53.3, 101.1}, 1.0, Zone::RightArm, true},
		{R(Middle2), {29.4, 55.5, 101.8}, R(Middle3), {32.7, 56.1, 98.1}, 1.0, Zone::RightArm, true},
		{R(Pinky1), {23, 56, 102.4}, R(Pinky2), {22.7, 51.7, 99.2}, 1.1, Zone::RightArm, true},
		{R(Ring2), {25.7, 55.7, 99.7}, R(Ring3), {28.5, 56.3, 97.9}, 2.0, Zone::RightArm, true},
		{R(Thumb1), {21.3, 49.4, 109.3}, R(Thumb2), {25.9, 50.7, 107.8}, 1.9, Zone::RightArm, true},
		{R(Thumb2), {23.9, 48.3, 109.1}, R(Thumb3), {30.6, 46.5, 105.8}, 1.1, Zone::RightArm, true},
		{Hips, {-4.1, -1.1, 96.6}, R(Thigh), {1, 4.5, 81.6}, 9.6, Zone::RightLeg, true},
		{R(Thigh), {-0.1, 4.6, 85.1}, R(Thigh), {1.1, 8.4, 61}, 8.3, Zone::RightLeg, true},
		{R(Thigh), {2.8, 9.4, 64.5}, R(Knee), {0.8, 9.4, 51.3}, 8.3, Zone::RightLeg, true},
		{R(Knee), {4.3, 10.1, 53}, R(Knee), {4, 10, 46.9}, 6.5, Zone::RightLeg, true},
		{Torso, {-3.8, 6.5, 99.7}, Hips, {-4.2, 12.5, 93.9}, 5.4, Zone::Pelvis, true},
		{Torso, {0.8, 14.6, 101.7}, R(Thigh), {5.9, 4.9, 90.6}, 4.8, Zone::RightLeg, true},
		{Hips, {-2.1, 0, 90.5}, R(Thigh), {-3.1, 7.7, 85}, 6.2, Zone::RightLeg, true},
		{R(Thigh), {3.9, 10.5, 87.4}, R(Thigh), {5, 10.9, 69.4}, 6.2, Zone::RightLeg, true},
		{R(Thigh), {-2.2, 12.4, 89.9}, R(Thigh), {2, 13.2, 68.9}, 4.0, Zone::RightLeg, true},
		{R(Thigh), {2.8, 1.6, 56.9}, R(Shin), {5.1, 4.4, 43.4}, 1.7, Zone::RightLeg, true},
		{R(Knee), {0.9, 10.9, 50.4}, R(Shin), {-2, 10.6, 30.8}, 6.2, Zone::RightLeg, true},
		{R(Shin), {0.4, 7.7, 48.5}, R(Shin), {-2.4, 10.9, 23.1}, 5.8, Zone::RightLeg, true},
		{R(Shin), {-1.6, 10.7, 19.7}, R(Foot), {-3.5, 10.2, 8.3}, 4.8, Zone::RightLeg, true},
		{R(Foot), {-5.8, 9.1, 3.7}, R(Foot), {11.9, 9.3, 2.8}, 3.4, Zone::RightLeg, true},
		{R(Foot), {-5.7, 11.9, 3.1}, R(Foot), {12.8, 12.8, 2.3}, 2.9, Zone::RightLeg, true},
		{R(Foot), {11.1, 7.3, 1.9}, R(Foot), {15.4, 9.6, 2.5}, 2.5, Zone::RightLeg, true},
		{R(Foot), {-0.9, 10.6, 10.4}, R(Foot), {6.3, 10.4, 3.7}, 4.1, Zone::RightLeg, true},
	};
	return Parts;
}

inline const std::vector<OutlinePart>& Of(Attire outfit)
{
	switch (outfit)
	{
	case Attire::Player: return Player();
	case Attire::GuestLongHair: return GuestLongHair();
	case Attire::Crew: return Crew();
	default: return Guest();
	}
}
}

/** The outline in the body frame, for bones that PosePerson has placed for this pose. */
inline std::vector<BodyCapsule<Zone>> BodyOutline(Attire outfit, const PersonPose& person, const BodyPose& pose)
{
	using namespace PersonBones;
	const std::vector<OutlinePart>& parts = OutlineData::Of(outfit);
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
