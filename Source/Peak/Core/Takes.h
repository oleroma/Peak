// Whole moves of the invaders, played as they are: every joint of the trunk and the legs, the hips and the gun, 30 times a second.
// They come from NVIDIA's motion model Kimodo, which learned to move from people; nobody in particular is recorded here.
// Tools/assets/motion/takes.py writes the file. A frame is seen from its root: the point on the floor under the hips, turned to
// where he faces. Axes and units are those of the body frame, and a turn is away from the rest pose of the soldier's own skeleton.
#pragma once

#include <cstring>
#include <string>
#include <vector>

#include "PeakMath.h"

namespace PeakCore
{
/** A turn, as a unit quaternion. */
struct Turning
{
	double X = 0.0, Y = 0.0, Z = 0.0, W = 1.0;

	Vec3 operator*(const Vec3& v) const
	{
		const Vec3 axis{X, Y, Z}, twice = Cross(axis, v) * 2.0;
		return v + twice * W + Cross(axis, twice);
	}
	Turning operator*(const Turning& o) const
	{
		return {W * o.X + X * o.W + Y * o.Z - Z * o.Y, W * o.Y - X * o.Z + Y * o.W + Z * o.X, W * o.Z + X * o.Y - Y * o.X + Z * o.W, W * o.W - X * o.X - Y * o.Y - Z * o.Z};
	}
	Turning Back() const { return {-X, -Y, -Z, W}; }
	Turning Unit() const
	{
		const double size = 1.0 / std::max(std::sqrt(X * X + Y * Y + Z * Z + W * W), 1e-12);
		return {X * size, Y * size, Z * size, W * size};
	}
	/** Axis times radians, the short way round. */
	Vec3 Vector() const
	{
		const Vec3 axis{X, Y, Z};
		const double sine = Length(axis), sign = W < 0.0 ? -1.0 : 1.0;
		return sine < 1e-9 ? axis * (2.0 * sign) : axis * (2.0 * sign * std::atan2(sine, W * sign) / sine);
	}
	static Turning Of(const Vec3& vector)
	{
		const double angle = Length(vector), share = angle < 1e-9 ? .5 : std::sin(angle * .5) / angle;
		return {vector.x * share, vector.y * share, vector.z * share, std::cos(angle * .5)};
	}
	static Turning About(const Vec3& axis, double degrees) { return Of(axis * (degrees * DegToRad)); }
	/** The shortest turn from one direction to another. */
	static Turning Between(const Vec3& from, const Vec3& to)
	{
		const Vec3 a = Normalized(from), b = Normalized(to), axis = Cross(a, b);
		const double cosine = Dot(a, b);
		if (cosine < -.99999)
		{
			return Of(Normalized(Cross(a, std::fabs(a.x) < .8 ? Vec3{1, 0, 0} : Vec3{0, 1, 0})) * Pi);
		}
		return Turning{axis.x, axis.y, axis.z, 1.0 + cosine}.Unit();
	}
	Turning Share(double t) const { return Of(Vector() * t); }
	double YawDeg() const
	{
		const Vec3 front = *this * Vec3{1, 0, 0};
		return std::atan2(front.y, front.x) * RadToDeg;
	}
};

/** The joints that a take moves, in the order of the file. Everything else on the body follows them. */
namespace TakeJoints
{
enum Joint { Hip, Waist, Spine1, Spine2, Neck1, Neck2, Head, LeftClavicle, LeftThigh, LeftCalf, LeftFoot, LeftToes, RightClavicle, RightThigh, RightCalf, RightFoot, RightToes, Count };
constexpr int PerSide = RightClavicle - LeftClavicle;
constexpr int Above(int joint)
{
	constexpr int Parents[Count] = {-1, Hip, Waist, Spine1, Spine2, Neck1, Neck2, Spine2, Hip, LeftThigh, LeftCalf, LeftFoot, Spine2, Hip, RightThigh, RightCalf, RightFoot};
	return Parents[joint];
}
constexpr int OtherSide(int joint) { return joint < LeftClavicle ? joint : joint < RightClavicle ? joint + PerSide : joint - PerSide; }
}

struct TakePose
{
	Vec3 Hips, Gun;
	Turning GunTurn, Turns[TakeJoints::Count];
	double Stands[2] = {1.0, 1.0}; // 1 with the ball of that foot on the ground

	/** The same done by somebody who has the gun in the other hand. */
	TakePose Mirrored() const
	{
		const auto over = [](const Turning& t) { return Turning{-t.X, t.Y, -t.Z, t.W}; };
		TakePose out;
		out.Hips = {Hips.x, -Hips.y, Hips.z};
		out.Gun = {Gun.x, -Gun.y, Gun.z};
		out.GunTurn = over(GunTurn);
		for (int i = 0; i < TakeJoints::Count; ++i)
		{
			out.Turns[i] = over(Turns[TakeJoints::OtherSide(i)]);
		}
		out.Stands[0] = Stands[1];
		out.Stands[1] = Stands[0];
		return out;
	}
};

class Takes
{
public:
	/** What a take is good for. One can be good for several things. */
	enum Kind : int { Aimed = 1, Carried = 2, Crouched = 4, Wary = 8, Resting = 16, LimpsLeft = 32, LimpsRight = 64, Vaults = 128, Climbs = 256, ClimbsAimed = 512, Descends = 1024, DescendsAimed = 2048, Person = 4096, Steady = 8192 }; // Wary: the gun down, but he expects somebody. On a stair the takes are of flat ground too: they have the lean and the steps for it. Steady: the same two steps of a run again and again
	struct Clip
	{
		std::string Name;
		int First = 0, Count = 0, Is = 0;
		int End() const { return First + Count; }
	};
	static constexpr double Rate = 30.0;
	static constexpr int Features = 31;

	struct Frame
	{
		Vec3 Step;        // of the root until the next frame, as seen from this one
		double Yaw = 0.0; // that it turns meanwhile, in degrees
		TakePose Pose;
	};

	/** False if this is no such file. */
	bool Read(const uint8_t* bytes, size_t size)
	{
		using namespace TakeJoints;
		Clips.clear();
		Frames.clear();
		constexpr size_t Head = 16, Rest = 12 * Count, Row = 36, Each = 40 + 8 * (Count + 1) + 4;
		int32_t counts[3] = {};
		if (size < Head + Rest || std::memcmp(bytes, "PKT1", 4) != 0)
		{
			return false;
		}
		std::memcpy(counts, bytes + 4, 12);
		if (counts[0] <= 0 || counts[1] <= 0 || counts[2] != Count || size != Head + Rest + Row * static_cast<size_t>(counts[0]) + Each * static_cast<size_t>(counts[1]))
		{
			return false;
		}
		const auto three = [](const uint8_t* at)
		{
			float v[3];
			std::memcpy(v, at, 12);
			return Vec3{v[0], v[1], v[2]};
		};
		for (int i = 0; i < Count; ++i)
		{
			Places[i] = three(bytes + Head + 12 * static_cast<size_t>(i));
		}
		const uint8_t* at = bytes + Head + Rest;
		for (int i = 0; i < counts[0]; ++i, at += Row)
		{
			char name[25] = {};
			int32_t of[3];
			std::memcpy(name, at, 24);
			std::memcpy(of, at + 24, 12);
			if (of[0] != (Clips.empty() ? 0 : Clips.back().End()) || of[1] < 24 || of[0] + of[1] > counts[1])
			{
				Clips.clear();
				return false;
			}
			Clips.push_back({name, of[0], of[1], of[2]});
		}
		Frames.resize(static_cast<size_t>(counts[1]));
		for (Frame& frame : Frames)
		{
			float yaw;
			frame.Step = three(at);
			std::memcpy(&yaw, at + 12, 4);
			frame.Yaw = yaw;
			frame.Pose.Hips = three(at + 16);
			frame.Pose.Gun = three(at + 28);
			at += 40;
			for (int i = -1; i < Count; ++i, at += 8)
			{
				int16_t q[4];
				std::memcpy(q, at, 8);
				(i < 0 ? frame.Pose.GunTurn : frame.Pose.Turns[i]) = Turning{q[0] / 32767.0, q[1] / 32767.0, q[2] / 32767.0, q[3] / 32767.0}.Unit();
			}
			int16_t stands[2];
			std::memcpy(stands, at, 4);
			frame.Pose.Stands[0] = stands[0];
			frame.Pose.Stands[1] = stands[1];
			at += 4;
		}
		Compare();
		return true;
	}

	/** One take made just now, for the body of these ones. */
	void Make(const Takes& body, const std::vector<Frame>& frames, int is)
	{
		std::copy(body.Places, body.Places + TakeJoints::Count, Places);
		Frames = frames;
		// A turning and its negative are the same, but not halfway to the next one.
		const auto near = [](const Turning& before, Turning& turn)
		{
			if (before.X * turn.X + before.Y * turn.Y + before.Z * turn.Z + before.W * turn.W < 0.0)
			{
				turn = {-turn.X, -turn.Y, -turn.Z, -turn.W};
			}
		};
		for (size_t i = 1; i < Frames.size(); ++i)
		{
			TakePose &before = Frames[i - 1].Pose, &pose = Frames[i].Pose;
			near(before.GunTurn, pose.GunTurn);
			for (int k = 0; k < TakeJoints::Count; ++k)
			{
				near(before.Turns[k], pose.Turns[k]);
			}
		}
		Clips.assign(1, {"made", 0, static_cast<int>(frames.size()), is});
		Compare();
	}

	bool Empty() const { return Frames.empty(); }
	const Frame& Raw(int frame) const { return Frames[static_cast<size_t>(frame)]; }
	const std::vector<Clip>& All() const { return Clips; }
	int Size() const { return static_cast<int>(Frames.size()); }
	/** Where a joint is in the rest pose. */
	const Vec3& Place(int joint) const { return Places[joint]; }
	const Clip& Of(double frame) const
	{
		size_t low = 0, high = Clips.size();
		while (high - low > 1)
		{
			const size_t middle = (low + high) / 2;
			(Clips[middle].First <= frame ? low : high) = middle;
		}
		return Clips[low];
	}

	/** Between two frames of one take, on a curve through its neighbours, so that nothing jerks 30 times a second. */
	TakePose At(double frame) const
	{
		const Clip& clip = Of(frame);
		const double in = Clamp(frame - clip.First, 0.0, clip.Count - 1.0), t = in - std::floor(in);
		const int at = clip.First + static_cast<int>(in);
		const auto pose = [&](int off) -> const TakePose& { return Frames[static_cast<size_t>(std::clamp(at + off, clip.First, clip.End() - 1))].Pose; };
		const TakePose &a = pose(-1), &b = pose(0), &c = pose(1), &d = pose(2);
		const double w[4] = {t * (t * (2.0 - t) - 1.0) * .5, (t * t * (3.0 * t - 5.0) + 2.0) * .5, t * (t * (4.0 - 3.0 * t) + 1.0) * .5, t * t * (t - 1.0) * .5};
		const auto place = [&w](const Vec3& e, const Vec3& f, const Vec3& g, const Vec3& h) { return e * w[0] + f * w[1] + g * w[2] + h * w[3]; };
		const auto turn = [&w](const Turning& e, const Turning& f, const Turning& g, const Turning& h)
		{
			return Turning{e.X * w[0] + f.X * w[1] + g.X * w[2] + h.X * w[3], e.Y * w[0] + f.Y * w[1] + g.Y * w[2] + h.Y * w[3],
				e.Z * w[0] + f.Z * w[1] + g.Z * w[2] + h.Z * w[3], e.W * w[0] + f.W * w[1] + g.W * w[2] + h.W * w[3]}.Unit();
		};
		TakePose out;
		out.Hips = place(a.Hips, b.Hips, c.Hips, d.Hips);
		out.Gun = place(a.Gun, b.Gun, c.Gun, d.Gun);
		out.GunTurn = turn(a.GunTurn, b.GunTurn, c.GunTurn, d.GunTurn);
		for (int i = 0; i < TakeJoints::Count; ++i)
		{
			out.Turns[i] = turn(a.Turns[i], b.Turns[i], c.Turns[i], d.Turns[i]);
		}
		for (int i = 0; i < 2; ++i)
		{
			out.Stands[i] = Lerp(b.Stands[i], c.Stands[i], t);
		}
		return out;
	}
	/** How the root goes there: cm/s ahead, to the right and up, and degrees to the right a second. */
	Vec3 Going(double frame, double& yaw) const
	{
		const Clip& clip = Of(frame);
		const int at = std::clamp(static_cast<int>(frame), clip.First, clip.End() - 2);
		const double t = Clamp(frame - at, 0.0, 1.0);
		const Frame &a = Frames[static_cast<size_t>(at)], &b = Frames[static_cast<size_t>(at + 1)];
		yaw = Lerp(a.Yaw, b.Yaw, t) * Rate;
		return (a.Step * (1.0 - t) + b.Step * t) * Rate;
	}

	/** By how much he turns in the next second there, in degrees. */
	double Turns(double frame) const
	{
		const Clip& clip = Of(frame);
		double yaw = 0.0;
		for (int i = static_cast<int>(frame), last = std::min(i + 30, clip.End()); i < last; ++i)
		{
			yaw += Frames[static_cast<size_t>(i)].Yaw;
		}
		return yaw;
	}

	/** Where the joints are for these turns. */
	void Joints(const TakePose& pose, Vec3 (&out)[TakeJoints::Count]) const
	{
		out[0] = pose.Hips;
		for (int i = 1; i < TakeJoints::Count; ++i)
		{
			const int above = TakeJoints::Above(i);
			out[i] = out[above] + pose.Turns[above] * (Places[i] - Places[above]);
		}
	}

	/** The ball of a foot in that frame, as seen from the root. 0 is the left one. */
	Vec3 Ball(int frame, int side) const
	{
		const float* row = &Table[static_cast<size_t>(frame) * Features + Future + 3 * static_cast<size_t>(side)];
		return Vec3{row[0], row[1], row[2]} * (1.0 / PerBall);
	}

	/** What somebody is about to do: where he will be 1/3, 2/3 and 1 second from now, and where he will face then, as seen from him now. */
	struct Wish
	{
		const Vec3* Feet = nullptr; // where his feet are and how fast, left and right, if they are not as in the take that he is in
		Vec3 At[3];
		double YawDeg[3] = {0.0, 0.0, 0.0};
		int Needs = Aimed; // any of these
	};
	/** The frame that goes on best from this one to what is wanted. Cost says how badly it fits, and Stays how badly it would fit to go on as now. */
	int Best(const Wish& wish, double now, double& cost, double& stays) const { return Best(wish, *this, now, cost, stays); }
	/** The same for somebody who is in the middle of another take, which need not be one of these. */
	int Best(const Wish& wish, const Takes& in, double now, double& cost, double& stays) const
	{
		float asked[Features] = {};
		Ask(wish, asked);
		if (now >= 0.0)
		{
			const float* from = &in.Table[static_cast<size_t>(std::min(static_cast<int>(now), in.Size() - 1)) * Features];
			std::copy(from + Future, from + Features, asked + Future);
			for (int i = 0; wish.Feet && i < 4; ++i)
			{
				const double weight = i < 2 ? PerBall : .005;
				asked[Future + 3 * i] = static_cast<float>(wish.Feet[i].x * weight);
				asked[Future + 3 * i + 1] = static_cast<float>(wish.Feet[i].y * weight);
				asked[Future + 3 * i + 2] = static_cast<float>(wish.Feet[i].z * weight);
			}
		}
		const auto off = [&](int frame, float most)
		{
			const float* row = &Table[static_cast<size_t>(frame) * Features];
			float sum = 0.0f;
			for (int i = now >= 0.0 ? Features - 1 : Future - 1; i >= 0 && sum < most; --i)
			{
				const float d = row[i] - asked[i];
				sum += d * d;
			}
			return sum;
		};
		const auto fits = [&wish](const Clip& clip) { return (clip.Is & wish.Needs) != 0; };
		// Whoever stays where he is stands as people do who have nowhere to go, and does not wait in the first step of something.
		const bool rests = Length(wish.At[2]) < 8.0 && std::fabs(wish.YawDeg[2]) < 12.0;
		int best = -1;
		float least = 1e30f;
		for (const Clip& clip : Clips)
		{
			if (!fits(clip))
			{
				continue;
			}
			const float more = rests && (clip.Is & Resting) == 0 ? Restless : 0.0f;
			const int tail = (clip.Is & (Person | Aimed | Resting)) == (Person | Aimed) ? 24 : Tail; // no walk begins right before its end
			for (int frame = clip.First + 2; frame < clip.End() - tail; ++frame)
			{
				const float sum = off(frame, least - more);
				if (sum < least - more)
				{
					least = sum + more;
					best = frame;
				}
			}
		}
		cost = least;
		stays = 1e30;
		if (now >= 0.0 && &in == this)
		{
			const Clip& clip = Of(now);
			if (fits(clip) && now < clip.End() - 4)
			{
				stays = off(static_cast<int>(now), 1e30f) + (rests && (clip.Is & Resting) == 0 ? Restless : 0.0f);
			}
		}
		return best;
	}
	/** The first take of that kind. */
	const Clip* First(int kind) const
	{
		const auto found = std::find_if(Clips.begin(), Clips.end(), [kind](const Clip& clip) { return (clip.Is & kind) != 0; });
		return found != Clips.end() ? &*found : nullptr;
	}
	bool Has(int kind) const
	{
		return std::any_of(Clips.begin(), Clips.end(), [kind](const Clip& clip) { return (clip.Is & kind) != 0; });
	}

private:
	static constexpr int Future = 13;    // the first so many features are the way ahead, the others the body now
	static constexpr float Restless = 3.0f;
	static constexpr int Tail = 12;      // a take is not begun so close to its end

	void Ask(const Wish& wish, float* out) const
	{
		for (int i = 0; i < 3; ++i)
		{
			const double yaw = wish.YawDeg[i] * DegToRad;
			out[4 * i] = static_cast<float>(wish.At[i].x * PerCm[i]);
			out[4 * i + 1] = static_cast<float>(wish.At[i].y * PerCm[i]);
			out[4 * i + 2] = static_cast<float>(std::cos(yaw) * Facing);
			out[4 * i + 3] = static_cast<float>(std::sin(yaw) * Facing);
		}
		out[12] = static_cast<float>(wish.At[1].z * .03);
	}
	static constexpr double PerCm[3] = {.05, .035, .025}, Facing = 1.6, PerBall = .035;

	/** Every frame as a row of numbers: the way ahead, the feet, and how feet and hips move. */
	void Compare()
	{
		using namespace TakeJoints;
		Table.assign(Frames.size() * Features, 0.0f);
		for (const Clip& clip : Clips)
		{
			for (int i = clip.First; i < clip.End(); ++i)
			{
				float* row = &Table[static_cast<size_t>(i) * Features];
				Wish ahead;
				Vec3 at;
				double yaw = 0.0;
				for (int k = 0; k < 30; ++k)
				{
					const Frame& f = Frames[static_cast<size_t>(std::min(i + k, clip.End() - 1))];
					const double c = std::cos(yaw * DegToRad), s = std::sin(yaw * DegToRad);
					at += {f.Step.x * c - f.Step.y * s, f.Step.x * s + f.Step.y * c, f.Step.z};
					yaw += i + k < clip.End() ? f.Yaw : 0.0;
					if (k % 10 == 9)
					{
						ahead.At[k / 10] = at;
						ahead.YawDeg[k / 10] = yaw;
					}
				}
				Ask(ahead, row);
				const int before = std::max(i - 1, clip.First), after = std::min(i + 1, clip.End() - 1);
				Vec3 now[Count], from[Count], to[Count];
				Joints(Frames[static_cast<size_t>(i)].Pose, now);
				Joints(Frames[static_cast<size_t>(before)].Pose, from);
				Joints(Frames[static_cast<size_t>(after)].Pose, to);
				float* next = row + Future;
				const auto put = [&next](const Vec3& v, double weight)
				{
					*next++ = static_cast<float>(v.x * weight);
					*next++ = static_cast<float>(v.y * weight);
					*next++ = static_cast<float>(v.z * weight);
				};
				const double rate = Rate / std::max(after - before, 1);
				put(now[LeftToes], PerBall);
				put(now[RightToes], PerBall);
				put((to[LeftToes] - from[LeftToes]) * rate, .005);
				put((to[RightToes] - from[RightToes]) * rate, .005);
				put({0, 0, now[Hip].z}, .06);
				put((to[Hip] - from[Hip]) * rate, .012);
			}
		}
	}

	std::vector<Clip> Clips;
	std::vector<Frame> Frames;
	std::vector<float> Table;
	Vec3 Places[TakeJoints::Count];
};
}
