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
		{Head, {-2.2, -0.5, 170.5}, Head, {-2.2, 0.5, 170.5}, 10.1, Zone::Head, false},
		{Head, {1.8, -0.4, 170.5}, Head, {1.8, 0.4, 170.5}, 10.2, Zone::Head, false},
		{Head, {-1.5, -0.1, 161.5}, Head, {-1.5, 0.1, 161.5}, 6.1, Zone::Head, false},
		{Head, {4.3, 0, 161.7}, Head, {4.3, 0, 161.7}, 7.8, Zone::Head, false},
		{Head, {-0.5, -2.6, 170.2}, Head, {-0.5, 2.6, 170.2}, 8.9, Zone::Head, false},
		{Head, {-0.6, -7.4, 162.9}, Head, {-0.6, 7.4, 162.9}, 3.8, Zone::Head, false},
		{Neck, {-3.6, -1.2, 150}, Neck, {-3.6, 1.2, 150}, 8.3, Zone::Neck, false},
		{Torso, {1.6, 0, 150.5}, Torso, {1.6, 0, 150.5}, 7.8, Zone::Neck, false},
		{Torso, {-2.8, -9.1, 142.5}, Torso, {-2.8, 9.1, 142.5}, 9.2, Zone::Thorax, false},
		{Torso, {-0.8, -0.3, 145.5}, Torso, {-0.8, 0.3, 145.5}, 11.5, Zone::Thorax, false},
		{Torso, {-4.3, -9.3, 129.8}, Torso, {-4.3, 9.3, 129.8}, 9.4, Zone::Thorax, false},
		{Torso, {4.3, -6.7, 129.6}, Torso, {4.3, 6.7, 129.6}, 9.9, Zone::Thorax, false},
		{Torso, {-3.1, -9.4, 137.3}, Torso, {-3.1, 9.4, 137.3}, 9.8, Zone::Thorax, false},
		{Torso, {0, -11, 127.7}, Torso, {0, 11, 127.7}, 8.5, Zone::Thorax, false},
		{Torso, {-4.5, -9.1, 123.1}, Torso, {-4.5, 9.1, 123.1}, 9.4, Zone::Thorax, false},
		{Torso, {4.6, -10.1, 117}, Torso, {4.6, 10.1, 117}, 9.4, Zone::Thorax, false},
		{Torso, {-4, -8.1, 115.2}, Torso, {-4, 8.1, 115.2}, 9.8, Zone::Abdomen, false},
		{Torso, {-3.3, -2.1, 104.8}, Torso, {-3.3, 2.1, 104.8}, 10.5, Zone::Abdomen, false},
		{Torso, {-1.6, -8.8, 104.7}, Torso, {-1.6, 8.8, 104.7}, 9.9, Zone::Abdomen, false},
		{Torso, {2.3, -12.6, 102.3}, Torso, {2.3, 12.6, 102.3}, 7.0, Zone::Abdomen, false},
		{Torso, {-0.7, -5.7, 110.4}, Torso, {-0.7, 5.7, 110.4}, 13.2, Zone::Abdomen, false},
		{Torso, {7, -9.1, 103}, Torso, {7, 9.1, 103}, 7.6, Zone::Abdomen, false},
		{Hips, {3.2, -8.9, 94.3}, Hips, {3.2, 8.9, 94.3}, 7.4, Zone::Pelvis, false},
		{Hips, {0.9, 0, 83.9}, Hips, {0.9, 0, 83.9}, 2.7, Zone::Pelvis, false},
		{Torso, {-2, 14.9, 143.4}, R(UpperArm), {-1.6, 22.2, 138.9}, 6.9, Zone::Thorax, true},
		{R(UpperArm), {-2.5, 20.7, 139.8}, R(UpperArmTwist), {-0.3, 31, 126.7}, 6.7, Zone::RightArm, true},
		{R(UpperArmTwist), {-3.1, 27.4, 129.4}, R(Elbow), {-0.5, 36.8, 123.1}, 5.6, Zone::RightArm, true},
		{R(Elbow), {-0.6, 36.7, 122.6}, R(Forearm), {5.5, 41.5, 117.8}, 5.2, Zone::RightArm, true},
		{R(Forearm), {6.6, 42.7, 116.9}, R(ForearmTwist), {12.4, 46.1, 114.3}, 4.1, Zone::RightArm, true},
		{R(ForearmTwist), {11.6, 46.9, 114}, R(Hand), {17.3, 49.8, 110.8}, 3.1, Zone::RightArm, true},
		{R(Hand), {21.1, 51.5, 107.6}, R(Hand), {25.6, 52.3, 105.3}, 3.2, Zone::RightArm, true},
		{R(Index1), {28.8, 53.1, 105.6}, R(Index2), {31.9, 53.2, 103.2}, 1.2, Zone::RightArm, true},
		{R(Index2), {31.2, 53.4, 104}, R(Index3), {34.5, 53.3, 100.8}, 1.0, Zone::RightArm, true},
		{R(Middle1), {25, 54.2, 103.5}, R(Middle2), {30.2, 55, 99.5}, 2.2, Zone::RightArm, true},
		{R(Pinky1), {23.4, 55.7, 102.2}, R(Pinky2), {23, 51.7, 99.5}, 1.5, Zone::RightArm, true},
		{R(Ring2), {25.5, 56.2, 99.2}, R(Ring3), {29.1, 57.1, 97.3}, 1.5, Zone::RightArm, true},
		{R(Thumb2), {21.5, 49.5, 110.4}, R(Thumb3), {30.3, 46.5, 105.9}, 1.2, Zone::RightArm, true},
		{Hips, {-5.4, 3.1, 96.7}, R(Thigh), {-0.1, 3.2, 84.2}, 8.9, Zone::RightLeg, true},
		{R(Thigh), {3, 9, 85.4}, R(Thigh), {2.8, 9.6, 60}, 8.1, Zone::RightLeg, true},
		{R(Thigh), {0.8, 8.3, 61.6}, R(Knee), {2.2, 9.7, 52.2}, 8.3, Zone::RightLeg, true},
		{R(Knee), {2.3, 7, 54.1}, R(Knee), {4.5, 9.7, 46.9}, 6.4, Zone::RightLeg, true},
		{Torso, {1.3, 7.6, 99.8}, Hips, {-2.2, 11.5, 94.1}, 6.6, Zone::Pelvis, true},
		{Hips, {-2.4, 0.1, 90.4}, R(Thigh), {-3.5, 7.6, 85.1}, 6.0, Zone::RightLeg, true},
		{R(Thigh), {0.6, 8.9, 88.1}, R(Thigh), {-0.4, 6.1, 74.4}, 8.1, Zone::RightLeg, true},
		{R(Thigh), {2.8, 1.8, 84.4}, R(Thigh), {-0.6, 6.9, 65.3}, 7.0, Zone::RightLeg, true},
		{R(Thigh), {-1.6, 5.1, 50.3}, R(Shin), {-0.3, 6.8, 34.5}, 3.5, Zone::RightLeg, true},
		{R(Knee), {0.3, 11, 50.1}, R(Shin), {-2.1, 10.4, 27.7}, 6.3, Zone::RightLeg, true},
		{R(Shin), {-2.9, 10.6, 28.9}, R(Shin), {-2.3, 10.8, 17.8}, 5.3, Zone::RightLeg, true},
		{R(Shin), {-1.3, 10.5, 15.5}, R(Foot), {-4.1, 10.1, 8}, 4.4, Zone::RightLeg, true},
		{R(Foot), {-6.4, 8.8, 3.3}, R(Foot), {13.8, 8.2, 2.5}, 2.9, Zone::RightLeg, true},
		{R(Foot), {-5.9, 11.8, 3.1}, R(Foot), {10.8, 13.4, 2.4}, 2.8, Zone::RightLeg, true},
		{R(Foot), {13.9, 12.6, 2.3}, R(Foot), {15.4, 9.4, 2.4}, 2.5, Zone::RightLeg, true},
		{R(Foot), {-0.6, 10.6, 10.4}, R(Foot), {7.3, 11, 3.5}, 3.8, Zone::RightLeg, true},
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
