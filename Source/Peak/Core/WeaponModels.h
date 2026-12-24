// The guns as they are drawn: the shapes of the real ones, on the measurements of Weapons.h. The sights stand exactly
// where the aiming code looks through them, and rear apertures and notches are as wide as there.
// What moves on the real gun is a mesh of its own, all in the gun's frame; WeaponMotion.h says where each part is.
// Side views are read as x and z in centimetres, x forward along the bore, origin at the bore over the trigger.
#pragma once

#include "Shapes.h"
#include "Weapons.h"

namespace PeakCore
{
/** The pieces of a gun that move on their own. The handle is what the left hand works: the pump, or the MP5's cocking handle. */
enum class GunPart : uint8_t { Body, Bolt, Magazine, Handle, Trigger, Count };
inline constexpr int GunPartCount = static_cast<int>(GunPart::Count);

/** Finishes that only show on the parts of the player's own gun. They follow the five of WeaponShapes. */
enum class GunFinish : int { Brass = 5, Hull, Hole, Count };

namespace WeaponModels
{
using namespace Shapes;
using WeaponShapes::Black;
using WeaponShapes::Grey;
using WeaponShapes::Paint;
using WeaponShapes::Polymer;
using WeaponShapes::Wood;

inline constexpr int Brass = static_cast<int>(GunFinish::Brass), Hull = static_cast<int>(GunFinish::Hull), Hole = static_cast<int>(GunFinish::Hole);

/** A gun in its parts, and once more in one piece for everybody who is not looking down on it. */
struct GunModel
{
	ShapeMesh Parts[GunPartCount];
	ShapeMesh Whole;
};

class GunBuilder
{
public:
	GunBuilder& Into(GunPart part)
	{
		Now = static_cast<int>(part);
		return *this;
	}
	GunBuilder& Add(const Solid& solid, int slot, double creaseDeg = 56.0)
	{
		Whole.Add(solid, slot, creaseDeg);
		return AddInside(solid, slot, creaseDeg);
	}
	GunBuilder& AddBoth(Solid solid, int slot, double creaseDeg = 56.0)
	{
		Add(solid, slot, creaseDeg);
		return Add(solid.Mirror(), slot, creaseDeg);
	}
	/** Only seen while something is open or taken out, so the gun in one piece goes without. */
	GunBuilder& AddInside(const Solid& solid, int slot, double creaseDeg = 56.0)
	{
		Parts[Now].Add(solid, slot, creaseDeg);
		return *this;
	}
	GunModel Result() const
	{
		GunModel out;
		for (int i = 0; i < GunPartCount; ++i)
		{
			out.Parts[i] = Parts[i].Result();
		}
		out.Whole = Whole.Result();
		return out;
	}

private:
	ShapeBuilder Parts[GunPartCount], Whole;
	int Now = 0;
};

/** The section of a receiver where a window is cut into its right side, from the right half of the whole section. */
inline Outline Notched(const Outline& right, double low, double high, double depth)
{
	Outline out;
	const auto edge = [&](double v)
	{
		for (size_t i = 0; i + 1 < right.size(); ++i)
		{
			if (right[i].v <= v && right[i + 1].v >= v)
			{
				return Corner{Lerp(right[i].u, right[i + 1].u, (v - right[i].v) / std::max(right[i + 1].v - right[i].v, 1e-9)), v};
			}
		}
		return right.back();
	};
	for (const Corner& c : right)
	{
		if (c.v < low - .02)
		{
			out.push_back(c);
		}
	}
	out.push_back(edge(low));
	out.push_back({depth, low});
	out.push_back({depth, high});
	out.push_back(edge(high));
	for (const Corner& c : right)
	{
		if (c.v > high + .02)
		{
			out.push_back(c);
		}
	}
	for (size_t i = right.size(); i-- > 0;)
	{
		out.push_back({-right[i].u, right[i].v});
	}
	return out;
}

/** A cartridge lying along x with its base at 0, or the empty case. */
inline ShapeMesh CartridgeShape(WeaponId id, bool fired)
{
	ShapeBuilder out;
	if (id == WeaponId::M870)
	{
		out.Add(Lathe({{0, 1.0}, {.1, 1.12}, {.25, 1.12}, {.3, 1.03}, {1.5, 1.03}, {1.55, .98}}, 14), Brass);
		out.Add(fired ? Tube(1.5, 6.6, 1.0, .85, 1.5, .08, 14) : Lathe({{1.5, 1.0}, {5.7, 1.0}, {5.85, .9}, {5.85, .6}, {5.7, .4}, {5.7, 0}}, 14), Hull);
		return out.Result();
	}
	struct CaseSize { double Base, Neck, Shoulder, Length, Bullet; };
	const CaseSize s = id == WeaponId::M4A1 ? CaseSize{.48, .32, 3.65, 4.5, 5.74} : id == WeaponId::AKM ? CaseSize{.57, .43, 3.05, 3.87, 5.6} : CaseSize{.49, .48, 1.0, 1.9, 2.9};
	out.Add(Lathe({{0, s.Base * .85}, {.06, s.Base}, {.14, s.Base}, {.2, s.Base * .84}, {.3, s.Base * .84}, {.38, s.Base}, {s.Shoulder - .3, s.Base * .96},
		{s.Shoulder + .1, s.Neck}, {s.Length, s.Neck}, {s.Length, s.Neck * .8}, {s.Length - .5, s.Neck * .8}, {s.Length - .5, 0}}, 10), Brass);
	if (!fired)
	{
		out.Add(Lathe({{s.Length - .3, s.Neck * .97}, {Lerp(s.Length, s.Bullet, .45), s.Neck * .85}, {Lerp(s.Length, s.Bullet, .8), s.Neck * .5}, {s.Bullet, 0}}, 10), Brass);
	}
	return out.Result();
}

/** A round on top of an open magazine: the case, and the bullet in front of it. */
inline Solid TopRound(double x0, double x1, double y, double z, double radius)
{
	return Lathe({{x0, radius * .9}, {x0 + .1, radius}, {Lerp(x0, x1, .68), radius * .95}, {Lerp(x0, x1, .75), radius * .7}, {Lerp(x0, x1, .9), radius * .5}, {x1, 0}}, 8).Move({0, y, z});
}

/** A pin across the gun. */
inline Solid Pin(double x, double z, double y0, double y1, double radius, int around = 10)
{
	const double bevel = std::min(radius * .3, (y1 - y0) * .2);
	return Rod(y0, y1, radius, bevel, around).Warp([&](const Vec3& p) { return Vec3{x + p.y, p.x, z + p.z}; });
}

/** A rod along the gun that is not on the bore. */
inline Solid RodAt(double x0, double x1, double y, double z, double radius, double bevel, int around)
{
	return Rod(x0, x1, radius, bevel, around).Move({0, y, z});
}

/** A ring to look through. */
inline Solid Aperture(double x, double z, double innerRadius, double wall, double depth, int around)
{
	const double in = innerRadius, out = innerRadius + wall, d = depth / 2;
	return Lathe({{x - d, in}, {x - d, out}, {x + d, out}, {x + d, in}}, around, true).Move({0, 0, z});
}

/** A grip: slices from the top to the bottom, leaning back like the hand that holds it. */
struct GripSlice
{
	double X, Z, Front, Side;
};
inline Solid Grip(const std::vector<GripSlice>& rows, double power, double roundEnd)
{
	std::vector<Slice> slices;
	for (const GripSlice& row : rows)
	{
		slices.push_back({{row.X, 0, row.Z}, row.Side, row.Front, power});
	}
	return Limb(slices, {1, 0, 0}, 14, 0.0, roundEnd);
}

/** A stock: slices that stand upright, given by their top and bottom edge. */
struct StockSlice
{
	double X, Bottom, Top, Side;
};
inline Solid Stock(const std::vector<StockSlice>& rows, double power, int around = 14)
{
	std::vector<Slice> slices;
	for (const StockSlice& row : rows)
	{
		slices.push_back({{row.X, 0, (row.Bottom + row.Top) / 2}, row.Side, (row.Top - row.Bottom) / 2, power, {-1, 0, 0}});
	}
	return Limb(slices, {0, 0, 1}, around);
}

/** The middle line of a magazine that bends forward, as in WeaponShapes::AddMagazine. */
struct MagazineLine
{
	double X, Z, Length, FirstDeg, StepDeg;
	int Pieces;

	/** A point t of the way down, off to the front by the given distance. */
	Corner At(double t, double front) const
	{
		double x = X, z = Z, angle = FirstDeg;
		const double pieces = t * Pieces;
		constexpr double Fine = .25;
		for (double done = 0.0; done < pieces - 1e-9; done += Fine)
		{
			// Bends evenly instead of from piece to piece.
			angle = FirstDeg + StepDeg * (done + Fine / 2 - .5);
			x += Length * Fine * std::sin(angle * DegToRad);
			z -= Length * Fine * std::cos(angle * DegToRad);
		}
		return {x + front * std::cos(angle * DegToRad), z + front * std::sin(angle * DegToRad)};
	}
	Outline Body(double depth, int rows, double from = 0.0, double to = 1.0) const
	{
		Outline out;
		for (int i = 0; i <= rows; ++i)
		{
			out.push_back(At(Lerp(from, to, static_cast<double>(i) / rows), depth / 2));
		}
		for (int i = rows; i >= 0; --i)
		{
			out.push_back(At(Lerp(from, to, static_cast<double>(i) / rows), -depth / 2));
		}
		return out;
	}
	Outline Line(double front, int rows, double from, double to) const
	{
		Outline out;
		for (int i = 0; i <= rows; ++i)
		{
			out.push_back(At(Lerp(from, to, static_cast<double>(i) / rows), front));
		}
		return out;
	}
};

inline GunModel M4A1()
{
	GunBuilder gun;
	// Upper receiver: straight sides, shoulders that run up to the rail.
	const Outline upper{{1.45, -1.5}, {1.55, -1.2}, {1.55, .7}, {1.3, 1.6}, {.95, 2.0}, {.8, 2.5}};
	gun.Add(Bar(Symmetric(upper), -9, 1.75, 0), Black);
	gun.Add(Bar(Notched(upper, -.8, 1.0, .5), 1.75, 7.65, 0), Black);
	gun.Add(Bar(Symmetric(upper), 7.65, 10.5, 0), Black);
	gun.AddInside(SharpBox({1.8, .4, -.77}, {7.6, .56, .97}), Hole);
	Outline rail{{-9, 2.35}, {10.5, 2.35}};
	for (int tooth = 19; tooth > 0; --tooth)
	{
		// Slots of 5 mm every 10 mm, and low under the rear sight.
		const double x = -9.1 + tooth;
		rail.push_back({x + .55, 3.08});
		rail.push_back({x + .05, 3.08});
		rail.push_back({x, 2.75});
		rail.push_back({x - .4, 2.75});
	}
	rail.erase(rail.begin() + 2, rail.begin() + 3);
	rail.insert(rail.begin() + 2, {10.5, 3.08});
	gun.Add(Plate(rail, -1.06, 1.06, 0), Black, 30);
	gun.Add(BevelBox({-10.6, -1.0, 1.3}, {-8.6, 1.0, 2.0}, .15), Black);                          // charging handle
	gun.Add(BevelBox({-10.9, -1.9, 1.35}, {-9.9, 1.9, 1.95}, .18), Black);
	gun.Add(Rod(0, 3, .62, .12, 12).Warp([](const Vec3& p) { return RotateAround(p, {0, 0, 1}, -.45) + Vec3{-7.4, 2.3, .45}; }), Black); // forward assist
	gun.Add(Plate({{-.4, -.6}, {1.5, -.6}, {1.5, 1.1}, {.7, 1.1}}, 1.4, 2.05, .15), Black);       // case deflector
	// The bolt carrier in the ejection port, with the bolt's head and the extractor in front.
	gun.Into(GunPart::Bolt);
	gun.Add(BevelBox({1.8, .62, -.74}, {5.9, 1.48, .94}, .14), Grey);
	gun.Add(RodAt(5.8, 7.62, .72, .1, .72, .08, 12), Grey);
	gun.Add(BevelBox({2.4, 1.4, .25}, {5.2, 1.53, .5}, .04), Grey);
	gun.AddInside(BevelBox({-1.5, .62, -.74}, {1.85, 1.44, .94}, .14), Grey);
	gun.Into(GunPart::Body);
	gun.Add(BevelBox({1.7, 1.4, -1.35}, {7.8, 1.85, -.85}, .1), Black);                           // its open cover
	// Lower receiver, magazine well, and the controls.
	gun.Add(Plate({{-9.6, 1.1}, {-8.7, 1.1}, {-8.2, -1.4}, {4, -1.4}, {4, -4.2}, {-6.4, -4.5}, {-8.2, -4.2}, {-9.9, -1.6}}, -1.25, 1.25, .2), Black);
	gun.Add(Plate({{3.1, -1.4}, {10.2, -1.4}, {10.25, -6.6}, {10.45, -7.3}, {3.0, -7.3}, {2.9, -4.4}}, -1.48, 1.48, .22), Black);
	gun.Add(BevelBox({9.4, -.75, -2.6}, {10.9, .75, -1.3}, .2), Black);                           // front pivot lug
	gun.Add(Pin(9.2, -2.0, -1.6, 1.6, .33), Black);
	gun.Add(Pin(-7.4, -2.0, -1.4, 1.4, .33), Black);
	gun.Add(Pin(2.2, -3.2, 1.2, 1.55, .42), Grey);                                                // magazine catch
	gun.Add(Plate({{2.2, -1.6}, {3.6, -1.7}, {3.5, -3.0}, {3.0, -3.3}, {2.6, -2.6}}, -1.85, -1.2, .1), Grey); // bolt catch
	gun.Add(Pin(-4.6, -2.7, -1.6, 1.4, .45), Black);
	gun.Add(Plate({{-5.0, -2.3}, {-5.0, -3.1}, {-2.7, -2.75}, {-2.7, -2.45}}, -1.75, -1.4, .08), Black); // selector
	gun.Add(Strip({{3.3, -7.0}, {-2.4, -7.0}, {-3.6, -6.5}, {-4.2, -5.4}}, .32, -.55, .55), Black);
	gun.Into(GunPart::Trigger);
	gun.Add(Strip({{-.5, -4.2}, {-.25, -5.0}, {-.3, -5.7}, {.0, -6.3}, {.35, -6.6}}, .45, -.33, .33), Grey, 60);
	gun.Into(GunPart::Body);
	gun.Add(Grip({{-3.9, -3.9, 1.75, 1.25}, {-4.7, -5.4, 1.75, 1.2}, {-5.1, -6.7, 1.95, 1.3}, {-5.55, -7.5, 1.7, 1.3}, {-6.2, -9.4, 1.75, 1.38}, {-7.1, -11.8, 1.85, 1.38}, {-7.6, -13.1, 1.95, 1.35}}, 2.5, .25), Polymer);
	// Magazine with its long ribs and floor plate.
	gun.AddInside(SharpBox({3.35, -1.24, -7.33}, {9.9, 1.24, -7.2}), Hole);                       // the open well
	gun.Into(GunPart::Magazine);
	const MagazineLine line{6.6, -6.6, 6, 3, 10, 2};
	gun.AddInside(BevelBox({3.64, -1.12, -6.9}, {9.5, 1.12, -2.3}, .15), Grey);                   // what is hidden in the well
	gun.AddInside(TopRound(3.9, 9.3, -.3, -2.1, .48), Brass);
	gun.AddInside(TopRound(3.9, 9.3, .45, -2.5, .48), Brass);
	gun.Add(Plate(line.Body(6.0, 5), -1.13, 1.13, .22), Grey);
	gun.Add(Strip(line.Line(.9, 5, .06, .93), .5, -1.24, 1.24), Grey, 60);
	gun.Add(Strip(line.Line(-1.2, 5, .06, .93), .5, -1.24, 1.24), Grey, 60);
	gun.Add(Plate(line.Body(6.5, 1, .965, 1.02), -1.3, 1.3, .1), Grey);
	gun.Into(GunPart::Body);
	// Handguard: ribbed oval between the delta ring and the front cap.
	gun.Add(Lathe({{10.4, 1.7}, {10.7, 2.25}, {11.5, 2.4}, {12.3, 2.05}, {12.5, 1.8}}, 18), Black);
	Outline guard{{12.4, 2.2}, {12.7, 2.4}};
	for (int rib = 0; rib < 8; ++rib)
	{
		const double x = 13.4 + rib * 1.72;
		for (const Corner& c : {Corner{x, 2.4}, Corner{x + .25, 2.62}, Corner{x + .85, 2.62}, Corner{x + 1.1, 2.4}})
		{
			guard.push_back({c.u, c.v * (1.0 - .06 * rib / 7.0)});
		}
	}
	guard.push_back({28.0, 2.2});
	guard.push_back({28.4, 1.95});
	gun.Add(Lathe(guard, 16, false, 1.0, 1.08), Polymer, 60);
	gun.Add(Rod(28.2, 28.9, 1.95, .15, 16), Black);
	// Barrel with the thinner step, flash hider with slots.
	gun.Add(Lathe({{28.4, .95}, {33.6, .95}, {33.8, .74}, {38.6, .74}, {38.8, .92}, {45.9, .92}, {46.0, .8}, {46.3, .8}}, 14), Black);
	gun.Add(Lathe({{46.2, .85}, {46.4, 1.1}, {47.4, 1.1}, {47.4, .6}}, 14), Black);
	Outline cage;
	for (int i = 0; i < 28; ++i)
	{
		// Four slots of the cage are open to the sky, the bottom is closed so no dust flies up.
		const double a = 2.0 * Pi * (i + .5) / 28, up = std::cos(a);
		const double r = up > -.5 && i % 4 < 2 ? .62 : 1.1;
		cage.push_back({r * std::sin(a), r * std::cos(a)});
	}
	gun.Add(Bar(cage, 47.3, 49.7, 0), Black, 40);
	gun.Add(Tube(49.6, 50.5, 1.1, .5, .7, .12, 14), Black);
	// Front sight: the A-shaped tower, its protective ears and the post.
	gun.Add(Plate({{29.3, -1.3}, {30.2, -1.35}, {31.2, -1.35}, {33.4, -1.2}, {33.4, 1.0}, {32.9, 1.4}, {29.8, 1.4}, {29.3, 1.0}}, -.95, .95, .2), Black);
	gun.Add(Strip({{29.6, .8}, {30.3, 2.9}, {30.75, 4.7}, {30.8, 5.3}}, .62, -.5, .5), Black);
	gun.Add(Strip({{33.2, .8}, {32.1, 2.9}, {31.4, 4.7}, {31.2, 5.3}}, .62, -.5, .5), Black);
	gun.Add(BevelBox({30.35, -.85, 4.5}, {31.65, .85, 5.1}, .12), Black);
	gun.AddBoth(Plate({{30.35, 4.7}, {31.65, 4.7}, {31.5, 6.2}, {31.2, 7.0}, {30.75, 7.0}, {30.45, 6.2}}, .6, .9, .07), Black);
	gun.Add(BevelBox({30.9, -.11, 4.9}, {31.1, .11, 6.6}, .03), Grey);
	gun.Add(RodAt(30.78, 30.92, 0, 6.44, .12, .02, 10), Paint);
	gun.Add(Plate({{34.6, -.7}, {36.6, -.7}, {36.6, -1.5}, {36.2, -1.75}, {34.6, -1.75}}, -.45, .45, .1), Black); // bayonet lug
	gun.Add(Strip({{30.2, -1.2}, {29.9, -2.0}, {30.6, -2.6}, {31.6, -2.6}, {32.2, -2.0}, {31.9, -1.2}}, .28, -.2, .2), Black); // sling swivel
	// Rear sight.
	gun.Add(Plate({{-7.7, 2.7}, {-3.9, 2.7}, {-4.2, 3.6}, {-4.9, 4.0}, {-6.9, 4.0}, {-7.6, 3.4}}, -1.1, 1.1, .15), Black);
	gun.Add(BevelBox({-6.15, -.45, 3.8}, {-5.45, .45, 5.85}, .1).Warp([](const Vec3& p) { return Vec3{p.x, p.y * (p.z < 5 ? 1.7 : .9), p.z}; }), Black);
	gun.Add(Aperture(-5.8, 6.6, .7, .16, .5, 28), Black, 40);
	gun.Add(Pin(-5.6, 3.5, 1.0, 1.75, .5, 12), Black);                                            // windage knob
	// Buffer tube, castle nut and the sliding stock.
	gun.Add(Rod(-27.5, -9.4, 1.45, .15, 16).Move({0, 0, .1}), Black);
	gun.Add(Rod(-11.4, -10.2, 1.72, .15, 12).Move({0, 0, .1}), Black, 20);
	gun.Add(Stock({{-16, -1.9, 1.8, 1.65}, {-16.5, -2.1, 2.0, 1.85}, {-24, -2.2, 2.05, 1.85}, {-32.2, -2.4, 2.1, 1.85}}, 2.8), Polymer);
	gun.Add(Plate({{-16.6, -1.2}, {-16.4, -2.9}, {-18.2, -3.4}, {-20.2, -3.2}, {-21.6, -3.6}, {-32.4, -10.0}, {-32.4, -1.2}}, -1.0, 1.0, .3), Polymer);
	gun.Add(Plate({{-17.2, -2.4}, {-17.0, -3.7}, {-19.8, -4.1}, {-20.2, -3.2}}, -.6, .6, .15), Polymer); // its release lever
	gun.Add(Plate({{-31.8, 2.1}, {-33.0, 2.0}, {-33.3, 1.4}, {-33.3, -10.0}, {-33.0, -10.7}, {-32.2, -10.8}, {-31.4, -10.1}, {-31.8, -4}}, -1.85, 1.85, .3), Polymer);
	return gun.Result();
}

inline GunModel AKM()
{
	GunBuilder gun;
	// Stamped receiver under a ribbed top cover.
	gun.Add(Plate({{-10, -.3}, {-10, -3.6}, {-9.4, -4.2}, {15.5, -4.2}, {15.5, 1.2}, {12.0, 1.2}, {12.0, .5}, {3.0, .5}, {3.0, 1.2}, {-8.8, 1.2}}, -1.6, 1.6, .16), Black);
	const auto cover = [](double grow)
	{
		return Symmetric({{1.6 + grow, .4}, {1.62 + grow, 1.4}, {1.4 + grow, 2.3 + grow * .5}, {.95 + grow * .6, 2.9 + grow * .8}, {.35, 3.12 + grow}});
	};
	const Outline half{{1.6, .3}, {1.62, 1.4}, {1.4, 2.3}, {.95, 2.9}, {.35, 3.12}};
	gun.Add(Bar(Symmetric(half), -9.6, 3.0, 0), Black);
	gun.Add(Bar(Notched(half, .52, 2.12, .5), 3.0, 12.0, 0), Black);
	gun.Add(Bar(Symmetric(half), 12.0, 12.4, 0), Black);
	gun.AddInside(SharpBox({3.05, .4, .54}, {11.95, .56, 2.1}), Hole);
	for (const double x : {-6.4, -3.6, -.8})
	{
		gun.Add(Bar(cover(.12), x, x + .7, .08), Black);
	}
	gun.Add(BevelBox({-10.1, -.5, 1.2}, {-9.3, .5, 2.4}, .15), Black);                            // cover catch
	gun.Into(GunPart::Bolt);
	gun.Add(BevelBox({3.1, .6, .56}, {11.85, 1.56, 1.98}, .16), Grey);                            // bolt carrier
	gun.Add(BevelBox({4.6, 1.5, .85}, {9.6, 1.62, 1.25}, .05), Grey);
	gun.AddInside(BevelBox({-1.0, .6, .56}, {3.15, 1.5, 1.98}, .16), Grey);
	gun.Add(Limb({{{10.6, 1.5, 1.4}, .5, .55}, {{10.8, 2.5, 1.4}, .36, .36}, {{11.2, 3.4, 1.42}, .36, .36}, {{11.35, 4.3, 1.45}, .44, .44}}, {0, 0, 1}, 10, 0, .7), Grey);
	gun.Into(GunPart::Body);
	gun.Add(Plate({{-5.2, -1.2}, {-4.2, -.5}, {-2.6, -.9}, {6.8, -.2}, {7.1, .5}, {6.5, .75}, {5.6, .4}, {-3.6, -1.9}, {-4.8, -2.0}}, 1.62, 1.86, .06), Black); // selector
	for (const Corner& rivet : {Corner{-8.6, -2.6}, Corner{-7.0, -3.4}, Corner{12.8, -3.2}, Corner{14.2, -1.0}, Corner{12.6, -.4}, Corner{3.6, -3.7}})
	{
		gun.Add(Pin(rivet.u, rivet.v, -1.7, 1.7, .3, 8), Black);
	}
	gun.Add(Pin(-1.8, -2.4, -1.72, 1.72, .28, 8), Grey);
	gun.Add(Plate({{5.5, -1.2}, {9.6, -1.2}, {9.4, -2.6}, {5.7, -2.6}}, -1.68, 1.68, .08), Black); // stamped dimple over the magazine
	// Rear sight block with the leaf on it.
	gun.Add(Plate({{12.2, -3.2}, {17.6, -3.2}, {17.6, 2.7}, {17.0, 3.8}, {14.6, 3.9}, {12.2, 2.6}}, -1.35, 1.35, .22), Black);
	gun.Add(Strip({{17, 3.7}, {15.2, 4.1}, {12.7, 4.95}}, .32, -.75, .75), Black);
	gun.Add(BevelBox({14.1, -.95, 4.05}, {14.9, .95, 4.6}, .1), Black);
	gun.Add(BevelBox({12.5, -.85, 4.75}, {13.0, .85, 5.2}, .06), Black);
	gun.AddBoth(BevelBox({12.5, .25, 4.95}, {13, .85, 6}, .05), Black);
	// Wood: a lower handguard that swells for the palm, and the upper one around the gas tube.
	const auto wood = [](double x, double bottom, double top, double side) { return Slice{{x, 0, (bottom + top) / 2}, side, (top - bottom) / 2, 3.0, {1, 0, 0}}; };
	gun.Add(Limb({wood(17.2, -2.7, .8, 1.85), wood(17.6, -3.1, 1, 2.1), wood(19.6, -3.25, 1, 2.15), wood(21.4, -3.45, 1, 2.45), wood(26.6, -3.45, 1, 2.45),
		wood(28.6, -3.25, 1, 2.15), wood(32.6, -3.15, 1, 2.05), wood(33, -2.8, .8, 1.8)}, {0, 0, 1}, 18), Wood, 55);
	gun.Add(Limb({wood(17.6, 1.0, 3.4, 1.4), wood(18, .9, 3.75, 1.65), wood(31.1, .95, 3.6, 1.6), wood(31.5, 1.1, 3.3, 1.4)}, {0, 0, 1}, 16), Wood, 55);
	gun.AddBoth(Plate({{19.6, 1.35}, {21.9, 1.35}, {21.9, 1.9}, {19.6, 1.9}}, 1.55, 1.7, .05), Black); // the vents
	gun.AddBoth(Plate({{25.6, 1.35}, {27.9, 1.35}, {27.9, 1.9}, {25.6, 1.9}}, 1.55, 1.7, .05), Black);
	gun.Add(Plate({{32.8, -3}, {34.4, -2.7}, {34.4, .9}, {32.8, 1.1}}, -1.75, 1.75, .25), Black);
	gun.Add(RodAt(31.3, 36.4, 0, 2.4, .92, .1, 14), Black);
	gun.Add(Plate({{35.2, 1.6}, {35.8, 3.35}, {37.0, 3.2}, {39.9, .9}, {40.4, -.8}, {39.8, -1.15}, {37.0, -1.15}, {36.6, .2}}, -.95, .95, .25), Black); // gas block
	gun.Add(RodAt(34.2, 53.6, 0, -1.4, .24, .05, 8), Grey);                                       // cleaning rod
	gun.Add(RodAt(53.2, 54.0, 0, -1.4, .32, .08, 8), Grey);
	gun.Add(Rod(33, 54.6, .78, .05, 14), Black);
	// The brake is cut at a slant, its lower lip reaches further.
	gun.Add(Tube(54.0, 57.0, 1.12, .5, 1.6, .1, 16).Warp([](const Vec3& p) { return Vec3{p.x > 55.0 ? p.x - (p.z + 1.12) * .7 : p.x, p.y, p.z}; }), Black);
	// Front sight.
	gun.Add(Plate({{48.6, -1.75}, {52.6, -1.75}, {52.8, -1.2}, {52.8, .9}, {51.9, 1.2}, {51.5, 3.0}, {51.4, 4.5}, {49.7, 4.5}, {49.4, 2.6}, {48.6, 1.1}}, -.85, .85, .22), Black);
	gun.Add(Pin(50.5, 4.1, -.98, .98, .8, 12), Black);
	gun.AddBoth(Plate({{49.75, 4.2}, {51.25, 4.2}, {51.35, 5.6}, {51.05, 6.6}, {50.7, 7.0}, {50.3, 7.0}, {49.95, 6.6}, {49.65, 5.6}}, .65, .95, .08), Black);
	gun.Add(BevelBox({50.38, -.12, 4.4}, {50.62, .12, 6}, .03), Grey);
	gun.Add(RodAt(50.28, 50.42, 0, 5.84, .15, .02, 10), Paint);
	// Stock, grip, trigger.
	gun.Add(Stock({{-9.2, -3.9, -.1, 1.35}, {-10.2, -4.4, .0, 1.5}, {-13, -4.9, -.4, 1.6}, {-17, -6.0, -1.0, 1.65}, {-22, -8.0, -1.6, 1.7}, {-27, -10.2, -2.05, 1.72}, {-30.5, -11.4, -2.3, 1.72}}, 2.7, 16), Wood);
	gun.Add(Plate({{-30.4, -2.2}, {-30.4, -11.5}, {-30.8, -11.6}, {-31, -11.0}, {-31, -3.0}, {-30.8, -2.2}}, -1.75, 1.75, .12), Grey);
	gun.Add(Strip({{-25.5, -9.4}, {-25.7, -10.6}, {-24.9, -11.0}, {-22.6, -10.0}, {-22.4, -9.2}, {-22.9, -8.2}}, .3, -.25, .25), Black);
	gun.Add(Grip({{-5.8, -3.9, 1.8, 1.3}, {-6.5, -5.4, 1.6, 1.2}, {-7.2, -7.2, 1.6, 1.3}, {-8.3, -9.7, 1.75, 1.42}, {-9.5, -12.2, 1.85, 1.42}, {-9.8, -12.9, 1.7, 1.3}}, 2.5, .2), Polymer);
	gun.Add(Strip({{4.0, -4.1}, {3.5, -5.6}, {2.9, -7.2}, {-3.2, -7.3}, {-4.4, -6.8}, {-4.9, -5.4}, {-4.9, -4.0}}, .28, -.65, .65), Black);
	gun.Into(GunPart::Trigger);
	gun.Add(Strip({{-1.2, -4}, {-.9, -5}, {-.95, -5.8}, {-.6, -6.5}, {-.2, -6.8}}, .45, -.35, .35), Grey, 60);
	gun.Into(GunPart::Body);
	gun.Add(Strip({{3.1, -4.2}, {3.5, -5.2}, {3.2, -6.7}, {2.6, -6.9}}, .35, -.55, .55), Black);  // magazine catch
	// The magazine, with ribs that follow the bend.
	gun.AddInside(SharpBox({4.2, -1.38, -4.26}, {11.0, 1.38, -4.1}), Hole);
	gun.Into(GunPart::Magazine);
	const MagazineLine line{7.6, -3.6, 3.7, 5, 9, 5};
	gun.AddInside(BevelBox({4.4, -1.25, -4.1}, {10.8, 1.25, -1.6}, .2), Grey);
	gun.AddInside(TopRound(4.7, 10.5, -.35, -1.4, .56), Brass);
	gun.AddInside(TopRound(4.7, 10.5, .5, -1.85, .56), Brass);
	gun.Add(Plate(line.Body(6.5, 9), -1.26, 1.26, .25), Grey);
	for (const double front : {2.0, .3, -1.4})
	{
		gun.Add(Strip(line.Line(front, 9, .16, .94), .45, -1.38, 1.38), Grey, 60);
	}
	gun.Add(Plate(line.Body(6.9, 1, .97, 1.015), -1.45, 1.45, .12), Grey);
	gun.Into(GunPart::Body);
	return gun.Result();
}

inline GunModel MP5A3()
{
	GunBuilder gun;
	// Pressed receiver: round above, slab sided below, with the long groove of the bolt.
	const Outline pressed{{1.55, -2}, {1.6, -.9}, {1.78, -.6}, {1.8, .5}, {1.6, 1.4}, {1.15, 2.1}, {.45, 2.48}};
	gun.Add(Bar(Symmetric(pressed), -14, 3.55, 0), Black);
	gun.Add(Bar(Notched(pressed, -.25, 1.55, .6), 3.55, 9.05, 0), Black);
	gun.Add(Bar(Symmetric(pressed), 9.05, 14.5, 0), Black);
	gun.AddInside(SharpBox({3.6, .5, -.22}, {9.0, .66, 1.52}), Hole);
	gun.AddBoth(BevelBox({-12, 1.7, -.35}, {-4.5, 1.9, .1}, .08), Black);
	gun.Add(Plate({{-15, 2.0}, {-13.6, 2.4}, {-13.6, -4.4}, {-14.6, -4.4}, {-15, -3.8}}, -1.9, 1.9, .3), Black);
	gun.Into(GunPart::Bolt);
	gun.Add(BevelBox({3.6, .7, -.2}, {8.95, 1.52, 1.45}, .16), Grey);                              // bolt in the ejection port
	gun.Add(BevelBox({5.6, 1.46, .1}, {8.4, 1.62, .45}, .05), Grey);
	gun.AddInside(BevelBox({-2.0, .7, -.2}, {3.65, 1.48, 1.45}, .16), Grey);
	gun.Into(GunPart::Body);
	gun.AddBoth(BevelBox({-12.6, 1.4, 1.0}, {-10.4, 1.75, 1.7}, .1), Black);
	// Cocking tube with the handle folded forward and out.
	gun.Add(RodAt(11.5, 28.6, 0, 2.7, 1.02, .15, 14), Black);
	gun.AddInside(SharpBox({13.0, -1.06, 2.58}, {23.4, -.9, 2.98}), Hole);                        // its slot
	gun.Into(GunPart::Handle);
	gun.Add(Limb({{{21.6, -.7, 2.8}, .38, .38}, {{22.0, -1.6, 3.0}, .4, .45}, {{22.9, -2.6, 3.2}, .42, .55}, {{23.5, -3.1, 3.3}, .4, .5}}, {0, 0, 1}, 10, 0, .6), Black);
	gun.Into(GunPart::Body);
	// Handguard, swelling to the front.
	const auto guard = [](double x, double bottom, double top, double side) { return Slice{{x, 0, (bottom + top) / 2}, side, (top - bottom) / 2, 2.7, {1, 0, 0}}; };
	gun.Add(Limb({guard(13.8, -2.6, 1.3, 1.9), guard(14.1, -2.9, 1.6, 2.15), guard(17, -3.1, 1.8, 2.3), guard(22, -3.4, 1.9, 2.45), guard(26.2, -3.4, 1.9, 2.45), guard(26.9, -3, 1.6, 2.1)}, {0, 0, 1}, 18), Polymer, 55);
	for (int rib = 0; rib < 6; ++rib)
	{
		const double x = 16.4 + rib * 1.65;
		gun.Add(Limb({guard(x, -3.42 + (5 - rib) * .05, .6, 2.45), guard(x + .75, -3.42 + (5 - rib) * .05, .6, 2.45)}, {0, 0, 1}, 12), Polymer, 55);
	}
	// Barrel with its three lugs.
	gun.Add(Tube(26.5, 33, .76, .45, 1.2, .1, 14), Black);
	gun.Add(Rod(29.7, 30.9, .92, .1, 14), Black);
	for (int lug = 0; lug < 3; ++lug)
	{
		gun.Add(BevelBox({30.0, -.3, .6}, {31.0, .3, 1.12}, .08).Warp([&](const Vec3& p) { return RotateAround(p, {1, 0, 0}, lug * 2.0 * Pi / 3.0); }), Black);
	}
	// Front sight: post inside a full hood.
	gun.Add(Plate({{26.6, -1.4}, {28.6, -1.4}, {28.9, -.6}, {28.9, 3.4}, {28.5, 4.3}, {27.1, 4.3}, {26.7, 3.4}}, -.95, .95, .2), Black);
	gun.Add(BevelBox({27.68, -.11, 4.1}, {27.92, .11, 5.5}, .03), Grey);
	gun.Add(RodAt(27.58, 27.7, 0, 5.39, .11, .02, 10), Paint);
	gun.Add(Aperture(27.8, 5.5, 1.1, .22, 1.2, 24), Black, 40);
	// Rear sight: a turning drum that leans, on its base, with the ring in use standing up.
	gun.Add(Plate({{-9.0, 2.1}, {-3.4, 2.1}, {-3.9, 3.2}, {-4.6, 3.5}, {-8.0, 3.5}, {-8.6, 3.0}}, -1.15, 1.15, .18), Black);
	gun.Add(Lathe({{-1.0, .95}, {-.8, 1.12}, {.8, 1.12}, {1.0, .95}}, 16).Warp([](const Vec3& p) { return Vec3{-6.2 + p.y, p.x, 3.75 + p.z}; }), Black);
	gun.Add(BevelBox({-6.5, -.4, 4.3}, {-5.9, .4, 4.95}, .08), Black);
	gun.Add(Aperture(-6.2, 5.5, .7, .16, .6, 28), Black, 40);
	// Trigger group with the grip in one piece.
	gun.Add(Plate({{-12.4, -1.8}, {3.6, -1.8}, {3.6, -4.6}, {2.4, -4.9}, {-7.6, -4.9}, {-9.4, -4.4}, {-12.4, -3.2}}, -1.65, 1.65, .3), Polymer);
	gun.Add(Grip({{-5.6, -4.3, 1.95, 1.45}, {-6.1, -5.6, 1.75, 1.4}, {-6.7, -7.2, 1.75, 1.5}, {-7.8, -9.8, 1.85, 1.55}, {-8.8, -12.2, 1.95, 1.5}, {-9.1, -12.8, 1.8, 1.4}}, 2.5, .2), Polymer);
	gun.Add(Strip({{3.5, -4.4}, {3.6, -6.4}, {2.8, -7.6}, {-2.8, -7.75}, {-4.4, -7.4}, {-5.4, -6.6}}, .4, -.7, .7), Polymer);
	gun.Into(GunPart::Trigger);
	gun.Add(Strip({{-1.0, -4.7}, {-.7, -5.6}, {-.75, -6.2}, {-.3, -7.0}}, .5, -.4, .4), Grey, 60);
	gun.Into(GunPart::Body);
	gun.Add(Pin(-4.4, -3.1, -1.85, 1.85, .5), Black);
	gun.Add(Plate({{-4.7, -2.8}, {-4.7, -3.4}, {-2.2, -3.25}, {-2.2, -2.95}}, -2.0, -1.75, .06), Black);
	// Magazine well, its lever, and the curved magazine.
	gun.Add(Plate({{3.4, -1.8}, {9.6, -1.8}, {9.7, -4.2}, {9.4, -4.6}, {3.8, -4.6}, {3.4, -4.2}}, -1.42, 1.42, .2), Black);
	gun.Add(Strip({{3.9, -4.2}, {4.0, -5.4}, {3.7, -6.0}}, .5, -.7, .7), Black);
	gun.AddInside(SharpBox({4.7, -1.18, -4.66}, {8.75, 1.18, -4.5}), Hole);
	gun.Into(GunPart::Magazine);
	const MagazineLine line{6.7, -4, 4.8, 3, 8, 3};
	gun.AddInside(BevelBox({4.93, -1.07, -4.4}, {8.45, 1.07, -1.9}, .18), Grey);
	gun.AddInside(TopRound(5.2, 8.1, 0, -1.7, .5), Brass);
	gun.Add(Plate(line.Body(3.6, 7), -1.08, 1.08, .25), Grey);
	gun.Add(Strip(line.Line(.7, 6, .1, .93), .35, -1.16, 1.16), Grey, 60);
	gun.Add(Strip(line.Line(-.7, 6, .1, .93), .35, -1.16, 1.16), Grey, 60);
	gun.Add(Plate(line.Body(4.1, 1, .97, 1.02), -1.25, 1.25, .1), Grey);
	gun.Into(GunPart::Body);
	// Stock pulled out on its two rails.
	gun.AddBoth(BevelBox({-33.8, 1.45, .1}, {-13.8, 2.05, 1.5}, .15), Grey);
	gun.Add(Plate({{-33.2, 2.6}, {-34.5, 2.5}, {-35, 1.4}, {-34.8, -5.6}, {-34.95, -9.0}, {-34.4, -9.7}, {-33.6, -9.3}, {-33.5, -6.0}, {-33.2, -2.0}}, -1.9, 1.9, .3), Polymer);
	return gun.Result();
}

inline GunModel Glock17()
{
	GunBuilder gun;
	// Slide: a block with chamfered shoulders.
	gun.Into(GunPart::Bolt);
	const Outline slide = Symmetric({{1.24, -1.25}, {1.275, -1.1}, {1.275, .62}, {1.0, 1.2}, {.85, 1.35}});
	gun.Add(Bar(slide, -4.6, 3.0, 0), Black, 40);
	gun.Add(Bar({{1.24, -1.25}, {1.275, -1.1}, {1.275, .2}, {-.4, .2}, {-.4, 1.35}, {-.85, 1.35}, {-1.0, 1.2}, {-1.275, .62}, {-1.275, -1.1}, {-1.24, -1.25}}, 3.0, 6.55, 0), Black, 40);
	gun.Add(Bar(slide, 6.55, 13.7, 0), Black, 40);
	gun.Add(Bar(slide, 13.7, 13.95, .14), Black, 40);
	gun.Into(GunPart::Body);
	gun.Add(BevelBox({-4.5, -1.1, -1.6}, {13.3, 1.1, -1.1}, .05), Black);                         // the rails in the gap below it
	gun.Into(GunPart::Bolt);
	gun.Add(BevelBox({1.2, 1.2, .1}, {2.95, 1.33, .5}, .04), Black);                              // extractor
	gun.AddInside(SharpBox({3.02, -.38, .17}, {6.53, 1.2, .23}), Hole);
	for (int cut = 0; cut < 7; ++cut)
	{
		const double x = -4.15 + cut * .42;
		gun.AddBoth(Plate({{x, -1.1}, {x + .2, -1.1}, {x + .2, .55}, {x, .55}}, 1.2, 1.335, .04), Polymer);
	}
	gun.Into(GunPart::Body);
	gun.Add(Plate({{3.1, .1}, {6.45, .1}, {6.45, 1.31}, {3.1, 1.31}}, -.36, 1.2, .1), Grey);       // chamber in the ejection port
	gun.AddInside(RodAt(6.0, 12.6, 0, 0, .7, .05, 12), Grey);                                      // the barrel the slide uncovers
	gun.Add(Tube(12.4, 14.05, .7, .45, 1.2, .08, 16), Grey);
	gun.Add(Rod(13.0, 14.0, .4, .1, 12).Move({0, 0, -1.6}), Grey);
	gun.Into(GunPart::Bolt);
	gun.Add(BevelBox({-4.75, -1.0, -1.1}, {-4.5, 1.0, .9}, .08), Polymer);                        // back plate
	gun.Into(GunPart::Body);
	// Frame and grip in one piece: dust cover with its rail slot, finger grooves, and the tang over the hand.
	gun.Add(Plate({{-6.15, -1.95}, {-5.9, -1.6}, {-4.9, -1.35}, {13.5, -1.35}, {13.6, -2.35}, {13.2, -2.75}, {11.5, -2.75}, {11.5, -2.45}, {10.9, -2.45}, {10.9, -2.85}, {8.4, -2.95},
		{7.6, -3.25}, {1.6, -3.3}, {.95, -3.9}, {.75, -4.7}, {.3, -5.3}, {.45, -6.1}, {-.05, -7.0}, {.0, -7.8}, {-.5, -8.7}, {-.5, -9.5}, {-1.1, -11.2},
		{-6.0, -11.2}, {-5.6, -9.0}, {-4.9, -6.0}, {-4.3, -3.9}, {-4.5, -3.2}, {-4.95, -2.65}, {-5.75, -2.3}}, -1.47, 1.47, .42)
		.Warp([](const Vec3& p) { return Vec3{p.x, p.y * Lerp(1.0, .86, Ramp(p.z, -4.2, -3.0)), p.z}; }), Polymer);
	gun.AddInside(SharpBox({-5.75, -1.14, -11.26}, {-1.35, 1.14, -11.1}), Hole);
	gun.Into(GunPart::Magazine);
	gun.Add(Plate({{-6.2, -11.28}, {-1.0, -11.28}, {-.7, -11.5}, {-1.0, -11.95}, {-6.1, -12.05}, {-6.4, -11.7}}, -1.55, 1.55, .1), Black); // floor plate
	gun.AddInside(Plate({{-5.5, -11.35}, {-1.65, -11.35}, {.2, -3.4}, {-3.6, -2.9}}, -1.04, 1.04, .16), Black);
	gun.AddInside(TopRound(-3.3, -.2, 0, -2.75, .5).Pitch(8, {-1.7, 0, -2.75}), Brass);
	gun.Into(GunPart::Body);
	gun.Add(Strip({{.2, -5.5}, {1.3, -5.95}, {7.2, -5.95}, {7.9, -5.4}, {7.75, -4.4}, {8.0, -3.4}, {8.4, -2.7}}, .5, -.55, .55), Polymer);
	gun.Into(GunPart::Trigger);
	gun.Add(Strip({{4.0, -3.0}, {4.45, -4.0}, {4.35, -4.8}, {4.0, -5.5}}, .5, -.35, .35), Black, 60);
	gun.Into(GunPart::Body);
	gun.Add(Pin(4.6, -2.2, -1.32, 1.32, .2, 8), Grey);
	gun.Add(Pin(-2.8, -2.2, -1.32, 1.32, .17, 8), Grey);
	gun.Add(BevelBox({1.6, -1.45, -1.75}, {5, -1.2, -1.35}, .06), Black);                         // slide stop
	gun.Add(Pin(1.0, -4.0, -1.5, -1.2, .35, 10), Black);                                          // magazine catch
	// Sights: white dot in front, white outline behind.
	gun.Into(GunPart::Bolt);
	gun.Add(BevelBox({12.6, -.19, 1.05}, {13.2, .19, 1.9}, .03), Black);
	gun.Add(RodAt(12.52, 12.64, 0, 1.66, .12, .02, 10), Paint);
	gun.Add(BevelBox({-4, -1, 1.2}, {-3.2, 1, 1.45}, .03), Black);
	gun.AddBoth(BevelBox({-4, .27, 1.3}, {-3.2, .97, 1.9}, .04), Black);
	gun.AddBoth(BevelBox({-4.05, .305, 1.48}, {-3.95, .395, 1.86}, .01), Paint);
	gun.Add(BevelBox({-4.05, -.395, 1.36}, {-3.95, .395, 1.45}, .01), Paint);
	return gun.Result();
}

inline GunModel M870()
{
	GunBuilder gun;
	// Milled receiver, round on top, sloping down behind to the stock.
	const Outline milled{{1.3, -3.95}, {1.55, -3.7}, {1.6, -.2}, {1.5, .9}, {1.1, 1.7}, {.45, 2.08}};
	gun.Add(Bar(Symmetric(milled), -2.4, 4.35, 0), Black);
	gun.Add(Bar(Notched(milled, -.52, 1.4, .5), 4.35, 11.65, 0), Black);
	gun.Add(Bar(Symmetric(milled), 11.65, 16, 0), Black);
	gun.AddInside(SharpBox({4.4, .4, -.5}, {11.6, .56, 1.37}), Hole);
	gun.AddInside(SharpBox({4.9, -1.15, -4.0}, {13.4, 1.15, -3.9}), Hole);                        // the loading port below
	gun.Add(Bar(Symmetric(milled), -5, -2.4, .02).Warp([](const Vec3& p) { return Vec3{p.x < -4 && p.z < -1 ? p.x + .7 : p.x, p.y, p.x < -4 && p.z > .5 ? .5 + (p.z - .5) * .4 : p.z}; }), Black);
	gun.Into(GunPart::Bolt);
	gun.Add(BevelBox({4.4, .6, -.46}, {11.55, 1.45, 1.3}, .16), Grey);                             // bolt in the ejection port
	gun.Add(BevelBox({7.4, 1.4, .1}, {11.2, 1.52, .5}, .04), Grey);
	gun.AddInside(BevelBox({3.4, .6, -.46}, {4.45, 1.35, 1.2}, .1), Grey);
	gun.Into(GunPart::Body);
	gun.Add(Pin(-1.8, -3.1, -1.66, 1.66, .28, 8), Grey);
	gun.Add(Pin(6.2, -3.1, -1.66, 1.66, .28, 8), Grey);
	// Barrel, magazine tube, the clamp between them.
	gun.Add(Lathe({{15.8, 1.35}, {18.5, 1.3}, {21, 1.08}, {60.8, 1.03}, {61, .95}, {61, .88}, {58, .88}, {58, 0}}, 18), Black);
	gun.Add(RodAt(15.8, 53.6, 0, -2.75, 1.2, .1, 16), Black);
	gun.Add(Lathe({{53.3, 1.2}, {53.5, 1.36}, {55.0, 1.36}, {55.4, 1.0}, {55.5, .6}}, 14).Move({0, 0, -2.75}), Grey);
	gun.Add(Plate({{43.4, .4}, {45.6, .4}, {45.6, -3.9}, {45.2, -4.2}, {43.8, -4.2}, {43.4, -3.9}}, -.75, .75, .2), Black);
	gun.Add(RodAt(43.5, 45.5, 0, -2.75, 1.42, .15, 16), Black);
	gun.Add(RodAt(43.5, 45.5, 0, 0, 1.25, .15, 16), Black);
	gun.Into(GunPart::Handle);
	gun.AddBoth(BevelBox({7, 1.1, -3.1}, {25, 1.45, -2.1}, .1), Grey);                            // action bars
	// The pump, turned with grooves for the hand.
	Outline pump{{24, 1.85}, {24.4, 2.15}, {25.4, 2.25}};
	for (int groove = 0; groove < 9; ++groove)
	{
		const double x = 25.8 + groove * 1.5;
		for (const Corner& c : {Corner{x, 2.3}, Corner{x + .3, 2.12}, Corner{x + .6, 2.12}, Corner{x + .9, 2.3}})
		{
			pump.push_back(c);
		}
	}
	pump.push_back({40.3, 2.2});
	pump.push_back({40.8, 1.9});
	gun.Add(Lathe(pump, 18, false, 1.04, .94).Move({0, 0, -2.85}), Wood, 60);
	gun.Into(GunPart::Body);
	// Trigger plate and guard.
	gun.Add(Plate({{-5, -3.7}, {4.6, -3.7}, {4.8, -4.4}, {4.2, -4.8}, {-4.4, -4.8}, {-5, -4.4}}, -1, 1, .15), Black);
	gun.Add(Strip({{4.2, -4.6}, {3.7, -5.8}, {2.6, -6.9}, {.8, -7.25}, {-2, -7.2}, {-3.6, -6.6}, {-4.3, -5.6}, {-4.5, -4.6}}, .36, -.55, .55), Black);
	gun.Into(GunPart::Trigger);
	gun.Add(Strip({{-1.2, -4.6}, {-.8, -5.4}, {-.85, -6.0}, {-.4, -6.8}}, .45, -.35, .35), Grey, 60);
	gun.Into(GunPart::Body);
	gun.Add(Pin(3.4, -4.3, -1.25, 1.25, .35, 8), Black);                                          // safety
	// Stock: a slim wrist that turns into the grip, then the comb and the pad.
	gun.Add(Limb({{{-4.0, 0, -1.5}, 1.45, 2.35, 2.6, {-1, 0, 0}}, {{-6.0, 0, -2.0}, 1.55, 2.4, 2.5, {-1, 0, -.15}}, {{-9.0, 0, -3.3}, 1.55, 2.25, 2.3, {-1, 0, -.3}}, {{-12.0, 0, -4.7}, 1.6, 2.3, 2.3, {-1, 0, -.35}},
		{{-15.0, 0, -5.7}, 1.65, 2.55, 2.4, {-1, 0, -.2}}, {{-19.0, 0, -6.3}, 1.72, 2.85, 2.5, {-1, 0, 0}}, {{-27.0, 0, -7.0}, 1.78, 3.6, 2.6, {-1, 0, 0}}, {{-35.4, 0, -7.75}, 1.78, 4.4, 2.6, {-1, 0, 0}}}, {0, 0, 1}, 16), Wood);
	gun.Add(Stock({{-35.3, -12.15, -3.35, 1.78}, {-36.2, -12.25, -3.25, 1.82}, {-36.5, -12.0, -3.5, 1.65}}, 2.6, 16), Polymer);
	// Rifle sights.
	gun.Add(Plate({{20.4, .8}, {23.6, .8}, {23.3, 1.9}, {22.6, 2.3}, {21.2, 2.3}, {20.7, 1.8}}, -.6, .6, .12), Black);
	gun.AddBoth(BevelBox({21.8, .255, 2.1}, {22.3, .905, 3}, .05), Black);
	gun.Add(BevelBox({21.8, -.85, 1.9}, {22.3, .85, 2.35}, .05), Black);
	gun.Add(Plate({{53.4, .8}, {58.6, .8}, {58.4, 1.7}, {57.2, 1.75}}, -.5, .5, .1), Black);
	gun.Add(Plate({{57.0, 1.5}, {58.4, 1.5}, {58.4, 3}, {57.42, 3}}, -.13, .13, .02), Black);
	gun.Add(RodAt(57.3, 57.46, 0, 2.72, .12, .02, 10), Paint);
	GunModel out = gun.Result();
	out.Parts[static_cast<int>(GunPart::Magazine)] = CartridgeShape(WeaponId::M870, false);
	return out;
}
}

/** Hands that are made for one gun. Right hands, mirrored for the left; z runs up the grip and x to the muzzle. */
namespace HandModels
{
using namespace Shapes;

/** Adds the pieces of a hand to one mesh, on the side asked for. */
class HandBuilder
{
public:
	HandBuilder(int slot, bool fine, double side) : Slot(slot), Fine(fine), Side(side) {}

	/** The hand from the wrist to the knuckles: a slab that stands on its edge. */
	HandBuilder& Palm(const std::vector<Slice>& slices, const Vec3& edge) { return Add(Limb(slices, edge, Fine ? 12 : 7, Fine ? .9 : 0.0, Fine ? .8 : 0.0)); }
	/** More of the palm, whose lower end is inside the wrist. */
	HandBuilder& Heel(const std::vector<Slice>& slices) { return Add(Limb(slices, {1, 0, 0}, Fine ? 10 : 6, 0.0, Fine ? .8 : 0.0)); }
	/** A finger or thumb. Thumbs are nearest to the eye and get more sides. */
	HandBuilder& Finger(const std::vector<Vec3>& joints, const std::vector<double>& radii, const Vec3& hint = {0, 0, 1}) { return Add(Wire(joints, radii, hint, Fine ? (radii[1] > 1.2 ? 9 : 6) : 5, 0, .8)); }
	/** The other fingers closed around something 2a deep and 2b wide, the first of them at the given height. */
	HandBuilder& Around(double a, double b, double top, double drop, int first)
	{
		static constexpr double Radii[] = {.92, .95, .9, .8};
		for (int i = first; i < 4; ++i)
		{
			const double r = Radii[i], z = top - 1.9 * i;
			std::vector<Vec3> joints{{a * .1, b + .9, z + drop * .5}}; // starts inside the hand
			std::vector<double> thick{r};
			static const std::vector<double> All{40.0, 0.0, -42.0, -100.0}, Few{35.0, -45.0};
			const std::vector<double>& angles = Fine ? All : Few;
			for (size_t k = 0; k < angles.size(); ++k)
			{
				// The joints are corners, and the finger slopes down on its way around.
				const double angle = angles[k] * DegToRad, share = std::min((40.0 - angles[k]) / 152.0, 1.0), bend = k % 2 == 0 ? 1.09 : 1.03;
				joints.push_back({(a + r) * std::cos(angle) * bend, (b + r) * std::sin(angle) * bend, z + drop * (.5 - share)});
				thick.push_back(r * (k % 2 == 0 ? 1.05 : .98) * Lerp(1.0, .86, share));
			}
			Finger(joints, thick);
		}
		return *this;
	}
	ShapeMesh Result() const { return Mesh.Result(); }

private:
	HandBuilder& Add(Solid solid)
	{
		if (Side < 0.0)
		{
			solid.Mirror();
		}
		Mesh.Add(solid, Slot, 80);
		return *this;
	}

	ShapeBuilder Mesh;
	int Slot;
	bool Fine;
	double Side;
};

/** The firing hand high on a pistol, wrist below the slide, thumb forward along the frame. */
inline constexpr Vec3 PistolWrist{-7.4, 2.7, -6.2};
inline ShapeMesh PistolGrip(int slot, bool fine, double side)
{
	constexpr double A = 2.55, B = 1.45;
	HandBuilder hand(slot, fine, side);
	hand.Palm({{PistolWrist, 1.95, 2.5, 2.2}, {{-6.0, 2.6, -4.2}, 1.85, 2.8, 2.3}, {{-4.1, 2.6, -1.9}, 1.7, 3.5, 2.5}, {{-1.9, B + 1.15, -.5}, 1.35, 4.0, 2.7}, {{.3, B + 1.25, .1}, 1.1, 4.0, 2.8}, {{1.9, B + 1.05, .3}, .85, 3.7, 2.7}}, {0, 0, 1});
	hand.Finger({{A * .1, B + 1.0, 2.95}, {A * .8 + .6, B + 1.5, 3.1}, {A + 1.8, B + 1.0, 3.3}, {A + 2.9, B * .55, 3.35}, {A + 3.1, -.5, 3.35}}, {1.0, .98, .9, .84, .74});
	hand.Around(A, B, 2.95, -.2, 1);
	// The heel of the hand closes the back of the grip up to the web under the tang.
	hand.Heel({{{-7.0, 2.5, -5.7}, 1.9, 1.9, 2.1}, {{-5.4, 1.9, -3.2}, 2.8, 1.8, 2.2}, {{-4.2, 1.1, -.6}, 3.0, 1.6, 2.3}, {{-3.9, .6, 1.3}, 2.6, 1.25, 2.3}, {{-3.9, .3, 2.5}, 1.9, .8, 2.2}});
	// The thumb goes over the web and along the frame.
	hand.Finger({{-3.4, 2.0, -3.2}, {-4.5, -.3, .1}, {-3.5, -B - .6, 1.9}, {-1.7, -B - .95, 2.8}, {.1, -B - .95, 3.15}, {1.8, -B - .95, 3.3}, {3.4, -B - .8, 3.35}}, {.5, 1.6, 1.4, 1.14, 1.0, .98, .78});
	return hand.Result();
}

/** The firing hand on the slim wrist of a stock, from below: the thumb stays on its own side, so the wood is free under the sights. */
inline constexpr Vec3 StockWrist{-4.4, 3.8, -6.6};
inline ShapeMesh StockGrip(int slot, bool fine, double side)
{
	constexpr double A = 2.0, B = 1.5;
	HandBuilder hand(slot, fine, side);
	hand.Palm({{StockWrist, 1.95, 2.5, 2.2}, {{-3.5, 3.5, -4.7}, 1.8, 2.8, 2.3}, {{-2.4, 3.1, -2.4}, 1.6, 3.3, 2.5}, {{-1.0, B + 1.3, -.5}, 1.3, 3.8, 2.7}, {{.7, B + 1.3, .4}, 1.05, 3.8, 2.8}, {{1.8, B + 1.1, .8}, .85, 3.5, 2.7}}, {-.6, 0, 1});
	hand.Finger({{A * .1, B + 1.0, 2.95}, {A * .8 + .6, B + 1.5, 3.2}, {A + 1.9, B + 1.1, 3.5}, {A + 3.4, B * .7, 3.7}, {A + 4.4, -.2, 3.7}}, {1.0, .98, .9, .84, .74});
	hand.Around(A, B, 2.95, -.2, 1);
	hand.Finger({{-3.4, 3.2, -2.8}, {-3.0, 2.9, -.6}, {-2.1, 2.7, 1.5}, {-.6, 2.55, 3.4}, {.6, 2.5, 4.9}, {1.4, 2.4, 6.0}}, {1.5, 1.6, 1.35, 1.05, 1.0, .78});
	return hand.Result();
}

/** The other hand of a pistol: its palm on the free side of the grip, its fingers over those of the firing hand, its thumb below the other. */
inline constexpr Vec3 PistolSupportWrist{-6.4, -4.4, -6.8};
inline ShapeMesh PistolSupport(int slot, bool fine, double side)
{
	constexpr double A = 3.9, B = 2.9;
	HandBuilder hand(slot, fine, side);
	hand.Palm({{{PistolSupportWrist.x, -PistolSupportWrist.y, PistolSupportWrist.z}, 1.95, 2.4, 2.2}, {{-5.1, 4.1, -4.8}, 1.9, 2.7, 2.3}, {{-3.3, 3.8, -3.2}, 1.7, 3.2, 2.5}, {{-1.0, 3.7, -2.1}, 1.35, 3.5, 2.6}, {{1.4, 3.8, -1.4}, 1.1, 3.5, 2.6}, {{3.0, 3.4, -.9}, .85, 3.3, 2.5}}, {0, 0, 1});
	// Its heel fills what the firing hand leaves free behind the grip.
	hand.Heel({{{-6.0, 4.1, -6.3}, 1.8, 1.9, 2.1}, {{-4.7, 3.1, -4.0}, 2.2, 1.8, 2.2}, {{-3.5, 2.5, -1.9}, 1.7, 1.6, 2.4}, {{-2.9, 2.7, -.4}, 1.3, 1.3, 2.3}});
	hand.Around(A, B, 2.5, -1.4, 0);
	hand.Finger({{-4.2, 3.3, -3.4}, {-3.4, 3.2, -1.0}, {-1.5, 3.2, 1.0}, {1.2, 3.0, 2.3}, {3.6, 2.7, 2.9}, {5.4, 2.4, 3.2}}, {1.7, 1.8, 1.45, 1.05, 1.0, .78});
	return hand.Result();
}

/** A left hand with a shell between two fingers and the thumb, which leaves its front free to see. In the shell's frame: x to its crimp, the base at 0. */
inline constexpr Vec3 ShellWrist{-10.6, -2.4, -7.4};
inline ShapeMesh ShellHand(int slot, bool fine)
{
	HandBuilder hand(slot, fine, 1.0);
	hand.Palm({{ShellWrist, 2.5, 1.9, 2.2}, {{-8.8, -1.9, -6.5}, 2.7, 1.8, 2.3}, {{-6.4, -.6, -5.4}, 3.4, 1.5, 2.5}, {{-4.2, .5, -4.6}, 3.8, 1.2, 2.6}, {{-2.6, 1.1, -4.1}, 3.6, .95, 2.6}}, {0, 0, 1});
	// The shell lies in the furrow between the first two fingers, the other two are curled in.
	hand.Finger({{-4.4, -1.2, -4.6}, {-1.2, -1.3, -2.9}, {.5, -1.15, -1.95}, {1.7, -1.35, -1.25}, {2.6, -1.5, -.7}}, {1.0, .98, .9, .86, .72});
	hand.Finger({{-4.4, .5, -4.6}, {-.9, .8, -2.9}, {1.0, 1.05, -1.8}, {2.3, 1.45, -1.0}, {3.1, 1.6, -.4}}, {1.02, 1.0, .92, .88, .74});
	hand.Finger({{-4.4, 2.1, -4.6}, {-1.0, 2.8, -3.4}, {.4, 2.95, -2.1}, {-.2, 2.85, -.7}, {-1.2, 2.7, -.5}}, {.98, .96, .88, .84, .7});
	hand.Finger({{-4.6, 3.3, -4.6}, {-1.7, 4.4, -3.7}, {-.5, 4.5, -2.5}, {-1.0, 4.3, -1.3}, {-1.9, 4.1, -1.1}}, {.88, .86, .78, .74, .64});
	hand.Finger({{-7.6, -.8, -6.0}, {-6.2, -2.6, -3.6}, {-4.5, -2.8, -1.3}, {-2.8, -2.1, .4}, {-1.2, -1.1, 1.5}, {-.1, -.5, 1.8}}, {.6, 1.5, 1.2, .98, .95, .72});
	return hand.Result();
}
}

/** All the parts of a gun, and the gun in one piece. The 870's magazine part is the shell that the hand brings. */
inline WeaponModels::GunModel MakeGunModel(WeaponId id)
{
	switch (id)
	{
	case WeaponId::AKM: return WeaponModels::AKM();
	case WeaponId::MP5A3: return WeaponModels::MP5A3();
	case WeaponId::Glock17: return WeaponModels::Glock17();
	case WeaponId::M870: return WeaponModels::M870();
	default: return WeaponModels::M4A1();
	}
}

/** The gun in one piece, for people further away and for guns that lie about. */
inline ShapeMesh MakeWeaponModel(WeaponId id)
{
	return MakeGunModel(id).Whole;
}

inline bool GunHasPart(WeaponId id, GunPart part)
{
	return part != GunPart::Handle || id == WeaponId::MP5A3 || id == WeaponId::M870;
}

/** Turns the finishes of the parts into the five of WeaponShapes, for drawing without a material that knows them all. */
inline int PlainFinish(int slot)
{
	return slot == WeaponModels::Brass ? WeaponShapes::Grey : slot == WeaponModels::Hull ? WeaponShapes::Wood : slot == WeaponModels::Hole ? WeaponShapes::Black : slot;
}

/** A loaded cartridge or its empty case, along x with the base at 0. */
inline ShapeMesh MakeCartridgeModel(WeaponId id, bool fired)
{
	return WeaponModels::CartridgeShape(id, fired);
}
}
