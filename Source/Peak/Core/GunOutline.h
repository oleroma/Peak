// The outline of a gun that is held where a wall hides it. Whoever holds it feels where it is, and the line round it stands for
// that, as HandLine does for where it points. Only what the wall hides is drawn, and it is worked out from the gun alone.
//
// It is made from the gun's own shape: a small picture of it as the eye has it, and the line round that. So it needs no material
// and no extra pass, and costs the same on every graphics card.
#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

#include "HandLine.h"
#include "WeaponModels.h"
#include "WeaponMotion.h"

namespace PeakCore
{
namespace HandLineTuning
{
inline TunedSwitch Outlined{"Corners", "Gun outline", true, "The outline of your gun where a wall hides it, while you shoot round a corner."};
}

class GunOutline
{
public:
	/**
	 * Gun is where it is as the eye has it: x ahead, y right, z up, cm. Hidden is asked for points in the same measure, some
	 * dozens of them: whether something stands between the eye and there. The rest is as for HandLine::Draw.
	 */
	template <typename HiddenFunction>
	std::vector<HandLinePiece> Draw(WeaponId id, const ShapeFrame& gun, const GunPose& pose, double fovDeg, double strength, HiddenFunction&& hidden)
	{
		std::vector<HandLinePiece> out;
		if (strength <= 0.0 || !HandLineTuning::Outlined)
		{
			return out;
		}
		if (!Fits || id != Id)
		{
			Take(id);
		}
		if (!Picture(gun, pose, 1.0 / std::tan(Clamp(fovDeg, 20.0, 150.0) * .5 * DegToRad)))
		{
			return out;
		}
		constexpr double Wide = .0017;
		std::vector<signed char> asked(static_cast<size_t>((Across / Block + 1) * (Down / Block + 1)), static_cast<signed char>(-1));
		for (int y = 0; y + 1 < Down; ++y) for (int x = 0; x + 1 < Across; ++x)
		{
			// Where the edge of the gun crosses the sides of the square between four points of the picture.
			const size_t here = static_cast<size_t>(y * Across + x), below = here + static_cast<size_t>(Across);
			const double at[4] = {Soft[here], Soft[here + 1], Soft[below + 1], Soft[below]};
			if ((at[0] > .5) == (at[1] > .5) && (at[1] > .5) == (at[2] > .5) && (at[2] > .5) == (at[3] > .5))
			{
				continue;
			}
			const double cx[4] = {0, 1, 1, 0}, cy[4] = {0, 0, 1, 1};
			double px[4], py[4];
			int found = 0;
			for (int i = 0; i < 4; ++i)
			{
				const int next = (i + 1) % 4;
				if ((at[i] > .5) != (at[next] > .5))
				{
					const double t = (.5 - at[i]) / (at[next] - at[i]);
					px[found] = Left + Cell * (x + Lerp(cx[i], cx[next], t));
					py[found++] = Top + Cell * (y + Lerp(cy[i], cy[next], t));
				}
			}
			signed char& known = asked[static_cast<size_t>(y / Block * (Across / Block + 1) + x / Block)];
			if (known < 0)
			{
				const double depth = Near(x, y);
				known = depth < 1e8 && hidden(Vec3{depth, px[0] * depth / Scale, -py[0] * depth / Scale}) ? 1 : 0;
			}
			for (int i = 0; known > 0 && i + 1 < found; i += 2)
			{
				out.push_back({px[i], py[i], px[i + 1], py[i + 1], Wide, .75 * strength});
			}
		}
		return out;
	}

private:
	static constexpr int Finest = 120, Block = 4;

	void Take(WeaponId id)
	{
		const WeaponModels::GunModel model = MakeGunModel(id);
		for (int p = 0; p < GunPartCount; ++p)
		{
			Corners[p].clear();
			Triangles[p].clear();
			for (const ShapeVertex& v : model.Parts[p].Vertices) { Corners[p].push_back(v.At); }
			for (const ShapeSection& s : model.Parts[p].Sections) { Triangles[p].insert(Triangles[p].end(), s.Indices.begin(), s.Indices.end()); }
		}
		Id = id;
		Fits = true;
	}

	bool Picture(const ShapeFrame& gun, const GunPose& pose, double scale)
	{
		constexpr double Nearest = 4.0, Edge = 1.15; // a little more than the screen, or its border would count as the gun's
		Scale = scale;
		double low[2] = {1e9, 1e9}, high[2] = {-1e9, -1e9};
		for (int p = 0; p < GunPartCount; ++p)
		{
			Seen[p].clear();
			if (!pose.Seen[p]) { continue; }
			const ShapeFrame part = gun.Inside(pose.Parts[p]);
			for (const Vec3& corner : Corners[p])
			{
				const Vec3 at = part.Point(corner);
				Seen[p].push_back(at.x > Nearest ? Vec3{at.x, scale * at.y / at.x, -scale * at.z / at.x} : Vec3{});
				if (at.x > Nearest)
				{
					const Vec3& s = Seen[p].back();
					low[0] = std::min(low[0], s.y);
					low[1] = std::min(low[1], s.z);
					high[0] = std::max(high[0], s.y);
					high[1] = std::max(high[1], s.z);
				}
			}
		}
		for (int i = 0; i < 2; ++i)
		{
			low[i] = std::max(low[i], -Edge);
			high[i] = std::min(high[i], Edge);
		}
		if (high[0] <= low[0] || high[1] <= low[1])
		{
			return false;
		}
		Cell = std::max({high[0] - low[0], high[1] - low[1], .02}) / Finest;
		Left = low[0] - 3.0 * Cell;
		Top = low[1] - 3.0 * Cell;
		Across = static_cast<int>((high[0] - low[0]) / Cell) + 7;
		Down = static_cast<int>((high[1] - low[1]) / Cell) + 7;
		Depth.assign(static_cast<size_t>(Across * Down), 1e9);
		for (int p = 0; p < GunPartCount; ++p)
		{
			for (size_t i = 0; pose.Seen[p] && i + 2 < Triangles[p].size(); i += 3)
			{
				Fill(Seen[p][static_cast<size_t>(Triangles[p][i])], Seen[p][static_cast<size_t>(Triangles[p][i + 1])], Seen[p][static_cast<size_t>(Triangles[p][i + 2])]);
			}
		}
		Soften();
		return true;
	}

	/** One triangle: how far, right and down. */
	void Fill(const Vec3& a, const Vec3& b, const Vec3& c)
	{
		if (a.x <= 0.0 || b.x <= 0.0 || c.x <= 0.0)
		{
			return;
		}
		const double ax = (a.y - Left) / Cell, ay = (a.z - Top) / Cell, bx = (b.y - Left) / Cell, by = (b.z - Top) / Cell, cx = (c.y - Left) / Cell, cy = (c.z - Top) / Cell;
		const double area = (bx - ax) * (cy - ay) - (cx - ax) * (by - ay);
		if (std::fabs(area) < 1e-9)
		{
			return;
		}
		const auto cell = [](double v, int most) { return static_cast<int>(Clamp(v, 0.0, static_cast<double>(most - 1))); };
		const int x0 = cell(std::ceil(std::min({ax, bx, cx})), Across), x1 = cell(std::floor(std::max({ax, bx, cx})), Across);
		const int y0 = cell(std::ceil(std::min({ay, by, cy})), Down), y1 = cell(std::floor(std::max({ay, by, cy})), Down);
		const double far = std::min({a.x, b.x, c.x});
		for (int y = y0; y <= y1; ++y) for (int x = x0; x <= x1; ++x)
		{
			const double v = ((x - ax) * (cy - ay) - (cx - ax) * (y - ay)) / area, w = ((bx - ax) * (y - ay) - (x - ax) * (by - ay)) / area;
			if (v >= 0.0 && w >= 0.0 && v + w <= 1.0)
			{
				double& there = Depth[static_cast<size_t>(y * Across + x)];
				there = std::min(there, far);
			}
		}
	}

	bool In(int x, int y) const { return x >= 0 && y >= 0 && x < Across && y < Down && Depth[static_cast<size_t>(y * Across + x)] < 1e8; }
	/** How much of the place around each point is gun, so that the line has no steps. */
	void Soften()
	{
		Soft.assign(Depth.size(), 1e-4); // never exactly half
		for (int y = 1; y + 1 < Down; ++y) for (int x = 1; x + 1 < Across; ++x)
		{
			const size_t at = static_cast<size_t>(y * Across + x);
			if (Depth[at] > 1e8) { continue; }
			for (int j = -1; j <= 1; ++j) for (int i = -1; i <= 1; ++i) { Soft[static_cast<size_t>((y + j) * Across + x + i)] += (i == 0 ? 2 : 1) * (j == 0 ? 2 : 1) / 16.0; }
		}
	}
	double Near(int x, int y) const
	{
		double least = 1e9;
		for (int j = -1; j <= 2; ++j) for (int i = -1; i <= 2; ++i) { least = In(x + i, y + j) ? std::min(least, Depth[static_cast<size_t>((y + j) * Across + x + i)]) : least; }
		return least;
	}

	WeaponId Id = WeaponId::M4A1;
	bool Fits = false;
	std::vector<Vec3> Corners[GunPartCount], Seen[GunPartCount];
	std::vector<int> Triangles[GunPartCount];
	std::vector<double> Depth, Soft;
	double Scale = 1.0, Cell = 1.0, Left = 0.0, Top = 0.0;
	int Across = 0, Down = 0;
};
}
