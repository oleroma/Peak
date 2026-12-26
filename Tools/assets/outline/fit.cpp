// Finds the capsules of Core/Outline.h: fit <SoldierOlive|SoldierGrey|ManTan|ManBlack|ManGreen|ManGrey|ManCap|Crew|CrewDark|CrewCamo|CrewHeavy|CrewBrown|PlayerArms|GuestMan|GuestWoman> <rounds> case...  prints the table
#define main measure_main
#include "measure.cpp"
#undef main
#include <random>
using namespace PersonBones;
static const auto& BindNow() { return RestOf(Attire::Crew, LookNow()); }
struct FitPart { int Kind; int BoneA; Vec3 A; int BoneB; Vec3 B; double R; Zone Id; }; // Kind 0: across the middle, 1: on both sides, given for the right
static int R(SideBone b) { return Of(b, 1); }
static bool WithSpine(const string& who) { return who.rfind("Man", 0) == 0 || who.rfind("Soldier", 0) == 0; }
static vector<FitPart> Begin(const string& who)
{
	vector<FitPart> f; const auto mid = [&](int bone, double x, double y, double z, double r, Zone id) { f.push_back({0, bone, {x, y, z}, bone, {x, y, z}, r, id}); };
	const auto side = [&](int a, Vec3 A, int b, Vec3 B, double r, Zone id) { f.push_back({1, a, A, b, B, r, id}); };
	mid(PersonBones::Head, -1, 1, 170, 10, Zone::Head); mid(PersonBones::Head, 2, 1, 168, 9.5, Zone::Head); mid(PersonBones::Head, -3, 1, 164, 8, Zone::Head); mid(PersonBones::Head, 4, 2, 159, 6.5, Zone::Head); mid(PersonBones::Head, 0, 4, 172, 7, Zone::Head); mid(PersonBones::Head, 1, 6, 163, 4.5, Zone::Head);
	mid(PersonBones::Neck, -1, 2, 152, 7, Zone::Neck); mid(Torso, -2, 6, 149, 5, Zone::Neck);
	for (const double z : {143.0, 137.0, 130.0, 123.0, 116.0, 109.0, 102.0}) { const int bone = WithSpine(who) ? z > 126 ? (int)Spine3 : z > 112 ? (int)Spine2 : (int)Spine1 : z > 112 ? (int)Torso : (int)Belly; mid(bone, -4, 9, z, 8, z > 118 ? Zone::Thorax : Zone::Abdomen); mid(bone, 3, 9, z - 3, 8, z > 118 ? Zone::Thorax : Zone::Abdomen); }
	mid(PersonBones::Hips, -1, 7, 95, 10, Zone::Pelvis); mid(PersonBones::Hips, -1, 6, 88, 9, Zone::Pelvis); mid(PersonBones::Hips, 0, 3, 81, 6, Zone::Pelvis);
	const Zone arm = Zone::RightArm, leg = Zone::RightLeg; const auto& bind = BindNow(); const auto at = [&](SideBone b) { return bind[R(b)].Origin; };
	side(RightClavicle, {-2, 12, 145}, RightClavicle, {-2, 17, 143}, 6, Zone::Thorax); side(Torso, {-2, 12, 145}, R(UpperArm), {-1, 20, 141}, 7, Zone::Thorax); side(R(UpperArm), {0, 20, 142}, R(UpperArmTwist), {0, 29, 132}, 6.5, arm); side(R(UpperArmTwist), {0, 28, 133}, R(Elbow), {0, 37, 122}, 5.5, arm);
	side(R(Elbow), at(Elbow), R(Forearm), {7, 41, 118}, 5, arm); side(R(Forearm), {6, 41, 118}, R(ForearmTwist), {14, 47, 113}, 4.5, arm); side(R(ForearmTwist), {13, 47, 113}, R(Hand), {20, 51, 109}, 3.7, arm);
	side(R(Hand), {21, 51, 109}, R(Hand), {26, 54, 106}, 3.6, arm); side(R(Index1), at(Index1), R(Index2), at(Index2), 1.8, arm); side(R(Index2), at(Index2), R(Index3), {34.5, 53.6, 101}, 1.4, arm);
	side(R(Middle1), at(Middle1), R(Middle2), at(Middle2), 2, arm); side(R(Middle2), at(Middle2), R(Middle3), {33, 56.2, 98}, 1.4, arm); side(R(Pinky1), at(Pinky1), R(Pinky2), at(Pinky2), 2, arm); side(R(Ring2), at(Ring2), R(Ring3), {29.5, 57.5, 97.3}, 1.6, arm);
	side(R(Thumb1), at(Thumb1), R(Thumb2), at(Thumb2), 2.2, arm); side(R(Thumb2), at(Thumb2), R(Thumb3), {31.5, 46, 106}, 1.5, arm);
	side(PersonBones::Hips, {0, 9, 92}, R(Thigh), {1, 9, 78}, 9, leg); side(R(Thigh), {1, 9, 82}, R(Thigh), {1, 10, 66}, 8, leg); side(R(Thigh), {1, 10, 68}, R(Knee), {2, 10, 52}, 7, leg); side(R(Knee), {4, 10, 53}, R(Knee), {4, 10, 46}, 6.5, leg);
	const int waist = WithSpine(who) ? (int)Spine1 : (int)Belly; side(waist, {0, 8, 98}, PersonBones::Hips, {0, 10, 90}, 7, Zone::Pelvis); side(waist, {4, 6, 97}, R(Thigh), {4, 9, 80}, 6, leg); side(PersonBones::Hips, {-4, 8, 88}, R(Thigh), {-4, 9, 76}, 6, leg); side(R(Thigh), {4, 7, 84}, R(Thigh), {3, 8, 76}, 6, leg); side(R(Thigh), {-3, 8, 84}, R(Thigh), {-3, 9, 72}, 6, leg); side(R(Thigh), {0, 13, 84}, R(Thigh), {0, 13, 70}, 5, leg); side(R(Thigh), {-1, 10, 60}, R(Shin), {-3, 10, 40}, 5.5, leg);
	side(R(Knee), {0, 10, 48}, R(Shin), {-2, 10, 34}, 6, leg); side(R(Shin), {-2, 10, 34}, R(Shin), {-2, 10, 20}, 5.5, leg); side(R(Shin), {-2, 10, 20}, R(Foot), {-2, 10, 9}, 5, leg);
	side(R(Foot), {-5, 9, 4}, RightToes, {9, 9, 3}, 3.5, leg); side(R(Foot), {-5, 11, 4}, RightToes, {9, 12, 3}, 3.5, leg); side(RightToes, {9, 9, 3}, RightToes, {15, 9, 3}, 3, leg); side(RightToes, {9, 13, 3}, RightToes, {14, 13, 3}, 3, leg); side(R(Foot), {-2, 10, 9}, R(Foot), {8, 10, 6}, 4, leg);
	if (who.rfind("Soldier", 0) == 0) // the places above are those of the older bodies, and his limbs rest at other ones
		for (FitPart& p : f) for (const auto& [bone, place] : {std::pair<int, Vec3*>{p.BoneA, &p.A}, {p.BoneB, &p.B}}) if (bone >= FirstSide && bone < Belly && !(place->x == bind[bone].Origin.x && place->y == bind[bone].Origin.y))
		{ const ShapeFrame& was = ManBind()[bone]; const Vec3 d = *place - was.Origin; *place = bind[bone].Point({Dot(d, was.X), Dot(d, was.Y), Dot(d, was.Z)}); }
	return f;
}
struct Field { const PersonPose* Pose; Vec3 Across, Up; double U0, V0; int W, H; vector<float> Gain; vector<unsigned char> Count; };
static constexpr double C = .8;
static double Weight = 1.0;
static int OnLeft(int b) { return b == RightClavicle || b == RightToes ? b - 1 : b >= FirstSide && b < Belly ? b - PerSide : b; }
static Vec3 Follow(const PersonPose& p, int bone, const Vec3& at) { const ShapeFrame& r = BindNow()[bone]; const Vec3 q = at - r.Origin; return p[bone].At.Point({Dot(q, r.X), Dot(q, r.Y), Dot(q, r.Z) * p[bone].Stretch}); }
template <class F> static void Rows(const Field& f, const Vec3& a, const Vec3& b, double r, F&& row)
{
	double ax = (Dot(a, f.Across) - f.U0) / C, ay = (Dot(a, f.Up) - f.V0) / C, bx = (Dot(b, f.Across) - f.U0) / C, by = (Dot(b, f.Up) - f.V0) / C; r /= C; if (r <= 0) return;
	if (ay > by) { std::swap(ax, bx); std::swap(ay, by); } const double dx = bx - ax, dy = by - ay, len = std::sqrt(dx * dx + dy * dy); const double nx = len > 1e-6 ? dy / len * r : 0, ny = len > 1e-6 ? -dx / len * r : 0;
	for (int y = std::max(0, (int)std::ceil(ay - r)); y <= std::min(f.H - 1, (int)std::floor(by + r)); ++y)
	{
		double lo = 1e9, hi = -1e9; for (int e = 0; e < 2; ++e) { const double cx = e ? bx : ax, cy = e ? by : ay, q = r * r - (y - cy) * (y - cy); if (q >= 0) { const double s = std::sqrt(q); lo = std::min(lo, cx - s); hi = std::max(hi, cx + s); } }
		if (dy > 1e-9) for (int s = -1; s <= 1; s += 2) { const double t = (y - (ay + s * ny)) / dy; if (t >= 0 && t <= 1) { const double x = ax + s * nx + t * dx; lo = std::min(lo, x); hi = std::max(hi, x); } }
		const int x0 = std::max(0, (int)std::ceil(lo)), x1 = std::min(f.W - 1, (int)std::floor(hi)); if (x1 >= x0) row(y * f.W + x0, y * f.W + x1);
	}
}
static void Ends(const FitPart& p, int copy, const PersonPose& pose, Vec3& a, Vec3& b)
{
	if (p.Kind == 0) { a = Follow(pose, p.BoneA, {p.A.x, -p.A.y, p.A.z}); b = Follow(pose, p.BoneB, p.A); return; }
	const auto m = [&](int bone, Vec3 v) { if (copy == 0) return Follow(pose, bone, v); v.y = -v.y; return Follow(pose, OnLeft(bone), v); }; a = m(p.BoneA, p.A); b = m(p.BoneB, p.B);
}
static double Score(vector<Field>& fields, const FitPart& p)
{
	double sum = 0; Vec3 a, b, c, d;
	for (Field& f : fields)
	{
		Ends(p, 0, *f.Pose, a, b); Rows(f, a, b, p.R, [&](int x, int to) { for (; x <= to; ++x) if (!f.Count[x]) sum += f.Gain[x]; });
		if (p.Kind == 1) { Rows(f, a, b, p.R, [&](int x, int to) { for (; x <= to; ++x) ++f.Count[x]; }); Ends(p, 1, *f.Pose, c, d); Rows(f, c, d, p.R, [&](int x, int to) { for (; x <= to; ++x) if (!f.Count[x]) sum += f.Gain[x]; }); Rows(f, a, b, p.R, [&](int x, int to) { for (; x <= to; ++x) --f.Count[x]; }); }
	}
	return sum;
}
static void Lay(vector<Field>& fields, const FitPart& p, int by) { Vec3 a, b; for (Field& f : fields) for (int k = 0; k <= p.Kind; ++k) { Ends(p, k, *f.Pose, a, b); Rows(f, a, b, p.R, [&](int x, int to) { for (; x <= to; ++x) f.Count[x] = (unsigned char)(f.Count[x] + by); }); } }
int main(int argc, char** argv)
{
	const string who = argv[1]; const int rounds = atoi(argv[2]); vector<string> cases(argv + 3, argv + argc); vector<Dump> dumps(cases.size()); vector<Field> fields; Outside = who != "PlayerArms"; const bool guard = who.rfind("Crew", 0) == 0 || WithSpine(who); if (guard) GuardName = who;
	const double views[][2] = {{0, 0}, {90, 0}, {45, 0}, {-45, 0}, {20, 0}, {-70, 0}, {0, 25}, {90, 25}, {45, -20}, {180, 40}};
	for (size_t i = 0; i < cases.size(); ++i)
	{
		if (!Load(cases[i], dumps[i])) return 1; if (cases[i][0] == 's') dumps[i].Team = guard ? 1 : who == "PlayerArms" ? 0 : 2;
		if (who == "PlayerArms") { const auto& h = dumps[i].Pose.Bones.Head; dumps[i].Bones[PersonBones::Head].At = {h.Origin, h.X, h.Y, h.Z}; } double off; const auto tris = Drawn(dumps[i], who == "GuestWoman" ? "w" : "m", off);
		for (const auto& view : views)
		{
			const double a = view[0] * DegToRad, e = view[1] * DegToRad; const Vec3 from{std::cos(a) * std::cos(e), std::sin(a) * std::cos(e), std::sin(e)}; Field f; f.Pose = &dumps[i].Bones; f.Across = {-std::sin(a), std::cos(a), 0}; f.Up = Cross(from, f.Across);
			double lo[2] = {1e9, 1e9}, hi[2] = {-1e9, -1e9}; for (const Tri& t : tris) for (const Vec3& p : t.P) { const double u = Dot(p, f.Across), v = Dot(p, f.Up); lo[0] = std::min(lo[0], u); hi[0] = std::max(hi[0], u); lo[1] = std::min(lo[1], v); hi[1] = std::max(hi[1], v); }
			f.W = int((hi[0] - lo[0] + 24) / C); f.H = int((hi[1] - lo[1] + 24) / C); f.U0 = lo[0] - 12; f.V0 = lo[1] - 12; const size_t n = size_t(f.W) * f.H; vector<char> person(n, 0), any(n, 0);
			for (const Tri& t : tris)
			{
				double x[3], y[3]; for (int k = 0; k < 3; ++k) { x[k] = (Dot(t.P[k], f.Across) - f.U0) / C; y[k] = (Dot(t.P[k], f.Up) - f.V0) / C; } const double area = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]); if (std::fabs(area) < 1e-12) continue;
				for (int Y = (int)std::ceil(std::min({y[0], y[1], y[2]})); Y <= std::max({y[0], y[1], y[2]}); ++Y) for (int X = (int)std::ceil(std::min({x[0], x[1], x[2]})); X <= std::max({x[0], x[1], x[2]}); ++X) { const double b1 = ((X - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (Y - y[0])) / area, b2 = ((x[1] - x[0]) * (Y - y[0]) - (X - x[0]) * (y[1] - y[0])) / area; if (b1 < -1e-9 || b2 < -1e-9 || b1 + b2 > 1 + 1e-9) continue; any[Y * f.W + X] = 1; if (t.Part != Extra) person[Y * f.W + X] = 1; }
			}
			vector<char> empty(n); for (size_t c = 0; c < n; ++c) empty[c] = !person[c]; const auto out = Distances(any, f.W, f.H), in = Distances(empty, f.W, f.H); const double k = C / Cell; // Distances speaks in cells of the other tool
			f.Gain.resize(n); for (size_t c = 0; c < n; ++c) { const double o = out[c] * k, d = in[c] * k; f.Gain[c] = float(person[c] ? 1 + .5 * d * d + .12 * d * d * d * d : any[c] ? 0 : -Weight * (.6 + .7 * o * o + .1 * o * o * o * o)); } f.Count.assign(n, 0); fields.push_back(std::move(f));
		}
	}
	vector<FitPart> parts = Begin(who); for (const auto& p : parts) Lay(fields, p, 1); std::mt19937 rng(getenv("FIT_SEED") ? atoi(getenv("FIT_SEED")) : 7); std::normal_distribution<double> g(0, 1);
	for (int round = 0; round < rounds; ++round)
	{
		const double step = Lerp(1.6, .1, (double)round / rounds);
		if (round == rounds / 2 || round == rounds * 3 / 4) for (size_t i = 0; i < parts.size();) { Lay(fields, parts[i], -1); if (Score(fields, parts[i]) < 2.0 * fields.size()) parts.erase(parts.begin() + i); else Lay(fields, parts[i++], 1); }
		for (FitPart& p : parts)
		{
			Lay(fields, p, -1); double best = Score(fields, p);
			for (int t = 0; t < 14; ++t)
			{
				FitPart q = p; const int what = t % 7; const auto move = [&](Vec3& v) { v += Vec3{g(rng), g(rng), g(rng)} * step; };
				if (what == 0 || what == 4) move(q.A); if (what == 1 || what == 4) move(q.B); if (what == 2 || what == 5) q.R += g(rng) * step * .6; if (what == 3) { const Vec3 d = Vec3{g(rng), g(rng), g(rng)} * step; q.A += d; q.B += d; } if (what == 5) move(q.A); if (what == 6) { q.R += g(rng) * step * .6; move(q.B); }
				if (p.Kind == 0) { q.A.y = std::fabs(q.A.y); q.B = q.A; } q.R = std::max(q.R, 1.0); const double s = Score(fields, q); if (s > best) { best = s; p = q; }
			}
			Lay(fields, p, 1);
		}
	}
	for (const FitPart& p : parts) { Lay(fields, p, -1); const double s = Score(fields, p); Lay(fields, p, 1); static const char* Z[] = {"Head", "Neck", "Thorax", "Abdomen", "Pelvis", "Arm", "Arm", "Leg", "Leg"};
		const auto name = [](int b) { return b >= FirstSide && b != Belly && b < Spine1 ? string(Name(b)).substr(5) : string(Name(b)); };
		printf("\t{%s, {%.1f, %.1f, %.1f}, %s, {%.1f, %.1f, %.1f}, %.1f, Zone::%s, %s}, // %.0f\n", name(p.BoneA).c_str(), p.A.x, p.Kind ? p.A.y : -p.A.y, p.A.z, name(p.BoneB).c_str(), p.B.x, p.B.y, p.B.z, p.R, Z[(int)p.Id], p.Kind ? "true" : "false", s); }
	double lost = 0, ghost = 0; for (Field& f : fields) for (size_t c = 0; c < f.Gain.size(); ++c) { if (f.Gain[c] > 0 && !f.Count[c]) lost += C * C; if (f.Gain[c] < 0 && f.Count[c]) ghost += C * C; } if (getenv("FIT_VIEWS")) for (size_t i = 0; i < fields.size(); ++i) { double l = 0; for (size_t c = 0; c < fields[i].Gain.size(); ++c) if (fields[i].Gain[c] > 0 && !fields[i].Count[c]) l = std::max(l, (double)fields[i].Gain[c]); printf("// %d.%d %.1f\n", (int)i / 10, (int)i % 10, l); }
	printf("// %s: only drawn %.0f, only hit %.0f cm2 a view\n", who.c_str(), lost / fields.size(), ghost / fields.size());
}
