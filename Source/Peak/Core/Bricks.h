// The movement of the invaders made while it is needed: NVIDIA's motion model MotionBricks is shown how he moved in the last four
// frames and where and how he should be about .7 s later, and fills in what lies between. What he should be like then is a moment
// of the takes (Takes.h), so he keeps their way of holding himself. Mover.h plays the answer like a take.
//
// Here is everything but the model itself, which somebody else runs (BrickEngine): it may take its time, and he goes on meanwhile.
// Numbers going in and coming out are those of the file mmm_v6_soma_fp32.onnx: x to the left, y up, z ahead, in m, 30 a second.
#pragma once

#include <memory>

#include "BrickBody.h"

namespace PeakCore
{
/** What goes into the model: four poses that were, four that shall be. The names of the arrays in the file stand beside them. */
struct BrickAsk
{
	static constexpr int Poses = 8, PoseSize = 267, Lengths = 11;
	float Root[Poses][5] = {};           // global_root_values: place of the hips, cosine and sine of the heading
	float Going[Poses][4] = {};          // local_root_values: turn a second, speed along x and z, height of the hips
	float Pose[Poses][PoseSize] = {};    // local_poses: places of the other joints from under the hips, then all turns
	int32_t HasRoot[Poses] = {};         // has_global_root_values
	int32_t HasGoing[Poses] = {};        // has_local_root_values
	int32_t HasPose[Poses] = {};         // has_local_poses
	int32_t MayLast[Lengths] = {};       // allowed_pred_num_tokens: 6 to 16 times four frames
	// Not for the model: how long what he has lasts, in s, and whether somebody sees him.
	double Within = 0.0;
	bool Seen = true;
};
struct BrickAnswer
{
	static constexpr int Most = 64, Size = 366;
	float Motion[Most][Size] = {};       // pred_global_motions
	int32_t Tokens = 0;                  // pred_num_tokens, 0 if nothing was made
};

/** Runs the model, in its own time. */
class BrickEngine
{
public:
	virtual ~BrickEngine() = default;
	/** A number for this question, or -1 if there is no room for one now. */
	virtual int Ask(const BrickAsk& ask) = 0;
	/** Nothing until the answer is there, and then it is given away once. */
	virtual std::shared_ptr<const BrickAnswer> Answered(int number) = 0;
	virtual void Forget(int number) = 0;
};

/** A pose of a take and where its root is, on a floor that all of one question share. */
struct RootedPose
{
	Vec3 At;
	double YawDeg = 0.0;
	TakePose Pose;
};

class Bricks
{
public:
	/** Frames from the last pose that was to the first that shall be, if the model may use so many times four frames. */
	static constexpr int Between(int tokens) { return 4 * tokens - 7; }
	static constexpr int LeastTokens = 6, MostTokens = 16;

	/** Four poses that were, then four that shall be. */
	Bricks(const Takes& body, const RootedPose (&poses)[BrickAsk::Poses]) : Body(&body)
	{
		std::copy(poses, poses + BrickAsk::Poses, Given);
	}

	BrickAsk Question(int least, int most)
	{
		BrickAsk out;
		Skeleton bodies[BrickAsk::Poses];
		for (int i = 0; i < BrickAsk::Poses; ++i)
		{
			bodies[i] = Modelled(Given[i]);
		}
		// Seen from the last pose that was, which has to look along x.
		const Skeleton& last = bodies[Last];
		Middle = {last.Places[0].x, 0, last.Places[0].z};
		Round = Turning::Of({0, last.Heading() - Pi / 2.0, 0});
		const Turning back = Round.Back();
		for (Skeleton& body : bodies)
		{
			for (int i = 0; i < BrickBody::Count; ++i)
			{
				body.Places[i] = back * (body.Places[i] - Middle);
				body.Turns[i] = back * body.Turns[i];
			}
		}
		for (int i = 0; i < BrickAsk::Poses; ++i)
		{
			const bool ends = i == Last || i == BrickAsk::Poses - 1;
			const Skeleton &now = bodies[i], &next = bodies[ends ? i : i + 1];
			const Vec3 hips = now.Places[0], goes = (next.Places[0] - hips) * Takes::Rate;
			const double heading = now.Heading();
			const float root[5] = {F(hips.x), F(hips.y), F(hips.z), F(std::cos(heading)), F(std::sin(heading))};
			const float going[4] = {F(std::remainder(next.Heading() - heading, 2.0 * Pi) * Takes::Rate), F(goes.x), F(goes.z), F(hips.y)};
			std::copy(root, root + 5, out.Root[i]);
			std::copy(going, going + 4, out.Going[i]);
			float* to = out.Pose[i];
			const auto put = [&to](const Vec3& v)
			{
				*to++ = F(v.x);
				*to++ = F(v.y);
				*to++ = F(v.z);
			};
			for (int k = 1; k < BrickBody::Count; ++k)
			{
				put(now.Places[k] - Vec3{hips.x, 0, hips.z});
			}
			for (int k = 0; k < BrickBody::Count; ++k)
			{
				put(now.Turns[k] * Vec3{1, 0, 0});
				put(now.Turns[k] * Vec3{0, 1, 0});
			}
			out.HasRoot[i] = out.HasPose[i] = 1;
			out.HasGoing[i] = ends ? 0 : 1;
		}
		for (int tokens = std::max(least, LeastTokens); tokens <= std::min(most, MostTokens); ++tokens)
		{
			out.MayLast[tokens - LeastTokens] = 1;
		}
		return out;
	}

	/** The poses that were and all that the model puts after them, up to the first one that shall be. Empty if it makes no sense. */
	std::vector<RootedPose> Movement(const BrickAnswer& answer) const
	{
		using namespace TakeJoints;
		std::vector<RootedPose> out;
		if (answer.Tokens < LeastTokens || answer.Tokens > MostTokens)
		{
			return out;
		}
		constexpr int Border = 3;
		const int frames = 4 * answer.Tokens - 2 * Border; // from the last that was to the first that shall be
		std::vector<Skeleton> made(static_cast<size_t>(frames));
		for (int i = 0; i < frames; ++i)
		{
			const float* row = answer.Motion[Border + i];
			for (int k = 0; k < 5 + 3 * (BrickBody::Count - 1) + 6 * BrickBody::Count; ++k)
			{
				if (!(std::fabs(row[k]) < 100.0f))
				{
					return out;
				}
			}
			Skeleton& body = made[static_cast<size_t>(i)];
			body.Places[0] = Round * Vec3{row[0], row[1], row[2]} + Middle;
			const float* turns = row + 5 + 3 * (BrickBody::Count - 1);
			for (int k = 0; k < BrickBody::Count; ++k, turns += 6)
			{
				body.Turns[k] = (Round * FromAxes({turns[0], turns[1], turns[2]}, {turns[3], turns[4], turns[5]})).Unit();
			}
			body.Hang();
		}

		// Into poses of the soldier.
		out.assign(Given, Given + Last);
		Vec3 off[2][Count];
		std::vector<RootedPose> goes(static_cast<size_t>(frames));
		for (int i = 0; i < frames; ++i)
		{
			goes[static_cast<size_t>(i)] = Ours(made[static_cast<size_t>(i)]);
			const float* contact = answer.Motion[Border + i] + BrickAnswer::Size - 4;
			goes[static_cast<size_t>(i)].Pose.Stands[0] = contact[1] > .5f ? 1.0 : 0.0;
			goes[static_cast<size_t>(i)].Pose.Stands[1] = contact[3] > .5f ? 1.0 : 0.0;
		}
		// It begins exactly with the last pose that was, and ends with the first that shall be.
		const RootedPose &from = Given[Last], &to = Given[Last + 1], first = goes.front(), end = goes.back();
		for (int i = 0; i < Count; ++i)
		{
			const int above = Above(i);
			const auto own = [above, i](const RootedPose& pose)
			{
				return above < 0 ? Turning::About({0, 0, 1}, pose.YawDeg) * pose.Pose.Turns[i] : pose.Pose.Turns[above].Back() * pose.Pose.Turns[i];
			};
			off[0][i] = above < 0 ? (own(from) * own(first).Back()).Vector() : (own(first).Back() * own(from)).Vector();
			off[1][i] = above < 0 ? (own(to) * own(end).Back()).Vector() : (own(end).Back() * own(to)).Vector();
		}
		const auto hips = [](const RootedPose& pose) { return pose.At + Turning::About({0, 0, 1}, pose.YawDeg) * pose.Pose.Hips; };
		const auto trunk = [](const RootedPose& pose) { return pose.Pose.Turns[Hip].YawDeg() + std::remainder(pose.Pose.Turns[Spine2].YawDeg() - pose.Pose.Turns[Hip].YawDeg(), 360.0) * .5; };
		const Vec3 slipped[2] = {hips(from) - hips(first), hips(to) - hips(end)};
		// The gun hangs on the chest.
		const auto hangs = [this](const RootedPose& pose, Turning& turn)
		{
			Vec3 joints[Count];
			Body->Joints(pose.Pose, joints);
			const Turning back = pose.Pose.Turns[Spine2].Back();
			turn = back * pose.Pose.GunTurn;
			return back * (pose.Pose.Gun - joints[Spine2]);
		};
		Turning carried[2];
		const Vec3 carries[2] = {hangs(from, carried[0]), hangs(to, carried[1])};
		const Vec3 swings = (carried[0].Back() * carried[1]).Vector();
		std::vector<double> yaws(static_cast<size_t>(frames));
		std::vector<Vec3> under(static_cast<size_t>(frames));
		for (int i = 0; i < frames; ++i)
		{
			RootedPose& pose = goes[static_cast<size_t>(i)];
			const double t = static_cast<double>(i) / (frames - 1);
			Turning was[Count];
			std::copy(pose.Pose.Turns, pose.Pose.Turns + Count, was);
			for (int k = 0; k < Count; ++k)
			{
				const Turning more = Turning::Of(off[0][k] * (1.0 - t) + off[1][k] * t);
				const int above = Above(k);
				pose.Pose.Turns[k] = (above < 0 ? more * was[k] : pose.Pose.Turns[above] * was[above].Back() * was[k] * more).Unit();
			}
			under[static_cast<size_t>(i)] = hips(pose) + slipped[0] * (1.0 - t) + slipped[1] * t;
			// Where he faces, against the middle between hips and chest, goes over from the one end to the other.
			yaws[static_cast<size_t>(i)] = trunk(pose) - Lerp(trunk(from), trunk(to), t);
		}
		for (int i = 1; i < frames; ++i)
		{
			yaws[static_cast<size_t>(i)] = yaws[static_cast<size_t>(i - 1)] + std::remainder(yaws[static_cast<size_t>(i)] - yaws[static_cast<size_t>(i - 1)], 360.0);
		}
		for (int i = 0; i < frames; ++i)
		{
			RootedPose& pose = goes[static_cast<size_t>(i)];
			// Without the sway of the hips from step to step.
			double yaw = 0.0, all = 0.0;
			Vec3 place;
			const int reach = std::min({4, i, frames - 1 - i});
			for (int k = -reach; k <= reach; ++k)
			{
				const double weight = std::exp(-k * k / 12.0);
				yaw += yaws[static_cast<size_t>(i + k)] * weight;
				place += under[static_cast<size_t>(i + k)] * weight;
				all += weight;
			}
			pose.YawDeg = yaw / all;
			pose.At = place * (1.0 / all);
			pose.At.z = 0.0;
			const Turning back = Turning::About({0, 0, 1}, -pose.YawDeg);
			pose.Pose.Hips = back * (under[static_cast<size_t>(i)] - pose.At);
			for (Turning& turn : pose.Pose.Turns)
			{
				turn = back * turn;
			}
			const double t = static_cast<double>(i) / (frames - 1);
			Vec3 joints[Count];
			Body->Joints(pose.Pose, joints);
			pose.Pose.Gun = joints[Spine2] + pose.Pose.Turns[Spine2] * (carries[0] * (1.0 - t) + carries[1] * t);
			pose.Pose.GunTurn = pose.Pose.Turns[Spine2] * carried[0] * Turning::Of(swings * t);
			out.push_back(pose);
		}
		return out;
	}

	/** How far, in cm, the hips are at most from the straight way between the two ends, so that nonsense can be thrown away. */
	double Off(const std::vector<RootedPose>& movement) const
	{
		const Vec3 from = movement[Last].At, way = movement.back().At - from;
		double most = 0.0;
		for (size_t i = Last; i < movement.size(); ++i)
		{
			const Vec3 off = movement[i].At - from;
			const double share = Clamp(Dot(off, way) / std::max(Dot(way, way), 1.0), 0.0, 1.0);
			most = std::max(most, Length(off - way * share));
		}
		return most;
	}

private:
	static constexpr int Last = 3;            // of the poses that were
	static constexpr double Floor = 5.0;      // cm that the ball of a standing foot is above the floor, as in takes.py
	static constexpr double TheirFloor = .065; // the same in the model, in m
	static float F(double value) { return static_cast<float>(value); }

	/** From the game's axes (x ahead, y to the right, z up) into the model's, and back. */
	static Vec3 In(const Vec3& v) { return {-v.y, v.z, v.x}; }
	static Vec3 Out(const Vec3& v) { return {v.z, -v.x, v.y}; }
	// One of the two has its y the other way round, so turns go backwards about what stays the same.
	static Turning In(const Turning& t) { return {t.Y, -t.Z, -t.X, t.W}; }
	static Turning Out(const Turning& t) { return {-t.Z, t.X, -t.Y, t.W}; }

	static Turning FromAxes(const Vec3& first, const Vec3& second)
	{
		const Vec3 x = Normalized(first), z = Normalized(Cross(x, second)), y = Cross(z, x);
		const double trace = x.x + y.y + z.z;
		if (trace > 0.0)
		{
			return Turning{y.z - z.y, z.x - x.z, x.y - y.x, 1.0 + trace}.Unit();
		}
		if (x.x > y.y && x.x > z.z)
		{
			return Turning{1.0 + x.x - y.y - z.z, y.x + x.y, z.x + x.z, y.z - z.y}.Unit();
		}
		if (y.y > z.z)
		{
			return Turning{y.x + x.y, 1.0 + y.y - x.x - z.z, z.y + y.z, z.x - x.z}.Unit();
		}
		return Turning{z.x + x.z, z.y + y.z, 1.0 + z.z - x.x - y.y, x.y - y.x}.Unit();
	}

	/** The model's own body. */
	struct Skeleton
	{
		Vec3 Places[BrickBody::Count];
		Turning Turns[BrickBody::Count];
		/** Everything in its place, from the hips on. */
		void Hang()
		{
			for (int i = 1; i < BrickBody::Count; ++i)
			{
				const int above = BrickBody::All[i].Above;
				Places[i] = Places[above] + Turns[above] * BrickBody::All[i].Place;
			}
		}
		double Heading() const
		{
			const Vec3 across = Places[BrickBody::RightLeg] - Places[BrickBody::LeftLeg];
			return std::atan2(across.z, -across.x);
		}
		double Lower() const { return std::min(Places[BrickBody::LeftToes].y, Places[BrickBody::RightToes].y); }
		Vec3 Legs() const { return (Places[BrickBody::LeftLeg] + Places[BrickBody::RightLeg]) * .5; }
	};

	Skeleton Modelled(const RootedPose& given) const
	{
		using namespace TakeJoints;
		Vec3 joints[Count];
		Body->Joints(given.Pose, joints);
		const Turning round = Turning::About({0, 0, 1}, given.YawDeg);
		Skeleton out;
		for (int i = 0; i < BrickBody::Count; ++i)
		{
			const BrickBody::Joint& joint = BrickBody::All[i];
			out.Turns[i] = joint.Ours >= 0 ? In(round * given.Pose.Turns[joint.Ours] * joint.Extra.Back()) * joint.Rest
				: out.Turns[joint.Holds >= 0 ? joint.Holds : joint.Above] * joint.Fixed;
			out.Turns[i] = out.Turns[i].Unit();
		}
		out.Hang();
		const Vec3 legs = In(given.At + round * ((joints[LeftThigh] + joints[RightThigh]) * .5)) * (1.0 / BrickBody::CmPerM);
		// The soldier's legs are longer: his lower foot is as high as the model's.
		const double foot = (given.At.z + std::min(joints[LeftToes].z, joints[RightToes].z) - Floor) / BrickBody::CmPerM + TheirFloor;
		out.Places[0] = Vec3{legs.x - out.Legs().x, foot - out.Lower(), legs.z - out.Legs().z};
		out.Hang();
		return out;
	}

	RootedPose Ours(const Skeleton& body) const
	{
		using namespace TakeJoints;
		RootedPose out;
		for (int i = 0; i < BrickBody::Count; ++i)
		{
			const BrickBody::Joint& joint = BrickBody::All[i];
			if (joint.Ours >= 0)
			{
				out.Pose.Turns[joint.Ours] = (Out(body.Turns[i] * joint.Rest.Back()) * joint.Extra).Unit();
			}
		}
		Vec3 joints[Count];
		Body->Joints(out.Pose, joints);
		const Vec3 legs = Out(body.Legs()) * BrickBody::CmPerM, at = (joints[LeftThigh] + joints[RightThigh]) * .5;
		out.Pose.Hips = {legs.x - at.x, legs.y - at.y, (body.Lower() - TheirFloor) * BrickBody::CmPerM + Floor - std::min(joints[LeftToes].z, joints[RightToes].z)};
		return out;
	}

	const Takes* Body;
	RootedPose Given[BrickAsk::Poses];
	Vec3 Middle;
	Turning Round;
};
}
