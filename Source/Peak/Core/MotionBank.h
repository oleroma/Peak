// Recorded people, and what a body here takes over from them: where the feet stand and when they leave the ground, how the hips
// carry the weight from one to the other, how the trunk turns and sways. Tools/assets/motion/bank.py writes the file. What is
// called recorded here may also come from a model that learned to move from recordings: Assets/manifest/motion.json says which.
// A frame is seen from its root: a point on the floor 8 cm behind the eyes, which follows the way without the sway of the steps
// and turns with the gun or with the way. How somebody holds themselves is up to Core/Gait.h: the trunk, the eyes and the hips
// are what they do besides standing still. Axes, units and turns are those of Core/Gait.h.
#pragma once

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "PeakMath.h"

namespace PeakCore
{
struct MotionFrame
{
	struct Tilt
	{
		double Yaw = 0.0, Bow = 0.0, Roll = 0.0; // degrees: to the right, forwards, to the right
	};
	struct Foot
	{
		Vec3 At;              // the ground under the ankle, as if the sole were flat, seen from the middle of hips that stand still. Its height is that of a foot in the air
		double Yaw = 0.0, Pitch = 0.0; // degrees, positive with the heel up
		double Done = 1.0;    // the share of a step that is over
		double Stands = 1.0;  // 0 in the air
		Vec3 Knee{1, 0, 0};   // which way the knee points
	};
	Vec3 Going;               // of the root: ahead and to the right in cm/s, and degrees to the right a second
	Vec3 Neck;                // cm that the head moves, not counting how it turns
	Tilt Chest, Hips, Head;
	Vec3 Middle;              // cm that the middle between the hip joints moves
	Foot Feet[2];

	static MotionFrame Mix(const MotionFrame& a, const MotionFrame& b, double t)
	{
		MotionFrame out;
		const auto mix = [t](const Vec3& from, const Vec3& to) { return from * (1.0 - t) + to * t; };
		const auto turn = [t](double from, double to) { return from + std::remainder(to - from, 360.0) * t; };
		const auto tilt = [&turn](const Tilt& from, const Tilt& to) { return Tilt{turn(from.Yaw, to.Yaw), turn(from.Bow, to.Bow), turn(from.Roll, to.Roll)}; };
		out.Going = mix(a.Going, b.Going);
		out.Neck = mix(a.Neck, b.Neck);
		out.Chest = tilt(a.Chest, b.Chest);
		out.Hips = tilt(a.Hips, b.Hips);
		out.Head = tilt(a.Head, b.Head);
		out.Middle = mix(a.Middle, b.Middle);
		for (int i = 0; i < 2; ++i)
		{
			const Foot &from = a.Feet[i], &to = b.Feet[i];
			out.Feet[i] = {mix(from.At, to.At), turn(from.Yaw, to.Yaw), turn(from.Pitch, to.Pitch), Lerp(from.Done, to.Done, t), Lerp(from.Stands, to.Stands, t), Normalized(mix(from.Knee, to.Knee), {1, 0, 0})};
		}
		return out;
	}
	/** The same done the other way round, for somebody who has the gun in the left hand. */
	static MotionFrame Mirrored(const MotionFrame& in)
	{
		const auto over = [](const Vec3& v) { return Vec3{v.x, -v.y, v.z}; };
		const auto tilt = [](const Tilt& t) { return Tilt{-t.Yaw, t.Bow, -t.Roll}; };
		MotionFrame out;
		out.Going = {in.Going.x, -in.Going.y, -in.Going.z};
		out.Neck = over(in.Neck);
		out.Chest = tilt(in.Chest);
		out.Hips = tilt(in.Hips);
		out.Head = tilt(in.Head);
		out.Middle = over(in.Middle);
		for (int i = 0; i < 2; ++i)
		{
			const Foot& from = in.Feet[1 - i];
			out.Feet[i] = {over(from.At), -from.Yaw, from.Pitch, from.Done, from.Stands, over(from.Knee)};
		}
		return out;
	}
};

class MotionBank
{
public:
	/** What somebody did while they were recorded. */
	enum class Kind : int32_t { Aim, Carry, Run, Free };
	struct Clip
	{
		std::string Name;
		int First = 0, Count = 0;
		Kind Is = Kind::Aim;
	};

	/** False if this is no such file. */
	bool Read(const uint8_t* bytes, size_t size)
	{
		Clips.clear();
		Numbers.clear();
		constexpr size_t Head = 20, Row = 44;
		if (size < Head || std::memcmp(bytes, "PKM1", 4) != 0)
		{
			return false;
		}
		int32_t count = 0, frames = 0, fields = 0;
		float rate = 0.0f;
		std::memcpy(&count, bytes + 4, 4);
		std::memcpy(&frames, bytes + 8, 4);
		std::memcpy(&fields, bytes + 12, 4);
		std::memcpy(&rate, bytes + 16, 4);
		const size_t start = Head + Row * static_cast<size_t>(std::max(count, 0)), numbers = static_cast<size_t>(std::max(frames, 0)) * Fields;
		if (count <= 0 || frames <= 0 || fields != Fields || rate <= 0.0f || size != start + numbers * sizeof(float))
		{
			return false;
		}
		for (int i = 0; i < count; ++i)
		{
			const uint8_t* row = bytes + Head + Row * static_cast<size_t>(i);
			char name[33] = {};
			int32_t of[3];
			std::memcpy(name, row, 32);
			std::memcpy(of, row + 32, sizeof(of));
			if (of[0] < 0 || of[1] <= 0 || of[0] + of[1] > frames)
			{
				Clips.clear();
				return false;
			}
			Clips.push_back({name, of[0], of[1], static_cast<Kind>(of[2])});
		}
		Rate = rate;
		Numbers.resize(numbers);
		std::memcpy(Numbers.data(), bytes + start, numbers * sizeof(float));
		return true;
	}

	double FramesPerSecond() const { return Rate; }
	const std::vector<Clip>& All() const { return Clips; }
	const Clip* Find(const std::string& name) const
	{
		for (const Clip& clip : Clips)
		{
			if (clip.Name == name)
			{
				return &clip;
			}
		}
		return nullptr;
	}
	/** Between two frames of a clip. Before its beginning and after its end the first and the last one hold. */
	MotionFrame At(const Clip& clip, double frame) const
	{
		const double at = Clamp(frame, 0.0, clip.Count - 1.0);
		const int before = std::min(static_cast<int>(at), clip.Count - 1), after = std::min(before + 1, clip.Count - 1);
		return MotionFrame::Mix(Frame(clip.First + before), Frame(clip.First + after), at - before);
	}
	MotionFrame Frame(int index) const
	{
		const float* v = &Numbers[static_cast<size_t>(index) * Fields];
		const auto three = [v](int i) { return Vec3{v[i], v[i + 1], v[i + 2]}; };
		const auto tilt = [v](int i) { return MotionFrame::Tilt{v[i], v[i + 1], v[i + 2]}; };
		MotionFrame out;
		out.Going = three(0) * Rate;
		out.Neck = three(3);
		out.Chest = tilt(6);
		out.Hips = tilt(9);
		out.Head = tilt(12);
		out.Middle = three(15);
		for (int i = 0; i < 2; ++i)
		{
			const int foot = 18 + 10 * i;
			out.Feet[i] = {three(foot), v[foot + 3], v[foot + 4], v[foot + 5], v[foot + 6], three(foot + 7)};
		}
		return out;
	}

private:
	static constexpr int Fields = 58;

	std::vector<Clip> Clips;
	std::vector<float> Numbers;
	double Rate = 30.0;
};
}
