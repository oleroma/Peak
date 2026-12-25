// Enough of HLSL for a C++ compiler to run the shader code of Content/Python/peak_shine.py as it stands. shine.py wraps every
// piece of it in a function with this in front, so the preview has the same formulas as the game down to the last digit.
#pragma once

#include <cmath>
#include <cstdint>

namespace hlsl
{
template <class T, int A, int B>
struct Pick2
{
	float v[4];
	operator T() const { return T(v[A], v[B]); }
	Pick2& operator=(const T& o) { v[A] = o.x; v[B] = o.y; return *this; }
	Pick2& operator=(const Pick2& o) { return *this = T(o); }
	void operator+=(const T& o) { *this = T(v[A] + o.x, v[B] + o.y); }
	void operator-=(const T& o) { *this = T(v[A] - o.x, v[B] - o.y); }
	void operator*=(const T& o) { *this = T(v[A] * o.x, v[B] * o.y); }
	void operator*=(float s) { *this = T(v[A] * s, v[B] * s); }
};
template <class T, int A, int B, int C>
struct Pick3
{
	float v[4];
	operator T() const { return T(v[A], v[B], v[C]); }
	Pick3& operator=(const T& o) { v[A] = o.x; v[B] = o.y; v[C] = o.z; return *this; }
	Pick3& operator=(const Pick3& o) { return *this = T(o); }
	void operator*=(const T& o) { *this = T(v[A] * o.x, v[B] * o.y, v[C] * o.z); }
	void operator*=(float s) { *this = T(v[A] * s, v[B] * s, v[C] * s); }
	void operator+=(const T& o) { *this = T(v[A] + o.x, v[B] + o.y, v[C] + o.z); }
};
struct float2
{
	union { struct { float x, y; }; struct { float r, g; }; Pick2<float2, 0, 1> xy; Pick2<float2, 1, 0> yx; Pick2<float2, 0, 0> xx; Pick2<float2, 1, 1> yy; };
	float2() : x(0), y(0) {}
	float2(float a, float b) : x(a), y(b) {}
	float2(const float2& o) : x(o.x), y(o.y) {}
	float2& operator=(const float2& o) { x = o.x; y = o.y; return *this; }
};
struct float3
{
	union
	{
		struct { float x, y, z; };
		struct { float r, g, b; };
		Pick2<float2, 0, 1> xy; Pick2<float2, 0, 2> xz; Pick2<float2, 1, 2> yz; Pick2<float2, 1, 0> yx; Pick2<float2, 2, 0> zx; Pick2<float2, 2, 1> zy; Pick2<float2, 0, 1> rg; Pick2<float2, 1, 2> gb;
		Pick3<float3, 0, 1, 2> xyz; Pick3<float3, 1, 2, 0> yzx; Pick3<float3, 0, 2, 1> xzy; Pick3<float3, 2, 0, 1> zxy; Pick3<float3, 1, 0, 2> yxz; Pick3<float3, 0, 1, 2> rgb;
	};
	float3() : x(0), y(0), z(0) {}
	float3(float a, float b, float c) : x(a), y(b), z(c) {}
	float3(const float2& a, float c) : x(a.x), y(a.y), z(c) {}
	float3(float a, const float2& b) : x(a), y(b.x), z(b.y) {}
	float3(const float3& o) : x(o.x), y(o.y), z(o.z) {}
	float3& operator=(const float3& o) { x = o.x; y = o.y; z = o.z; return *this; }
};
struct float4
{
	union
	{
		struct { float x, y, z, w; };
		struct { float r, g, b, a; };
		Pick2<float2, 0, 1> xy; Pick2<float2, 2, 3> zw; Pick2<float2, 0, 2> xz; Pick2<float2, 1, 2> yz; Pick2<float2, 1, 3> yw; Pick2<float2, 3, 2> wz; Pick2<float2, 1, 0> yx; Pick2<float2, 3, 0> wx; Pick2<float2, 0, 1> rg;
		Pick3<float3, 0, 1, 2> xyz; Pick3<float3, 1, 2, 3> yzw; Pick3<float3, 0, 1, 2> rgb;
	};
	float4() : x(0), y(0), z(0), w(0) {}
	float4(float a, float b, float c, float d) : x(a), y(b), z(c), w(d) {}
	float4(const float3& a, float d) : x(a.x), y(a.y), z(a.z), w(d) {}
	float4(const float2& a, const float2& b) : x(a.x), y(a.y), z(b.x), w(b.y) {}
	float4(const float4& o) : x(o.x), y(o.y), z(o.z), w(o.w) {}
	float4& operator=(const float4& o) { x = o.x; y = o.y; z = o.z; w = o.w; return *this; }
};

#define EACH(OP) \
	inline float2 operator OP(const float2& a, const float2& b) { return {a.x OP b.x, a.y OP b.y}; } \
	inline float2 operator OP(const float2& a, float b) { return {a.x OP b, a.y OP b}; } \
	inline float2 operator OP(float a, const float2& b) { return {a OP b.x, a OP b.y}; } \
	inline float3 operator OP(const float3& a, const float3& b) { return {a.x OP b.x, a.y OP b.y, a.z OP b.z}; } \
	inline float3 operator OP(const float3& a, float b) { return {a.x OP b, a.y OP b, a.z OP b}; } \
	inline float3 operator OP(float a, const float3& b) { return {a OP b.x, a OP b.y, a OP b.z}; } \
	inline float4 operator OP(const float4& a, const float4& b) { return {a.x OP b.x, a.y OP b.y, a.z OP b.z, a.w OP b.w}; } \
	inline float4 operator OP(const float4& a, float b) { return {a.x OP b, a.y OP b, a.z OP b, a.w OP b}; } \
	inline float4 operator OP(float a, const float4& b) { return {a OP b.x, a OP b.y, a OP b.z, a OP b.w}; } \
	inline float2& operator OP##=(float2& a, const float2& b) { return a = a OP b; } \
	inline float2& operator OP##=(float2& a, float b) { return a = a OP b; } \
	inline float3& operator OP##=(float3& a, const float3& b) { return a = a OP b; } \
	inline float3& operator OP##=(float3& a, float b) { return a = a OP b; } \
	inline float4& operator OP##=(float4& a, const float4& b) { return a = a OP b; } \
	inline float4& operator OP##=(float4& a, float b) { return a = a OP b; }
EACH(+)
EACH(-)
EACH(*)
EACH(/)
#undef EACH
inline float2 operator-(const float2& a) { return {-a.x, -a.y}; }
inline float3 operator-(const float3& a) { return {-a.x, -a.y, -a.z}; }
inline float4 operator-(const float4& a) { return {-a.x, -a.y, -a.z, -a.w}; }

#define ONE(NAME, CODE) \
	inline float NAME(float a) { return CODE; } \
	inline float2 NAME(const float2& v) { return {NAME(v.x), NAME(v.y)}; } \
	inline float3 NAME(const float3& v) { return {NAME(v.x), NAME(v.y), NAME(v.z)}; } \
	inline float4 NAME(const float4& v) { return {NAME(v.x), NAME(v.y), NAME(v.z), NAME(v.w)}; }
ONE(sin, ::sinf(a))
ONE(cos, ::cosf(a))
ONE(tan, ::tanf(a))
ONE(exp, ::expf(a))
ONE(exp2, ::exp2f(a))
ONE(log2, ::log2f(a))
ONE(sqrt, ::sqrtf(a))
ONE(abs, ::fabsf(a))
ONE(floor, ::floorf(a))
ONE(round, ::roundf(a))
ONE(frac, a - ::floorf(a))
ONE(saturate, a < 0.0f ? 0.0f : a > 1.0f ? 1.0f : a)
ONE(sign, a > 0.0f ? 1.0f : a < 0.0f ? -1.0f : 0.0f)
#undef ONE
inline int abs(int a) { return a < 0 ? -a : a; }

#define TWO(NAME, CODE) \
	inline float NAME(float a, float b) { return CODE; } \
	inline float2 NAME(const float2& a, const float2& b) { return {NAME(a.x, b.x), NAME(a.y, b.y)}; } \
	inline float3 NAME(const float3& a, const float3& b) { return {NAME(a.x, b.x), NAME(a.y, b.y), NAME(a.z, b.z)}; } \
	inline float4 NAME(const float4& a, const float4& b) { return {NAME(a.x, b.x), NAME(a.y, b.y), NAME(a.z, b.z), NAME(a.w, b.w)}; } \
	inline float2 NAME(const float2& a, float b) { return {NAME(a.x, b), NAME(a.y, b)}; } \
	inline float3 NAME(const float3& a, float b) { return {NAME(a.x, b), NAME(a.y, b), NAME(a.z, b)}; }
TWO(min, a < b ? a : b)
TWO(max, a > b ? a : b)
TWO(pow, ::powf(a, b))
TWO(fmod, ::fmodf(a, b))
TWO(step, b >= a ? 1.0f : 0.0f)
#undef TWO
inline float atan2(float a, float b) { return ::atan2f(a, b); }
inline float clamp(float a, float low, float high) { return min(max(a, low), high); }
inline float2 clamp(const float2& a, float low, float high) { return min(max(a, low), high); }
inline float2 clamp(const float2& a, const float2& low, const float2& high) { return min(max(a, low), high); }
inline float lerp(float a, float b, float t) { return a + (b - a) * t; }
inline float2 lerp(const float2& a, const float2& b, float t) { return a + (b - a) * t; }
inline float3 lerp(const float3& a, const float3& b, float t) { return a + (b - a) * t; }
inline float4 lerp(const float4& a, const float4& b, float t) { return a + (b - a) * t; }
inline float3 lerp(const float3& a, const float3& b, const float3& t) { return a + (b - a) * t; }
inline float smoothstep(float a, float b, float x) { const float t = saturate((x - a) / (b - a)); return t * t * (3.0f - 2.0f * t); }
inline float dot(const float2& a, const float2& b) { return a.x * b.x + a.y * b.y; }
inline float dot(const float3& a, const float3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline float dot(const float4& a, const float4& b) { return a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w; }
inline float length(const float2& a) { return ::sqrtf(dot(a, a)); }
inline float length(const float3& a) { return ::sqrtf(dot(a, a)); }
inline float3 cross(const float3& a, const float3& b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline float2 normalize(const float2& a) { return a / length(a); }
inline float3 normalize(const float3& a) { return a / length(a); }
inline float3 reflect(const float3& i, const float3& n) { return i - n * (2.0f * dot(n, i)); }

struct SamplerState {};

/** A picture with all its smaller levels, four numbers a point, read the way a graphics card does. */
struct Texture2D
{
	const float* Data = nullptr; // the levels one after the other, each half as wide
	int Wide = 0, High = 0, Levels = 0;
	bool Wrap = false;
	float4 SampleGrad(const SamplerState&, const float2& uv, const float2& dx, const float2& dy) const;
};

inline float4 Point(const float* data, int wide, int high, int x, int y, bool wrap)
{
	x = wrap ? ((x % wide) + wide) % wide : x < 0 ? 0 : x >= wide ? wide - 1 : x;
	y = wrap ? ((y % high) + high) % high : y < 0 ? 0 : y >= high ? high - 1 : y;
	const float* p = data + 4 * (static_cast<size_t>(y) * wide + x);
	return {p[0], p[1], p[2], p[3]};
}

inline float4 Level(const Texture2D& t, const float2& uv, int level)
{
	const float* data = t.Data;
	int wide = t.Wide, high = t.High;
	for (int n = 0; n < level; ++n)
	{
		data += 4 * static_cast<size_t>(wide) * high;
		wide = wide > 1 ? wide / 2 : 1;
		high = high > 1 ? high / 2 : 1;
	}
	const float x = uv.x * wide - 0.5f, y = uv.y * high - 0.5f;
	const float fx = frac(x), fy = frac(y);
	const int ix = static_cast<int>(::floorf(x)), iy = static_cast<int>(::floorf(y));
	return lerp(lerp(Point(data, wide, high, ix, iy, t.Wrap), Point(data, wide, high, ix + 1, iy, t.Wrap), fx),
		lerp(Point(data, wide, high, ix, iy + 1, t.Wrap), Point(data, wide, high, ix + 1, iy + 1, t.Wrap), fx), fy);
}

inline float4 Texture2DSampleLevel(const Texture2D& t, const SamplerState&, const float2& uv, float level)
{
	level = clamp(level, 0.0f, static_cast<float>(t.Levels - 1));
	const int low = static_cast<int>(level);
	const float part = level - low;
	return part < 0.001f ? Level(t, uv, low) : lerp(Level(t, uv, low), Level(t, uv, low + 1 < t.Levels ? low + 1 : low), part);
}

/** As sharp as the short side of the pixel allows, with up to eight looks along the long one. */
inline float4 Texture2D::SampleGrad(const SamplerState& s, const float2& uv, const float2& dx, const float2& dy) const
{
	const float2 size(static_cast<float>(Wide), static_cast<float>(High));
	const float x = length(dx * size), y = length(dy * size), wide = max(max(x, y), 1.0e-6f), narrow = max(min(x, y), wide / 8.0f);
	const int looks = static_cast<int>(clamp(::ceilf(wide / max(narrow, 1.0f)), 1.0f, 8.0f));
	float4 sum;
	for (int n = 0; n < looks; ++n)
	{
		sum += Texture2DSampleLevel(*this, s, uv + (x > y ? dx : dy) * ((n + 0.5f) / looks - 0.5f), log2(max(narrow, 1.0f)));
	}
	return sum / static_cast<float>(looks);
}

inline float4 UnpackNormalMap(const float4& t)
{
	const float x = t.x * 2.0f - 1.0f, y = t.y * 2.0f - 1.0f;
	return {x, y, ::sqrtf(saturate(1.0f - x * x - y * y)), 1.0f};
}
}
