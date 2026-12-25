// Enough of HLSL for clang to compile the shader code of Content/Python/peak_skyline.py as it stands, so that the preview
// runs the formulas of the game and not a copy of them. Needs clang: its vectors have .xyz and .rgb like HLSL.
#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

typedef float float2 __attribute__((ext_vector_type(2)));
typedef float float3 __attribute__((ext_vector_type(3)));
typedef float float4 __attribute__((ext_vector_type(4)));

namespace hlsl
{
inline void put(float* v, int& n, float a) { v[n++] = a; }
inline void put(float* v, int& n, float2 a) { v[n++] = a.x; v[n++] = a.y; }
inline void put(float* v, int& n, float3 a) { v[n++] = a.x; v[n++] = a.y; v[n++] = a.z; }
inline void put(float* v, int& n, float4 a) { v[n++] = a.x; v[n++] = a.y; v[n++] = a.z; v[n++] = a.w; }
inline void put(float* v, int& n, double a) { v[n++] = float(a); }
inline void put(float* v, int& n, int a) { v[n++] = float(a); }
template <class... A> float2 make2(A... a) { float v[8]; int n = 0; (put(v, n, a), ...); float2 r; r.x = v[0]; r.y = v[1]; return r; }
template <class... A> float3 make3(A... a) { float v[12]; int n = 0; (put(v, n, a), ...); float3 r; r.x = v[0]; r.y = v[1]; r.z = v[2]; return r; }
template <class... A> float4 make4(A... a) { float v[16]; int n = 0; (put(v, n, a), ...); float4 r; r.x = v[0]; r.y = v[1]; r.z = v[2]; r.w = v[3]; return r; }
}

inline float dot(float2 a, float2 b) { return a.x * b.x + a.y * b.y; }
inline float dot(float3 a, float3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline float dot(float4 a, float4 b) { return a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w; }
template <class T> float length(T a) { return std::sqrt(dot(a, a)); }
template <class T> T normalize(T a) { return a / length(a); }
inline float3 cross(float3 a, float3 b) { float3 r; r.x = a.y * b.z - a.z * b.y; r.y = a.z * b.x - a.x * b.z; r.z = a.x * b.y - a.y * b.x; return r; }
template <class V> V splat(float s) { V v = s; return v; }

#define HLSL_ONE(name, call) \
	inline float name(float a) { return call(a); } \
	inline float2 name(float2 a) { float2 r; r.x = call(a.x); r.y = call(a.y); return r; } \
	inline float3 name(float3 a) { float3 r; r.x = call(a.x); r.y = call(a.y); r.z = call(a.z); return r; } \
	inline float4 name(float4 a) { float4 r; r.x = call(a.x); r.y = call(a.y); r.z = call(a.z); r.w = call(a.w); return r; }
namespace hlsl
{
inline float one_frac(float a) { return a - std::floor(a); }
inline float one_saturate(float a) { return a < 0.0f ? 0.0f : a > 1.0f ? 1.0f : a; }
inline float one_sign(float a) { return a > 0.0f ? 1.0f : a < 0.0f ? -1.0f : 0.0f; }
inline float one_rsqrt(float a) { return 1.0f / std::sqrt(a); }
}
HLSL_ONE(sin, std::sin)
HLSL_ONE(cos, std::cos)
HLSL_ONE(exp, std::exp)
HLSL_ONE(exp2, std::exp2)
HLSL_ONE(log2, std::log2)
HLSL_ONE(sqrt, std::sqrt)
HLSL_ONE(floor, std::floor)
HLSL_ONE(round, std::nearbyint)
HLSL_ONE(abs, std::fabs)
HLSL_ONE(frac, hlsl::one_frac)
HLSL_ONE(saturate, hlsl::one_saturate)
HLSL_ONE(sign, hlsl::one_sign)
HLSL_ONE(rsqrt, hlsl::one_rsqrt)

#define HLSL_TWO(name, expression) \
	inline float name(float a, float b) { return expression; } \
	inline float2 name(float2 p, float2 q) { float2 r; { float a = p.x, b = q.x; r.x = expression; } { float a = p.y, b = q.y; r.y = expression; } return r; } \
	inline float3 name(float3 p, float3 q) { float3 r; { float a = p.x, b = q.x; r.x = expression; } { float a = p.y, b = q.y; r.y = expression; } { float a = p.z, b = q.z; r.z = expression; } return r; } \
	inline float4 name(float4 p, float4 q) { float4 r; { float a = p.x, b = q.x; r.x = expression; } { float a = p.y, b = q.y; r.y = expression; } { float a = p.z, b = q.z; r.z = expression; } { float a = p.w, b = q.w; r.w = expression; } return r; }
HLSL_TWO(min, a < b ? a : b)
HLSL_TWO(max, a > b ? a : b)
HLSL_TWO(pow, std::pow(a, b))
HLSL_TWO(fmod, std::fmod(a, b))
HLSL_TWO(step, b >= a ? 1.0f : 0.0f)
HLSL_TWO(atan2, std::atan2(a, b))
template <class V> V max(V a, float b) requires(!std::is_arithmetic_v<V>) { return max(a, splat<V>(b)); }
template <class V> V min(V a, float b) requires(!std::is_arithmetic_v<V>) { return min(a, splat<V>(b)); }
template <class V> V pow(V a, float b) requires(!std::is_arithmetic_v<V>) { return pow(a, splat<V>(b)); }
inline float asin(float a) { return std::asin(a); }
inline float acos(float a) { return std::acos(a); }
inline float tan(float a) { return std::tan(a); }

template <class V> V lerp(V a, V b, float t) { return a + (b - a) * t; }
template <class V> V lerp(V a, V b, V t) requires(!std::is_arithmetic_v<V>) { return a + (b - a) * t; }
inline float smoothstep(float a, float b, float x) { const float t = saturate((x - a) / (b - a)); return t * t * (3.0f - 2.0f * t); }
template <class V> V smoothstep(float a, float b, V x) requires(!std::is_arithmetic_v<V>) { const V t = saturate((x - a) / (b - a)); return t * t * (3.0f - 2.0f * t); }
template <class V> V clamp(V x, V a, V b) { return min(max(x, a), b); }
inline float3 reflect(float3 i, float3 n) { return i - 2.0f * dot(i, n) * n; }
inline bool any(float a) { return a != 0.0f; }

struct SamplerState {};

/** A texture with the mips that Unreal makes of it: averages of four, taken from linear values. */
struct Texture2D
{
	struct Level { int W = 0, H = 0; std::vector<float4> Texels; };
	std::vector<Level> Levels;

	float4 At(const Level& l, int x, int y) const
	{
		x = ((x % l.W) + l.W) % l.W;
		y = ((y % l.H) + l.H) % l.H;
		return l.Texels[size_t(y) * size_t(l.W) + size_t(x)];
	}
	float4 Bilinear(int level, float u, float v) const
	{
		const Level& l = Levels[size_t(level)];
		const float x = u * float(l.W) - 0.5f, y = v * float(l.H) - 0.5f;
		const float fx = std::floor(x), fy = std::floor(y);
		const int ix = int(fx), iy = int(fy);
		const float ax = x - fx, ay = y - fy;
		return lerp(lerp(At(l, ix, iy), At(l, ix + 1, iy), ax), lerp(At(l, ix, iy + 1), At(l, ix + 1, iy + 1), ax), ay);
	}
	float4 Trilinear(float mip, float u, float v) const
	{
		mip = std::min(std::max(mip, 0.0f), float(Levels.size() - 1));
		const int low = int(mip);
		const float part = mip - float(low);
		const float4 a = Bilinear(low, u, v);
		return part <= 0.0f ? a : lerp(a, Bilinear(std::min(low + 1, int(Levels.size()) - 1), u, v), part);
	}
	/** Several samples along the long side of the footprint, as a graphics card does it with 8 x anisotropy. */
	float4 Grad(float2 uv, float2 dx, float2 dy) const
	{
		float2 size;
		size.x = float(Levels[0].W);
		size.y = float(Levels[0].H);
		const float a = length(dx * size), b = length(dy * size);
		const float2 way = a > b ? dx : dy;
		const float longest = std::max(a, b), shortest = std::max(std::min(a, b), longest / 8.0f);
		const int count = std::max(1, int(std::ceil(longest / std::max(shortest, 1.0e-6f) - 0.01f)));
		const float mip = std::log2(std::max(shortest, 1.0e-6f));
		float4 sum = 0.0f;
		for (int n = 0; n < count; ++n)
		{
			const float2 at = uv + way * ((float(n) + 0.5f) / float(count) - 0.5f);
			sum += Trilinear(mip, at.x, at.y);
		}
		return sum / float(count);
	}
};
inline float4 Texture2DSampleGrad(const Texture2D& t, SamplerState, float2 uv, float2 dx, float2 dy) { return t.Grad(uv, dx, dy); }
inline float4 Texture2DSampleLevel(const Texture2D& t, SamplerState, float2 uv, float mip) { return t.Trilinear(mip, uv.x, uv.y); }

#define BRANCH
#define FLATTEN
#define LOOP
#define UNROLL
#define half float
#define half3 float3
#define half4 float4
// From here on float3(...) with brackets makes a vector, as it does in HLSL.
#define float2(...) hlsl::make2(__VA_ARGS__)
#define float3(...) hlsl::make3(__VA_ARGS__)
#define float4(...) hlsl::make4(__VA_ARGS__)
