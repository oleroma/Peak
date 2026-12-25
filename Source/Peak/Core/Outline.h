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
		{Head, {-1.8, 0, 165.5}, Head, {-1.8, 0, 165.5}, 8.5, Zone::Head, false},
		{Head, {1.5, -0.6, 171.2}, Head, {1.5, 0.6, 171.2}, 7.9, Zone::Head, false},
		{Head, {-0.2, 0, 157.2}, Head, {-0.2, 0, 157.2}, 6.2, Zone::Head, false},
		{Head, {4.3, -0.2, 158.6}, Head, {4.3, 0.2, 158.6}, 4.9, Zone::Head, false},
		{Head, {-3.4, -0.9, 171.5}, Head, {-3.4, 0.9, 171.5}, 7.1, Zone::Head, false},
		{Head, {5.1, 0, 163.5}, Head, {5.1, 0, 163.5}, 5.2, Zone::Head, false},
		{Torso, {-1.1, -0.8, 145.9}, Torso, {-1.1, 0.8, 145.9}, 8.5, Zone::Neck, false},
		{Torso, {-3.1, -16.7, 142.4}, Torso, {-3.1, 16.7, 142.4}, 5.3, Zone::Thorax, false},
		{Torso, {-0.4, -5.1, 139.6}, Torso, {-0.4, 5.1, 139.6}, 11.0, Zone::Thorax, false},
		{Torso, {-2.1, -11, 136.9}, Torso, {-2.1, 11, 136.9}, 9.2, Zone::Thorax, false},
		{Torso, {0.5, -7.2, 129.4}, Torso, {0.5, 7.2, 129.4}, 11.9, Zone::Thorax, false},
		{Torso, {-1.7, -4.1, 119.8}, Torso, {-1.7, 4.1, 119.8}, 9.5, Zone::Thorax, false},
		{Torso, {0.1, -7.8, 122.5}, Torso, {0.1, 7.8, 122.5}, 10.3, Zone::Thorax, false},
		{Torso, {3.5, -3.2, 119}, Torso, {3.5, 3.2, 119}, 9.0, Zone::Thorax, false},
		{Torso, {0.1, -8.2, 117.8}, Torso, {0.1, 8.2, 117.8}, 9.3, Zone::Abdomen, false},
		{Torso, {0.1, -6.6, 111}, Torso, {0.1, 6.6, 111}, 10.6, Zone::Abdomen, false},
		{Torso, {0.7, -9, 104}, Torso, {0.7, 9, 104}, 9.4, Zone::Abdomen, false},
		{Torso, {-3.9, -6, 101.8}, Torso, {-3.9, 6, 101.8}, 9.2, Zone::Abdomen, false},
		{Torso, {-1.6, -12.4, 100.5}, Torso, {-1.6, 12.4, 100.5}, 6.7, Zone::Abdomen, false},
		{Hips, {1.9, -1.1, 107.9}, Hips, {1.9, 1.1, 107.9}, 10.9, Zone::Pelvis, false},
		{Torso, {-7.4, 2.2, 133.2}, R(UpperArm), {-4, 22.5, 138.6}, 5.0, Zone::Thorax, true},
		{R(UpperArm), {-0.7, 19.9, 142.1}, R(UpperArmTwist), {0.8, 30.3, 128.4}, 6.2, Zone::RightArm, true},
		{R(UpperArmTwist), {-3.4, 25.9, 132.1}, R(Elbow), {-0.3, 36.4, 122.7}, 5.5, Zone::RightArm, true},
		{R(Elbow), {2.1, 37.7, 122.1}, R(Forearm), {6.9, 42.5, 116.8}, 4.9, Zone::RightArm, true},
		{R(Forearm), {0.8, 40.3, 120.3}, R(ForearmTwist), {12.1, 45.9, 114.3}, 4.1, Zone::RightArm, true},
		{R(ForearmTwist), {14.5, 46.8, 113.6}, R(Hand), {19, 50.6, 109.5}, 3.1, Zone::RightArm, true},
		{R(Hand), {22.4, 50.3, 108.5}, R(Hand), {27.2, 52.9, 105}, 2.5, Zone::RightArm, true},
		{R(Index1), {29.7, 53, 105.1}, R(Index2), {25.7, 54.6, 99.1}, 1.3, Zone::RightArm, true},
		{R(Index2), {31.4, 53.4, 104}, R(Index3), {34.4, 53.4, 101.1}, 1.0, Zone::RightArm, true},
		{R(Middle1), {25.6, 55.1, 103.4}, R(Middle2), {29.5, 55.5, 99.8}, 1.6, Zone::RightArm, true},
		{R(Middle2), {29.3, 54.9, 102.1}, R(Middle3), {32.4, 56, 98}, 1.1, Zone::RightArm, true},
		{R(Pinky1), {22, 50.5, 102}, R(Pinky2), {24.4, 55.2, 101.1}, 1.9, Zone::RightArm, true},
		{R(Ring2), {25.3, 56.4, 99}, R(Ring3), {29.2, 57.3, 97}, 1.2, Zone::RightArm, true},
		{R(Thumb1), {21.7, 51.1, 104.5}, R(Thumb2), {25.4, 50, 107.6}, 2.0, Zone::RightArm, true},
		{R(Thumb2), {24.9, 48.2, 108.7}, R(Thumb3), {30.5, 46.5, 105.8}, 1.0, Zone::RightArm, true},
		{Hips, {-2.5, 4.4, 96.7}, R(Thigh), {0.8, 4.5, 81.6}, 9.5, Zone::RightLeg, true},
		{R(Thigh), {2.5, 7.6, 89.2}, R(Thigh), {2.2, 9.3, 57}, 8.4, Zone::RightLeg, true},
		{R(Thigh), {3.3, 9.8, 64.5}, R(Knee), {0, 8.9, 50.7}, 7.7, Zone::RightLeg, true},
		{R(Knee), {0.9, 13.6, 54}, R(Knee), {2.1, 13.5, 51.4}, 4.2, Zone::RightLeg, true},
		{Torso, {4.2, 9.3, 100.8}, Hips, {-0.6, 8.4, 93.8}, 7.6, Zone::Pelvis, true},
		{Hips, {0.9, 0, 87.5}, R(Thigh), {-0.3, 4.9, 63.1}, 4.9, Zone::RightLeg, true},
		{R(Thigh), {3.7, 10.2, 82.2}, R(Thigh), {4.2, 10.7, 68.4}, 6.6, Zone::RightLeg, true},
		{R(Thigh), {-4.2, 5.7, 76.9}, R(Thigh), {-3.7, 7, 60}, 3.9, Zone::RightLeg, true},
		{R(Thigh), {-2.6, 9.7, 88.8}, R(Thigh), {-1.9, 7.7, 73.8}, 5.3, Zone::RightLeg, true},
		{R(Thigh), {2.3, 8.4, 50.2}, R(Shin), {-0.9, 9.2, 37.5}, 6.0, Zone::RightLeg, true},
		{R(Knee), {0.6, 11.2, 50.5}, R(Shin), {-2.3, 9.6, 27.3}, 6.2, Zone::RightLeg, true},
		{R(Shin), {-1.1, 10.7, 32.6}, R(Shin), {-4.6, 9.7, 7.8}, 5.8, Zone::RightLeg, true},
		{R(Shin), {-2.6, 12, 29.3}, R(Foot), {1.3, 10.5, 9.1}, 4.9, Zone::RightLeg, true},
		{R(Foot), {-6.7, 8.7, 4.1}, R(Foot), {11.6, 9, 2.7}, 3.4, Zone::RightLeg, true},
		{R(Foot), {-6.3, 11.9, 3}, R(Foot), {11, 13.6, 2}, 2.6, Zone::RightLeg, true},
		{R(Foot), {14.2, 11.8, 2.5}, R(Foot), {14.8, 8.5, 2.5}, 2.8, Zone::RightLeg, true},
		{R(Foot), {-2.2, 8.3, 9.7}, R(Foot), {4.1, 10.5, 5.7}, 4.5, Zone::RightLeg, true},
	};
	return Parts;
}

inline const std::vector<OutlinePart>& Guest()
{
	static const std::vector<OutlinePart> Parts = {
		{Head, {-1.2, 0, 167.2}, Head, {-1.2, 0, 167.2}, 9.0, Zone::Head, false},
		{Head, {3.5, 0, 171.2}, Head, {3.5, 0, 171.2}, 7.4, Zone::Head, false},
		{Head, {-3.8, 0, 161.7}, Head, {-3.8, 0, 161.7}, 4.7, Zone::Head, false},
		{Head, {4.7, 0, 159.5}, Head, {4.7, 0, 159.5}, 5.9, Zone::Head, false},
		{Head, {-2.3, -0.7, 171.3}, Head, {-2.3, 0.7, 171.3}, 7.5, Zone::Head, false},
		{Head, {7.4, -0.1, 163}, Head, {7.4, 0.1, 163}, 4.1, Zone::Head, false},
		{Neck, {-1.6, 0, 152.4}, Neck, {-1.6, 0, 152.4}, 7.0, Zone::Neck, false},
		{Torso, {-3.1, -4.8, 145.9}, Torso, {-3.1, 4.8, 145.9}, 8.0, Zone::Neck, false},
		{Torso, {-2.3, -10.9, 142}, Torso, {-2.3, 10.9, 142}, 9.6, Zone::Thorax, false},
		{Torso, {-1.7, -8.5, 139}, Torso, {-1.7, 8.5, 139}, 11.2, Zone::Thorax, false},
		{Torso, {-5.6, -7.9, 133.3}, Torso, {-5.6, 7.9, 133.3}, 8.1, Zone::Thorax, false},
		{Torso, {4.6, -7.1, 131.5}, Torso, {4.6, 7.1, 131.5}, 9.1, Zone::Thorax, false},
		{Torso, {-3.6, -5.6, 127.3}, Torso, {-3.6, 5.6, 127.3}, 10.6, Zone::Thorax, false},
		{Torso, {3, -5, 124.3}, Torso, {3, 5, 124.3}, 11.0, Zone::Thorax, false},
		{Torso, {-4.4, -6.1, 122.3}, Torso, {-4.4, 6.1, 122.3}, 9.4, Zone::Thorax, false},
		{Torso, {-0.3, -6.9, 117.6}, Torso, {-0.3, 6.9, 117.6}, 9.7, Zone::Thorax, false},
		{Torso, {-4.2, -4.8, 114.6}, Torso, {-4.2, 4.8, 114.6}, 9.7, Zone::Abdomen, false},
		{Torso, {4.3, -3.9, 113.4}, Torso, {4.3, 3.9, 113.4}, 9.5, Zone::Abdomen, false},
		{Torso, {-3.1, -4, 107.3}, Torso, {-3.1, 4, 107.3}, 10.9, Zone::Abdomen, false},
		{Torso, {0, -6.8, 109.1}, Torso, {0, 6.8, 109.1}, 9.5, Zone::Abdomen, false},
		{Torso, {4.3, -4.1, 103.9}, Torso, {4.3, 4.1, 103.9}, 9.5, Zone::Abdomen, false},
		{Hips, {-3.8, -1.2, 103.7}, Hips, {-3.8, 1.2, 103.7}, 11.3, Zone::Pelvis, false},
		{Hips, {5.2, -5.8, 93.6}, Hips, {5.2, 5.8, 93.6}, 8.2, Zone::Pelvis, false},
		{Hips, {-3.2, 0, 88.4}, Hips, {-3.2, 0, 88.4}, 5.7, Zone::Pelvis, false},
		{Torso, {-2.4, 15.8, 143.8}, R(UpperArm), {-1, 21.5, 139.7}, 6.2, Zone::Thorax, true},
		{R(UpperArm), {-0.1, 22.4, 138.1}, R(UpperArmTwist), {0, 28.2, 130.2}, 6.1, Zone::RightArm, true},
		{R(UpperArmTwist), {-5, 18.7, 138.5}, R(Elbow), {1.8, 35.8, 123.2}, 5.3, Zone::RightArm, true},
		{R(Elbow), {1.2, 36.2, 122.7}, R(Forearm), {5.8, 40.6, 118.8}, 4.7, Zone::RightArm, true},
		{R(Forearm), {4.8, 40.6, 118.9}, R(ForearmTwist), {13.7, 46.8, 112.2}, 4.2, Zone::RightArm, true},
		{R(ForearmTwist), {15.5, 48.1, 111.1}, R(Hand), {18.4, 50.2, 109}, 4.0, Zone::RightArm, true},
		{R(Hand), {21.7, 48.9, 110.1}, R(Hand), {28.2, 52.9, 105}, 1.7, Zone::RightArm, true},
		{R(Index2), {30.9, 53.3, 104.1}, R(Index3), {34.3, 53.3, 101.1}, 1.0, Zone::RightArm, true},
		{R(Middle1), {25.4, 52.8, 103.4}, R(Middle2), {28, 54.1, 100.8}, 2.1, Zone::RightArm, true},
		{R(Middle2), {29.7, 55.4, 101.5}, R(Middle3), {32.4, 55.9, 98}, 1.0, Zone::RightArm, true},
		{R(Pinky1), {22.3, 52.4, 101.7}, R(Pinky2), {23.7, 54.9, 101.1}, 1.6, Zone::RightArm, true},
		{R(Ring2), {25.7, 55.8, 99.7}, R(Ring3), {28.8, 56.7, 97.5}, 1.7, Zone::RightArm, true},
		{R(Thumb1), {21.2, 50.1, 105}, R(Thumb2), {25.1, 49.2, 107.6}, 2.3, Zone::RightArm, true},
		{R(Thumb2), {23.4, 48.5, 109.7}, R(Thumb3), {30.7, 46.4, 105.6}, 1.0, Zone::RightArm, true},
		{Hips, {-5.9, 1.8, 97.8}, R(Thigh), {-1.6, 6.2, 86.5}, 9.3, Zone::RightLeg, true},
		{R(Thigh), {0.7, 6.5, 81.1}, R(Thigh), {1, 8.6, 61.9}, 7.8, Zone::RightLeg, true},
		{R(Thigh), {4, 9.5, 64.8}, R(Knee), {1, 9.8, 51.3}, 7.4, Zone::RightLeg, true},
		{Torso, {-1.7, 8.2, 101.8}, Hips, {-2.1, 7.9, 94.6}, 8.0, Zone::Pelvis, true},
		{Torso, {9.7, 5.1, 98.5}, R(Thigh), {4.8, 11.4, 89.8}, 4.5, Zone::RightLeg, true},
		{Hips, {0.9, -0.9, 88.6}, R(Thigh), {4.9, 4, 79.2}, 5.9, Zone::RightLeg, true},
		{R(Thigh), {3.3, 9.7, 82.8}, R(Thigh), {3.8, 9.7, 68.8}, 7.4, Zone::RightLeg, true},
		{R(Thigh), {-4.8, 3.1, 85.1}, R(Thigh), {-3.2, 8, 82.2}, 6.5, Zone::RightLeg, true},
		{R(Thigh), {2.8, 11.4, 92}, R(Thigh), {3.6, 12.9, 79}, 4.7, Zone::RightLeg, true},
		{R(Thigh), {-5.3, 7.1, 65}, R(Shin), {-4.3, 7.3, 46.5}, 2.0, Zone::RightLeg, true},
		{R(Knee), {1.8, 10.3, 50}, R(Shin), {-0.6, 10.5, 33.2}, 6.7, Zone::RightLeg, true},
		{R(Shin), {1, 11.5, 37.6}, R(Shin), {-0.2, 11.4, 16.6}, 5.4, Zone::RightLeg, true},
		{R(Shin), {-2.8, 10.1, 27.5}, R(Foot), {-5.1, 10.5, 8.7}, 4.7, Zone::RightLeg, true},
		{R(Foot), {-6, 8.5, 3.5}, R(Foot), {14.3, 8.4, 2.5}, 3.1, Zone::RightLeg, true},
		{R(Foot), {-5.9, 11.6, 3.2}, R(Foot), {12.1, 13.1, 2.5}, 3.1, Zone::RightLeg, true},
		{R(Foot), {6.5, 10.7, 5.2}, R(Foot), {15.2, 10.9, 2.4}, 2.7, Zone::RightLeg, true},
		{R(Foot), {1.1, 11.5, 11.9}, R(Foot), {3.4, 10.8, 6.6}, 3.9, Zone::RightLeg, true},
	};
	return Parts;
}

inline const std::vector<OutlinePart>& GuestLongHair()
{
	static const std::vector<OutlinePart> Parts = {
		{Head, {-3.6, 0, 169.8}, Head, {-3.6, 0, 169.8}, 7.2, Zone::Head, false},
		{Head, {0.3, 0, 170.9}, Head, {0.3, 0, 170.9}, 7.4, Zone::Head, false},
		{Head, {-1.6, -0.9, 164.5}, Head, {-1.6, 0.9, 164.5}, 7.3, Zone::Head, false},
		{Head, {3.6, 0, 161.1}, Head, {3.6, 0, 161.1}, 6.0, Zone::Head, false},
		{Head, {-2.7, -0.7, 172.1}, Head, {-2.7, 0.7, 172.1}, 6.1, Zone::Head, false},
		{Head, {3.1, -0.2, 167.5}, Head, {3.1, 0.2, 167.5}, 5.8, Zone::Head, false},
		{Neck, {-1.6, 0, 154.1}, Neck, {-1.6, 0, 154.1}, 5.3, Zone::Neck, false},
		{Torso, {-4.1, -4.3, 148.8}, Torso, {-4.1, 4.3, 148.8}, 4.0, Zone::Neck, false},
		{Torso, {-3.6, -9.9, 144}, Torso, {-3.6, 9.9, 144}, 6.4, Zone::Thorax, false},
		{Torso, {-1.2, -11.8, 140.9}, Torso, {-1.2, 11.8, 140.9}, 8.1, Zone::Thorax, false},
		{Torso, {-1.5, -10, 135.8}, Torso, {-1.5, 10, 135.8}, 7.9, Zone::Thorax, false},
		{Torso, {7.3, -10, 129.9}, Torso, {7.3, 10, 129.9}, 7.7, Zone::Thorax, false},
		{Torso, {-1.2, -9.6, 129.4}, Torso, {-1.2, 9.6, 129.4}, 8.1, Zone::Thorax, false},
		{Torso, {3.8, -10.3, 135.1}, Torso, {3.8, 10.3, 135.1}, 7.2, Zone::Thorax, false},
		{Torso, {-1, -6.2, 117}, Torso, {-1, 6.2, 117}, 9.6, Zone::Thorax, false},
		{Torso, {6.7, -9.5, 122.9}, Torso, {6.7, 9.5, 122.9}, 7.2, Zone::Thorax, false},
		{Torso, {-1, -8.1, 123.4}, Torso, {-1, 8.1, 123.4}, 8.8, Zone::Abdomen, false},
		{Torso, {2.8, -7.7, 114.2}, Torso, {2.8, 7.7, 114.2}, 8.4, Zone::Abdomen, false},
		{Torso, {-2.2, -6.5, 110.4}, Torso, {-2.2, 6.5, 110.4}, 8.5, Zone::Abdomen, false},
		{Torso, {0.8, -6.9, 105.9}, Torso, {0.8, 6.9, 105.9}, 10.3, Zone::Abdomen, false},
		{Torso, {-3.4, -5.4, 103.4}, Torso, {-3.4, 5.4, 103.4}, 8.0, Zone::Abdomen, false},
		{Hips, {-0.5, -2.2, 103.4}, Hips, {-0.5, 2.2, 103.4}, 11.8, Zone::Pelvis, false},
		{Torso, {-3.2, 14.9, 144.4}, R(UpperArm), {-2.6, 21.9, 140.5}, 5.1, Zone::Thorax, true},
		{R(UpperArm), {-2.1, 22.2, 140.9}, R(UpperArmTwist), {-0.3, 27.1, 133.2}, 4.5, Zone::RightArm, true},
		{R(UpperArmTwist), {0.2, 27.4, 133.5}, R(Elbow), {0.4, 35.9, 122.9}, 3.8, Zone::RightArm, true},
		{R(Elbow), {-1.5, 34.3, 122.9}, R(Forearm), {8.3, 39, 116.2}, 3.1, Zone::RightArm, true},
		{R(Forearm), {6.5, 37.8, 118.2}, R(ForearmTwist), {16.9, 43.9, 109.5}, 1.7, Zone::RightArm, true},
		{R(ForearmTwist), {9.1, 41, 111.9}, R(Hand), {22.5, 48.6, 104.8}, 1.4, Zone::RightArm, true},
		{R(Hand), {16.3, 46.5, 107.7}, R(Hand), {23, 51.8, 103.5}, 1.8, Zone::RightArm, true},
		{R(Index1), {25.6, 50.1, 103}, R(Index2), {28.9, 52.3, 100.5}, 1.0, Zone::RightArm, true},
		{R(Middle1), {21.5, 51.9, 98}, R(Middle2), {26.5, 45.3, 91.9}, 1.0, Zone::RightArm, true},
		{R(Pinky1), {24.3, 54.8, 99.8}, R(Pinky2), {21.9, 54.8, 98.3}, 1.6, Zone::RightArm, true},
		{R(Thumb1), {21.8, 48.7, 102.7}, R(Thumb2), {21.2, 44.8, 107}, 1.7, Zone::RightArm, true},
		{R(Thumb2), {21.6, 45.3, 107.6}, R(Thumb3), {26.7, 45.3, 103.9}, 1.0, Zone::RightArm, true},
		{Hips, {-3.4, 6, 97.9}, R(Thigh), {-1.8, 8.1, 85.2}, 9.1, Zone::RightLeg, true},
		{R(Thigh), {4.3, 5.6, 70.8}, R(Thigh), {-2.9, 4.8, 62.7}, 10.9, Zone::RightLeg, true},
		{R(Thigh), {9.5, 7.2, 70.9}, R(Knee), {2.8, 7.8, 57.3}, 7.7, Zone::RightLeg, true},
		{Torso, {-0.5, 11.4, 100.9}, Hips, {-0.9, 12.5, 94}, 6.9, Zone::Pelvis, true},
		{Torso, {7.6, -0.1, 93.8}, R(Thigh), {-7.8, 6.3, 73.6}, 7.2, Zone::RightLeg, true},
		{Hips, {3.3, 11.1, 93.5}, R(Thigh), {-2.6, 6.6, 89.7}, 6.8, Zone::RightLeg, true},
		{R(Thigh), {-0.4, 13.6, 88.8}, R(Thigh), {4.7, 9.3, 64.4}, 6.1, Zone::RightLeg, true},
		{R(Thigh), {1.9, 9.1, 84.9}, R(Thigh), {5.9, 3.5, 68.2}, 8.8, Zone::RightLeg, true},
		{R(Thigh), {-1.9, 12.2, 89.2}, R(Thigh), {3.3, 12, 53.9}, 5.0, Zone::RightLeg, true},
		{R(Thigh), {1.9, 8.9, 63.7}, R(Shin), {-4.9, 10.9, 30.9}, 3.2, Zone::RightLeg, true},
		{R(Knee), {1.9, 10, 51.2}, R(Shin), {-2.5, 11.5, 31.3}, 5.4, Zone::RightLeg, true},
		{R(Shin), {-0.1, 11.7, 33.9}, R(Shin), {-2, 11.1, 19.9}, 3.7, Zone::RightLeg, true},
		{R(Shin), {-4.9, 11.8, 31.2}, R(Foot), {-1.3, 10.4, 9.1}, 2.9, Zone::RightLeg, true},
		{R(Foot), {-3.7, 11.3, 1.3}, R(Foot), {11.7, 11.7, 1.2}, 3.0, Zone::RightLeg, true},
		{R(Foot), {-3.8, 11, 4.8}, R(Foot), {9.8, 7.9, 0.7}, 2.5, Zone::RightLeg, true},
		{R(Foot), {7.8, 13.5, 0.7}, R(Foot), {13.4, 8.7, 0.7}, 2.5, Zone::RightLeg, true},
		{R(Foot), {-2.7, 10.5, 8.8}, R(Foot), {6.6, 10.2, 2.6}, 2.7, Zone::RightLeg, true},
	};
	return Parts;
}

inline const std::vector<OutlinePart>& Crew()
{
	static const std::vector<OutlinePart> Parts = {
		{Head, {-2.2, -0.6, 170.4}, Head, {-2.2, 0.6, 170.4}, 10.1, Zone::Head, false},
		{Head, {4, -0.4, 171.7}, Head, {4, 0.4, 171.7}, 8.1, Zone::Head, false},
		{Head, {3.8, 0, 159.3}, Head, {3.8, 0, 159.3}, 6.9, Zone::Head, false},
		{Head, {6.4, -1.2, 164.9}, Head, {6.4, 1.2, 164.9}, 5.6, Zone::Head, false},
		{Head, {0.3, -0.8, 170.3}, Head, {0.3, 0.8, 170.3}, 10.5, Zone::Head, false},
		{Head, {-0.3, -5.6, 163.2}, Head, {-0.3, 5.6, 163.2}, 5.3, Zone::Head, false},
		{Neck, {-3.9, -1.1, 150.4}, Neck, {-3.9, 1.1, 150.4}, 7.9, Zone::Neck, false},
		{Torso, {-0.9, 0, 149.5}, Torso, {-0.9, 0, 149.5}, 10.3, Zone::Neck, false},
		{Torso, {-2.5, -9.7, 141.7}, Torso, {-2.5, 9.7, 141.7}, 9.8, Zone::Thorax, false},
		{Torso, {2.2, -11.2, 138.9}, Torso, {2.2, 11.2, 138.9}, 9.0, Zone::Thorax, false},
		{Torso, {-4.8, -10.3, 136.1}, Torso, {-4.8, 10.3, 136.1}, 8.1, Zone::Thorax, false},
		{Torso, {2.8, -8.4, 129.8}, Torso, {2.8, 8.4, 129.8}, 9.7, Zone::Thorax, false},
		{Torso, {-2.7, -7.8, 127.9}, Torso, {-2.7, 7.8, 127.9}, 11.5, Zone::Thorax, false},
		{Torso, {-0.2, -10.3, 122.7}, Torso, {-0.2, 10.3, 122.7}, 8.8, Zone::Thorax, false},
		{Torso, {-5.4, -9.2, 120.3}, Torso, {-5.4, 9.2, 120.3}, 8.4, Zone::Thorax, false},
		{Torso, {5, -4.4, 124.8}, Torso, {5, 4.4, 124.8}, 8.4, Zone::Thorax, false},
		{Torso, {-3.7, -8, 113.1}, Torso, {-3.7, 8, 113.1}, 10.0, Zone::Abdomen, false},
		{Torso, {4.6, -9.3, 114.1}, Torso, {4.6, 9.3, 114.1}, 10.3, Zone::Abdomen, false},
		{Torso, {-2.6, -10.1, 107.1}, Torso, {-2.6, 10.1, 107.1}, 8.4, Zone::Abdomen, false},
		{Torso, {1.9, -12.1, 102.5}, Torso, {1.9, 12.1, 102.5}, 7.5, Zone::Abdomen, false},
		{Torso, {-4.1, -3.8, 105.1}, Torso, {-4.1, 3.8, 105.1}, 9.6, Zone::Abdomen, false},
		{Torso, {7.6, -11.9, 102.5}, Torso, {7.6, 11.9, 102.5}, 6.3, Zone::Abdomen, false},
		{Hips, {-4.6, -2, 96.5}, Hips, {-4.6, 2, 96.5}, 9.7, Zone::Pelvis, false},
		{Hips, {1, 0, 84}, Hips, {1, 0, 84}, 2.6, Zone::Pelvis, false},
		{Torso, {-1.9, 16.6, 144.2}, R(UpperArm), {-2.2, 24.4, 138.5}, 5.9, Zone::Thorax, true},
		{R(UpperArm), {-5.4, 21.7, 136.9}, R(UpperArmTwist), {-2.6, 33.5, 124.2}, 5.0, Zone::RightArm, true},
		{R(UpperArmTwist), {-0.5, 26.7, 133.3}, R(Elbow), {0.5, 36.2, 122.2}, 5.7, Zone::RightArm, true},
		{R(Elbow), {-2.4, 36.1, 123.6}, R(Forearm), {7.7, 42.2, 117.1}, 4.8, Zone::RightArm, true},
		{R(Forearm), {0.6, 40.2, 119.7}, R(ForearmTwist), {12.2, 46.1, 114.5}, 4.0, Zone::RightArm, true},
		{R(ForearmTwist), {14.8, 47.5, 112.9}, R(Hand), {16.9, 49.9, 110.8}, 3.2, Zone::RightArm, true},
		{R(Hand), {20.6, 50.6, 108.4}, R(Hand), {25.4, 53.4, 103.9}, 3.2, Zone::RightArm, true},
		{R(Index1), {29.3, 53.1, 105.1}, R(Index2), {26.1, 47.3, 101.9}, 1.4, Zone::RightArm, true},
		{R(Index2), {31.2, 53.3, 104}, R(Index3), {34.3, 53.3, 101.2}, 1.1, Zone::RightArm, true},
		{R(Middle2), {29.5, 55.3, 101.7}, R(Middle3), {32.8, 55.9, 97.9}, 1.0, Zone::RightArm, true},
		{R(Pinky1), {23.3, 56.2, 102.2}, R(Pinky2), {21.7, 50.9, 99.1}, 1.0, Zone::RightArm, true},
		{R(Ring2), {25.5, 56.1, 99.6}, R(Ring3), {29.1, 56.9, 97.3}, 1.6, Zone::RightArm, true},
		{R(Thumb1), {24.2, 48.9, 109}, R(Thumb2), {26.6, 48.6, 107.6}, 1.4, Zone::RightArm, true},
		{R(Thumb2), {26.6, 47.6, 107.8}, R(Thumb3), {30.7, 46.5, 105.7}, 1.0, Zone::RightArm, true},
		{Hips, {-1.8, 0, 93.9}, R(Thigh), {1.1, 6.3, 77}, 9.5, Zone::RightLeg, true},
		{R(Thigh), {-0.2, 5.5, 77.5}, R(Thigh), {0.5, 8.2, 59.9}, 7.8, Zone::RightLeg, true},
		{R(Thigh), {2.8, 9.1, 65.6}, R(Knee), {0.7, 9.5, 50.7}, 8.3, Zone::RightLeg, true},
		{R(Knee), {4.5, 10.6, 53}, R(Knee), {4.3, 10.1, 46.7}, 6.2, Zone::RightLeg, true},
		{Torso, {-1.1, 5.8, 97.2}, Hips, {2, 8.2, 95.5}, 8.5, Zone::Pelvis, true},
		{Torso, {-3.8, 12.5, 102.6}, R(Thigh), {3.7, 6.4, 84.7}, 5.5, Zone::RightLeg, true},
		{Hips, {-3.4, 11.9, 94.5}, R(Thigh), {-3.3, 7.7, 85.4}, 6.2, Zone::RightLeg, true},
		{R(Thigh), {3.2, 10.2, 85.7}, R(Thigh), {4.3, 9.4, 70.2}, 6.9, Zone::RightLeg, true},
		{R(Thigh), {4.3, 12.5, 78.5}, R(Thigh), {4.7, 12.5, 64.4}, 4.8, Zone::RightLeg, true},
		{R(Thigh), {5.5, 5.3, 53.5}, R(Shin), {-0.9, 7.6, 34.8}, 4.3, Zone::RightLeg, true},
		{R(Knee), {0.2, 10.9, 49}, R(Shin), {-1.8, 10.6, 30.5}, 6.2, Zone::RightLeg, true},
		{R(Shin), {-1.9, 9.7, 34.7}, R(Shin), {-2.6, 10.8, 22.2}, 5.8, Zone::RightLeg, true},
		{R(Shin), {-1.6, 10.7, 18.7}, R(Foot), {-3.6, 10.1, 8.3}, 4.7, Zone::RightLeg, true},
		{R(Foot), {-5.7, 8.9, 3.5}, R(Foot), {13.8, 8.6, 2.8}, 3.2, Zone::RightLeg, true},
		{R(Foot), {-5.8, 11.3, 3.4}, R(Foot), {6.9, 13.1, 2.8}, 3.1, Zone::RightLeg, true},
		{R(Foot), {10.3, 13.7, 2.3}, R(Foot), {15, 11.3, 2.4}, 2.7, Zone::RightLeg, true},
		{R(Foot), {-0.3, 10.7, 11.1}, R(Foot), {8, 11, 3.1}, 3.3, Zone::RightLeg, true},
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
	if (inside.Hit)
	{
		return inside;
	}
	TissueTrack graze = TraceZones(outline, pose, origin, dir, maxDistance, round, speed, GrazeCm);
	for (const Organ deep : {Organ::Heart, Organ::CervicalSpine, Organ::ThoracicSpine})
	{
		// Bent over a gun the spine comes close to the skin of the back. What only passes under the skin there does not break it.
		graze.OrganHit[static_cast<size_t>(deep)] = false;
		graze.OrganDamage[static_cast<size_t>(deep)] = 0.0;
	}
	return graze;
}
}
