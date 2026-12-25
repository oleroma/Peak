// Sine, root of squares and the like that give the same number on every machine, down to the last digit.
//
// The map is made by dice, and the dice of a place are found from where it is. The maths library of Windows rounds the last digit
// of a sine differently than that of Linux. A corner that is meant to lie at 100 then lies a hair below it, falls into the next
// field, and another car stands there. So whatever builds the map takes its functions from here. They use nothing but
// + - * / and the square root, which every machine rounds alike, and calculate with twice the digits before they round.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

// Unreal lets the compiler reorder sums, and Clang rounds a product and a sum in one go where it can. From here on neither may, in all
// of Core/, because PeakMath.h includes this first.
#if defined(__clang__)
#pragma STDC FP_CONTRACT OFF
#elif defined(_MSC_VER)
#pragma float_control(precise, on)
#pragma fp_contract(off)
#endif

namespace PeakCore
{
namespace Exact
{
/** The sum of both is the number, and Low is less than half a last digit of High. */
struct Wide
{
	double High = 0.0, Low = 0.0;
};
constexpr Wide HalfPi{1.5707963267948966, 6.123233995736766e-17};
constexpr double HalfPiRest = -1.4973849048591833e-33;
constexpr Wide Ln2{0.6931471805599453, 2.3190468138462996e-17};
constexpr double Ln2Rest = 5.707708438416212e-34;

inline Wide Sum(double a, double b)
{
	const double s = a + b, t = s - a;
	return {s, (a - (s - t)) + (b - t)};
}
inline Wide Tidy(double a, double b) // when a is the larger one
{
	const double s = a + b;
	return {s, b - (s - a)};
}
inline Wide Times(double a, double b)
{
	constexpr double Cut = 134217729.0; // 2^27 + 1
	const double p = a * b, u = a * Cut, v = b * Cut, ah = u - (u - a), al = a - ah, bh = v - (v - b), bl = b - bh;
	return {p, ((ah * bh - p) + ah * bl + al * bh) + al * bl};
}
inline Wide operator-(const Wide& a) { return {-a.High, -a.Low}; }
inline Wide operator+(const Wide& a, const Wide& b)
{
	const Wide s = Sum(a.High, b.High), t = Sum(a.Low, b.Low), u = Tidy(s.High, s.Low + t.High);
	return Tidy(u.High, u.Low + t.Low);
}
inline Wide operator-(const Wide& a, const Wide& b) { return a + -b; }
inline Wide operator*(const Wide& a, const Wide& b)
{
	const Wide p = Times(a.High, b.High);
	return Tidy(p.High, p.Low + (a.High * b.Low + a.Low * b.High));
}
inline Wide operator/(const Wide& a, const Wide& b)
{
	const double first = a.High / b.High;
	const Wide left = a - b * Wide{first};
	const double second = left.High / b.High;
	const Wide rest = left - b * Wide{second};
	const Wide q = Tidy(first, second);
	return Tidy(q.High, q.Low + rest.High / b.High);
}
inline double Round(const Wide& a) { return a.High + a.Low; }

/** Sine and cosine of a number of at most a few million. */
struct Circle
{
	Wide Sin, Cos;
};
struct Turned
{
	Wide Rest; // at most an eighth of a circle
	int Quarter = 0;
};
inline Turned Reduce(const Wide& angle)
{
	const double quarters = std::floor(angle.High / HalfPi.High + 0.5);
	return {angle - Times(quarters, HalfPi.High) - Times(quarters, HalfPi.Low) - Wide{quarters * HalfPiRest}, static_cast<int>(static_cast<int64_t>(quarters) & 3)};
}
inline Circle Turn(const Wide& s, const Wide& c, int quarter)
{
	return quarter == 0 ? Circle{s, c} : quarter == 1 ? Circle{c, -s} : quarter == 2 ? Circle{-s, -c} : Circle{-c, s};
}
inline Circle Around(const Wide& angle)
{
	const auto [r, quarter] = Reduce(angle);
	const Wide square = r * r;
	Wide s = r, c{1.0}, odd = r, even{1.0};
	for (int n = 1; n < 15 && std::fabs(even.High) > 1e-34; ++n)
	{
		even = -(even * square) / Wide{(2.0 * n - 1.0) * (2.0 * n)};
		odd = -(odd * square) / Wide{(2.0 * n) * (2.0 * n + 1.0)};
		c = c + even;
		s = s + odd;
	}
	return Turn(s, c, quarter);
}
/** The same about ten times as fast, wrong by at most Near of the number. */
constexpr double Near = 4e-18;
inline Circle Quickly(const Wide& angle)
{
	constexpr Wide Sixth{1.0 / 6.0, 9.25185853854297e-18};
	const auto [r, quarter] = Reduce(angle);
	const Wide square = r * r, cube = r * square * Sixth;
	const double z = square.High, fourth = z * z;
	const double odd = r.High * fourth * (1.0 / 120 + z * (-1.0 / 5040 + z * (1.0 / 362880 + z * (-1.0 / 39916800 + z * (1.0 / 6227020800 + z * (-1.0 / 1307674368000 + z / 355687428096000))))));
	const double even = fourth * z * (-1.0 / 720 + z * (1.0 / 40320 + z * (-1.0 / 3628800 + z * (1.0 / 479001600 + z * (-1.0 / 87178291200 + z * (1.0 / 20922789888000 - z / 6402373705728000))))));
	const Wide half{-0.5 * square.High, -0.5 * square.Low}, flat = square * square * Wide{Sixth.High * 0.25, Sixth.Low * 0.25};
	return Turn(r - cube + Wide{odd}, Wide{1.0} + half + flat + Wide{even}, quarter);
}
/** Whether that much off would still round to the same number. If not, the slow way has to decide. */
inline bool Sure(const Wide& a)
{
	const double off = Near * a.High;
	return a.High + (a.Low + off) == a.High + (a.Low - off);
}
inline double Sin(double a)
{
	const Wide quick = Quickly({a}).Sin;
	return a == 0.0 ? a : Round(Sure(quick) ? quick : Around({a}).Sin);
}
inline double Cos(double a)
{
	const Wide quick = Quickly({a}).Cos;
	return Round(Sure(quick) ? quick : Around({a}).Cos);
}
inline double Tan(double a)
{
	const Circle c = Around({a});
	return a == 0.0 ? a : Round(c.Sin / c.Cos);
}

inline Wide Root(const Wide& square)
{
	if (square.High <= 0.0)
	{
		return {};
	}
	const double near = std::sqrt(square.High);
	const Wide rest = square - Times(near, near);
	return Tidy(near, rest.High / (2.0 * near));
}
inline double Hypot(double x, double y) { return Round(Root(Times(x, x) + Times(y, y))); }

/** The angle of the point x, y, whose distance from the middle is 1. */
inline double AngleOf(const Wide& y, const Wide& x)
{
	// A rough one first, from the smaller of the two, then twice the way that is left.
	const double ax = std::fabs(x.High), ay = std::fabs(y.High), t = std::min(ax, ay) / std::max(ax, ay);
	double rough = t * (0.9998660 + t * t * (-0.3302995 + t * t * (0.1801410 + t * t * (-0.0851330 + t * t * 0.0208351))));
	rough = ay > ax ? HalfPi.High - rough : rough;
	rough = x.High < 0.0 ? 2.0 * HalfPi.High - rough : rough;
	const auto closer = [&y, &x](const Wide& angle, const Circle& c)
	{
		const Wide off = y * c.Cos - x * c.Sin; // the sine of what is left
		return angle + off + Wide{off.High * off.High * off.High / 6.0};
	};
	const Wide first{y.High < 0.0 ? -rough : rough}, quick = closer(first, Quickly(first));
	return Round(Sure(quick) ? quick : closer(quick, Around(quick)));
}
inline double Atan2(double y, double x)
{
	if (y == 0.0)
	{
		return x > 0.0 || (x == 0.0 && !std::signbit(x)) ? y : std::copysign(2.0 * HalfPi.High, y);
	}
	const double large = std::max(std::fabs(x), std::fabs(y));
	const Wide u{x / large}, v{y / large}; // for the rough one; the division costs a digit, so the way that is left uses x and y
	const Wide far = Root(Times(x, x) + Times(y, y));
	return AngleOf(v.High == 0.0 ? v : Wide{y} / far, u.High == 0.0 ? u : Wide{x} / far);
}
/** For sines and cosines from -1 to 1. */
inline double Asin(double s) { return s == 0.0 ? s : AngleOf({s}, Root(Wide{1.0} - Times(s, s))); }
inline double Acos(double c) { return c >= 1.0 ? 0.0 : AngleOf(Root(Wide{1.0} - Times(c, c)), {c}); }

inline Wide WideExp(const Wide& a)
{
	const double twos = std::floor(a.High / Ln2.High + 0.5);
	const Wide r = a - Times(twos, Ln2.High) - Times(twos, Ln2.Low) - Wide{twos * Ln2Rest};
	Wide sum{1.0}, part{1.0};
	for (int n = 1; n < 30 && std::fabs(part.High) > 1e-34; ++n)
	{
		part = part * r / Wide{static_cast<double>(n)};
		sum = sum + part;
	}
	const int by = static_cast<int>(twos);
	return {std::ldexp(sum.High, by), std::ldexp(sum.Low, by)};
}
inline double Exp(double a) { return a < -700.0 ? 0.0 : Round(WideExp({a})); }
inline double Log(double a)
{
	int twos = 0;
	const double part = std::frexp(a, &twos), t = (part - 1.0) / (part + 1.0); // part is from a half to 1
	Wide sum{twos * Ln2.High + 2.0 * t * (1.0 + t * t / 3.0 + t * t * t * t / 5.0)};
	for (int n = 0; n < 3; ++n)
	{
		const Wide e = WideExp(sum);
		sum = sum + Wide{2.0} * (Wide{a} - e) / (Wide{a} + e);
	}
	return Round(sum);
}
}
}
