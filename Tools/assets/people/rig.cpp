// The game's own rules for posing people, as a library for build_people.py, so that cloth, fingers and pictures are made
// with exactly what the game does. Matrices are row by row, in the game's body frame.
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
}

extern "C"
{
int peak_bones() { return PersonBones::Count; }
const char* peak_bone_name(int bone) { return PersonBones::Name(bone); }

/** pose: lean, crouch, down, fall, leg room, aim pitch, stride phase, stride amount. gun: a matrix, for example from peak_gun. */
void peak_pose(const double* pose, const double* gun, int weapon, double firmness, double* bones, double* gunPlace)
{
	BodyPose body;
	body.Lean.AngleDeg = pose[0];
	body.Lean.Posture = {pose[1], pose[2]};
	body.FallDeg = pose[3];
	body.LegRoom = pose[4];
	body.AimPitchDeg = pose[5];
	body.StridePhase = pose[6];
	body.StrideAmount = pose[7];
	GunHold hold;
	hold.Id = static_cast<WeaponId>(weapon);
	hold.Firmness = firmness;
	if (gun)
	{
		hold.Gun = Read(gun);
	}
	else
	{
		// Where APeakCharacter holds it, pose[8] being how far it is aimed and pose[9] the view's pitch.
		const bool pistol = hold.Id == WeaponId::Glock17;
		const Vec3 hip{pistol ? 38.0 : 26.0, 13, -17}, sighted{pistol ? 48.0 : 30.0, 0, -GetWeapon(hold.Id).SightHeightCm};
		const Vec3 origin = body.TorsoPoint({}), eye = body.TorsoPoint({8, 0, 165});
		ShapeFrame view{eye, body.TorsoPoint({1, 0, 0}) - origin, body.TorsoPoint({0, 1, 0}) - origin, body.TorsoPoint({0, 0, 1}) - origin};
		view = PersonRig::Turned(view, view.Y, -pose[9] * DegToRad);
		hold.Gun = view;
		hold.Gun.Origin = view.Point(hip * (1.0 - pose[8]) + sighted * pose[8]);
	}
	const PersonPose person = PosePerson(PlaceBody(body, hold), hold);
	for (size_t i = 0; i < person.size(); ++i)
	{
		Write(person[i].At, person[i].Stretch, bones + 16 * i);
	}
	Write(hold.Gun, 1.0, gunPlace);
}

/** Six numbers and the zone for each capsule. Returns how many there are. */
int peak_zones(const double* pose, double* out)
{
	BodyPose body;
	body.Lean.AngleDeg = pose[0];
	body.Lean.Posture = {pose[1], pose[2]};
	body.FallDeg = pose[3];
	body.LegRoom = pose[4];
	body.AimPitchDeg = pose[5];
	body.StridePhase = pose[6];
	body.StrideAmount = pose[7];
	const auto zones = BodyZones(body);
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
