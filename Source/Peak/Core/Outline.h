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
		{Head, {-2.4, 0, 170.7}, Head, {-2.4, 0, 170.7}, 8.5, Zone::Head, false},
		{Head, {3.4, 0, 164.7}, Head, {3.4, 0, 164.7}, 6.8, Zone::Head, false},
		{Head, {-1.8, 0, 165.2}, Head, {-1.8, 0, 165.2}, 8.4, Zone::Head, false},
		{Head, {3, 0, 159.8}, Head, {3, 0, 159.8}, 6.2, Zone::Head, false},
		{Head, {2.2, -1.2, 171.8}, Head, {2.2, 1.2, 171.8}, 7.0, Zone::Head, false},
		{Head, {-1.2, -0.3, 157.1}, Head, {-1.2, 0.3, 157.1}, 5.6, Zone::Head, false},
		{Neck, {2.2, -0.1, 151.7}, Neck, {2.2, 0.1, 151.7}, 3.5, Zone::Neck, false},
		{Torso, {-0.4, -3.5, 141.8}, Torso, {-0.4, 3.5, 141.8}, 10.2, Zone::Thorax, false},
		{Torso, {2.4, -9.4, 130.7}, Torso, {2.4, 9.4, 130.7}, 9.2, Zone::Thorax, false},
		{Torso, {-2.9, -15.1, 140.6}, Torso, {-2.9, 15.1, 140.6}, 6.9, Zone::Thorax, false},
		{Torso, {0, -8, 135.8}, Torso, {0, 8, 135.8}, 12.0, Zone::Thorax, false},
		{Torso, {-1.1, -9.9, 129.5}, Torso, {-1.1, 9.9, 129.5}, 9.3, Zone::Thorax, false},
		{Torso, {0.4, -6.6, 124.6}, Torso, {0.4, 6.6, 124.6}, 11.6, Zone::Thorax, false},
		{Torso, {0.6, -3.3, 114.7}, Torso, {0.6, 3.3, 114.7}, 11.5, Zone::Thorax, false},
		{Torso, {0.1, -8.1, 118.3}, Torso, {0.1, 8.1, 118.3}, 9.5, Zone::Abdomen, false},
		{Torso, {-0.2, -8.9, 111.6}, Torso, {-0.2, 8.9, 111.6}, 8.4, Zone::Abdomen, false},
		{Torso, {0.2, -6.2, 105.8}, Torso, {0.2, 6.2, 105.8}, 11.5, Zone::Abdomen, false},
		{Torso, {1.4, -10.8, 103.8}, Torso, {1.4, 10.8, 103.8}, 7.5, Zone::Abdomen, false},
		{Torso, {-0.4, -10.2, 101.5}, Torso, {-0.4, 10.2, 101.5}, 8.9, Zone::Abdomen, false},
		{Torso, {2.9, -6.4, 101.6}, Torso, {2.9, 6.4, 101.6}, 10.0, Zone::Abdomen, false},
		{Hips, {0.4, 0, 83.8}, Hips, {0.4, 0, 83.8}, 2.5, Zone::Pelvis, false},
		{Torso, {-2.7, 1.3, 147.9}, R(UpperArm), {-3.3, 21.7, 137.8}, 6.1, Zone::Thorax, true},
		{R(UpperArm), {-0.6, 19, 141.7}, R(UpperArmTwist), {-1.1, 27.9, 130.5}, 7.0, Zone::RightArm, true},
		{R(UpperArmTwist), {-2.9, 25.6, 132.5}, R(Elbow), {-1.1, 36.7, 122.3}, 5.1, Zone::RightArm, true},
		{R(Elbow), {-0.9, 36.8, 122.2}, R(Forearm), {5.3, 41.6, 117.8}, 5.1, Zone::RightArm, true},
		{R(Forearm), {6.1, 41.8, 116.8}, R(ForearmTwist), {15.3, 48.3, 112.2}, 3.4, Zone::RightArm, true},
		{R(ForearmTwist), {17.5, 49, 111.4}, R(Hand), {19, 50.8, 109.3}, 2.8, Zone::RightArm, true},
		{R(Hand), {21.4, 52.5, 106.3}, R(Hand), {27.6, 52.8, 104.4}, 2.7, Zone::RightArm, true},
		{R(Index1), {22.3, 52.9, 101.4}, R(Index2), {30.3, 54.8, 100.7}, 1.4, Zone::RightArm, true},
		{R(Index2), {31.6, 53.3, 103.8}, R(Index3), {34.5, 53.3, 101}, 1.0, Zone::RightArm, true},
		{R(Pinky1), {23.8, 54.8, 101.7}, R(Pinky2), {26.1, 54.8, 99.6}, 2.5, Zone::RightArm, true},
		{R(Thumb1), {22.1, 50.1, 109.2}, R(Thumb2), {25.3, 49.5, 107.8}, 2.0, Zone::RightArm, true},
		{R(Thumb2), {25.3, 48.3, 108.7}, R(Thumb3), {30.6, 46.5, 105.6}, 1.0, Zone::RightArm, true},
		{Hips, {-0.6, -0.4, 91.7}, R(Thigh), {0, 4.5, 75.9}, 7.5, Zone::RightLeg, true},
		{R(Thigh), {-4.3, 6.6, 88}, R(Thigh), {-3, 6.8, 59.1}, 4.2, Zone::RightLeg, true},
		{R(Thigh), {3.3, 9.4, 64.9}, R(Knee), {0.1, 9.4, 50.8}, 8.1, Zone::RightLeg, true},
		{Torso, {-7.3, 6.4, 100.6}, Hips, {-0.1, 10.1, 92.6}, 5.9, Zone::Pelvis, true},
		{Torso, {0.3, 10.5, 99.1}, R(Thigh), {4.4, 8.5, 91.4}, 6.0, Zone::RightLeg, true},
		{Hips, {-4.8, 5.3, 96.3}, R(Thigh), {-1.9, 7.7, 85.4}, 6.9, Zone::RightLeg, true},
		{R(Thigh), {3.3, 9.5, 83.4}, R(Thigh), {4.1, 10.1, 70.8}, 7.2, Zone::RightLeg, true},
		{R(Thigh), {2.7, 2.1, 84.9}, R(Thigh), {-0.3, 7.8, 62.3}, 7.3, Zone::RightLeg, true},
		{R(Thigh), {4.2, 10.8, 87.9}, R(Thigh), {-0.3, 10.3, 70.1}, 5.3, Zone::RightLeg, true},
		{R(Thigh), {0.7, 5.1, 59.7}, R(Shin), {1.2, 7.6, 41.1}, 4.7, Zone::RightLeg, true},
		{R(Knee), {0.5, 10.8, 50.1}, R(Shin), {-2, 10.6, 29.2}, 6.2, Zone::RightLeg, true},
		{R(Shin), {-1.4, 9.3, 34.9}, R(Shin), {-2.6, 10.5, 19.3}, 6.2, Zone::RightLeg, true},
		{R(Shin), {-1.5, 10.5, 17.5}, R(Foot), {-4.5, 9.6, 8.4}, 6.0, Zone::RightLeg, true},
		{R(Foot), {-6.7, 8.6, 4}, R(Foot), {11.9, 8.5, 2.7}, 3.3, Zone::RightLeg, true},
		{R(Foot), {-6.3, 11.7, 3.4}, R(Foot), {11.5, 13.2, 2.4}, 2.9, Zone::RightLeg, true},
		{R(Foot), {15.2, 8.4, 2.2}, R(Foot), {14.7, 11.8, 2.3}, 2.5, Zone::RightLeg, true},
		{R(Foot), {0.5, 11.1, 13.6}, R(Foot), {6, 10.6, 3.4}, 3.7, Zone::RightLeg, true},
	};
	return Parts;
}

inline const std::vector<OutlinePart>& Guest()
{
	static const std::vector<OutlinePart> Parts = {
		{Head, {-1.5, 0, 170.4}, Head, {-1.5, 0, 170.4}, 8.6, Zone::Head, false},
		{Head, {3.8, -0.2, 171.3}, Head, {3.8, 0.2, 171.3}, 7.2, Zone::Head, false},
		{Head, {-1, -0.2, 166}, Head, {-1, 0.2, 166}, 8.5, Zone::Head, false},
		{Head, {4.7, 0, 159.1}, Head, {4.7, 0, 159.1}, 5.8, Zone::Head, false},
		{Head, {5.4, -0.1, 163.2}, Head, {5.4, 0.1, 163.2}, 5.7, Zone::Head, false},
		{Neck, {-1.8, -0.1, 153.6}, Neck, {-1.8, 0.1, 153.6}, 6.4, Zone::Neck, false},
		{Torso, {-3.8, -2.8, 149.6}, Torso, {-3.8, 2.8, 149.6}, 6.0, Zone::Neck, false},
		{Torso, {-2.9, -6.4, 143.3}, Torso, {-2.9, 6.4, 143.3}, 9.0, Zone::Thorax, false},
		{Torso, {1.4, -11.5, 138.7}, Torso, {1.4, 11.5, 138.7}, 8.6, Zone::Thorax, false},
		{Torso, {-3.5, -9.6, 137}, Torso, {-3.5, 9.6, 137}, 9.7, Zone::Thorax, false},
		{Torso, {3.7, -6.5, 130.2}, Torso, {3.7, 6.5, 130.2}, 10.4, Zone::Thorax, false},
		{Torso, {-4.3, -6, 128.8}, Torso, {-4.3, 6, 128.8}, 9.9, Zone::Thorax, false},
		{Torso, {-0.9, -3.4, 122.2}, Torso, {-0.9, 3.4, 122.2}, 13.4, Zone::Thorax, false},
		{Torso, {6.7, -5, 122}, Torso, {6.7, 5, 122}, 7.5, Zone::Thorax, false},
		{Torso, {-0.2, -2.1, 113.3}, Torso, {-0.2, 2.1, 113.3}, 14.0, Zone::Abdomen, false},
		{Torso, {-2.9, -4, 107.7}, Torso, {-2.9, 4, 107.7}, 11.1, Zone::Abdomen, false},
		{Torso, {0.3, -4.9, 104.4}, Torso, {0.3, 4.9, 104.4}, 11.4, Zone::Abdomen, false},
		{Torso, {-5, -2.7, 102.2}, Torso, {-5, 2.7, 102.2}, 9.1, Zone::Abdomen, false},
		{Hips, {-5.9, -1.3, 100.9}, Hips, {-5.9, 1.3, 100.9}, 9.0, Zone::Pelvis, false},
		{Hips, {4.8, -3.5, 95.8}, Hips, {4.8, 3.5, 95.8}, 9.2, Zone::Pelvis, false},
		{Torso, {-4.4, 13.2, 142.9}, R(UpperArm), {-2.8, 20, 138.7}, 6.4, Zone::Thorax, true},
		{R(UpperArm), {0.4, 19.4, 142.4}, R(UpperArmTwist), {-0.4, 31.4, 127.5}, 5.8, Zone::RightArm, true},
		{R(UpperArmTwist), {3.6, 36.4, 125}, R(Elbow), {-0.7, 36, 122.8}, 3.3, Zone::RightArm, true},
		{R(Elbow), {1.3, 37.1, 122.1}, R(Forearm), {6.7, 41.3, 118.9}, 3.9, Zone::RightArm, true},
		{R(Forearm), {1.6, 38.6, 119.9}, R(ForearmTwist), {14.6, 47.3, 111.9}, 3.4, Zone::RightArm, true},
		{R(ForearmTwist), {16.1, 48.5, 110.9}, R(Hand), {20, 52, 106.8}, 3.7, Zone::RightArm, true},
		{R(Hand), {19.5, 49.7, 110}, R(Hand), {27.4, 52.8, 104.4}, 2.6, Zone::RightArm, true},
		{R(Index2), {31.6, 53.4, 103.5}, R(Index3), {34.1, 53.2, 101.2}, 1.1, Zone::RightArm, true},
		{R(Middle1), {23, 53.4, 102.4}, R(Middle2), {30, 55.2, 100.6}, 1.4, Zone::RightArm, true},
		{R(Pinky1), {23.3, 55.6, 102.4}, R(Pinky2), {24.1, 55.6, 97.5}, 1.0, Zone::RightArm, true},
		{R(Ring2), {26.2, 55.9, 98.1}, R(Ring3), {28.1, 55.6, 97.8}, 1.8, Zone::RightArm, true},
		{R(Thumb1), {17.6, 48, 108.2}, R(Thumb2), {19.6, 48.7, 109.1}, 1.9, Zone::RightArm, true},
		{R(Thumb2), {23.6, 49.1, 109.5}, R(Thumb3), {30.6, 46.4, 105.7}, 1.1, Zone::RightArm, true},
		{Hips, {-2, 1, 91}, R(Thigh), {1, 7.4, 73.3}, 7.8, Zone::RightLeg, true},
		{R(Thigh), {3.1, 9.2, 74.5}, R(Thigh), {3, 9.3, 61.6}, 8.0, Zone::RightLeg, true},
		{R(Thigh), {0, 7.4, 67.8}, R(Knee), {-0.2, 9.6, 51}, 7.0, Zone::RightLeg, true},
		{R(Knee), {3.5, 11.2, 51.3}, R(Knee), {-0.6, 7.8, 47.7}, 5.0, Zone::RightLeg, true},
		{Torso, {-3.8, 8.5, 101.8}, Hips, {-0.4, 9.4, 92.8}, 6.7, Zone::Pelvis, true},
		{Torso, {6.5, 2.8, 103.1}, R(Thigh), {3.3, 9, 88.1}, 7.6, Zone::RightLeg, true},
		{Hips, {-8, 4, 96.3}, R(Thigh), {-3.8, 8.2, 86.4}, 6.3, Zone::RightLeg, true},
		{R(Thigh), {5.5, 0.3, 84.7}, R(Thigh), {4.8, 7, 78.2}, 6.4, Zone::RightLeg, true},
		{R(Thigh), {-4.1, 1, 87.2}, R(Thigh), {3.6, 10.5, 80.5}, 7.2, Zone::RightLeg, true},
		{R(Thigh), {-5.6, 8.9, 81.7}, R(Thigh), {5.7, 12.6, 70.2}, 4.0, Zone::RightLeg, true},
		{R(Thigh), {3.6, 10.3, 54.5}, R(Shin), {0, 10.3, 39.1}, 6.7, Zone::RightLeg, true},
		{R(Knee), {3.6, 11.8, 49.7}, R(Shin), {0.5, 12, 22.8}, 4.8, Zone::RightLeg, true},
		{R(Shin), {-1.9, 10.2, 34.2}, R(Shin), {-0.4, 11.4, 16.6}, 5.7, Zone::RightLeg, true},
		{R(Shin), {-2.9, 10.4, 25.4}, R(Foot), {-4.9, 10.4, 8.4}, 4.8, Zone::RightLeg, true},
		{R(Foot), {-5.9, 8.2, 3.5}, R(Foot), {13.7, 11.9, 2.6}, 3.1, Zone::RightLeg, true},
		{R(Foot), {-5.4, 11.5, 3.7}, R(Foot), {8.9, 12.6, 2.9}, 3.6, Zone::RightLeg, true},
		{R(Foot), {4.7, 8, 2.5}, R(Foot), {14.8, 8.9, 2.5}, 3.0, Zone::RightLeg, true},
		{R(Foot), {1.1, 12.2, 12.2}, R(Foot), {5.7, 9.7, 3.1}, 3.5, Zone::RightLeg, true},
	};
	return Parts;
}

inline const std::vector<OutlinePart>& GuestLongHair()
{
	static const std::vector<OutlinePart> Parts = {
		{Head, {-3.2, 0, 170.5}, Head, {-3.2, 0, 170.5}, 7.4, Zone::Head, false},
		{Head, {0.5, -0.1, 171.6}, Head, {0.5, 0.1, 171.6}, 6.9, Zone::Head, false},
		{Head, {-1.3, -0.3, 165.3}, Head, {-1.3, 0.3, 165.3}, 7.8, Zone::Head, false},
		{Head, {4.2, -0.3, 159.7}, Head, {4.2, 0.3, 159.7}, 5.0, Zone::Head, false},
		{Head, {2.5, 0, 168}, Head, {2.5, 0, 168}, 6.3, Zone::Head, false},
		{Head, {6.4, -0.3, 162.9}, Head, {6.4, 0.3, 162.9}, 3.5, Zone::Head, false},
		{Neck, {-2.2, 0, 155}, Neck, {-2.2, 0, 155}, 5.0, Zone::Neck, false},
		{Torso, {-4.1, -1.8, 146.7}, Torso, {-4.1, 1.8, 146.7}, 6.9, Zone::Neck, false},
		{Torso, {-5.3, -9, 144.7}, Torso, {-5.3, 9, 144.7}, 4.9, Zone::Thorax, false},
		{Torso, {6.8, -9.3, 129.7}, Torso, {6.8, 9.3, 129.7}, 8.4, Zone::Thorax, false},
		{Torso, {-0.8, -10.6, 137.9}, Torso, {-0.8, 10.6, 137.9}, 8.7, Zone::Thorax, false},
		{Torso, {0.6, -8.3, 131.5}, Torso, {0.6, 8.3, 131.5}, 10.1, Zone::Thorax, false},
		{Torso, {-1.4, -9.2, 126.1}, Torso, {-1.4, 9.2, 126.1}, 7.9, Zone::Thorax, false},
		{Torso, {10.7, -11.4, 126}, Torso, {10.7, 11.4, 126}, 5.0, Zone::Thorax, false},
		{Torso, {1, -5.6, 120.3}, Torso, {1, 5.6, 120.3}, 11.4, Zone::Thorax, false},
		{Torso, {-0.5, -5.1, 112}, Torso, {-0.5, 5.1, 112}, 10.6, Zone::Abdomen, false},
		{Torso, {2.3, -7.1, 113.3}, Torso, {2.3, 7.1, 113.3}, 9.0, Zone::Abdomen, false},
		{Torso, {-4, -5.2, 103.4}, Torso, {-4, 5.2, 103.4}, 7.5, Zone::Abdomen, false},
		{Torso, {0.8, -6.8, 104.6}, Torso, {0.8, 6.8, 104.6}, 10.6, Zone::Abdomen, false},
		{Hips, {-0.2, -0.6, 101.1}, Hips, {-0.2, 0.6, 101.1}, 12.6, Zone::Pelvis, false},
		{Hips, {4.9, -5.3, 93.6}, Hips, {4.9, 5.3, 93.6}, 8.5, Zone::Pelvis, false},
		{Torso, {-4, 14.2, 142.9}, R(UpperArm), {-1.4, 22, 140.6}, 5.1, Zone::Thorax, true},
		{R(UpperArm), {-0.1, 20, 143.6}, R(UpperArmTwist), {-1.8, 29.8, 126.9}, 4.1, Zone::RightArm, true},
		{R(UpperArmTwist), {0.1, 25.5, 139.9}, R(Elbow), {1.7, 37.2, 121.8}, 2.5, Zone::RightArm, true},
		{R(Elbow), {-1.1, 34.7, 123}, R(Forearm), {6.3, 38.2, 118.5}, 3.1, Zone::RightArm, true},
		{R(Forearm), {4, 35.5, 117.5}, R(ForearmTwist), {16.2, 43.9, 109.6}, 1.8, Zone::RightArm, true},
		{R(ForearmTwist), {15.3, 44.8, 108.9}, R(Hand), {18.3, 46.5, 107.7}, 1.6, Zone::RightArm, true},
		{R(Hand), {17.2, 48.6, 106.2}, R(Hand), {21.9, 52.1, 103.1}, 1.7, Zone::RightArm, true},
		{R(Index1), {25.4, 47.3, 101.7}, R(Index2), {28.4, 52.3, 101.4}, 1.0, Zone::RightArm, true},
		{R(Middle1), {23.8, 45.4, 100.4}, R(Middle2), {26.9, 55.5, 98.9}, 1.2, Zone::RightArm, true},
		{R(Pinky1), {21.1, 56.1, 100.5}, R(Pinky2), {24, 56.2, 94.1}, 1.0, Zone::RightArm, true},
		{R(Ring2), {24.7, 56.8, 98.4}, R(Ring3), {27.6, 57.8, 95.6}, 1.0, Zone::RightArm, true},
		{R(Thumb1), {22.6, 48, 105.5}, R(Thumb2), {21.2, 46.9, 106.4}, 1.4, Zone::RightArm, true},
		{R(Thumb2), {22, 45.3, 107.4}, R(Thumb3), {26.5, 45.3, 103.8}, 1.0, Zone::RightArm, true},
		{Hips, {-4.8, 8.2, 96.4}, R(Thigh), {-4.4, 8.7, 84.9}, 6.6, Zone::RightLeg, true},
		{R(Thigh), {0.5, 13.4, 86.4}, R(Thigh), {0.6, 0.2, 62.6}, 6.0, Zone::RightLeg, true},
		{R(Thigh), {8.6, 5.8, 64}, R(Knee), {1, 9.4, 53.3}, 7.6, Zone::RightLeg, true},
		{R(Knee), {-1.7, 5.6, 55.8}, R(Knee), {-8.6, 5.4, 58.5}, 6.0, Zone::RightLeg, true},
		{Torso, {-0.9, 10.3, 101.1}, Hips, {0.2, 11.9, 93.3}, 7.5, Zone::Pelvis, true},
		{Torso, {5.7, 1.8, 93.6}, R(Thigh), {-1.2, 11.7, 89.1}, 6.9, Zone::RightLeg, true},
		{Hips, {11.6, -8.2, 85.7}, R(Thigh), {-9.4, 5.1, 61.3}, 5.9, Zone::RightLeg, true},
		{R(Thigh), {7.7, 4.3, 78}, R(Thigh), {5.2, 6.2, 68.6}, 10.7, Zone::RightLeg, true},
		{R(Thigh), {-4.7, 8.3, 77}, R(Thigh), {-5.2, 3.9, 58.5}, 6.1, Zone::RightLeg, true},
		{R(Thigh), {0.3, 16.2, 90.7}, R(Thigh), {0.7, 12.6, 66.8}, 3.5, Zone::RightLeg, true},
		{R(Thigh), {2.9, 13.4, 83.2}, R(Shin), {1.4, 10.9, 46.8}, 4.6, Zone::RightLeg, true},
		{R(Knee), {0.7, 10.1, 51.4}, R(Shin), {-2.9, 11.4, 30}, 5.6, Zone::RightLeg, true},
		{R(Shin), {-6, 13.3, 28}, R(Shin), {-1.6, 11.1, 23.1}, 3.9, Zone::RightLeg, true},
		{R(Shin), {-2.8, 11.4, 22.3}, R(Foot), {-2, 10.5, 8.4}, 3.1, Zone::RightLeg, true},
		{R(Foot), {-1, 10.3, 9.6}, R(Foot), {7.4, 10.1, 1}, 2.4, Zone::RightLeg, true},
		{R(Foot), {-3.3, 11.5, 3.2}, R(Foot), {9.4, 12.3, 1.1}, 3.2, Zone::RightLeg, true},
		{R(Foot), {6.4, 8.7, 2.6}, R(Foot), {13.1, 10.4, 0.8}, 2.6, Zone::RightLeg, true},
		{R(Foot), {-4.9, 10.3, 0.6}, R(Foot), {13.8, 7.6, 0.6}, 1.9, Zone::RightLeg, true},
	};
	return Parts;
}

inline const std::vector<OutlinePart>& Crew()
{
	static const std::vector<OutlinePart> Parts = {
		{Head, {-2.3, -0.7, 170.5}, Head, {-2.3, 0.7, 170.5}, 10.0, Zone::Head, false},
		{Head, {1.7, -0.2, 170.6}, Head, {1.7, 0.2, 170.6}, 10.3, Zone::Head, false},
		{Head, {2.2, 0, 159.9}, Head, {2.2, 0, 159.9}, 8.1, Zone::Head, false},
		{Head, {4.8, -0.1, 164.6}, Head, {4.8, 0.1, 164.6}, 7.5, Zone::Head, false},
		{Head, {-0.2, -2.9, 170.1}, Head, {-0.2, 2.9, 170.1}, 8.6, Zone::Head, false},
		{Head, {-0.3, -5.7, 163.4}, Head, {-0.3, 5.7, 163.4}, 5.4, Zone::Head, false},
		{Neck, {-0.2, -0.1, 147.6}, Neck, {-0.2, 0.1, 147.6}, 10.2, Zone::Neck, false},
		{Torso, {-3.4, -0.9, 150.2}, Torso, {-3.4, 0.9, 150.2}, 8.3, Zone::Neck, false},
		{Torso, {-3.4, -8.2, 143.2}, Torso, {-3.4, 8.2, 143.2}, 8.8, Zone::Thorax, false},
		{Torso, {-3.6, -9.9, 137.3}, Torso, {-3.6, 9.9, 137.3}, 9.3, Zone::Thorax, false},
		{Torso, {1, -8.2, 129.8}, Torso, {1, 8.2, 129.8}, 11.2, Zone::Thorax, false},
		{Torso, {-3.2, -9.1, 126.6}, Torso, {-3.2, 9.1, 126.6}, 10.3, Zone::Thorax, false},
		{Torso, {-0.7, -0.5, 129.1}, Torso, {-0.7, 0.5, 129.1}, 14.5, Zone::Thorax, false},
		{Torso, {-4.1, -8.2, 118.5}, Torso, {-4.1, 8.2, 118.5}, 9.7, Zone::Abdomen, false},
		{Torso, {1.6, -5.4, 115.7}, Torso, {1.6, 5.4, 115.7}, 14.1, Zone::Abdomen, false},
		{Torso, {-2.8, -7.3, 110.6}, Torso, {-2.8, 7.3, 110.6}, 11.0, Zone::Abdomen, false},
		{Torso, {2.3, -10.9, 103.7}, Torso, {2.3, 10.9, 103.7}, 8.9, Zone::Abdomen, false},
		{Torso, {-3.7, -8.9, 104.8}, Torso, {-3.7, 8.9, 104.8}, 8.8, Zone::Abdomen, false},
		{Torso, {0, -3.3, 96.8}, Torso, {0, 3.3, 96.8}, 10.1, Zone::Abdomen, false},
		{Hips, {-3.1, -1.5, 96.7}, Hips, {-3.1, 1.5, 96.7}, 11.0, Zone::Pelvis, false},
		{Hips, {1.1, 0, 84.2}, Hips, {1.1, 0, 84.2}, 3.0, Zone::Pelvis, false},
		{Torso, {-2.6, 14.4, 143.6}, R(UpperArm), {-1.5, 21.9, 139.1}, 6.8, Zone::Thorax, true},
		{R(UpperArm), {-0.2, 20.2, 142.5}, R(UpperArmTwist), {-0.4, 32.8, 125.6}, 5.7, Zone::RightArm, true},
		{R(UpperArmTwist), {-5.3, 24, 134}, R(Elbow), {-2.3, 36.8, 122.8}, 4.2, Zone::RightArm, true},
		{R(Elbow), {-0.8, 37.2, 122.9}, R(Forearm), {5.7, 41, 118.5}, 4.6, Zone::RightArm, true},
		{R(Forearm), {-3.8, 39.4, 120}, R(ForearmTwist), {15.7, 49.9, 111.1}, 2.4, Zone::RightArm, true},
		{R(ForearmTwist), {9.1, 43.2, 116.7}, R(Hand), {18.5, 50.3, 110}, 2.9, Zone::RightArm, true},
		{R(Hand), {20.6, 51.2, 108.1}, R(Hand), {27.4, 52.9, 104.5}, 2.8, Zone::RightArm, true},
		{R(Index1), {21.3, 52.8, 101.1}, R(Index2), {30.6, 55.2, 101.2}, 1.0, Zone::RightArm, true},
		{R(Index2), {31.6, 53.3, 103.7}, R(Index3), {34.4, 53.4, 101.1}, 1.0, Zone::RightArm, true},
		{R(Middle1), {21.1, 50.6, 103}, R(Middle2), {28.7, 55.6, 98.8}, 1.1, Zone::RightArm, true},
		{R(Pinky1), {23.5, 55.5, 102.3}, R(Pinky2), {24.5, 55.9, 99.7}, 1.6, Zone::RightArm, true},
		{R(Ring2), {26.1, 55, 95.5}, R(Ring3), {27.2, 55.6, 98.4}, 1.0, Zone::RightArm, true},
		{R(Thumb1), {22.2, 50.2, 109}, R(Thumb2), {25.3, 49, 107.8}, 2.1, Zone::RightArm, true},
		{R(Thumb2), {26, 48, 108.2}, R(Thumb3), {30.6, 46.6, 105.6}, 1.0, Zone::RightArm, true},
		{Hips, {-3, 11.9, 94.6}, R(Thigh), {-0.8, 4.5, 75.5}, 6.7, Zone::RightLeg, true},
		{R(Thigh), {2.8, 9, 85.5}, R(Thigh), {0.5, 7.3, 64}, 8.2, Zone::RightLeg, true},
		{R(Thigh), {3.1, 9.3, 69}, R(Knee), {0.9, 9.3, 50}, 8.3, Zone::RightLeg, true},
		{R(Knee), {4.3, 9.8, 52.8}, R(Knee), {4.1, 10.1, 46.9}, 6.4, Zone::RightLeg, true},
		{Torso, {5.2, 7.2, 101.7}, Hips, {-1.1, 10.3, 93.8}, 7.2, Zone::Pelvis, true},
		{Torso, {2.7, -2.9, 92.6}, R(Thigh), {3.3, 4.9, 73.3}, 6.6, Zone::RightLeg, true},
		{Hips, {4.4, 9.7, 95.6}, R(Thigh), {-2, 6.2, 70.5}, 5.9, Zone::RightLeg, true},
		{R(Thigh), {-2, 8.8, 84.4}, R(Thigh), {4.8, 11.1, 75.3}, 6.4, Zone::RightLeg, true},
		{R(Thigh), {-2.7, -1.1, 85.8}, R(Thigh), {-3.3, 6.9, 75.2}, 5.2, Zone::RightLeg, true},
		{R(Thigh), {-4.9, 7.4, 85.9}, R(Thigh), {4.9, 12.3, 79.6}, 4.6, Zone::RightLeg, true},
		{R(Thigh), {4.5, 6.2, 54.2}, R(Shin), {0.2, 8.4, 40.3}, 5.5, Zone::RightLeg, true},
		{R(Knee), {3, 11.7, 53.7}, R(Shin), {-1.9, 10.6, 30.8}, 6.1, Zone::RightLeg, true},
		{R(Shin), {-0.9, 9, 40.3}, R(Shin), {-2.6, 10.6, 23}, 5.8, Zone::RightLeg, true},
		{R(Shin), {-0.4, 11.3, 29.4}, R(Foot), {-3.5, 10.2, 8.3}, 4.7, Zone::RightLeg, true},
		{R(Foot), {-6.2, 8.7, 3.6}, R(Foot), {12.7, 8.4, 2.5}, 3.1, Zone::RightLeg, true},
		{R(Foot), {-6.2, 11, 3.6}, R(Foot), {8.6, 13, 2.6}, 3.2, Zone::RightLeg, true},
		{R(Foot), {12.5, 13.1, 2.4}, R(Foot), {15.2, 9.8, 2.4}, 2.8, Zone::RightLeg, true},
		{R(Foot), {0.4, 10.7, 9.4}, R(Foot), {5.3, 10.5, 3.8}, 4.1, Zone::RightLeg, true},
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
