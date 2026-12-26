// Drawn skin against hit shapes, ray by ray. measure [-new] [-v] [-sum] [-pics] case...
// Without -new only the zones of Anatomy.h count, with it the outline of Core/Outline.h as well. A case is s,lean,crouch,aim,
// speed,down,hold,gun,carry for a pose made here by Gait.h, or the name of dump/<name>.bin, a pose written by the running game.
#define _CRT_SECURE_NO_WARNINGS
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <cstring>
#include <map>
#include <string>
#include <thread>
#include <vector>
#include "PersonRig.h"
#include "Gait.h"
#include "Outline.h"
using namespace PeakCore;
using std::string; using std::vector;
static const string Home = std::getenv("PEAK_OUTLINE") ? string(std::getenv("PEAK_OUTLINE")) + "/" : "build/outline/"; // work folder of run.py
static constexpr double Cell = .5;
struct Mesh { vector<string> Joints; vector<float> P, W; vector<int> J, F, M, Piece; int Nv = 0, Nf = 0; };
static Mesh Load(const string& n)
{
	Mesh m; FILE* f = fopen((Home + n + ".mesh").c_str(), "rb"); int h[3]; fread(h, 4, 3, f); m.Nv = h[1]; m.Nf = h[2];
	for (int i = 0; i < h[0]; ++i) { char b[33] = {}; fread(b, 1, 32, f); m.Joints.push_back(b); }
	m.P.resize(m.Nv * 3); m.J.resize(m.Nv * 4); m.W.resize(m.Nv * 4); m.F.resize(m.Nf * 3); m.M.resize(m.Nf); m.Piece.resize(m.Nf);
	fread(m.P.data(), 4, m.P.size(), f); fread(m.J.data(), 4, m.J.size(), f); fread(m.W.data(), 4, m.W.size(), f); fread(m.F.data(), 4, m.F.size(), f); fread(m.M.data(), 4, m.M.size(), f); fread(m.Piece.data(), 4, m.Piece.size(), f); fclose(f); return m;
}
static string GuardName = "SoldierOlive"; // which of the guards
static int LookNow() { const char* names[] = {"SoldierOlive", "SoldierBlack", "SoldierTan", "SoldierGrey", "SoldierBrown", "ManTan", "ManBlack", "ManGreen", "ManGrey", "ManCap", "Crew", "CrewDark", "CrewCamo", "CrewHeavy", "CrewBrown"}; for (int i = 0; i < 15; ++i) if (GuardName == names[i]) return i; return 10; }
struct Dump { int Team, Gun; BodyPose Pose; PersonPose Bones; BodyPlacements Places; ShapeFrame GunAt; vector<float> Skin; };
static bool Outside = true; // a guard holds a gun as others see it, the player as they see it themselves
static bool Load(const string& n, Dump& d)
{
	if (n[0] == 's') // made here with Gait.h: s,lean,crouch,aim,speed,down
	{
		double lean = 0, crouch = 0, aim = 0, speed = 0, down = 0, held = 1, gun = 0, carry = 0; sscanf(n.c_str(), "s,%lf,%lf,%lf,%lf,%lf,%lf,%lf,%lf", &lean, &crouch, &aim, &speed, &down, &held, &gun, &carry);
		Gait gait; BodyPose& pose = d.Pose; pose.Lean.AngleDeg = lean; pose.Lean.Posture.Crouch = crouch + (Outside ? DuckBehindGun(held, carry, aim, lean) * (1.0 - crouch) : 0.0); pose.Lean.Posture.Down = down; GaitInput in; in.Hold = held; in.Aim = aim; in.Carry = carry; in.Shouldered = Outside ? 1.0 : 0.0; in.Stance = GunStance(WeaponId((int)gun)); in.Velocity = {speed, 0, 0};
		for (int i = 0; i < 250; ++i) { in.Position += in.Velocity * (1 / 120.0); gait.Update(pose, in, 1 / 120.0, [](double, double, double) { return GroundPoint{0.0, {0, 0, 1}}; }); }
		const Vec3 o = pose.AimPoint({}); GunHold hold; hold.Firmness = held; hold.Id = WeaponId((int)gun); hold.Shouldered = in.Shouldered; hold.Man = Outside && IsMan(Attire::Crew, LookNow()); hold.Soldier = Outside && IsSoldier(Attire::Crew, LookNow()); hold.Gun = {pose.AimPoint({8, 0, 165}), pose.AimPoint({1, 0, 0}) - o, pose.AimPoint({0, 1, 0}) - o, pose.AimPoint({0, 0, 1}) - o};
		hold.Gun.Origin = hold.Gun.Point(HipHold(hold.Id) * (1 - aim) + SightedHold(hold.Id) * aim + ShoulderedHold(hold.Id, aim) * hold.Shouldered + (hold.Man ? StockSettled(hold.Id, aim, pose.Lean.Posture.Crouch, lean, 1.0) : Vec3{})); HoldGun(pose, hold); d.Team = 1; d.Gun = (int)gun; d.Places = PlaceBody(pose, hold); d.Bones = PosePerson(d.Places, hold); d.GunAt = hold.Gun; d.Skin.clear(); return true;
	}
	FILE* f = fopen((Home + "dump/" + n + ".bin").c_str(), "rb"); if (!f) { printf("no %s\n", n.c_str()); return false; }
	int magic, size; const auto part = [&](void* to, size_t want) { fread(&size, 4, 1, f); if (size != (int)want) { printf("%s: size %d, want %d\n", n.c_str(), size, (int)want); exit(1); } fread(to, 1, want, f); };
	fread(&magic, 4, 1, f); fread(&d.Team, 4, 1, f); fread(&d.Gun, 4, 1, f); part(&d.Pose, sizeof d.Pose); part(&d.Bones, sizeof d.Bones); part(&d.Places, sizeof d.Places); part(&d.GunAt, sizeof d.GunAt);
	int c; fread(&c, 4, 1, f); d.Skin.resize(c * 3); fread(d.Skin.data(), 4, d.Skin.size(), f); fclose(f); return true;
}
enum Part { Head, Neck, Trunk, Hips, UpperArmP, ForearmP, HandP, ThighP, ShinP, FootP, Extra, Parts };
static const char* PartName[] = {"head", "neck", "trunk", "hips", "upper arm", "forearm", "hand", "thigh", "shin", "foot", "gear"};
static int PartOf(int b)
{
	using namespace PersonBones; if (b <= PersonBones::Hips) return ::Hips; if (b == Torso) return ::Trunk; if (b == PersonBones::Neck) return ::Neck; if (b == PersonBones::Head) return ::Head;
	const int s = (b - FirstSide) % PerSide; return s <= UpperArmTwist ? UpperArmP : s <= ForearmTwist ? ForearmP : s <= Pinky3 ? HandP : s <= Knee ? ThighP : s == Shin ? ShinP : FootP;
}
struct Tri { Vec3 P[3]; int Part, Side; };
static vector<Tri> Drawn(const Dump& d, const string& name, double& off)
{
	static std::map<string, Mesh> cache; const string file = d.Team == 1 ? GuardName : d.Team == 0 ? "PlayerArms" : name[0] == 'w' ? "GuestWoman" : "GuestMan";
	if (!cache.count(file)) cache[file] = Load(file);
	const Mesh& m = cache[file]; vector<int> ours; for (const auto& j : m.Joints) { int k = 0; while (k < PersonBones::Count && j != PersonBones::Name(k)) ++k; ours.push_back(k); }
	vector<Vec3> v(m.Nv); vector<int> bone(m.Nv);
	for (int i = 0; i < m.Nv; ++i)
	{
		Vec3 out; double sum = 0, most = -1; const Vec3 p{m.P[i * 3], m.P[i * 3 + 1], m.P[i * 3 + 2]};
		for (int k = 0; k < 4; ++k) { const double w = m.W[i * 4 + k]; if (w <= 0) continue; const int b = ours[m.J[i * 4 + k]]; const ShapeFrame& r = RestOf(d.Team == 1 ? Attire::Crew : Attire::Player, LookNow())[b]; const Vec3 q = p - r.Origin; out += d.Bones[b].At.Point({Dot(q, r.X), Dot(q, r.Y), Dot(q, r.Z) * d.Bones[b].Stretch}) * w; sum += w; if (w > most) { most = w; bone[i] = b; } }
		v[i] = out * (1 / sum);
	}
	// how far the game's own skinning is from this one: every 7th of its points to the nearest of ours
	off = 0; for (size_t i = 0; i < d.Skin.size() / 3; i += 97) { const Vec3 p{d.Skin[i * 3], d.Skin[i * 3 + 1], d.Skin[i * 3 + 2]}; double best = 1e9; for (const Vec3& q : v) best = std::min(best, Dot(p - q, p - q)); off = std::max(off, std::sqrt(best)); }
		vector<Tri> out;
	for (int t = 0; t < m.Nf; ++t)
	{
		Tri T; int b = 0; for (int k = 0; k < 3; ++k) { T.P[k] = v[m.F[t * 3 + k]]; b = bone[m.F[t * 3]]; }
		T.Part = PartOf(b); T.Side = b < PersonBones::FirstSide ? -1 : (b - PersonBones::FirstSide) / PersonBones::PerSide;
		if (m.M[t] >= 1000) T.Part = Extra; // pouches and what else hangs from a guard, marked by meshes.py
		if (file == "GuestWoman" && m.M[t] == 2 && m.P[m.F[t * 3] * 3] < -10.3f) T.Part = Extra; // the tail of hair
		out.push_back(T);
	}
	if (d.Team == 0) for (const BodyPiece bp : {BodyPiece::Head, BodyPiece::Torso}) // the shadow of the player: what a guard would see of the trunk
	{
		const ShapeMesh s = MakeBodyModel(bp, Attire::Player, HandShape::Relaxed); const BodyPlacement& at = d.Places.Of(bp);
		for (const auto& sec : s.Sections) for (size_t i = 0; i + 2 < sec.Indices.size(); i += 3) { Tri T; for (int k = 0; k < 3; ++k) T.P[k] = at.At.Point(s.Vertices[(size_t)sec.Indices[i + k]].At); T.Part = bp == BodyPiece::Head ? Head : Trunk; T.Side = -1; out.push_back(T); }
	}
	return out;
}
struct Result { double Lost = 0, Ghost = 0, LostGear = 0, LostMost = 0, GhostMost = 0; double LostIn[Parts] = {}, LostFar[Parts] = {}; std::map<int, double> GhostIn, GhostFar; double Area = 0; };
static const int MarginC = 0;
static vector<float> Distances(const vector<char>& set, int w, int h) // to the nearest cell of the set, cm
{
	vector<float> g(w * h, 1e9f), out(w * h);
	for (int x = 0; x < w; ++x) { float d = 1e9f; for (int y = 0; y < h; ++y) { d = set[y * w + x] ? 0 : d + 1; g[y * w + x] = d; } d = 1e9f; for (int y = h - 1; y >= 0; --y) { d = set[y * w + x] ? 0 : d + 1; g[y * w + x] = std::min(g[y * w + x], d); } }
	for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) { float b = 1e18f; for (int k = 0; k < w; ++k) { const float dx = float(k - x), v = g[y * w + k]; if (v < 1e8f) b = std::min(b, dx * dx + v * v); } out[y * w + x] = std::sqrt(b) * float(Cell); }
	return out;
}
static Result Compare(const vector<Tri>& tris, const std::function<int(const Vec3&, const Vec3&)>& hit, double yaw, double pitch, const string& pic)
{
	const double a = yaw * DegToRad, e = pitch * DegToRad; const Vec3 from{std::cos(a) * std::cos(e), std::sin(a) * std::cos(e), std::sin(e)}, across{-std::sin(a), std::cos(a), 0}, up = Cross(from, across);
	double lo[2] = {1e9, 1e9}, hi[2] = {-1e9, -1e9}; for (const Tri& t : tris) for (const Vec3& p : t.P) { const double u = Dot(p, across), v = Dot(p, up); lo[0] = std::min(lo[0], u); hi[0] = std::max(hi[0], u); lo[1] = std::min(lo[1], v); hi[1] = std::max(hi[1], v); }
	const int w = int((hi[0] - lo[0] + 30) / Cell), h = int((hi[1] - lo[1] + 30) / Cell); const double u0 = lo[0] - 15 + Cell / 2, v0 = lo[1] - 15 + Cell / 2;
	vector<float> depth(w * h, -1e9f); vector<char> person(w * h, 0), any(w * h, 0), part(w * h, -1);
	for (const Tri& t : tris)
	{
		double x[3], y[3], z[3]; for (int k = 0; k < 3; ++k) { x[k] = (Dot(t.P[k], across) - u0) / Cell; y[k] = (Dot(t.P[k], up) - v0) / Cell; z[k] = Dot(t.P[k], from); }
		const double area = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]); if (std::fabs(area) < 1e-12) continue;
		const int xa = std::max(0, (int)std::ceil(std::min({x[0], x[1], x[2]}))), xb = std::min(w - 1, (int)std::floor(std::max({x[0], x[1], x[2]}))), ya = std::max(0, (int)std::ceil(std::min({y[0], y[1], y[2]}))), yb = std::min(h - 1, (int)std::floor(std::max({y[0], y[1], y[2]})));
		for (int Y = ya; Y <= yb; ++Y) for (int X = xa; X <= xb; ++X)
		{
			const double b1 = ((X - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (Y - y[0])) / area, b2 = ((x[1] - x[0]) * (Y - y[0]) - (X - x[0]) * (y[1] - y[0])) / area; if (b1 < -1e-9 || b2 < -1e-9 || b1 + b2 > 1 + 1e-9) continue;
			const int c = Y * w + X; any[c] = 1; if (t.Part != Extra) { person[c] = 1; const float d = float(z[0] + b1 * (z[1] - z[0]) + b2 * (z[2] - z[0])); if (d > depth[c]) { depth[c] = d; part[c] = char(t.Part); } }
		}
	}
	vector<char> zone(w * h, -1), shot(w * h, 0); for (int c = 0; c < w * h; ++c) { zone[c] = char(hit(across * (u0 + (c % w) * Cell) + up * (v0 + (c / w) * Cell) + from * 400.0, -from)); shot[c] = zone[c] >= 0; }
	const vector<float> toShot = Distances(shot, w, h), toAny = Distances(any, w, h); Result r; const double A = Cell * Cell;
	for (int c = 0; c < w * h; ++c)
	{
		r.Area += person[c] * A;
		if (person[c] && !shot[c]) { r.Lost += A; r.LostMost = std::max(r.LostMost, (double)toShot[c]); r.LostIn[(int)part[c]] += A; r.LostFar[(int)part[c]] = std::max(r.LostFar[(int)part[c]], (double)toShot[c]); }
		if (any[c] && !person[c] && !shot[c]) r.LostGear += A;
		if (shot[c] && !any[c]) { r.Ghost += A; r.GhostMost = std::max(r.GhostMost, (double)toAny[c]); r.GhostIn[zone[c]] += A; r.GhostFar[zone[c]] = std::max(r.GhostFar[zone[c]], (double)toAny[c]); }
	}
	if (!pic.empty()) { FILE* f = fopen((Home + pic + ".raw").c_str(), "wb"); fwrite(&w, 4, 1, f); fwrite(&h, 4, 1, f); for (int c = 0; c < w * h; ++c) { const char v = char(person[c] | (any[c] << 1) | (shot[c] << 2)); fputc(v, f); } fclose(f); }
	return r;
}
static const char* ZoneName[] = {"Head", "Neck", "Thorax", "Abdomen", "Pelvis", "LeftArm", "RightArm", "LeftLeg", "RightLeg"};
/** A capsule made of triangles against IntersectCapsule: the two ways of looking must give the same outline. */
static void SelfTest()
{
	const Vec3 a{0, -10, 60}, b{5, 12, 110}; const double r = 9; const Vec3 z = Normalized(b - a), x = Normalized(Cross(z, {1, 0, 0})), y = Cross(z, x); vector<vector<Vec3>> rings; const int N = 96;
	for (int i = 0; i <= 48; ++i) { const double lat = -Pi / 2 + Pi * i / 48; for (int twice = 0; twice < (i == 24 ? 2 : 1); ++twice) { const Vec3 c = (i < 24 || (i == 24 && !twice)) ? a : b; vector<Vec3> ring; for (int k = 0; k < N; ++k) { const double t = 2 * Pi * k / N; ring.push_back(c + (x * std::cos(t) + y * std::sin(t)) * (r * std::cos(lat)) + z * (r * std::sin(lat))); } rings.push_back(ring); } }
	vector<Tri> tris; for (size_t i = 0; i + 1 < rings.size(); ++i) for (int k = 0; k < N; ++k) { const int n = (k + 1) % N; tris.push_back({{rings[i][k], rings[i][n], rings[i + 1][k]}, 0, 0}); tris.push_back({{rings[i][n], rings[i + 1][n], rings[i + 1][k]}, 0, 0}); }
	for (const double yaw : {0.0, 45.0, 90.0}) { const Result q = Compare(tris, [&](const Vec3& o, const Vec3& d) { return IntersectCapsule(o, d, a, b, r).Valid() ? 0 : -1; }, yaw, 0, ""); printf("self test, one capsule as triangles, %2.0f deg: drawn %.1f cm2, only drawn %.2f, only hit %.2f, apart %.2f cm\n", yaw, q.Area, q.Lost, q.Ghost, std::max(q.LostMost, q.GhostMost)); }
}
int main(int argc, char** argv)
{
	bool pics = false, verbose = false, sums = false, fresh = false, grid = false; vector<string> cases; for (int i = 1; i < argc; ++i) { const string s = argv[i]; if (s == "-pics") pics = true; else if (s == "-v") verbose = true; else if (s == "-grid") grid = true; else if (s == "-new") fresh = true; else if (s == "-sum") sums = true; else cases.push_back(s); }
	SelfTest(); const auto& round = GetWeapon(WeaponId::M4A1).Round;
	const struct { double Yaw, Pitch; const char* Name; } Views[] = {{0, 0, "front"}, {90, 0, "side"}, {45, 0, "45 right"}, {-45, 0, "45 left"}, {0, 25, "front, above"}, {90, 25, "side, above"}};
	vector<string> texts(cases.size()); vector<std::thread> pool; std::atomic<size_t> next{0}; vector<Dump> dumps(cases.size()); vector<vector<Tri>> tris(cases.size()); vector<double> off(cases.size());
	for (size_t i = 0; i < cases.size(); ++i) { if (!Load(cases[i], dumps[i])) return 1; tris[i] = Drawn(dumps[i], cases[i], off[i]); }
	vector<Result> all(cases.size() * 6);
	for (int t = 0; t < 8; ++t) pool.emplace_back([&] { for (size_t i; (i = next++) < cases.size() * 6;) { const size_t c = i / 6; const auto& v = Views[i % 6]; const BodyPose& pose = dumps[c].Pose; const auto outline = BodyOutline(dumps[c].Team == 1 ? Attire::Crew : dumps[c].Team == 0 ? Attire::Player : cases[c][0] == 'w' ? Attire::GuestLongHair : Attire::Guest, dumps[c].Bones, dumps[c].Pose, dumps[c].Team == 1 ? LookNow() : 0);
		all[i] = Compare(tris[c], [&](const Vec3& o, const Vec3& d) { const TissueTrack k = fresh ? TraceOutlined(pose, outline, o, d, 1000, round, 900) : TraceBody(pose, o, d, 1000, round, 900); return k.Hit ? (int)k.EntryZone : -1; }, v.Yaw, v.Pitch, pics && i % 6 < 4 ? cases[c] + "_" + std::to_string(i % 6) : ""); } });
	for (auto& t : pool) t.join();
	if (grid) for (size_t c = 0; c < cases.size(); ++c) { const auto outline = BodyOutline(dumps[c].Team == 1 ? Attire::Crew : dumps[c].Team == 0 ? Attire::Player : cases[c][0] == 'w' ? Attire::GuestLongHair : Attire::Guest, dumps[c].Bones, dumps[c].Pose, dumps[c].Team == 1 ? LookNow() : 0); int n = 0; for (int y = -60; y <= 60; y += 2) for (int z = 1; z < 190; z += 2) n += TraceOutlined(dumps[c].Pose, outline, {300, (double)y, (double)z}, {-1, 0, 0}, 600, round, 900).Hit; printf("grid %s %d\n", cases[c].c_str(), n); }
	double lost = 0, ghost = 0; std::map<string, double> worst;
	for (size_t i = 0; i < all.size(); ++i)
	{
		Result& r = all[i]; lost += r.Lost; ghost += r.Ghost; const auto& v = Views[i % 6];
		int lp = 0; for (int p = 0; p < Parts; ++p) { if (r.LostFar[p] > r.LostFar[lp]) lp = p; auto& w = worst[string("drawn ") + PartName[p]]; w = std::max(w, r.LostFar[p]); } int gp = 0; double gf = 0; for (auto& [z, f] : r.GhostFar) { if (f > gf) { gf = f; gp = z; } auto& w = worst[string("hit ") + ZoneName[z]]; w = std::max(w, f); }
		if (!sums) printf("%-14s %-12s drawn %5.0f | only drawn %4.0f cm2, %4.1f cm %-9s | only hit %4.0f cm2, %4.1f cm %-8s | gear %3.0f%s\n", cases[i / 6].c_str(), v.Name, r.Area, r.Lost, r.LostMost, r.LostMost > 0 ? PartName[lp] : "", r.Ghost, r.GhostMost, gf > 0 ? ZoneName[gp] : "", r.LostGear, i % 6 == 0 ? (" | skin off the game's " + std::to_string(off[i / 6])).c_str() : "");
		if (verbose) { printf("      "); for (int p = 0; p < Parts; ++p) if (r.LostIn[p] > 1) printf(" %s %.0f/%.1f", PartName[p], r.LostIn[p], r.LostFar[p]); printf("  ||"); for (auto& [z, s] : r.GhostIn) if (s > 1) printf(" %s %.0f/%.1f", ZoneName[z], s, r.GhostFar[z]); printf("\n"); }
	}
	printf("all: only drawn %.0f, only hit %.0f cm2 a view;", lost / all.size(), ghost / all.size()); for (auto& [n, w] : worst) if (w > 0) printf(" %s %.1f,", n.c_str(), w); printf("\n");
}
