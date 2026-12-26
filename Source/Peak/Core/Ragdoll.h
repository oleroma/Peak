// A body that its legs no longer hold: sixteen heavy parts on joints that bend as a man's do and no further, muscles that let go
// all at once or one after the other, and a floor, a stair or a wall that he comes to rest on.
// Extended position based dynamics in small steps of always the same length, after Müller, Macklin, Chentanez, Jeschke and Kim,
// "Detailed Rigid Body Simulation with Extended Position Based Dynamics", 2020.
// World and body share their axes: x forward, y right, z up, yaw from x to y. Centimetres, seconds and kilograms; muscles in
// newton metres.
#pragma once

#include <bit>
#include <iterator>
#include <vector>

#include "Anatomy.h"

namespace PeakCore
{
/** A turn in four numbers: a body that tumbles has no axis that may be singled out. */
struct Quaternion
{
	double w = 1.0, x = 0.0, y = 0.0, z = 0.0;

	constexpr Quaternion operator*(const Quaternion& o) const
	{
		return {w * o.w - x * o.x - y * o.y - z * o.z, w * o.x + x * o.w + y * o.z - z * o.y,
			w * o.y - x * o.z + y * o.w + z * o.x, w * o.z + x * o.y - y * o.x + z * o.w};
	}
	constexpr Quaternion Back() const { return {w, -x, -y, -z}; }
	constexpr Vec3 Turn(const Vec3& v) const
	{
		const Vec3 axis{x, y, z}, t = Cross(axis, v) * 2.0;
		return v + t * w + Cross(axis, t);
	}
	constexpr Vec3 TurnBack(const Vec3& v) const
	{
		const Vec3 axis{-x, -y, -z}, t = Cross(axis, v) * 2.0;
		return v + t * w + Cross(axis, t);
	}
	/** A small turn in radians, given in the axes that this one leads to. */
	void Nudge(const Vec3& t)
	{
		const Quaternion was = *this;
		w = was.w - .5 * (was.x * t.x + was.y * t.y + was.z * t.z);
		x = was.x + .5 * (was.w * t.x + was.y * t.z - was.z * t.y);
		y = was.y + .5 * (was.w * t.y + was.z * t.x - was.x * t.z);
		z = was.z + .5 * (was.w * t.z + was.x * t.y - was.y * t.x);
		const double fit = 1.5 - .5 * (w * w + x * x + y * y + z * z); // near enough to one over the length
		w *= fit;
		x *= fit;
		y *= fit;
		z *= fit;
	}
	void Straighten()
	{
		const double size = std::sqrt(w * w + x * x + y * y + z * z), fit = size > 1e-9 ? 1.0 / size : 0.0;
		*this = size > 1e-9 ? Quaternion{w * fit, x * fit, y * fit, z * fit} : Quaternion{};
	}
	static Quaternion Around(const Vec3& axis, double radians)
	{
		const double s = std::sin(radians * .5);
		return {std::cos(radians * .5), axis.x * s, axis.y * s, axis.z * s};
	}
	/** The shortest turn that brings one direction to another. */
	static Quaternion Between(const Vec3& from, const Vec3& to)
	{
		const Vec3 axis = Cross(from, to);
		Quaternion q{1.0 + Dot(from, to), axis.x, axis.y, axis.z};
		q.Straighten();
		return q;
	}
	/** The turn that carries the axes of the world to these. */
	static Quaternion To(const Vec3& front, const Vec3& right, const Vec3& up)
	{
		const double trace = front.x + right.y + up.z;
		Quaternion q;
		if (trace > 0.0)
		{
			const double s = std::sqrt(trace + 1.0) * 2.0;
			q = {.25 * s, (right.z - up.y) / s, (up.x - front.z) / s, (front.y - right.x) / s};
		}
		else if (front.x > right.y && front.x > up.z)
		{
			const double s = std::sqrt(1.0 + front.x - right.y - up.z) * 2.0;
			q = {(right.z - up.y) / s, .25 * s, (right.x + front.y) / s, (up.x + front.z) / s};
		}
		else if (right.y > up.z)
		{
			const double s = std::sqrt(1.0 + right.y - front.x - up.z) * 2.0;
			q = {(up.x - front.z) / s, (right.x + front.y) / s, .25 * s, (up.y + right.z) / s};
		}
		else
		{
			const double s = std::sqrt(1.0 + up.z - front.x - right.y) * 2.0;
			q = {(front.y - right.x) / s, (up.x + front.z) / s, (up.y + right.z) / s, .25 * s};
		}
		q.Straighten();
		return q;
	}
};

/** What a body consists of once it falls. */
enum class RagdollPart : uint8_t
{
	Pelvis, Belly, Chest, Head, LeftUpperArm, RightUpperArm, LeftForearm, RightForearm, LeftHand, RightHand,
	LeftThigh, RightThigh, LeftShin, RightShin, LeftFoot, RightFoot, Count
};

/** Every part but the pelvis hangs on one joint, so the joint i carries the part i + 1. */
enum class RagdollJoint : uint8_t
{
	Loins, Ribs, Neck, LeftShoulder, RightShoulder, LeftElbow, RightElbow, LeftWrist, RightWrist,
	LeftHip, RightHip, LeftKnee, RightKnee, LeftAnkle, RightAnkle, Count
};

/** The surfaces next to a ball, each as the plane through the point of it that is nearest. Three are enough for any corner. */
struct NearPlanes
{
	struct Plane
	{
		Vec3 Normal{0, 0, 1};
		double Distance = 0.0; // of the middle of the ball, negative inside
	};
	Plane Planes[3];
	int Count = 0;

	/** Keeps the three nearest ones, and two floors that meet without a step as one. */
	void Add(const Vec3& normal, double distance)
	{
		int furthest = 0;
		for (int i = 0; i < Count; ++i)
		{
			if (Dot(Planes[i].Normal, normal) > .999 && std::fabs(Planes[i].Distance - distance) < .5)
			{
				Planes[i].Distance = std::min(Planes[i].Distance, distance);
				return;
			}
			furthest = Planes[i].Distance > Planes[furthest].Distance ? i : furthest;
		}
		if (Count < 3)
		{
			Planes[Count++] = {normal, distance};
		}
		else if (distance < Planes[furthest].Distance)
		{
			Planes[furthest] = {normal, distance};
		}
	}
};

/** A box that does not give, turned whichever way. */
struct SolidBox
{
	Vec3 Middle, Half;
	Vec3 X{1, 0, 0}, Y{0, 1, 0}, Z{0, 0, 1};

	Vec3 Inside(const Vec3& p) const
	{
		const Vec3 d = p - Middle;
		return {Dot(d, X), Dot(d, Y), Dot(d, Z)};
	}
	/** How far p is from its surface, negative for a p inside, and the way from there to p. */
	double Nearest(const Vec3& p, Vec3& normal) const
	{
		const Vec3 at = Inside(p), off = at - Vec3{Clamp(at.x, -Half.x, Half.x), Clamp(at.y, -Half.y, Half.y), Clamp(at.z, -Half.z, Half.z)};
		const double far = Length(off);
		if (far > 1e-9)
		{
			normal = (X * off.x + Y * off.y + Z * off.z) * (1.0 / far);
			return far;
		}
		const double x = Half.x - std::fabs(at.x), y = Half.y - std::fabs(at.y), z = Half.z - std::fabs(at.z);
		normal = z <= x && z <= y ? Z * (at.z < 0.0 ? -1.0 : 1.0) : x <= y ? X * (at.x < 0.0 ? -1.0 : 1.0) : Y * (at.y < 0.0 ? -1.0 : 1.0);
		return -std::min({x, y, z});
	}
};

/** What stands around a falling man. Ragdoll::Update takes it as its world. */
struct SolidBoxes
{
	std::vector<SolidBox> Boxes;

	NearPlanes operator()(const Vec3& at, double reach) const
	{
		NearPlanes out;
		for (const SolidBox& box : Boxes)
		{
			Vec3 normal;
			const double distance = box.Nearest(at, normal);
			if (distance < reach)
			{
				out.Add(normal, distance);
			}
		}
		return out;
	}
};

/** What pulls a joint. At strength 0 nothing does. */
struct RagdollMuscle
{
	Quaternion Target;     // of the part, seen from the one that it hangs on
	double Strength = 0.0; // the most it can pull, in newton metres
	double Firmness = 0.0; // newton metres for each radian that is missing
	double Damping = 0.0;  // newton metres for each radian a second that the joint moves, whichever way
};

/** What a bullet has cut on its way: below it no muscle works any more, from that moment on. */
enum class NervesCut : uint8_t { None, Legs, All };
inline NervesCut CutBy(const TissueTrack& track)
{
	return track.Struck(Organ::Brain) || track.Struck(Organ::CervicalSpine) ? NervesCut::All
		: track.Struck(Organ::ThoracicSpine) || track.Struck(Organ::LumbarSpine) ? NervesCut::Legs : NervesCut::None;
}

/** The moment in which a body stops holding itself up. */
struct RagdollStart
{
	BodyBones Now, Before;       // the last two poses as they were drawn; the one before may be empty
	double Seconds = 1.0 / 60.0; // from one to the other
	Vec3 Position;               // of the body frame in the world, now
	double YawDeg = 0.0;
	Vec3 Velocity;               // of the actor in the world
	double TurningDeg = 0.0;     // how fast the body frame turns, degrees a second
	bool Hit = false;            // by a bullet just now. Without one he has bled out and faints
	Zone Where = Zone::Thorax;
	Vec3 Way;                    // that it flew, in the body frame
	double Force = 1.0;          // 1 for a rifle round that stays in the body
	NervesCut Cut = NervesCut::None;
	uint64_t Seed = 0;           // no two men fall alike
};

struct RagdollInput
{
	Vec3 Position;      // of the body frame in the world, now
	double YawDeg = 0.0;
	bool Grip = false;  // a finger is clamped on the trigger
	int Fist = 1;       // of which hand, 0 for the left one
};

class Ragdoll
{
public:
	static constexpr double Tick = 1.0 / 480.0;
	static constexpr int PartCount = static_cast<int>(RagdollPart::Count), JointCount = static_cast<int>(RagdollJoint::Count);

	bool Active() const { return Started; }
	/** Lies still, for good. */
	bool AtRest() const { return Asleep; }
	/** Seconds since the start. */
	double Falling() const { return Time; }

	/** Joules, above the height at which he began. */
	double Energy() const
	{
		double sum = 0.0;
		for (const Part& p : Parts)
		{
			const Vec3 spin = p.Turn.TurnBack(p.Spin);
			const double turning = spin.x * spin.x / p.Nimble.x + spin.y * spin.y / p.Nimble.y + spin.z * spin.z / p.Nimble.z;
			sum += (.5 * Dot(p.Speed, p.Speed) + Gravity * (p.At.z - Ground)) / p.Light + .5 * turning;
		}
		return sum * 1e-4;
	}
	Vec3 PartAt(RagdollPart part) const { return Parts[static_cast<int>(part)].At; }
	Vec3 SpeedOf(RagdollPart part) const { return Parts[static_cast<int>(part)].Speed; }
	Vec3 SpinOf(RagdollPart part) const { return Parts[static_cast<int>(part)].Spin; }

	/** By how many degrees the joint that is worst off is bent further than it goes. */
	double Overbent(int* which = nullptr) const
	{
		double most = 0.0;
		for (int j = 0; j < JointCount; ++j)
		{
			const Bending now = BendingOf(j);
			for (int k = 0; k < 4; ++k)
			{
				const double over = std::max({now.Cap[k], now.Low, now.High}) - (Links[j].Bent[k] + std::max(Links[j].Wrung[0], Links[j].Wrung[1])) * Fresh;
				if (over * RadToDeg > most)
				{
					most = over * RadToDeg;
					if (which)
					{
						*which = j;
					}
				}
			}
		}
		return most;
	}

	void Begin(const RagdollStart& start)
	{
		*this = Ragdoll();
		Started = true;
		Ground = start.Position.z;
		BoneFrame now[PartCount], before[PartCount];
		Take(start.Now, now);
		Take(start.Before.Body ? start.Before : start.Now, before);
		const double dt = std::max(start.Seconds, 1e-4);
		const Vec3 placeBefore = start.Position - start.Velocity * dt;
		const double yawBefore = start.YawDeg - start.TurningDeg * dt;
		const Quaternion turn = Yaw(start.YawDeg), turnBefore = Yaw(yawBefore);
		for (int i = 0; i < PartCount; ++i)
		{
			const Build& build = BuildOf(i);
			Part& p = Parts[i];
			p.Light = 1.0 / build.Mass;
			p.Nimble = {1.0 / build.Inertia.x, 1.0 / build.Inertia.y, 1.0 / build.Inertia.z};
			p.Turn = turn * Quaternion::To(now[i].X, now[i].Y, now[i].Z);
			p.At = start.Position + turn.Turn(now[i].Point(build.Middle));
			p.Speed = (p.At - placeBefore - turnBefore.Turn(before[i].Point(build.Middle))) * (1.0 / dt);
			p.Spin = Speeds(turnBefore * Quaternion::To(before[i].X, before[i].Y, before[i].Z), p.Turn, dt);
			p.Was = p.At;
			p.TurnWas = p.Turn;
		}
		const double lengths[] = {Length(start.Now.Shoulder[0] - start.Now.Elbow[0]), Length(start.Now.Shoulder[1] - start.Now.Elbow[1]),
			Length(start.Now.Elbow[0] - start.Now.Wrist[0]), Length(start.Now.Elbow[1] - start.Now.Wrist[1]),
			Length(start.Now.Leg[0][0] - start.Now.Leg[0][1]), Length(start.Now.Leg[1][0] - start.Now.Leg[1][1]),
			Length(start.Now.Leg[0][1] - start.Now.Leg[0][2]), Length(start.Now.Leg[1][1] - start.Now.Leg[1][2])};
		constexpr int limbs[] = {3, 4, 5, 6, 9, 10, 11, 12};
		for (int i = 0; i < 8; ++i)
		{
			Links[limbs[i]].Longer = lengths[i] - ShapeOf(limbs[i]).InPart.z;
		}
		for (int j = 0; j < JointCount; ++j)
		{
			Settle(j);
		}
		for (int i = 0; i < PairCount; ++i)
		{
			Pairs[i].Overlap = std::max(-Gap(i).Free, 0.0);
		}
		Plan(start);
	}

	/** The gun goes off in a cramped hand, and nothing holds the arm that it throws. Degrees is what the muzzle rises. */
	void Jolt(double degrees, int fist)
	{
		if (!Started || Asleep)
		{
			return;
		}
		const double hard = std::min(degrees, 4.0) * 26.0, aside = std::cos(++Shots * 2.4 + Time * 9.0);
		const Vec3 back = Parts[6 + fist].Turn.Turn({0, 0, 1}), across = Normalized(Cross(back, {0, 0, 1}), {0, 1, 0});
		const Vec3 push = back * (hard * .8) + across * (hard * aside) + Vec3{0, 0, hard * 1.1};
		Parts[8 + fist].Speed += push;
		Parts[6 + fist].Speed += push * .7;
		Parts[4 + fist].Speed += push * .3;
	}

	/** Moves on by one frame and sets the bones of the pose. World is asked as world(middle, reach) for the planes near a ball. */
	template <typename World>
	void Update(BodyPose& pose, const RagdollInput& in, double dt, const World& world)
	{
		dt = Clamp(dt, 0.0, .25);
		Owed += dt;
		const int ticks = static_cast<int>(std::floor(Owed / Tick + 1e-6));
		if (!Asleep)
		{
			std::copy(std::begin(Parts), std::end(Parts), std::begin(Sound));
			if (SinceAsked >= AskEvery)
			{
				Ask(world, std::max(ticks, AskEvery) * Tick);
			}
			for (int i = 0; i < ticks && !Asleep; ++i)
			{
				if (Ticks++ % ActEvery == 0)
				{
					Calm(in.Grip || (Twitches > 0 && Time < Twitch[Twitches - 1].When + .2 && Time > .5));
					Act(in);
				}
				Step();
			}
			for (const Part& p : Parts)
			{
				// Whatever a broken pose or world may do to the numbers, he does not vanish: he stays where he was.
				if (!Finite(p.At.x + p.At.y + p.At.z + p.Turn.w + p.Turn.x + p.Turn.y + p.Turn.z))
				{
					std::copy(std::begin(Sound), std::end(Sound), std::begin(Parts));
					Rest();
					break;
				}
			}
		}
		Owed = Asleep ? 0.0 : std::max(Owed - ticks * Tick, 0.0);
		SinceAsked += ticks;
		Read(pose.Bones, in);
	}

private:
	static constexpr double Gravity = 981.0;
	static constexpr double Tipping = .35, TopplesTo = 2.5;
	static constexpr int AskEvery = 8, ActEvery = 8, EggCount = 25;

	struct Part
	{
		Vec3 At, Was;             // the middle of its weight
		Quaternion Turn, TurnWas; // from its own axes to those of the world
		Vec3 Speed, Spin;         // in the world
		double Light = 1.0;       // one over its weight
		Vec3 Nimble{1, 1, 1};     // one over its inertia around its own axes

		Vec3 Place(const Vec3& arm) const { return At + Turn.Turn(arm); }
		/** How far something gives that is pushed with 1, for a push whose torque around the own axes is this. */
		double Gives(const Vec3& torque) const { return Light + Turns(torque); }
		double Turns(const Vec3& torque) const { return torque.x * torque.x * Nimble.x + torque.y * torque.y * Nimble.y + torque.z * torque.z * Nimble.z; }
		void Push(const Vec3& way, const Vec3& torque, double much)
		{
			At += way * (much * Light);
			Twist(torque, much);
		}
		void Twist(const Vec3& torque, double much) { Turn.Nudge({torque.x * Nimble.x * much, torque.y * Nimble.y * much, torque.z * Nimble.z * much}); }
		/** The same for speeds. */
		void Kick(const Vec3& way, const Vec3& torque, double much)
		{
			Speed += way * (much * Light);
			Whirl(torque, much);
		}
		void Whirl(const Vec3& torque, double much) { Spin += Turn.Turn({torque.x * Nimble.x * much, torque.y * Nimble.y * much, torque.z * Nimble.z * much}); }
	};

	/** Weight and measures of each part, in the frame that Take() gives it. */
	struct Build
	{
		double Mass;
		Vec3 Middle, Inertia;
	};
	/** A man of 85 kg with 15 kg of helmet, vest, belt and boots. Shares after de Leva, 1996. */
	static const Build& BuildOf(int part)
	{
		static constexpr Build Builds[] = {
			{12.0, {-.5, 0, 96}, {1640, 1060, 1730}}, {13.5, {0, 0, 112}, {1370, 870, 1800}}, {24.0, {-.5, 0, 130}, {4900, 3300, 4100}}, {7.5, {.5, 0, 167}, {400, 420, 380}},
			{2.3, {0, 0, 14}, {190, 190, 90}}, {2.3, {0, 0, 14}, {190, 190, 90}}, {1.4, {0, 0, 14.5}, {90, 90, 60}}, {1.4, {0, 0, 14.5}, {90, 90, 60}},
			{.6, {0, 0, -6.5}, {60, 60, 30}}, {.6, {0, 0, -6.5}, {60, 60, 30}}, // slower to turn than hands are, for the sake of calm
			{12.0, {0, 0, 24}, {1980, 1980, 440}}, {12.0, {0, 0, 24}, {1980, 1980, 440}}, {3.7, {0, 0, 24}, {580, 580, 200}}, {3.7, {0, 0, 24}, {580, 580, 200}},
			{1.6, {4.5, 0, -4.5}, {120, 160, 160}}, {1.6, {4.5, 0, -4.5}, {120, 160, 160}}};
		return Builds[part];
	}

	/** A joint of a ball in a socket keeps the long axis of its part out of up to four caps around directions of the other part. */
	struct Cap
	{
		Vec3 Axis;
		double Radius; // degrees
		double Near = 0.0; // cosine of where flesh and sinews begin to push back
	};
	static constexpr double Soft = 10.0 * DegToRad;
	struct Shape
	{
		int Parent;
		Vec3 InParent, InPart;  // where the joint is in the frames of both
		bool Hinge;             // bends around y alone
		double Least, Most;     // degrees around the hinge, or of the twist around the long axis
		Vec3 Along;             // the long axis, towards the far end
		Vec3 Middle;            // where it points halfway through its range, from which the twist is counted
		Cap Caps[4];
		double Stop;            // newton metres with which flesh and sinews push back where the bones meet
		double Rub, Damping;    // what is left in the joints of a dead man, newton metres and for each radian a second
		Quaternion Untwisted{};
	};
	static Vec3 Mirrored(const Vec3& v) { return {v.x, -v.y, v.z}; }
	static Quaternion Mirrored(const Quaternion& q) { return {q.w, -q.x, q.y, -q.z}; }
	struct ShapeTable
	{
		Shape Of[JointCount];
		ShapeTable()
		{
			constexpr Vec3 Up{0, 0, 1}, Down{0, 0, -1}, Front{1, 0, 0}, Rear{-1, 0, 0}, Right{0, 1, 0}, Left{0, -1, 0};
			Of[0] = {0, {-2, 0, 103}, {-2, 0, 103}, false, -18, 18, Up, Up, {{Down, 148}, {Rear, 76}, {Left, 70}, {Right, 70}}, 70, 9, 5};
			Of[1] = {1, {-2, 0, 119}, {-2, 0, 119}, false, -20, 20, Up, Up, {{Down, 150}, {Rear, 74}, {Left, 70}, {Right, 70}}, 70, 9, 5};
			Of[2] = {2, {-1.5, 0, 150}, {-1.5, 0, 150}, false, -58, 58, Up, Up, {{Down, 130}, {Rear, 52}, {Left, 52}, {Right, 52}}, 25, .8, .5};
			// The right side. The left one is its mirror image.
			Pair(3, {2, {0, 18.5, 141}, {0, 0, 26}, false, -55, 85, Down, Normalized({.45, .4, -.8}), {{Rear, 42}, {Normalized({-.55, -.85, 0}), 55}, {Up, 32}, {Left, 38}}, 20, .8, .45});
			Pair(5, {4, {0, 0, 0}, {0, 0, 25.5}, true, -148, 0, Down, Down, {}, 12, .35, .2});
			Pair(7, {6, {0, 0, 0}, {0, 0, 0}, false, -80, 80, Down, Down, {{Up, 108}, {Front, 62}, {Rear, 62}}, 4, .2, .08});
			Pair(9, {0, {0, 9, 92}, {0, 0, 42.1}, false, -42, 32, Down, Normalized({.66, .12, -.74}), {{Rear, 72}, {Up, 57}, {Left, 65}, {Right, 42}}, 60, 3, 2});
			Pair(11, {10, {0, 0, 0}, {0, 0, 42.2}, true, 0, 148, Down, Down, {}, 40, 1.2, .8});
			Pair(13, {12, {0, 0, 0}, {0, 0, 0}, false, -20, 20, Front, Front, {{Rear, 130}, {Up, 66}, {Left, 72}, {Right, 72}}, 15, 1.2, .3});
			for (Shape& s : Of)
			{
				s.Untwisted = Quaternion::Between(s.Along, s.Middle).Back();
				s.Least *= DegToRad;
				s.Most *= DegToRad;
				for (Cap& cap : s.Caps)
				{
					cap.Radius *= DegToRad;
					cap.Near = cap.Radius <= 0.0 ? 2.0 : std::cos(std::min(cap.Radius + Soft, Pi));
				}
			}
		}
		void Pair(int left, const Shape& right)
		{
			Shape s = right;
			s.Parent = right.Parent > 2 ? right.Parent + 1 : right.Parent;
			Of[left + 1] = s;
			s.Parent = right.Parent;
			s.InParent = Mirrored(s.InParent);
			s.InPart = Mirrored(s.InPart);
			s.Along = Mirrored(s.Along);
			s.Middle = Mirrored(s.Middle);
			for (Cap& cap : s.Caps)
			{
				cap.Axis = Mirrored(cap.Axis);
			}
			if (!s.Hinge)
			{
				s.Least = -right.Most;
				s.Most = -right.Least;
			}
			Of[left] = s;
		}
	};
	static const Shape& ShapeOf(int joint)
	{
		static const ShapeTable Table;
		return Table.Of[joint];
	}

	/** A place where the skin can touch something: an egg, as thick in each direction as half its axes say. Some slide along a limb. */
	struct Egg
	{
		int Part;
		Vec3 At, Half;
		double Slides; // cm up along the limb
		double Grip;   // of cloth or rubber on concrete
	};
	static const Egg& EggOf(int egg)
	{
		constexpr double Cloth = .62, Rubber = .85, Glove = .6;
		static constexpr Egg Eggs[EggCount] = {
			{3, {-.3, 0, 170}, {11.5, 10.3, 10.3}, 0, .5}, {3, {4, 0, 161}, {7.6, 6.5, 6.5}, 0, .5},
			{2, {-.8, -9, 140}, {12.2, 14.5, 9}, 0, Cloth}, {2, {-.8, 9, 140}, {12.2, 14.5, 9}, 0, Cloth}, {2, {0, -8, 125}, {13.8, 11, 10}, 0, Cloth}, {2, {0, 8, 125}, {13.8, 11, 10}, 0, Cloth},
			{1, {.3, 0, 111}, {13.8, 18, 8}, 0, Cloth}, {0, {-.5, -7.5, 96}, {13.6, 11, 10.5}, 0, Cloth}, {0, {-.5, 7.5, 96}, {13.6, 11, 10.5}, 0, Cloth},
			{4, {0, 0, 0}, {5, 5, 5}, 0, Cloth}, {5, {0, 0, 0}, {5, 5, 5}, 0, Cloth}, {6, {0, 0, 3}, {4, 4, 4}, 20, Cloth}, {7, {0, 0, 3}, {4, 4, 4}, 20, Cloth},
			{8, {.3, 0, -8}, {4.4, 2.8, 8}, 0, Glove}, {9, {.3, 0, -8}, {4.4, 2.8, 8}, 0, Glove},
			{10, {.8, 0, 0}, {7.6, 7.2, 7.2}, 0, Cloth}, {11, {.8, 0, 0}, {7.6, 7.2, 7.2}, 0, Cloth}, {10, {0, 0, 6}, {8.6, 9, 8}, 26, Cloth}, {11, {0, 0, 6}, {8.6, 9, 8}, 26, Cloth},
			{12, {-.6, 0, 2}, {6.2, 6, 6}, 34, Cloth}, {13, {-.6, 0, 2}, {6.2, 6, 6}, 34, Cloth},
			{14, {-3, 0, -4.4}, {3.8, 3.8, 3.6}, 0, Rubber}, {15, {-3, 0, -4.4}, {3.8, 3.8, 3.6}, 0, Rubber}, {14, {12.5, 0, -5}, {4.8, 4.6, 3}, 0, Rubber}, {15, {12.5, 0, -5}, {4.8, 4.6, 3}, 0, Rubber}};
		return Eggs[egg];
	}

	/** A stretch of the body that no other one passes through. */
	struct Tube
	{
		int Part;
		Vec3 A, B;
		double Radius;
	};
	static constexpr int TubeCount = 17, PairCount = 49;
	static const Tube& TubeOf(int tube)
	{
		static constexpr Tube Tubes[TubeCount] = {
			{0, {-.5, -5, 97}, {-.5, 5, 97}, 12.5}, {1, {0, -5, 111}, {0, 5, 111}, 12.5}, {2, {0, -5, 125}, {0, 5, 125}, 13}, {2, {-.5, -7, 139}, {-.5, 7, 139}, 11}, {3, {.5, 0, 161}, {-.3, 0, 170}, 9.8},
			{4, {0, 0, 17}, {0, 0, 0}, 4.8}, {5, {0, 0, 17}, {0, 0, 0}, 4.8}, {6, {0, 0, 24}, {0, 0, 0}, 4}, {7, {0, 0, 24}, {0, 0, 0}, 4}, {8, {0, 0, -2}, {0, 0, -14}, 2.8}, {9, {0, 0, -2}, {0, 0, -14}, 2.8},
			{10, {0, 0, 32}, {0, 0, 0}, 7.8}, {11, {0, 0, 32}, {0, 0, 0}, 7.8}, {12, {0, 0, 38}, {0, 0, 2}, 5.8}, {13, {0, 0, 38}, {0, 0, 2}, 5.8}, {14, {-3, 0, -4}, {13, 0, -5}, 3.8}, {15, {-3, 0, -4}, {13, 0, -5}, 3.8}};
		return Tubes[tube];
	}
	static const int (&PairOf(int pair))[2]
	{
		static constexpr int Of[PairCount][2] = {
			{11, 12}, {11, 14}, {12, 13}, {13, 14}, {13, 16}, {14, 15}, {15, 16}, {11, 16}, {12, 15},                       // legs
			{7, 0}, {7, 1}, {7, 2}, {7, 3}, {8, 0}, {8, 1}, {8, 2}, {8, 3}, {9, 0}, {9, 1}, {9, 2}, {9, 3}, {10, 0}, {10, 1}, {10, 2}, {10, 3}, // arms and trunk
			{5, 2}, {6, 2}, {5, 1}, {6, 1}, {7, 4}, {8, 4}, {9, 4}, {10, 4}, {5, 4}, {6, 4},                                    // arms and head
			{7, 11}, {7, 12}, {8, 11}, {8, 12}, {9, 11}, {9, 12}, {10, 11}, {10, 12}, {7, 8}, {9, 10},                          // arms and thighs, arm and arm
			{11, 2}, {12, 2}, {11, 4}, {12, 4}};                                                                             // knees and chest
		return Of[pair];
	}
	struct Between
	{
		double Overlap = 0.0; // at the start, when clothes and pouches may lie in each other
		bool Close = true;
	};

	/** One joint of this body: at the start he stood as he was drawn, and only bit by bit the bones come to where they belong. */
	struct Link
	{
		Vec3 Gap;             // from where the joint belongs to where it was, in the frame of the other part
		double Longer = 0.0;  // cm that this limb was drawn longer than it is
		double Bent[4] = {};  // radians by which a limit was passed
		double Wrung[2] = {};
	};
	struct Touch
	{
		Vec3 At;                // of the egg, in the frame of the part and from the middle of its weight
		int Count = 0;
		Vec3 Normal[3];
		double Offset[3] = {};  // of the plane along its normal
		double Sunk[3] = {};    // cm that it was in there when that was found out
		double Pressed[3] = {};  // by how hard it was pushed out just now, kg cm
		Vec3 Arm[3];
		double Along = .5;      // of an egg that slides
	};
	/** A hand on its way to a place on the body or on the floor. */
	struct Pull
	{
		int On = 2; // the part that the place is on, in the frame that Take() gives it
		Vec3 Place;
		double Most = 0.0, From = 9.0; // newtons, and seconds after the start
		double Force = 0.0;            // now
	};
	struct Twitching
	{
		int Joint = 0;
		double When = 0.0, Long = 0.0, Much = 0.0, Degrees = 0.0;
	};

	static Quaternion Yaw(double degrees) { return Quaternion::Around({0, 0, 1}, degrees * DegToRad); }
	static Vec3 Speeds(const Quaternion& from, const Quaternion& to, double dt)
	{
		const Quaternion by = to * from.Back();
		const double fit = (by.w < 0.0 ? -2.0 : 2.0) / dt;
		return {by.x * fit, by.y * fit, by.z * fit};
	}
	static Vec3 Capped(const Vec3& v, double most)
	{
		const double much = Dot(v, v);
		return much > most * most ? v * (most / std::sqrt(much)) : v;
	}
	static double Smooth(double t)
	{
		t = Clamp(t, 0.0, 1.0);
		return t * t * (3.0 - 2.0 * t);
	}

	/** A limb between two joints, with z towards the body. */
	static BoneFrame Limb(const Vec3& low, const Vec3& high, const Vec3& right)
	{
		const Vec3 up = Normalized(high - low), side = Normalized(right - up * Dot(right, up), {0, 1, 0});
		return {low, Cross(side, up), side, up};
	}

	/** The parts of a pose, in the body frame. Those of the trunk are given as in BodyBones, limbs from their far joint. */
	static void Take(const BodyBones& b, BoneFrame (&out)[PartCount])
	{
		out[0] = b.Pelvis;
		out[1] = BoneFrame::Mix(b.Pelvis, b.Chest, .5, {-1.5, 0, 111});
		out[2] = b.Chest;
		out[3] = b.Head;
		for (int i = 0; i < 2; ++i)
		{
			const Vec3 upper = Normalized(b.Shoulder[i] - b.Elbow[i]), fore = b.Wrist[i] - b.Elbow[i];
			// An arm bends to the front. One that is straight does not tell where that is, so the chest helps.
			const Vec3 front = Normalized(fore) + (b.Chest.X * .9 + b.Chest.Z * .3) * .12, side = Cross(upper, front);
			out[4 + i] = Limb(b.Elbow[i], b.Shoulder[i], side);
			out[6 + i] = Limb(b.Wrist[i], b.Elbow[i], side);
			const Vec3 back = Normalized(-fore);
			if (Dot(b.Hand[i].Z, back) > .6)
			{
				out[8 + i] = b.Hand[i];
			}
			else
			{
				// On a gun, where Hand says how the grip lies. It lets go and hangs.
				const Vec3 hangs = Normalized(back + Vec3{0, 0, .4 + .9 * std::max(-back.z, 0.0)});
				const Vec3 y = Normalized(Cross(hangs, b.Chest.X * .45 + b.Chest.Z * .6 + b.Chest.Y * (i == 0 ? .8 : -.8)), b.Chest.Y);
				out[8 + i] = {{}, Cross(y, hangs), y, hangs};
			}
			out[8 + i].Origin = b.Wrist[i];
			out[10 + i] = Limb(b.Leg[i][1], b.Leg[i][0], b.LegRight[i]);
			out[12 + i] = Limb(b.Leg[i][2], b.Leg[i][1], b.LegRight[i]);
			out[14 + i] = b.Foot[i];
		}
	}

	/** Radians by which a joint is over each of its limits, negative within them. */
	struct Bending
	{
		double Cap[4] = {-9, -9, -9, -9}, Low = -9, High = -9;
	};
	Bending BendingOf(int joint) const
	{
		const Shape& s = ShapeOf(joint);
		const Quaternion between = Parts[s.Parent].Turn.Back() * Parts[joint + 1].Turn;
		Bending out;
		if (s.Hinge)
		{
			const double bent = Bent(s, between);
			out.Low = s.Least - bent;
			out.High = bent - s.Most;
			return out;
		}
		const Vec3 along = between.Turn(s.Along);
		for (int k = 0; k < 4; ++k)
		{
			out.Cap[k] = s.Caps[k].Radius > 0.0 ? s.Caps[k].Radius - std::acos(Clamp(Dot(along, s.Caps[k].Axis), -1.0, 1.0)) : -9.0;
		}
		const double wrung = Wrung(s, between);
		out.Low = s.Least - wrung;
		out.High = wrung - s.Most;
		return out;
	}
	/** How far a hinge is bent, counted so that one that was forced past its end knows the way back. */
	static double Bent(const Shape& s, const Quaternion& between)
	{
		const double bent = 2.0 * std::atan2(between.y, between.w), middle = (s.Least + s.Most) * .5;
		return bent > middle + Pi ? bent - 2.0 * Pi : bent < middle - Pi ? bent + 2.0 * Pi : bent;
	}
	static double Wrung(const Shape& s, const Quaternion& between)
	{
		const Quaternion turned = s.Untwisted * between;
		const double side = turned.w < 0.0 ? -1.0 : 1.0;
		return 2.0 * std::atan2(Dot({turned.x, turned.y, turned.z}, s.Along) * side, turned.w * side);
	}

	/** Where a joint is, seen from both of its parts, at the start. */
	void Settle(int joint)
	{
		const Shape& s = ShapeOf(joint);
		const Part &a = Parts[s.Parent], &b = Parts[joint + 1];
		Link& link = Links[joint];
		const Vec3 inA = s.InParent - BuildOf(s.Parent).Middle, inB = s.InPart + Vec3{0, 0, link.Longer} - BuildOf(joint + 1).Middle;
		link.Gap = a.Turn.TurnBack(b.Place(inB) - a.Place(inA));
		const Bending over = BendingOf(joint);
		for (int k = 0; k < 4; ++k)
		{
			link.Bent[k] = std::max(over.Cap[k], 0.0);
		}
		link.Wrung[0] = std::max(over.Low, 0.0);
		link.Wrung[1] = std::max(over.High, 0.0);
	}

	// ------------------------------------------------------------ what the muscles still do

	/** All at once, curled up around the wound, arched by a blow in the back, over a leg that is gone, or out of breath and blood. */
	enum class Manner : uint8_t { Drops, Curls, Arches, Buckles, Faints };

	/** What one joint does on the way down: it holds, then gives, and what is left brakes. */
	struct Order
	{
		double Tone = 0.0;               // share of the full strength
		double Holds = 0.0, Gives = .05; // seconds
		double Keeps = 0.0;              // share that is left of the tone
		double Brakes = 0.0;             // newton metres for each radian a second, once it has given
		Quaternion Stood;                // where the joint was
		Quaternion Wants;                // where the reaction takes it
		Quaternion Jerks;                // what the blow does to it first, on top of how it stood
	};
	struct Power
	{
		double Strength, Firmness; // of a man who is awake
		double Slack;              // newton metres with which skin, sinews and clothes pull a limp joint to its middle
	};
	static const Power& PowerOf(int joint)
	{
		static constexpr Power Of[JointCount] = {
			{140, 420, 12}, {140, 420, 12}, {28, 60, 1.6}, {55, 100, 2}, {55, 100, 2}, {45, 80, 1.2}, {45, 80, 1.2}, {8, 14, .5}, {8, 14, .5},
			{190, 600, 7}, {190, 600, 7}, {180, 700, 4}, {180, 700, 4}, {110, 500, 2.5}, {110, 500, 2.5}};
		return Of[joint];
	}
	static Quaternion Bow(double degrees) { return Quaternion::Around({0, 1, 0}, degrees * DegToRad); }
	static Quaternion Mix(const Quaternion& a, const Quaternion& b, double t)
	{
		const double u = 1.0 - t, v = a.w * b.w + a.x * b.x + a.y * b.y + a.z * b.z < 0.0 ? -t : t;
		Quaternion q{a.w * u + b.w * v, a.x * u + b.x * v, a.y * u + b.y * v, a.z * u + b.z * v};
		q.Straighten();
		return q;
	}
	/** An upper arm that points there from the shoulder, turned inwards. Given for the right one. */
	static Quaternion Raised(int side, const Vec3& way, double inwards)
	{
		const Quaternion q = Quaternion::Between({0, 0, -1}, Normalized(way)) * Quaternion::Around({0, 0, -1}, inwards * DegToRad);
		return side == 0 ? Mirrored(q) : q;
	}

	void Plan(const RagdollStart& start)
	{
		Random random(start.Seed);
		const double falls = random.Unit();
		const Vec3 way = Normalized({start.Way.x, start.Way.y, 0}, {-1, 0, 0}), from = -way;
		const bool head = start.Where == Zone::Head || start.Where == Zone::Neck, leg = start.Where == Zone::LeftLeg || start.Where == Zone::RightLeg;
		const bool low = start.Where == Zone::Abdomen || start.Where == Zone::Pelvis, arm = start.Where == Zone::LeftArm || start.Where == Zone::RightArm;
		How = !start.Hit || arm ? Manner::Faints : head || start.Cut == NervesCut::All ? Manner::Drops : leg ? Manner::Buckles : way.x > .55 ? Manner::Arches : Manner::Curls;

		// The knee that is bent more gives first, mostly.
		const auto bend = [this](int i) { return 2.0 * std::fabs((Parts[10 + i].Turn.Back() * Parts[12 + i].Turn).y); };
		First = leg ? (start.Where == Zone::RightLeg ? 1 : 0) : (bend(1) > bend(0)) == random.Chance(.7) ? 1 : 0;
		Side = (leg || random.Chance(.75)) == (First == 1) ? 1.0 : -1.0;
		const int other = 1 - First;

		// Dead weight: slightly bowed and turned to one side, knees and elbows a little bent, feet hanging.
		const double tilt = Side * random.Range(8, 18);
		Limp[0] = Bow(random.Range(6, 16)) * Quaternion::Around({1, 0, 0}, -tilt * DegToRad);
		Limp[1] = Bow(random.Range(6, 16)) * Quaternion::Around({1, 0, 0}, -tilt * DegToRad) * Quaternion::Around({0, 0, 1}, random.Range(-12, 12) * DegToRad);
		Limp[2] = Bow(random.Range(5, 20)) * Quaternion::Around({1, 0, 0}, -Side * random.Range(5, 20) * DegToRad);
		for (int i = 0; i < 2; ++i)
		{
			const double s = i == 0 ? -1.0 : 1.0;
			Limp[3 + i] = Raised(i, {random.Range(.1, .5), random.Range(.1, .5), -.85}, random.Range(0, 40));
			Limp[5 + i] = Bow(-random.Range(18, 55));
			if (random.Chance(.5))
			{
				// Not both arms lie along the body: this one ends beside the head.
				Limp[3 + i] = Raised(i, {random.Range(.2, .5), random.Range(.6, .9), random.Range(-.1, .5)}, random.Range(0, 30));
				Limp[5 + i] = Bow(-random.Range(55, 100));
				Aside[i] = 1.0;
			}
			Limp[7 + i] = Quaternion::Around({1, 0, 0}, s * random.Range(5, 25) * DegToRad);
			Limp[9 + i] = Bow(-random.Range(8, 40)) * Quaternion::Around({1, 0, 0}, -s * random.Range(4, 14) * DegToRad) * Quaternion::Around({0, 0, 1}, s * random.Range(8, 26) * DegToRad);
			Limp[11 + i] = Bow(random.Range(10, 45));
			Limp[13 + i] = Bow(random.Range(15, 30)) * Quaternion::Around({1, 0, 0}, -s * 8.0 * DegToRad);
		}
		for (int j = 0; j < JointCount; ++j)
		{
			Orders[j].Stood = Orders[j].Wants = Parts[ShapeOf(j).Parent].Turn.Back() * Parts[j + 1].Turn;
		}

		// How strongly, for how long, how quickly gone, what is left, and how it brakes.
		const auto order = [this](int joint, double tone, double holds, double gives, double keeps, double brakes)
		{
			Order& o = Orders[joint];
			o.Tone = tone;
			o.Holds = holds;
			o.Gives = gives;
			o.Keeps = keeps;
			o.Brakes = brakes;
		};
		// Bows the trunk that way, given in degrees for loins, ribs and neck.
		const auto bow = [this](const Vec3& to, double loins, double ribs, double neck)
		{
			const Vec3 axis = Cross({0, 0, 1}, Normalized(to, {1, 0, 0}));
			Orders[0].Wants = Quaternion::Around(axis, loins * DegToRad);
			Orders[1].Wants = Quaternion::Around(axis, ribs * DegToRad);
			Orders[2].Wants = Quaternion::Around(axis, neck * DegToRad);
		};
		// A leg that lets him down but does not drop him.
		const auto sink = [&](int i, double when, double keeps, double brakes)
		{
			order(9 + i, .8, when + random.Range(.03, .12), .25, keeps * 1.5, brakes * .7);
			order(11 + i, .9, when, .16, keeps, brakes);
			order(13 + i, .8, when, .2, keeps, 4);
			Orders[11 + i].Wants = Bow(random.Range(25, 45)) * Orders[11 + i].Stood;
		};
		const auto slack = [&](int i, double when, double gives)
		{
			for (const int j : {9 + i, 11 + i, 13 + i})
			{
				order(j, .8, when, gives * random.Range(.8, 1.2), 0, 1.5);
			}
		};
		Reacts = .04;
		Rises = .26;
		switch (How)
		{
		case Manner::Drops:
			for (int j = 0; j < JointCount; ++j)
			{
				order(j, .8, 0.0, random.Range(.03, .08), 0, 0);
			}
			slack(First, 0.0, .04);
			slack(other, random.Range(0, .05), .05);
			Ends = .02;
			Fades = .08;
			// A trunk that nothing holds folds at once, to the front as a rule because of the gun, and the head hangs before it lands.
			Folds = falls < .5 ? Vec3{1, Side * random.Range(.1, .45), 0} : falls < .78 ? Vec3{-.9, Side * random.Range(.2, .6), 0} : Vec3{.25, Side, 0};
			FoldsBy = random.Range(400, 600);
			Limp[2] = Quaternion::Around(Cross({0, 0, 1}, Normalized(Folds)), random.Range(34, 46) * DegToRad);
			Loose = 1.0;
			break;
		case Manner::Curls:
		case Manner::Arches:
		{
			const double when = random.Range(.05, .16), later = when + random.Range(.08, .26);
			sink(First, when, random.Range(.1, .2), random.Range(18, 30));
			sink(other, later, random.Range(.12, .26), random.Range(20, 34));
			Ends = random.Range(.95, 1.45);
			for (int j = 0; j < 9; ++j)
			{
				order(j, j < 2 ? .7 : .8, 9, 1, 1, j < 2 ? 14 : j == 2 ? 1.5 : 1.0);
			}
			if (How == Manner::Curls)
			{
				bow({std::max(from.x, .45), from.y * .8, 0}, low ? random.Range(24, 34) : random.Range(18, 28), low ? random.Range(18, 26) : random.Range(24, 32), random.Range(18, 34));
				for (int i = 0; i < 2; ++i)
				{
					Orders[9 + i].Wants = Bow(low ? -random.Range(35, 55) : -random.Range(20, 42)) * Orders[9 + i].Stood;
				}
				Reacts = .1;
				Folds = falls < .7 ? Vec3{1, Side * random.Range(.1, .5), 0} : Vec3{.3, Side, 0};
				FoldsBy = random.Range(240, 400);
				FoldsFrom = .12;
			}
			else
			{
				bow(from + Vec3{0, way.y * .5, 0}, random.Range(8, 13), random.Range(9, 14), random.Range(14, 26));
				Rises = .13;
				Turns = random.Range(.2, .32);
			}
			// The blow comes first: the shoulders are thrown back or forward and round, the chin goes to the chest. Then he folds.
			const Vec3 round = Cross({0, 0, 1}, way);
			const double hard = random.Range(.8, 1.2) * Clamp(start.Force, .5, 1.2);
			Orders[0].Jerks = Quaternion::Around(round, 5.0 * hard * DegToRad);
			Orders[1].Jerks = Quaternion::Around({0, 0, 1}, (random.Chance(.5) ? 11.0 : -11.0) * hard * DegToRad) * Quaternion::Around(round, 12.0 * hard * DegToRad);
			Orders[2].Jerks = Quaternion::Around(round, -20.0 * hard * DegToRad);
			break;
		}
		case Manner::Buckles:
			slack(First, 0.0, .05);
			sink(other, random.Range(.22, .4), random.Range(.1, .22), random.Range(18, 30));
			for (int j = 0; j < 9; ++j)
			{
				order(j, .75, 9, 1, 1, j < 2 ? 12 : 1.0);
			}
			bow({.8, Side * .5, 0}, random.Range(8, 16), random.Range(8, 16), random.Range(5, 18));
			Ends = random.Range(.8, 1.2);
			break;
		case Manner::Faints:
		{
			const double when = random.Range(.1, .25);
			sink(First, when, .05, random.Range(8, 16));
			sink(other, when + random.Range(.04, .2), .06, random.Range(8, 16));
			order(0, .6, .1, .5, .1, 10);
			order(1, .6, .05, .45, .1, 10);
			order(2, .7, 0, .3, 0, 1);
			for (int j = 3; j < 9; ++j)
			{
				order(j, .6, 0, random.Range(.2, .4), 0, .8);
			}
			bow({1, Side * random.Range(0, .6), 0}, random.Range(8, 18), random.Range(10, 20), random.Range(25, 38));
			Rises = .5;
			Ends = .7;
			break;
		}
		}
		if (start.Cut == NervesCut::Legs)
		{
			slack(0, 0.0, .05);
			slack(1, random.Range(0, .04), .05);
		}

		// Who runs has no leg under him in time: the one in front folds, the other comes after, and he goes over the shoulder on that side.
		const double going = std::hypot(start.Velocity.x, start.Velocity.y);
		Runs = Ramp(going, 150, 320);
		if (Runs > .5)
		{
			const Vec3 ahead = start.Velocity * (1.0 / going);
			First = Dot(Parts[12].At - Parts[13].At, ahead) > 0.0 ? 0 : 1;
			Side = First == 1 ? 1.0 : -1.0;
			for (int i = 0; i < 2; ++i)
			{
				const double when = i == First ? 0.0 : random.Range(.03, .1);
				order(9 + i, .5, when, .1, .25, 6);
				order(11 + i, .5, when, .06, .3, 3);
				order(13 + i, .5, when, .1, 0, 2);
				Orders[9 + i].Wants = Bow(i == First ? -random.Range(45, 65) : -random.Range(15, 35));
				Orders[11 + i].Wants = Bow(i == First ? random.Range(75, 100) : random.Range(50, 75));
			}
			if (How != Manner::Arches)
			{
				Folds = {1, Side * random.Range(.5, .9), 0};
				FoldsBy = std::max(FoldsBy, 260.0);
			}
			const double rolls = random.Range(2.2, 4.0) * Side;
			for (int i = 0; i < 4; ++i)
			{
				Parts[i].Spin += ahead * rolls;
			}
		}

		// Hands go to the wound where they can reach it, and to the floor on the side to which he goes down.
		if (How == Manner::Curls || How == Manner::Buckles)
		{
			const int near = from.y > .3 ? 1 : from.y < -.3 ? 0 : random.Chance(.5) ? 1 : 0;
			const bool both = How == Manner::Curls && random.Chance(.55);
			for (int i = 0; i < 2; ++i)
			{
				Order &shoulder = Orders[3 + i], &elbow = Orders[5 + i];
				shoulder.Wants = Raised(i, {random.Range(.25, .5), .05, -.9}, random.Range(25, 45));
				elbow.Wants = Bow(-random.Range(80, 110));
				shoulder.Tone = elbow.Tone = .3;
				if (i != near && !both)
				{
					continue;
				}
				Pull& pull = Pulls[i];
				const double s = i == 0 ? -1.0 : 1.0;
				pull.From = random.Range(.05, .16) + (i == near ? 0.0 : .06);
				pull.Most = random.Range(60, 100);
				if (leg)
				{
					pull.On = 10 + First;
					pull.Place = {11.0, 0, 24.0};
				}
				else
				{
					pull.On = low ? (start.Where == Zone::Pelvis ? 0 : 1) : 2;
					const double high = pull.On == 0 ? 97.0 : pull.On == 1 ? 109.0 : 126.0;
					pull.Place = {std::max(from.x, .3) * 18.0, from.y * 19.0 + s * 4.0, high + (i == near ? 0.0 : -5.0) + random.Range(-3, 3)};
				}
			}
			Braces = How == Manner::Buckles ? First : both ? -1 : 1 - near;
			BracesFrom = How == Manner::Buckles ? .1 : random.Range(.3, .6);
			if (Braces >= 0)
			{
				Pulls[Braces].From = 9.0;
			}
		}
		else if (How == Manner::Arches)
		{
			for (int i = 0; i < 2; ++i)
			{
				Orders[3 + i].Wants = Raised(i, {-.2, random.Range(.25, .5), -.85}, 10);
				Orders[5 + i].Wants = Bow(-random.Range(50, 95));
				Orders[3 + i].Tone = Orders[5 + i].Tone = .4;
			}
			Braces = random.Chance(.6) ? (Side > 0.0 ? 1 : 0) : -1;
			BracesFrom = Turns + .1;
		}

		// How the legs come to lie: one nearly stretched, the other drawn up as often as not.
		for (int i = 0; i < 2; ++i)
		{
			const bool drawn = i == First && random.Chance(Runs > .5 ? .9 : .65);
			const double hip = drawn ? random.Range(30, 55) : random.Range(0, 14), s = i == 0 ? -1.0 : 1.0;
			Lying[i] = Bow(-hip) * Quaternion::Around({1, 0, 0}, -s * random.Range(5, drawn ? 24 : 14) * DegToRad) * Quaternion::Around({0, 0, 1}, s * random.Range(10, 26) * DegToRad);
			Lying[2 + i] = Bow(drawn ? random.Range(45, 80) : random.Range(6, 26));
			// On his face a bent knee would put the foot in the air, so the leg that is drawn up lies out to the side.
			Prone[i] = drawn ? Bow(-random.Range(20, 34)) * Quaternion::Around({1, 0, 0}, -s * random.Range(20, 32) * DegToRad) * Quaternion::Around({0, 0, 1}, s * 30 * DegToRad) : Lying[i];
			Prone[2 + i] = Bow(drawn ? random.Range(28, 40) : random.Range(6, 14));
		}

		// Some twitch once more, weakly, where they lie.
		Twitches = start.Cut == NervesCut::All || !random.Chance(How == Manner::Drops ? .25 : .5) ? 0 : 1 + random.Index(3);
		double when = std::max(Ends, .7);
		for (int i = 0; i < Twitches; ++i)
		{
			when += random.Range(.12, .4);
			constexpr int joints[] = {9, 10, 11, 12, 5, 6, 13, 14};
			Twitch[i] = {joints[random.Index(start.Cut == NervesCut::Legs ? 1 : 8)], when, random.Range(.07, .13), random.Range(.05, .1), random.Chance(.5) ? 30.0 : -30.0};
		}

		// The bullet itself moves a heavy man by a few centimetres a second. What makes falls differ is how he happened to stand.
		constexpr int struck[] = {3, 3, 2, 1, 0, 4, 5, 10, 11};
		if (start.Hit)
		{
			Part& p = Parts[struck[static_cast<int>(start.Where)]];
			p.Speed += Yaw(start.YawDeg).Turn(start.Way) * (350.0 * Clamp(start.Force, 0.0, 1.5) * (head ? .4 : 1.0) * p.Light);
		}
		const double drift = 2.0 * Pi * random.Unit(), much = random.Range(3, 14);
		for (int i = 0; i < 4; ++i)
		{
			Parts[i].Speed += Vec3{std::cos(drift), std::sin(drift), 0} * (much * (i == 0 ? .4 : i == 1 ? .7 : 1.0));
		}
		// Where his weight was when the legs let go decides the rest: over the toes, over one foot or on the heels. Who walks goes on.
		const double tips = random.Unit();
		Faces = start.YawDeg;
		Tips = Yaw(start.YawDeg).Turn(How == Manner::Drops ? Folds * .8 : tips < .4 ? Vec3{1, Side * .3, 0} : tips < .75 ? Vec3{.3, Side, 0} : Vec3{-.4, Side * .3, 0}) * (3.0 * random.Range(.6, 1.4) * (1.0 - Ramp(going, 60, 200)));
	}

	/** 1 with the trunk still well above the floor on which he stood: he sits or kneels. */
	double Perched() const { return Ramp(std::max(Parts[0].At.z, Parts[2].At.z) - Ground, 24, 36); }

	/** What a limp body of these few parts does now and then and a real one never: sit up, kneel with the forehead on the floor, or throw its feet over its head. */
	void Topple()
	{
		const double high = Perched();
		const double from = Parts[2].Turn.Turn({1, 0, 0}).z < -.35 ? 1.2 : .5; // face down his legs get their time to slide back first
		if (Time > from && Time < TopplesTo && high > 0.0)
		{
			// Over to the side, and on the way that he already leans.
			const Vec3 spine = Parts[2].Turn.Turn({0, 0, 1}), across = Parts[0].Turn.Turn({0, Side, 0});
			const Vec3 to = Normalized(Vec3{across.x, across.y, 0} * .8 + Vec3{spine.x, spine.y, 0} * std::max(spine.z, 0.0), {1, 0, 0});
			for (int i = 0; i < 12; ++i) // all but the shins and feet
			{
				Parts[i].Speed += to * (18.0 * high * Ramp(Time, from, from + .4) * std::max(Parts[i].At.z - Ground - 8.0, 0.0) * ActEvery * Tick);
			}
		}
		for (int i = 0; i < 4 && Time > .3; ++i)
		{
			// Nor does anything lift him up again.
			Parts[i].Speed.z *= Parts[i].Speed.z > 0.0 ? std::exp(-14.0 * ActEvery * Tick) : 1.0;
		}
		for (int i = 10; i < PartCount && Time > .3; ++i)
		{
			Vec3& speed = Parts[i].Speed;
			if (i >= 12)
			{
				// Trunk down, legs down: no foot stands in the air for a while longer.
				speed.z -= 2200.0 * (1.0 - high) * Ramp(Parts[i].At.z - Ground, 13, 24) * Ramp(Time, .3, .45) * ActEvery * Tick;
			}
			if (speed.z > 0.0)
			{
				speed.z *= std::exp(-40.0 * Ramp(Parts[i].At.z - std::max(Parts[0].At.z, Ground + 10.0), 0, 30) * ActEvery * Tick);
			}
		}
	}

	void Act(const RagdollInput& in)
	{
		const double awake = 1.0 - Smooth((Time - Ends) / Fades), reacts = Smooth((Time - Reacts) / Rises);
		if (Time < Tipping)
		{
			for (Part& p : Parts)
			{
				p.Speed += Tips * (std::max(p.At.z - Ground, 0.0) * ActEvery * Tick);
			}
		}
		Topple();
		if (Time > FoldsFrom && Time < FoldsFrom + .3)
		{
			// The hips stay behind while the shoulders go.
			const double much = FoldsBy * std::max(Parts[2].Turn.Turn({0, 0, 1}).z, 0.0) * ActEvery * Tick;
			const Vec3 to = Yaw(Faces).Turn(Normalized(Folds));
			Parts[2].Speed += to * much;
			Parts[3].Speed += to * (much * 1.7);
			Parts[0].Speed += to * (-much * 1.2);
		}
		// Legs that ended up under him slide out, as his weight presses them to.
		const double slides = Smooth((Time - .45) / .35) * (1.0 - Smooth((Time - 1.9) / .5));
		Slips = 1.0 - .8 * slides;
		const double turned = How == Manner::Arches ? Smooth((Time - Turns) / .3) : 0.0;
		for (int j = 0; j < JointCount; ++j)
		{
			const Order& order = Orders[j];
			const Power& power = PowerOf(j);
			const double given = Smooth((Time - order.Holds) / order.Gives), tone = order.Tone * Lerp(1.0, order.Keeps, given) * awake * (j < 3 ? 1.0 - .6 * turned : 1.0);
			Quaternion wants = Mix(order.Stood, order.Wants, j >= 3 && j < 7 ? std::max(reacts, Smooth(Time / .15)) : reacts);
			if (j < 3 && Time < .24)
			{
				wants = wants * Mix(Quaternion{}, order.Jerks, Smooth(Time / .07) * (1.0 - Smooth((Time - .1) / .14)));
			}
			if (turned > 0.0 && j < 3)
			{
				wants = Mix(wants, Bow(j == 2 ? 5 : 12), turned);
			}
			const double pull = power.Strength * tone, slack = power.Slack * (1.0 - .8 * tone) * Smooth(Time / .15);
			Tensed[j] = {Mix(Limp[j], wants, pull / std::max(pull + slack, 1e-9)), pull + slack, power.Firmness * tone + slack * 1.6, order.Brakes * given * awake};
			if (j >= 9 && j < 13 && slides > 0.0)
			{
				const double much = slides * (1.0 - .7 * awake);
				const Quaternion lies = Mix(Lying[j - 9], Prone[j - 9], Ramp(-Parts[0].Turn.Turn({1, 0, 0}).z, .1, .6));
				Tensed[j].Target = Mix(Tensed[j].Target, lies, much);
				Tensed[j].Strength += (j < 11 ? 60.0 : 42.0) * much;
				Tensed[j].Firmness += (j < 11 ? 75.0 : 55.0) * much;
				Tensed[j].Damping += 7.0 * much;
			}
			else if (j >= 2 && j < 7 && (Loose > 0.0 || (j > 2 && !(in.Grip && (j == 3 + in.Fist || j == 5 + in.Fist)))))
			{
				// Arms that let go of a gun drop, and so does a head that nobody holds.
				if (j > 2)
				{
					const double out = Aside[(j - 3) % 2] * Smooth((Time - .25) / .15) * (1.0 - Smooth((Time - 1.1) / .4));
					Tensed[j].Strength += (j < 5 ? 34.0 : 14.0) * out;
					Tensed[j].Firmness += (j < 5 ? 46.0 : 20.0) * out;
					Tensed[j].Damping += 2.5 * out;
				}
				const double drops = std::max(Loose, .75) * Smooth(Time / .03) * (1.0 - Smooth((Time - .3) / .2));
				Tensed[j].Strength += (j == 2 ? 7.0 : j < 5 ? 26.0 : 9.0) * drops;
				Tensed[j].Firmness += (j == 2 ? 14.0 : j < 5 ? 40.0 : 14.0) * drops;
			}
		}
		for (int i = 0; i < Twitches; ++i)
		{
			const Twitching& t = Twitch[i];
			if (Time > t.When && Time < t.When + t.Long)
			{
				RagdollMuscle& muscle = Tensed[t.Joint];
				muscle.Target = Bow(t.Degrees) * Quaternion(Parts[ShapeOf(t.Joint).Parent].Turn.Back() * Parts[t.Joint + 1].Turn);
				muscle.Strength = PowerOf(t.Joint).Strength * t.Much;
				muscle.Firmness = muscle.Strength * 4.0;
			}
		}
		const Part& chest = Parts[2];
		const Vec3 spine = chest.Turn.Turn({0, 0, 1}), right = chest.Turn.Turn({0, 1, 0});
		for (int i = 0; i < 2; ++i)
		{
			const double s = i == 0 ? -1.0 : 1.0;
			Pull& pull = Pulls[i];
			if (i == in.Fist && in.Grip)
			{
				pull = {2, {36, s * 15.0, 128}, 60.0, 0.0, 60.0};
				Tensed[5 + i].Damping += 2.0;
				Tensed[7 + i] = {Quaternion{}, 8.0, 14.0, .5};
				continue;
			}
			pull.Force = pull.Most * Smooth((Time - pull.From) / .1) * awake;
			if (pull.Force > 0.0)
			{
				// The palm lies on the wound.
				const Part &fore = Parts[6 + i], &under = Parts[pull.On];
				const Vec3 middle = pull.On >= 10 ? Vec3{0, 0, pull.Place.z} : Vec3{0, 0, pull.Place.z + 4.0};
				const Vec3 z = fore.Turn.Turn({0, 0, 1}), out = under.Turn.Turn(Normalized(pull.Place - middle)) * s;
				const Vec3 y = Normalized(out - z * Dot(out, z), fore.Turn.Turn({0, 1, 0}));
				Tensed[7 + i] = {fore.Turn.Back() * Quaternion::To(Cross(y, z), y, z), 5.0 * awake, 9.0, .3};
			}
			if (i == Braces && Time > BracesFrom && awake > 0.0)
			{
				// The arm goes out to where he falls, and folds under the weight.
				const Vec3 lean = Vec3{spine.x, spine.y, 0} + Vec3{chest.Speed.x, chest.Speed.y, 0} * .003;
				const double falls = Ramp(Length(lean), .15, .5) * awake;
				const Vec3 reach = Normalized(Normalized(lean) * .6 + right * (s * .35) + Vec3{0, 0, -1});
				const Vec3 there = chest.Turn.TurnBack(reach);
				if (falls > 0.0)
				{
					Tensed[3 + i] = {Mix(Tensed[3 + i].Target, Quaternion::Between({0, 0, -1}, there), falls), 50.0 * falls + 5.0, 90.0, 3.0};
					Tensed[5 + i] = {Bow(-28), 36.0 * falls + 3.0, 70.0, 4.0};
				}
			}
		}
	}

	// ------------------------------------------------------------ what the world does

	template <typename World>
	void Ask(const World& world, double seconds)
	{
		SinceAsked = 0;
		for (int i = 0; i < EggCount; ++i)
		{
			const Egg& egg = EggOf(i);
			Touch& t = Touches[i];
			const Part& p = Parts[egg.Part];
			t.At = egg.At + Vec3{0, 0, egg.Slides * t.Along} - BuildOf(egg.Part).Middle;
			const Vec3 at = p.Place(t.At);
			const double thick = std::max({egg.Half.x, egg.Half.y, egg.Half.z}), fast = Length(p.Speed) + Length(p.Spin) * Length(t.At);
			const NearPlanes near = world(at, thick + 3.0 + fast * seconds);
			t.Count = 0;
			double least = 1e9;
			for (int each = 0; each < near.Count; ++each)
			{
				const NearPlanes::Plane& plane = near.Planes[each];
				if (plane.Distance < 0.0 && Dot(plane.Normal, Parts[0].At - at) < 0.0)
				{
					continue; // a foot that was in a thin wall comes out on the side on which he stands
				}
				const int k = t.Count++;
				t.Normal[k] = plane.Normal;
				t.Offset[k] = Dot(plane.Normal, at) - plane.Distance;
				t.Pressed[k] = 0.0;
				const Vec3 n = p.Turn.TurnBack(plane.Normal);
				t.Sunk[k] = std::max(Thick(egg, n) - plane.Distance, 0.0);
				if (egg.Slides > 0.0)
				{
					// The next look is where the limb comes closest to this surface.
					const Vec3 nearest = t.At - n * plane.Distance;
					const double low = egg.At.z - BuildOf(egg.Part).Middle.z, along = Clamp((nearest.z - low) / egg.Slides, 0.0, 1.0);
					const Vec3 on{t.At.x, t.At.y, low + egg.Slides * along};
					const double off = Length(on - nearest);
					if (off < least)
					{
						least = off;
						t.Along = along;
					}
				}
			}
		}
		for (int i = 0; i < PairCount; ++i)
		{
			const int (&pair)[2] = PairOf(i);
			const Part &a = Parts[TubeOf(pair[0]).Part], &b = Parts[TubeOf(pair[1]).Part];
			Pairs[i].Close = Gap(i).Free < 2.0 + (Length(a.Speed - b.Speed) + 25.0 * (Length(a.Spin) + Length(b.Spin))) * seconds;
		}
	}

	static double Thick(const Egg& egg, const Vec3& n)
	{
		return std::sqrt(egg.Half.x * egg.Half.x * n.x * n.x + egg.Half.y * egg.Half.y * n.y * n.y + egg.Half.z * egg.Half.z * n.z * n.z);
	}

	/** Where two stretches of the body come closest. */
	struct Meeting
	{
		Vec3 A, B;         // on their axes
		double Free = 0.0; // cm between the skins
	};
	Meeting Gap(int which) const
	{
		const int (&pair)[2] = PairOf(which);
		const Tube &one = TubeOf(pair[0]), &two = TubeOf(pair[1]);
		const Part &a = Parts[one.Part], &b = Parts[two.Part];
		const Vec3 p = a.Place(one.A - BuildOf(one.Part).Middle), q = b.Place(two.A - BuildOf(two.Part).Middle);
		const Vec3 u = a.Turn.Turn(one.B - one.A), v = b.Turn.Turn(two.B - two.A), r = p - q;
		const double uu = Dot(u, u), vv = Dot(v, v), uv = Dot(u, v), ur = Dot(u, r), vr = Dot(v, r), whole = uu * vv - uv * uv;
		double s = whole > 1e-6 * uu * vv ? Clamp((uv * vr - ur * vv) / whole, 0.0, 1.0) : .5;
		double t = (uv * s + vr) / vv;
		if (t < 0.0 || t > 1.0)
		{
			t = Clamp(t, 0.0, 1.0);
			s = Clamp((uv * t - ur) / uu, 0.0, 1.0);
		}
		const Vec3 x = p + u * s, y = q + v * t;
		return {x, y, Length(x - y) - one.Radius - two.Radius};
	}

	// ------------------------------------------------------------ one small step

	void Step()
	{
		constexpr double h = Tick;
		Time += h;
		Fresh = 1.0 - Smooth(Time / .3);
		const double keep = 1.0 - Drag * h;
		for (Part& p : Parts)
		{
			p.Speed.z -= Gravity * h;
			p.Speed = p.Speed * keep;
			p.Spin = p.Spin * keep;
			p.Was = p.At;
			p.TurnWas = p.Turn;
			p.At += p.Speed * h;
			p.Turn.Nudge(p.Turn.TurnBack(p.Spin) * h);
		}
		for (int j = 0; j < JointCount; ++j)
		{
			Bend(j);
		}
		for (int i = 0; i < 2; ++i)
		{
			Reach(i);
		}
		for (int i = 0; i < PairCount; ++i)
		{
			if (Pairs[i].Close)
			{
				KeepApart(i);
			}
		}
		for (int i = 0; i < EggCount; ++i)
		{
			Stand(i);
		}
		for (Part& p : Parts)
		{
			// Nothing on a falling man is faster than this. What is got squeezed in somewhere.
			p.Speed = Capped((p.At - p.Was) * (1.0 / h), 1500.0);
			p.Spin = Capped(Speeds(p.TurnWas, p.Turn, h), 45.0);
		}
		for (int j = 0; j < JointCount; ++j)
		{
			Rub(j);
		}
		for (int i = 0; i < EggCount; ++i)
		{
			Rest(i);
		}
	}

	/** Turns the part of a joint against the other one, around an axis given in the frame of that one. */
	static void Turn(Part& a, Part& b, Quaternion& between, const Vec3& axis, double radians, double soft = 0.0, double most = 1e30)
	{
		const Vec3 inB = between.TurnBack(axis);
		const double much = Clamp(radians / (a.Turns(axis) + b.Turns(inB) + soft), -most, most);
		a.Twist(axis, -much);
		b.Twist(inB, much);
		between = a.Turn.Back() * b.Turn;
	}

	/** Pushes back towards the range from least to most: like flesh in the last degrees, like bone at the end. */
	static void Limit(Part& a, Part& b, Quaternion& between, const Vec3& axis, double now, double least, double most, double stop)
	{
		constexpr double Give = Soft * Soft / (1e4 * Tick * Tick);
		const double into = std::max(least + Soft - now, 0.0) - std::max(now - most + Soft, 0.0);
		if (into == 0.0)
		{
			return;
		}
		Turn(a, b, between, axis, into, Give / (stop * std::min(std::fabs(into), Soft)));
		const double beyond = std::max(least - now, 0.0) - std::max(now - most, 0.0);
		if (beyond != 0.0)
		{
			Turn(a, b, between, axis, beyond);
		}
	}

	void Bend(int joint)
	{
		constexpr double Unit = 1e4 * Tick * Tick;
		const Shape& s = ShapeOf(joint);
		Part &a = Parts[s.Parent], &b = Parts[joint + 1];
		const Link& link = Links[joint];
		Quaternion between = a.Turn.Back() * b.Turn;
		const RagdollMuscle& muscle = Tensed[joint];
		if (muscle.Strength > 0.0)
		{
			const Quaternion left = muscle.Target * between.Back();
			const Vec3 off = Vec3{left.x, left.y, left.z} * (left.w < 0.0 ? -2.0 : 2.0);
			const double size = Length(off);
			if (size > 1e-6)
			{
				Turn(a, b, between, off * (1.0 / size), size, 1.0 / (muscle.Firmness * Unit), muscle.Strength * Unit);
			}
		}
		if (s.Hinge)
		{
			// The axis first, then how far it is bent.
			const Vec3 right = between.Turn({0, 1, 0}), off{-right.z, 0, right.x};
			const double size = Length(off);
			if (size > 1e-7)
			{
				Turn(a, b, between, off * (1.0 / size), size);
			}
			Limit(a, b, between, {0, 1, 0}, Bent(s, between), s.Least - link.Wrung[0] * Fresh, s.Most + link.Wrung[1] * Fresh, s.Stop);
		}
		else
		{
			for (int k = 0; k < 4; ++k)
			{
				const Vec3 along = between.Turn(s.Along), &axis = s.Caps[k].Axis;
				const double c = Dot(along, axis);
				if (c > s.Caps[k].Near)
				{
					Limit(a, b, between, Normalized(Cross(axis, along), {0, 1, 0}), std::acos(std::min(c, 1.0)), s.Caps[k].Radius - link.Bent[k] * Fresh, 9.0, s.Stop);
				}
			}
			Limit(a, b, between, between.Turn(s.Along), Wrung(s, between), s.Least - link.Wrung[0] * Fresh, s.Most + link.Wrung[1] * Fresh, s.Stop);
		}
		// And both ends meet.
		const Vec3 inA = s.InParent + link.Gap * Fresh - BuildOf(s.Parent).Middle, inB = s.InPart + Vec3{0, 0, link.Longer * Fresh} - BuildOf(joint + 1).Middle;
		const Vec3 gap = b.Place(inB) - a.Place(inA);
		const double size = Length(gap);
		if (size > 1e-9)
		{
			const Vec3 n = gap * (1.0 / size), ta = Cross(inA, a.Turn.TurnBack(n)), tb = Cross(inB, b.Turn.TurnBack(n));
			const double much = size / (a.Gives(ta) + b.Gives(tb));
			a.Push(n, ta, much);
			b.Push(n, tb, -much);
		}
	}

	/** Flesh and sinews take the swing out of a joint. */
	void Rub(int joint)
	{
		constexpr double Unit = 1e4 * Tick;
		const Shape& s = ShapeOf(joint);
		Part &a = Parts[s.Parent], &b = Parts[joint + 1];
		const Vec3 spin = b.Spin - a.Spin;
		const double fast = Length(spin);
		if (fast < 1e-9)
		{
			return;
		}
		const Vec3 n = spin * (1.0 / fast), inA = a.Turn.TurnBack(n), inB = b.Turn.TurnBack(n);
		const double gives = a.Turns(inA) + b.Turns(inB), damping = (s.Damping + Tensed[joint].Damping) * Unit;
		const double much = std::min(fast * damping / (1.0 + damping * gives) + s.Rub * Holds[joint] * Unit, fast / gives);
		a.Whirl(inA, much);
		b.Whirl(inB, -much);
	}

	/** Moves a hand to its place, no faster than people do, and pulls the body towards the hand with the same force. */
	void Reach(int side)
	{
		const Pull& pull = Pulls[side];
		if (pull.Force <= 0.0)
		{
			return;
		}
		Part &hand = Parts[8 + side], &body = Parts[pull.On];
		const Vec3 palm = Vec3{0, 0, -6} - BuildOf(8 + side).Middle, on = pull.Place - BuildOf(pull.On).Middle;
		const Vec3 gap = body.Place(on) - hand.Place(palm), gapWas = body.Was + body.TurnWas.Turn(on) - hand.Was - hand.TurnWas.Turn(palm);
		const double size = Length(gapWas);
		if (size < 1e-6)
		{
			return;
		}
		const Vec3 left = gap - gapWas * (1.0 - std::min(9.0, 340.0 / size) * Tick);
		const double wrong = Length(left);
		if (wrong < 1e-9)
		{
			return;
		}
		const Vec3 n = left * (1.0 / wrong), ta = Cross(palm, hand.Turn.TurnBack(n)), tb = Cross(on, body.Turn.TurnBack(n));
		const double much = std::min(wrong / (hand.Gives(ta) + body.Gives(tb)), pull.Force * 100.0 * Tick * Tick);
		hand.Push(n, ta, much);
		body.Push(n, tb, -much);
	}

	/** Two limbs that touch: they give a little, as flesh does, and rub on each other. */
	void KeepApart(int which)
	{
		const Meeting m = Gap(which);
		const double depth = -m.Free - Pairs[which].Overlap * Fresh;
		if (depth <= 0.0)
		{
			return;
		}
		constexpr double Give = 1.0 / (1500.0 * 100.0 * Tick * Tick); // 1500 newtons for each cm
		const int (&pair)[2] = PairOf(which);
		const Tube &one = TubeOf(pair[0]), &two = TubeOf(pair[1]);
		Part &a = Parts[one.Part], &b = Parts[two.Part];
		const Vec3 n = Normalized(m.B - m.A, {0, 0, 1});
		const Vec3 inA = a.Turn.TurnBack(m.A + n * one.Radius - a.At), inB = b.Turn.TurnBack(m.B - n * two.Radius - b.At);
		const Vec3 ta = Cross(inA, a.Turn.TurnBack(n)), tb = Cross(inB, b.Turn.TurnBack(n));
		const double much = depth / (a.Gives(ta) + b.Gives(tb) + Give);
		Held[one.Part] = Held[two.Part] = Ticks;
		a.Push(n, ta, -much);
		b.Push(n, tb, much);
		Vec3 slid = b.Place(inB) - (b.Was + b.TurnWas.Turn(inB)) - a.Place(inA) + (a.Was + a.TurnWas.Turn(inA));
		slid += n * -Dot(slid, n);
		const double far = Length(slid);
		if (far > 1e-9)
		{
			const Vec3 way = slid * (1.0 / far), ra = Cross(inA, a.Turn.TurnBack(way)), rb = Cross(inB, b.Turn.TurnBack(way));
			const double hold = std::min(far / (a.Gives(ra) + b.Gives(rb)), .5 * much);
			a.Push(way, ra, hold);
			b.Push(way, rb, -hold);
		}
	}

	/** Nothing sinks in, and what is pressed on something only slides if it is pushed harder than it holds. */
	void Stand(int which)
	{
		Touch& t = Touches[which];
		const Egg& egg = EggOf(which);
		Part& p = Parts[egg.Part];
		for (int k = 0; k < t.Count; ++k)
		{
			t.Pressed[k] = 0.0;
			t.Sunk[k] = std::max(t.Sunk[k] - 40.0 * Tick, 0.0);
			const Vec3 n = p.Turn.TurnBack(t.Normal[k]);
			const double thick = Thick(egg, n), depth = t.Offset[k] + thick - Dot(t.Normal[k], p.Place(t.At)) - t.Sunk[k];
			if (depth <= 0.0)
			{
				continue;
			}
			const Vec3 arm = t.At - Vec3{egg.Half.x * egg.Half.x * n.x, egg.Half.y * egg.Half.y * n.y, egg.Half.z * egg.Half.z * n.z} * (1.0 / thick);
			const Vec3 torque = Cross(arm, n);
			const double much = depth / p.Gives(torque);
			p.Push(t.Normal[k], torque, much);
			t.Pressed[k] = much;
			Held[egg.Part] = Ticks;
			Carried = which < EggCount - 4 ? Ticks : Carried;
			t.Arm[k] = arm;
			Vec3 slid = p.Place(arm) - (p.Was + p.TurnWas.Turn(arm));
			slid += t.Normal[k] * -Dot(slid, t.Normal[k]);
			const double far = Length(slid);
			if (far > 1e-9)
			{
				const Vec3 way = slid * (1.0 / far), against = Cross(arm, p.Turn.TurnBack(way));
				p.Push(way, against, -std::min(far / p.Gives(against), egg.Grip * (egg.Part >= 10 ? Slips : 1.0) * much));
			}
		}
	}

	/** Nothing bounces off either, and flesh and pouches flatten where he rolls over them. */
	void Rest(int which)
	{
		constexpr double Flat = 2.2 / Tick; // cm that the weight stands off the middle of the ball that rolls
		const Touch& t = Touches[which];
		Part& p = Parts[EggOf(which).Part];
		for (int k = 0; k < t.Count; ++k)
		{
			if (t.Pressed[k] <= 0.0)
			{
				continue;
			}
			const double off = Dot(p.Speed + Cross(p.Spin, p.Turn.Turn(t.Arm[k])), t.Normal[k]);
			if (off > 0.0)
			{
				const Vec3 torque = Cross(t.Arm[k], p.Turn.TurnBack(t.Normal[k]));
				p.Kick(t.Normal[k], torque, -off / p.Gives(torque));
			}
			const double fast = Length(p.Spin);
			if (fast > 1e-9)
			{
				const Vec3 around = p.Turn.TurnBack(p.Spin * (1.0 / fast));
				p.Whirl(around, -std::min(fast / p.Turns(around), Flat * std::min(Stiff, 3.0) * t.Pressed[k]));
			}
		}
	}

	/** Looks whether he lies, takes the last swing out of him, and lets him be once nothing moves any more. */
	void Calm(bool busy)
	{
		constexpr double Each = ActEvery * Tick;
		// He lies once anything but his feet carries him and hips and chest are nearly still.
		const bool carried = Ticks - Carried <= ActEvery + 1;
		const double falls = std::max(Length(Parts[0].Speed), Length(Parts[2].Speed));
		Lain = carried && falls < 70.0 && !(Time < TopplesTo && Perched() > 0.0) ? Lain + Each : std::max(Lain - 2.0 * Each, 0.0);
		if (++Looks % 6 == 0)
		{
			// What trembles on the spot does not count as moving.
			Moved = 0.0;
			for (int i = 0; i < PartCount; ++i)
			{
				const Part& p = Parts[i];
				Moved = std::max({Moved, Length(p.At - Seen[i]), 8.0 * Length(p.Turn.Turn({1, 0, 0}) - SeenFront[i]), 8.0 * Length(p.Turn.Turn({0, 0, 1}) - SeenUp[i])});
				Seen[i] = p.At;
				SeenFront[i] = p.Turn.Turn({1, 0, 0});
				SeenUp[i] = p.Turn.Turn({0, 0, 1});
			}
			Quiet = Moved < .5 && Lain > .1 ? Quiet + 6.0 * Each : 0.0;
		}
		// Friction holds what is nearly still and does not slow down what falls, as a drag would. A limb is held once it lies on
		// something, itself or with what hangs on it.
		Stiff = 1.0 + 2.0 * Ramp(Lain, .1, .8) + 14.0 * Ramp(Lain, .6, 1.1) * Ramp(Time, 1.9, 2.5) + 14.0 * Ramp(Quiet, .0, .2);
		Drag = 1.2 * Ramp(Lain, .1, .5) + 8.0 * Ramp(Quiet, .05, .25) + 6.0 * Ramp(Time, 4.0, 6.0); // nobody rolls down a stair for ever
		int last[PartCount];
		for (int i = PartCount - 1; i >= 0; --i)
		{
			last[i] = i >= 4 && (i < 8 || (i >= 10 && i < 14)) ? std::max(Held[i], last[i + 2]) : Held[i];
		}
		for (int j = 0; j < JointCount; ++j)
		{
			Holds[j] = Ticks - last[j + 1] <= 6 * ActEvery ? Stiff : 1.0;
		}
		if (!busy && (Quiet > .25 || (Moved < 1.2 && Time > 2.7 && Lain > .8) || (Time > 4.7 && Lain > .4) || Time > 6.5))
		{
			Rest();
		}
	}
	void Rest()
	{
		Asleep = true;
		for (Part& p : Parts)
		{
			p.Speed = p.Spin = {};
		}
	}
	/** Looks at the bits, because compilers that calculate fast take it for granted that every number is one. */
	static bool Finite(double v) { return (std::bit_cast<uint64_t>(v) >> 52 & 0x7ff) != 0x7ff; }

	// ------------------------------------------------------------ and back to bones

	void Read(BodyBones& b, const RagdollInput& in) const
	{
		const Quaternion turn = Yaw(-in.YawDeg);
		BoneFrame f[PartCount];
		for (int i = 0; i < PartCount; ++i)
		{
			const Part& p = Parts[i];
			Quaternion q = p.Turn;
			q.Nudge(p.Turn.TurnBack(p.Spin) * Owed);
			q = turn * q;
			f[i] = {{}, q.Turn({1, 0, 0}), q.Turn({0, 1, 0}), q.Turn({0, 0, 1})};
			f[i].Origin = turn.Turn(p.At + p.Speed * Owed - in.Position) - f[i].Turn(BuildOf(i).Middle);
		}
		b.Pelvis = f[0];
		b.Chest = f[2];
		b.Head = f[3];
		const double off = Smooth(Time / .12);
		for (int i = 0; i < 2; ++i)
		{
			b.Shoulder[i] = f[2].Point(ShapeOf(3 + i).InParent + Links[3 + i].Gap * Fresh);
			b.FreeElbow[i] = b.Elbow[i] = f[4 + i].Origin;
			b.FreeHand[i] = b.Hand[i] = f[8 + i];
			b.Wrist[i] = f[8 + i].Origin;
			b.Palm[i] = f[8 + i].Point({0, 0, -4});
			b.Off[i] = i == 1 && in.Grip ? 0.0 : std::max(b.Off[i], off); // 1 is the hand that has the grip, whichever that is
			b.Leg[i][0] = f[10 + i].Point({0, 0, ShapeOf(9 + i).InPart.z + Links[9 + i].Longer * Fresh});
			b.Leg[i][1] = f[10 + i].Origin;
			b.Leg[i][2] = f[12 + i].Origin;
			b.Leg[i][3] = f[14 + i].Point({15, 0, -4});
			b.LegRight[i] = Normalized(f[10 + i].Y + f[12 + i].Y);
			b.Foot[i] = f[14 + i];
		}
		b.Body = b.Arms = b.Swinging = true;
		b.Limp = Clamp(Time / .1, 0.0, 1.0);
	}

	bool Started = false, Asleep = false;
	double Time = 0.0, Owed = 0.0, Ground = 0.0;
	double Fresh = 1.0; // how much of the drawn pose is still in the joints
	double Lain = 0.0, Quiet = 0.0; // seconds that he has lain, and that nothing has moved
	double Stiff = 1.0, Drag = 0.0, Moved = 99.0;
	double Holds[JointCount] = {}; // how much more friction than in the air
	int Held[PartCount] = {}; // the last tick in which each part lay on something
	int Looks = 0, Shots = 0;
	Vec3 Seen[PartCount], SeenFront[PartCount], SeenUp[PartCount];
	int SinceAsked = AskEvery, Ticks = 0, Carried = -99; // the last tick in which something other than a foot was pressed on the ground
	Manner How = Manner::Drops;
	int First = 0, Braces = -1, Twitches = 0; // the knee that gives first, the arm that goes to the floor
	Vec3 Folds{1, 0, 0}; // where the shoulders go when the trunk folds, seen from the way that he faced
	double FoldsBy = 0.0, FoldsFrom = 0.0, Faces = 0.0; // cm/s², seconds and degrees
	double Slips = 1.0; // what is left of the grip of legs on the floor
	double Loose = 0.0; // 1 for arms and a neck that let go at once
	Quaternion Lying[4], Prone[4]; // hips and knees, once he lies, and on his face
	double Aside[2] = {};          // 1 for an arm that is thrown out to the side
	double Runs = 0.0;             // 1 for who was running
	Vec3 Tips; // how fast he tips over at first, in a second and for each centimetre above the ground
	double Side = 1.0, Reacts = 0.0, Rises = .3, Turns = .25, Ends = 0.0, Fades = .45, BracesFrom = 9.0;
	Order Orders[JointCount];
	Quaternion Limp[JointCount];
	Twitching Twitch[3];
	Part Parts[PartCount], Sound[PartCount]; // and as they were a frame ago
	Link Links[JointCount];
	Touch Touches[EggCount];
	Between Pairs[PairCount];
	RagdollMuscle Tensed[JointCount];
	Pull Pulls[2];
};
}
