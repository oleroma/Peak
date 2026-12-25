// The game's own rules for posing people, as a library for build_people.py, so that cloth, fingers and pictures are made
// with exactly what the game does. Matrices are row by row, in the game's body frame.
#include "Gait.h"
#include "PersonRig.h"

using namespace PeakCore;

namespace
{
ShapeFrame Read(const double* m)
{
	return {{m[3], m[7], m[11]}, {m[0], m[4], m[8]}, {m[1], m[5], m[9]}, {m[2], m[6], m[10]}};
}

void Write(const ShapeFrame& f, double stretch, double* m)
{
	const double out[] = {f.X.x, f.Y.x, f.Z.x * stretch, f.Origin.x, f.X.y, f.Y.y, f.Z.y * stretch, f.Origin.y,
		f.X.z, f.Y.z, f.Z.z * stretch, f.Origin.z, 0, 0, 0, 1};
	std::copy(out, out + 16, m);
}

void Run(Gait& gait, BodyPose& body, GaitInput& in, double seconds)
{
	for (int frame = 0; frame < static_cast<int>(seconds * 60.0); ++frame)
	{
		in.Position += in.Velocity * (1.0 / 60.0);
		gait.Update(body, in, 1.0 / 60.0, [](double, double, double) { return GroundPoint{0, {0, 0, 1}}; });
	}
}

bool Outside = true; // people hold a gun as others see them, not as the player does before their own eyes

/** With the last number set, posed by the gait as in the game: the stride amount is a share of 330 cm/s, the phase a time. */
BodyPose BodyFor(const double* pose, int weapon, double firmness)
{
	BodyPose body;
	body.Lean.AngleDeg = pose[0];
	body.Lean.Posture = {pose[1], pose[2]};
	body.FallDeg = pose[3];
	body.LegRoom = pose[4];
	body.AimPitchDeg = pose[5];
	if (pose[10] > 0.0)
	{
		Gait gait;
		GaitInput in;
		in.Hold = firmness;
		in.Aim = pose[8];
		in.Shouldered = Outside ? 1.0 : 0.0;
		in.Stance = GunStance(static_cast<WeaponId>(weapon));
		in.Velocity = {330.0 * pose[7], 0, 0};
		body.Lean.Posture.Crouch += in.Shouldered * DuckBehindGun(firmness, 0.0, pose[8], pose[0]) * (1.0 - pose[1]); // as PeakCharacter::UpdateMotion does
		Run(gait, body, in, 1.0 + pose[6] * .1);
		return body;
	}
	body.StridePhase = pose[6];
	body.StrideAmount = pose[7];
	return body;
}

GunHold HoldFor(const BodyPose& body, const double* pose, const double* gun, int weapon, double firmness)
{
	GunHold hold;
	hold.Id = static_cast<WeaponId>(weapon);
	hold.Firmness = firmness;
	if (gun)
	{
		hold.Gun = Read(gun);
		return hold;
	}
	// Where APeakCharacter holds it, pose[8] being how far it is aimed and pose[9] the view's pitch.
	const Vec3 hip = HipHold(hold.Id), sighted = SightedHold(hold.Id);
	const Vec3 origin = body.AimPoint({}), eye = body.AimPoint({8, 0, 165});
	ShapeFrame view{eye, body.AimPoint({1, 0, 0}) - origin, body.AimPoint({0, 1, 0}) - origin, body.AimPoint({0, 0, 1}) - origin};
	view = PersonRig::Turned(view, view.Y, -pose[9] * DegToRad);
	hold.Gun = view;
	hold.Shouldered = Outside ? 1.0 : 0.0;
	hold.Gun.Origin = view.Point(hip * (1.0 - pose[8]) + sighted * pose[8] + ShoulderedHold(hold.Id, pose[8]) * hold.Shouldered);
	return hold;
}

BodyPose Holding(BodyPose body, const GunHold& hold)
{
	HoldGun(body, hold);
	return body;
}

void WritePose(const BodyPose& body, const GunHold& hold, double* bones)
{
	const PersonPose person = PosePerson(PlaceBody(body, hold), hold);
	for (size_t i = 0; i < person.size(); ++i)
	{
		Write(person[i].At, person[i].Stretch, bones + 16 * i);
	}
}
}

extern "C"
{
void peak_outside(int outside) { Outside = outside != 0; }
int peak_bones() { return PersonBones::Count; }
const char* peak_bone_name(int bone) { return PersonBones::Name(bone); }

/** pose: lean, crouch, down, fall, leg room, aim pitch, stride phase, stride amount, aimed, pitch of the view, gait. gun: a matrix, for example from peak_gun. */
void peak_pose(const double* pose, const double* gun, int weapon, double firmness, double* bones, double* gunPlace)
{
	const GunHold hold = HoldFor(BodyFor(pose, weapon, firmness), pose, gun, weapon, firmness);
	WritePose(Holding(BodyFor(pose, weapon, firmness), hold), hold, bones);
	Write(hold.Gun, 1.0, gunPlace);
}

/** Somebody shot at a stand, `seconds` later. fall picks where and from which side. Returns how much the pelvis faces up: 1 on the back. */
double peak_fall(int fall, double seconds, double* bones)
{
	Gait gait;
	BodyPose body;
	GaitInput in;
	in.Hold = 1.0;
	Run(gait, body, in, .5);
	gait.Hit(static_cast<Zone>(fall % static_cast<int>(Zone::Count)), {std::cos(fall * 1.3), std::sin(fall * 1.3), 0}, 1.0);
	in.Conscious = false;
	Run(gait, body, in, seconds);
	GunHold hold;
	hold.Firmness = 0.0;
	WritePose(body, hold, bones);
	return body.Bones.Pelvis.X.z;
}

/** Six numbers and the zone for each capsule, with the arms on the gun. Returns how many there are. */
int peak_zones(const double* pose, int weapon, double firmness, double* out)
{
	const BodyPose body = BodyFor(pose, weapon, firmness);
	const auto zones = BodyZones(Holding(body, HoldFor(body, pose, nullptr, weapon, firmness)));
	for (const auto& zone : zones)
	{
		const double row[] = {zone.A.x, zone.A.y, zone.A.z, zone.B.x, zone.B.y, zone.B.z, zone.Radius, static_cast<double>(zone.Id)};
		out = std::copy(row, row + 8, out);
	}
	return static_cast<int>(zones.size());
}

/** Five numbers for each finger: spread, the three bends, twist. Writes fifteen matrices. */
void peak_fingers(int side, const double* hand, const double* fingers, double* out)
{
	const ShapeFrame wrist = Read(hand);
	for (int f = 0; f < 5; ++f)
	{
		const double* p = fingers + 5 * f;
		for (const ShapeFrame& joint : PersonRig::Finger(wrist, f, {p[0], p[1], p[2], p[3], p[4]}, side))
		{
			Write(joint, 1.0, out);
			out += 16;
		}
	}
}

/** Where a hand holds a gun, in the gun's frame, and which shape it makes there. */
int peak_hold(int weapon, int left, double* out)
{
	const HandHold hold = HoldOf(static_cast<WeaponId>(weapon), left != 0);
	Write(hold.At, 1.0, out);
	return static_cast<int>(hold.Shape);
}
}
