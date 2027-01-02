// Shooting round a corner as a film, through the player's eyes and from behind them, with the rules and shapes of the game but without Unreal:
//   g++ -std=c++20 -O2 -pthread -I Source/Peak/Core -I Tests Tools/preview/corner_view.cpp -o corner_view
//   corner_view 0 1 | ffmpeg -f rawvideo -pix_fmt rgb24 -s 1280x720 -r 30 -i - -pix_fmt yuv420p OUT.mp4
// The first number is the gun, the second the side of the corner, 1 right or -1 left, or 0 for low cover, 112 cm high.
// 2 and -2 are the same corners without the button: how the gun is carried there. Bare shapes, a plain room, one lamp.
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <thread>

#include "BodyModels.h"
#include "CornerStage.h"
#include "GunOutline.h"
#include "Gait.h"
#include "HandLine.h"
#include "ShotKick.h"

using namespace PeakCore;

namespace
{
constexpr int Fps = 30;

struct Picture
{
	int W, H;
	double Fov;
	ShapeFrame Eye;
	std::vector<Vec3> Pixels;
	std::vector<double> Depth;
	double Nearer = 1.0; // NearDrawing::Share for what is drawn next: about the eye that changes nothing but the depth

	Picture(int w, int h, double fov, const ShapeFrame& eye) : W(w), H(h), Fov(fov), Eye(eye), Pixels(static_cast<size_t>(w * h)), Depth(static_cast<size_t>(w * h), 1e9) {}
	double Scale() const { return W / 2.0 / std::tan(Fov * DegToRad / 2); }
	size_t At(int x, int y) const { return static_cast<size_t>(y * W + x); }
};

const Vec3 Sun = Normalized(Vec3{-.5, .35, .8});

/** The wall with the edge, and a plain room with panels behind it. */
void Room(Picture& out, const World& walls)
{
	const double f = out.Scale();
	for (int py = 0; py < out.H; ++py) for (int px = 0; px < out.W; ++px)
	{
		const Vec3 way = Normalized(out.Eye.Turn({1.0, (px - out.W / 2.0) / f, (out.H / 2.0 - py) / f})), from = out.Eye.Origin;
		double t = 1e9;
		Vec3 color, normal;
		const auto plane = [&](double d, const Vec3& c, const Vec3& n) { if (d > 0 && d < t) { t = d; color = c; normal = n; } };
		plane(-from.z / way.z, {.15, .14, .13}, {0, 0, 1});
		plane((300.0 - from.z) / way.z, {.32, .32, .32}, {0, 0, -1});
		plane((760.0 - from.x) / way.x, {.30, .32, .33}, {-1, 0, 0});
		plane((-560.0 - from.y) / way.y, {.33, .31, .28}, {0, 1, 0});
		plane((560.0 - from.y) / way.y, {.33, .31, .28}, {0, -1, 0});
		for (const Block& b : walls.Blocks)
		{
			for (const Vec3& n : {Vec3{-1, 0, 0}, Vec3{1, 0, 0}, Vec3{0, 1, 0}, Vec3{0, -1, 0}})
			{
				const double at = n.x < 0 ? b.Low.x : n.x > 0 ? b.High.x : n.y > 0 ? b.High.y : b.Low.y;
				const double d = n.x != 0 ? (at - from.x) / way.x : (at - from.y) / way.y;
				const Vec3 p = from + way * d;
				const bool on = p.z < b.High.z && (n.x != 0 ? p.y > b.Low.y && p.y < b.High.y : p.x > b.Low.x && p.x < b.High.x);
				if (on) { plane(d, {.42, .33, .25}, n); }
			}
			const double above = (b.High.z - from.z) / way.z;
			const Vec3 top = from + way * above;
			if (top.x > b.Low.x && top.x < b.High.x && top.y > b.Low.y && top.y < b.High.y) { plane(above, {.46, .37, .29}, {0, 0, 1}); }
		}
		const Vec3 p = from + way * t;
		const double a = normal.y != 0 ? p.x : p.y, b = normal.z != 0 ? p.x : p.z;
		const auto line = [](double v, double each) { return std::fabs(std::remainder(v, each)) < 1.0; };
		color = color * (line(a + 11, 90) || line(b, 75) ? .72 : 1.0);
		out.Pixels[out.At(px, py)] = color * ((.62 + .55 * std::max(Dot(normal, Sun), 0.0)) / (1.0 + t / 2600.0));
		out.Depth[out.At(px, py)] = t * Dot(way, out.Eye.X);
	}
}

void Draw(Picture& out, const ShapeMesh& mesh, const ShapeFrame& at, const Vec3& tint, bool gun, bool mirrored = false, double length = 1.0)
{
	static const Vec3 Metal[] = {{.05, .05, .055}, {.24, .24, .25}, {.26, .13, .06}, {.065, .065, .06}, {.7, .7, .62}, {.62, .42, .14}, {.45, .06, .04}, {.01, .01, .01}};
	const double f = out.Scale();
	std::vector<Vec3> points, normals;
	for (const ShapeVertex& v : mesh.Vertices)
	{
		const Vec3 p{v.At.x, mirrored ? -v.At.y : v.At.y, v.At.z * length}, n{v.Normal.x, mirrored ? -v.Normal.y : v.Normal.y, v.Normal.z};
		const Vec3 far = at.Point(p) - out.Eye.Origin, turned = at.Turn(n);
		points.push_back({Dot(far, out.Eye.X), Dot(far, out.Eye.Y), Dot(far, out.Eye.Z)});
		normals.push_back(turned);
	}
	for (const ShapeSection& section : mesh.Sections)
	{
		const Vec3 color = gun ? Metal[std::min(static_cast<int>(section.Slot), 7)] : tint;
		for (size_t i = 0; i + 2 < section.Indices.size(); i += 3)
		{
			const size_t k[3] = {static_cast<size_t>(section.Indices[i]), static_cast<size_t>(section.Indices[i + 1]), static_cast<size_t>(section.Indices[i + 2])};
			double x[3], y[3];
			bool behind = false;
			for (int c = 0; c < 3; ++c)
			{
				const Vec3& p = points[k[c]];
				behind = behind || p.x * out.Nearer < 1.0;
				x[c] = out.W / 2.0 + f * p.y / p.x;
				y[c] = out.H / 2.0 - f * p.z / p.x;
			}
			const double area = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]);
			if (behind || std::fabs(area) < 1e-9) { continue; }
			const int x0 = std::max(0, static_cast<int>(std::min({x[0], x[1], x[2]}))), x1 = std::min(out.W - 1, static_cast<int>(std::ceil(std::max({x[0], x[1], x[2]}))));
			const int y0 = std::max(0, static_cast<int>(std::min({y[0], y[1], y[2]}))), y1 = std::min(out.H - 1, static_cast<int>(std::ceil(std::max({y[0], y[1], y[2]}))));
			for (int py = y0; py <= y1; ++py) for (int px = x0; px <= x1; ++px)
			{
				const double w1 = ((px - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (py - y[0])) / area, w2 = ((x[1] - x[0]) * (py - y[0]) - (px - x[0]) * (y[1] - y[0])) / area, w0 = 1 - w1 - w2;
				if (w0 < 0 || w1 < 0 || w2 < 0) { continue; }
				const double depth = out.Nearer / (w0 / points[k[0]].x + w1 / points[k[1]].x + w2 / points[k[2]].x);
				if (depth >= out.Depth[out.At(px, py)]) { continue; }
				out.Depth[out.At(px, py)] = depth;
				const Vec3 n = Normalized(normals[k[0]] * w0 + normals[k[1]] * w1 + normals[k[2]] * w2);
				const Vec3 back = Normalized(out.Eye.Turn({1.0, (px - out.W / 2.0) / f, (out.H / 2.0 - py) / f})) * -1.0;
				const double lit = .42 + .95 * std::max(Dot(n, Sun), 0.0), gleam = gun ? .22 * std::pow(std::max(Dot(n, Normalized(Sun + back)), 0.0), 30.0) : 0.0;
				out.Pixels[out.At(px, py)] = color * lit + Vec3{gleam, gleam, gleam};
			}
		}
	}
}

/** Over everything, as the game's canvas draws it. */
void DrawLine(Picture& out, const std::vector<HandLinePiece>& pieces)
{
	std::vector<double> cover(out.Pixels.size());
	const double half = out.W / 2.0;
	for (const HandLinePiece& p : pieces)
	{
		const double x0 = half + p.X0 * half, y0 = out.H / 2.0 + p.Y0 * half, x1 = half + p.X1 * half, y1 = out.H / 2.0 + p.Y1 * half, wide = std::max(p.Wide * half, 1.0) / 2;
		const double length = std::max((x1 - x0) * (x1 - x0) + (y1 - y0) * (y1 - y0), 1e-9);
		for (int y = std::max(0, static_cast<int>(std::min(y0, y1) - 3)); y <= std::min(out.H - 1, static_cast<int>(std::max(y0, y1) + 3)); ++y)
			for (int x = std::max(0, static_cast<int>(std::min(x0, x1) - 3)); x <= std::min(out.W - 1, static_cast<int>(std::max(x0, x1) + 3)); ++x)
			{
				const double t = Clamp(((x - x0) * (x1 - x0) + (y - y0) * (y1 - y0)) / length, 0.0, 1.0), off = std::hypot(x - x0 - t * (x1 - x0), y - y0 - t * (y1 - y0));
				cover[out.At(x, y)] = std::max(cover[out.At(x, y)], p.Alpha * Clamp(wide + .5 - off, 0.0, 1.0));
			}
	}
	for (size_t i = 0; i < cover.size(); ++i) { out.Pixels[i] = out.Pixels[i] * (1.0 - cover[i]) + Vec3{1.0, .86, .6} * (1.1 * cover[i]); }
}

struct Moment
{
	ShapeFrame Eye;
	double Fov = 90.0;
	BodyPlacements Body;
	ShapeFrame Gun;
	GunPose Pose;
	HandHold Front;
	double Change = 0.0, Nearer = 1.0;
	bool Flash = false;
	std::vector<HandLinePiece> Line, Outline;
};

struct Drawn
{
	WeaponId Id;
	decltype(MakeGunModel(WeaponId::M4A1)) Gun;
	std::vector<ShapeMesh> Mine, Theirs;
	ShapeMesh FrontHand, TriggerHand;
};

const Vec3 Skin{.52, .34, .24}, Sleeve{.12, .17, .25}, Trousers{.10, .10, .11}, Guard{.10, .12, .08};

void DrawGun(Picture& out, const Drawn& shapes, const Moment& now)
{
	for (int p = 0; p < GunPartCount; ++p)
	{
		if (now.Pose.Seen[p]) { Draw(out, shapes.Gun.Parts[p], now.Gun.Inside(now.Pose.Parts[p]), {}, true); }
	}
	if (now.Flash)
	{
		// Only a glow at the muzzle.
		const Vec3 far = now.Gun.Point({GetWeapon(shapes.Id).MuzzleForwardCm + 6.0, 0, 0}) - out.Eye.Origin;
		const double x = Dot(far, out.Eye.X), f = out.Scale(), cx = out.W / 2.0 + f * Dot(far, out.Eye.Y) / x, cy = out.H / 2.0 - f * Dot(far, out.Eye.Z) / x, size = f * 9.0 / x;
		for (int py = 0; py < out.H && x > 5.0; ++py) for (int px = 0; px < out.W; ++px)
		{
			const double r = std::hypot(px - cx, py - cy) / size;
			if (r < 3.0 && out.Depth[out.At(px, py)] > (x - 8.0) * out.Nearer) { out.Pixels[out.At(px, py)] += Vec3{2.2, 1.3, .5} * std::exp(-r * r * 2.0); }
		}
	}
}

void DrawBody(Picture& out, const Drawn& shapes, const Moment& now, bool ownEyes)
{
	for (int i = 0; i < static_cast<int>(BodyPiece::Count); ++i)
	{
		const BodyPiece piece = static_cast<BodyPiece>(i);
		const bool arm = piece >= BodyPiece::LeftUpperArm && piece <= BodyPiece::RightHand, hand = piece == BodyPiece::LeftHand || piece == BodyPiece::RightHand;
		if (ownEyes && !arm) { continue; }
		const int side = i - static_cast<int>(BodyPiece::LeftHand);
		const bool turned = hand && HandSwap::HandShare(side, now.Change) >= .5;
		const ShapeMesh& mesh = !hand ? shapes.Mine[static_cast<size_t>(i)] : (side == 0) != turned ? shapes.FrontHand : shapes.TriggerHand;
		const BodyPlacement& place = now.Body.Pieces[i];
		Draw(out, mesh, place.At, hand || piece == BodyPiece::Head ? Skin : i >= static_cast<int>(BodyPiece::LeftThigh) || piece == BodyPiece::Pelvis ? Trousers : Sleeve, false, turned, place.Length);
	}
}

GroundPoint Floor(double, double, double) { return {0.0, {0, 0, 1}}; }
}

int main(int count, char** given)
{
	const WeaponId id = static_cast<WeaponId>(count > 1 ? std::atoi(given[1]) : 0);
	const bool low = count > 2 && std::atoi(given[2]) == 0;
	const bool free = count > 2 && std::abs(std::atoi(given[2])) == 2;
	const int side = count > 2 && std::atoi(given[2]) < 0 ? -1 : 1, only = count > 3 ? std::atoi(given[3]) : -1; // one frame of it
	Carrier c;
	c.Plays = true;
	c.Around = low ? Counter(112.0, 45.0) : Wall(22.0 * side, side);
	c.Id = id;
	constexpr double Dt = 1.0 / 240;
	for (int i = 0; i < 360; ++i) { c.Step(Dt); }

	Drawn shapes{id, MakeGunModel(id), {}, {}, MakeBodyModel(BodyPiece::LeftHand, Attire::Player, HoldOf(id, true).Shape, {}), MakeBodyModel(BodyPiece::RightHand, Attire::Player, HoldOf(id, false).Shape, {})};
	for (int i = 0; i < static_cast<int>(BodyPiece::Count); ++i)
	{
		shapes.Mine.push_back(MakeBodyModel(static_cast<BodyPiece>(i), Attire::Player, HandShape::Relaxed, {}));
		shapes.Theirs.push_back(MakeBodyModel(static_cast<BodyPiece>(i), Attire::Crew, HandShape::Relaxed, {}));
	}
	Moment guard;
	{
		BodyPose stands;
		Gait legs;
		GaitInput in;
		for (int i = 0; i < 120; ++i) { legs.Update(stands, in, 1.0 / 60, Floor); }
		guard.Body = PlaceBody(stands, {});
		const ShapeFrame there{{430, 95.0 * side, 0}, {-1, 0, 0}, {0, -1, 0}, {0, 0, 1}};
		for (BodyPlacement& piece : guard.Body.Pieces) { piece.At = there.Inside(piece.At); }
	}

	struct Act { double Until, Roll; bool Button, Aim; double Yaw, Pitch; bool Fire; };
	// The hand is steered towards these angles against the view, right and up.
	const std::vector<Act> over = {
		{1.2, 0, false, false, 0, 0, false}, {2.6, 0, true, false, 0, 0, false}, {3.5, 0, true, false, 28, 8, false}, {4.5, 0, true, false, -24, -8, false}, {5.2, 0, true, false, 8, 0, false},
		{5.8, 0, true, false, 8, 0, true}, {6.2, 0, true, false, 8, 0, false}, {7.6, 0, true, true, 0, 0, false}, {8.8, 0, true, false, 8, 0, false}, {10.0, 0, false, false, 0, 0, false}};
	// Without the button: down behind the wall, half way up past the edge, up to aim, and down again with the aim held.
	const std::vector<Act> carried = {{1.0, 0, false, false, 0, 0, false}, {2.4, 26, false, false, 0, 0, false}, {3.4, 26, false, true, 0, 0, false}, {4.6, 0, false, true, 0, 0, false}, {5.4, 0, false, false, 0, 0, false}};
	const std::vector<Act> round = {
		{1.2, 0, false, false, 0, 0, false}, {2.4, 0, true, false, 0, 0, false}, {3.3, 18, true, false, 33, 6, false}, {4.3, -8, true, false, -18, -6, false}, {5.0, 4, true, false, 9, 1, false},
		{5.6, 4, true, false, 9, 1, true}, {6.0, 4, true, false, 9, 1, false}, {7.6, 27, true, true, 0, 0, false}, {8.8, 27, true, false, 9, 1, false}, {10.0, 0, false, false, 0, 0, false}};
	std::vector<Moment> film;
	Gait gait;
	BodyPose pose;
	HandLine line;
	GunOutline outline;
	ShotKick recoil;
	double sinceShot = 1.0, time = 0.0;
	for (const Act& act : low ? over : free ? carried : round)
	{
		for (; time < act.Until; time += Dt)
		{
			c.Roll += Clamp(act.Roll * side - c.Roll, -70.0 * Dt, 70.0 * Dt);
			c.Button = act.Button;
			c.Aiming = act.Aim;
			if (c.Shot.Steers() && (c.Peek.Settled() || c.Shot.Top().Settled()))
			{
				const double speed = CornerTuning::HandSpeed, most = (act.Fire ? 6.0 : 70.0) * Dt; // nobody holds against a burst at once
				c.Shot.Turn(Clamp((act.Yaw * side - c.Shot.YawDeg()) * 6.0 * Dt, -most, most) / speed, Clamp((act.Pitch - c.Shot.PitchDeg()) * 6.0 * Dt, -most, most) / speed);
			}
			sinceShot += Dt;
			c.Shots = act.Fire && sinceShot > 60.0 / GetWeapon(id).RoundsPerMinute && (c.Peek.Settled() || c.Shot.Top().Settled()) && c.Hands.CanFire() ? 1 : 0;
			if (c.Shots)
			{
				sinceShot = 0.0;
				recoil.Shot(id, GetWeapon(id).MuzzleRiseDeg() * c.ClimbHeld() / .85, c.Lean, true, [] { return .5; });
			}
			const double yawed = recoil.YawDeg(), pitched = recoil.PitchDeg();
			const ShotKick::Turn thrown = recoil.Update(Dt);
			c.Shot.Kick(thrown.Yaw + recoil.YawDeg() - yawed, thrown.Pitch + recoil.PitchDeg() - pitched); // the part that comes back by itself as well
			c.Step(Dt);
			line.Update(std::max(c.Peek.Blind(), c.Shot.Top().Share()), c.Aiming, Dt);
			pose.Lean.AngleDeg = c.Lean;
			pose.Lean.Posture = c.Posture();
			pose.HandsAside = c.Aside;
			GaitInput in;
			in.Hold = 1.0;
			in.Aim = c.Ads;
			in.Corner = c.Peek.Seen().Side;
			in.Hunch = c.Shot.Hunched();
			in.Side = 1.0 - 2.0 * HandSwap::Crossed(c.Change);
			gait.Update(pose, in, Dt, Floor);
			if (std::floor(time * Fps) == std::floor((time + Dt) * Fps)) { continue; }
			Moment now;
			const ShapeFrame tilt = TurnedFrame({}, {0, 0, c.Lean});
			now.Eye = {LeanPose{c.Lean, c.Posture()}.Eye(), tilt.X, tilt.Y, tilt.Z};
			now.Fov = Lerp(90.0, 65.0, AimPathAt(id, c.Ads).Share * c.Handling.Level());
			now.Gun = c.Gun;
			now.Pose = c.Handling.Pose();
			now.Front = now.Pose.Left;
			now.Change = c.Change;
			now.Nearer = c.Near.Share();
			now.Flash = sinceShot < 1.0 / Fps;
			GunHold hold;
			hold.Id = id;
			hold.Firmness = 1.0;
			hold.Gun = c.Gun;
			hold.Left = &now.Front;
			BodyPose held = pose;
			now.Body = HoldEitherWay(held, hold, c.Change).Places;
			const ShapeFrame muzzle = PersonRig::SeenFrom(now.Eye, {c.Muzzle, c.Gun.X, c.Gun.Y, c.Gun.Z});
			now.Line = line.Draw(muzzle.Origin, muzzle.X, now.Fov);
			now.Outline = outline.Draw(id, PersonRig::SeenFrom(now.Eye, now.Gun), now.Pose, now.Fov, line.Strength(), [&](const Vec3& at)
			{
				const double far = Length(at);
				return c.Around(now.Eye.Origin, now.Eye.Turn(at) * (1.0 / far), far) < far - .01;
			});
			film.push_back(now);
		}
	}

	constexpr int W = 1280, H = 720, InW = 460, InH = 320;
	const ShapeFrame outside = [&]
	{
		const Vec3 at{-150, 165.0 * side, 235}, x = Normalized(Vec3{60, 32.0 * side, 118} - at), y = Normalized(Cross({0, 0, 1}, x));
		return ShapeFrame{at, x, y, Cross(x, y)};
	}();
	std::vector<std::vector<unsigned char>> done(film.size());
	std::atomic<size_t> next{0};
	std::vector<std::thread> workers;
	for (int w = 0; w < 4; ++w)
	{
		workers.emplace_back([&]
		{
			for (size_t n = next++; n < film.size(); n = next++)
			{
				if (only >= 0 && static_cast<size_t>(only) != n) { continue; }
				const Moment& now = film[n];
				Picture eye(W, H, now.Fov, now.Eye), other(InW, InH, 68.0, outside);
				for (Picture* p : {&eye, &other})
				{
					Room(*p, c.Around);
					for (int i = 0; i < static_cast<int>(BodyPiece::Count); ++i) { Draw(*p, shapes.Theirs[static_cast<size_t>(i)], guard.Body.Pieces[i].At, i ? Guard : Vec3{.09, .09, .08}, false, false, guard.Body.Pieces[i].Length); }
					eye.Nearer = now.Nearer;
					DrawBody(*p, shapes, now, p == &eye);
					DrawGun(*p, shapes, now);
				}
				DrawLine(eye, now.Line);
				DrawLine(eye, now.Outline);
				std::vector<unsigned char>& bytes = done[n];
				bytes.resize(W * H * 3);
				for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x)
				{
					const int left = side > 0 ? 16 : W - InW - 16, ix = x - left, iy = y - 16;
					const bool in = ix >= 0 && iy >= 0 && ix < InW && iy < InH, rim = !in && ix >= -2 && iy >= -2 && ix < InW + 2 && iy < InH + 2;
					const Vec3 p = in ? other.Pixels[other.At(ix, iy)] : rim ? Vec3{.8, .8, .8} : eye.Pixels[eye.At(x, y)];
					const auto byte = [](double v) { return static_cast<unsigned char>(255 * std::pow(Clamp(v, 0.0, 1.0), 1 / 2.2)); };
					unsigned char* to = &bytes[static_cast<size_t>((y * W + x) * 3)];
					to[0] = byte(p.x);
					to[1] = byte(p.y);
					to[2] = byte(p.z);
				}
			}
		});
	}
	for (std::thread& worker : workers) { worker.join(); }
	for (const auto& bytes : done) { std::fwrite(bytes.data(), 1, bytes.size(), stdout); }
	return 0;
}
