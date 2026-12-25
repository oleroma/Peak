// Engine-independent maths shared by the simulation core.
// Nothing in Core/ may include an Unreal header: the same files are compiled by Tests/.
#pragma once

#include "Exact.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace PeakCore
{
constexpr double Pi = 3.14159265358979323846;
constexpr double DegToRad = Pi / 180.0;
constexpr double RadToDeg = 180.0 / Pi;

struct Vec3
{
	double x = 0.0, y = 0.0, z = 0.0;

	constexpr Vec3() = default;
	constexpr Vec3(double InX, double InY, double InZ) : x(InX), y(InY), z(InZ) {}

	constexpr Vec3 operator+(const Vec3& o) const { return {x + o.x, y + o.y, z + o.z}; }
	constexpr Vec3 operator-(const Vec3& o) const { return {x - o.x, y - o.y, z - o.z}; }
	constexpr Vec3 operator-() const { return {-x, -y, -z}; }
	constexpr Vec3 operator*(double s) const { return {x * s, y * s, z * s}; }
	Vec3& operator+=(const Vec3& o) { x += o.x; y += o.y; z += o.z; return *this; }
};

constexpr double Dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
constexpr Vec3 Cross(const Vec3& a, const Vec3& b)
{
	return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline double Length(const Vec3& v) { return std::sqrt(Dot(v, v)); }
inline Vec3 Normalized(const Vec3& v, const Vec3& fallback = {0, 0, 1})
{
	const double len = Length(v);
	return len > 1e-9 ? v * (1.0 / len) : fallback;
}
inline double Clamp(double v, double lo, double hi) { return std::min(std::max(v, lo), hi); }
inline double Lerp(double a, double b, double t) { return a + (b - a) * t; }
/** 0 at or below lo, 1 at or above hi, linear between. */
inline double Ramp(double v, double lo, double hi) { return Clamp((v - lo) / (hi - lo), 0.0, 1.0); }
inline double MoveTowards(double from, double to, double maxStep)
{
	return from + Clamp(to - from, -maxStep, maxStep);
}

/** Rodrigues rotation of v around a unit axis. */
inline Vec3 RotateAround(const Vec3& v, const Vec3& axis, double radians)
{
	const double c = Exact::Cos(radians), s = Exact::Sin(radians);
	return v * c + Cross(axis, v) * s + axis * (Dot(axis, v) * (1.0 - c));
}

/** Small deterministic generator, so the city is identical on every machine. */
class Random
{
public:
	explicit Random(uint64_t seed) : State(seed ^ 0x9E3779B97F4A7C15ull) {}
	double Unit()
	{
		State += 0x9E3779B97F4A7C15ull;
		uint64_t z = State;
		z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
		z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
		return static_cast<double>((z ^ (z >> 31)) >> 11) * (1.0 / 9007199254740992.0);
	}
	double Range(double lo, double hi) { return lo + (hi - lo) * Unit(); }
	bool Chance(double p) { return Unit() < p; }
	int Index(int count) { return std::min(static_cast<int>(Unit() * count), count - 1); }
	/** As if so many numbers had been drawn. */
	void Skip(uint64_t count) { State += count * 0x9E3779B97F4A7C15ull; }

private:
	uint64_t State;
};
}
