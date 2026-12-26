// As much of Unreal as PeakBot.cpp needs, so that the crew's own code can be compiled and can fight without the engine.
// Only for Tests/fight. Nothing here is part of the game.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <random>
#include <vector>

using int32 = int32_t;
using uint32 = uint32_t;
using uint64 = uint64_t;
using uint8 = uint8_t;
#define INDEX_NONE (-1)
#define PEAK_API
#define UCLASS(...)
#define UPROPERTY(...)
#define GENERATED_BODY()
#define TEXT(x) x
#define SCENE_QUERY_STAT(x) 0
#define UE_LOG(...)

struct FMath
{
	static inline std::mt19937 Dice{1};
	static double Unit() { return std::uniform_real_distribution<double>(0.0, 1.0)(Dice); }
	static float FRand() { return static_cast<float>(Unit()); }
	static double FRandRange(double a, double b) { return a + (b - a) * Unit(); }
	static int32 RandRange(int32 a, int32 b) { return std::uniform_int_distribution<int32>(a, b)(Dice); }
	static bool RandBool() { return Unit() < 0.5; }
	template <typename T> static T Square(T v) { return v * v; }
	template <typename T> static T Abs(T v) { return std::abs(v); }
	template <typename A, typename B> static auto Max(A a, B b) -> decltype(a + b) { return a > b ? a : b; }
	template <typename A, typename B> static auto Min(A a, B b) -> decltype(a + b) { return a < b ? a : b; }
	static double Clamp(double v, double a, double b) { return std::min(std::max(v, a), b); }
	static double Acos(double v) { return std::acos(v); }
	static double Atan2(double y, double x) { return std::atan2(y, x); }
	static double Sin(double v) { return std::sin(v); }
	static double RadiansToDegrees(double v) { return v * 180.0 / 3.14159265358979; }
	static double DegreesToRadians(double v) { return v * 3.14159265358979 / 180.0; }
	static int32 FloorToInt32(double v) { return static_cast<int32>(std::floor(v)); }
	template <typename T> static T Lerp(const T& a, const T& b, double t) { return a + (b - a) * t; }
};

struct FRotator;
struct FVector
{
	double X = 0.0, Y = 0.0, Z = 0.0;
	FVector() = default;
	FVector(double x, double y, double z) : X(x), Y(y), Z(z) {}
	static const FVector ZeroVector;
	FVector operator+(const FVector& o) const { return {X + o.X, Y + o.Y, Z + o.Z}; }
	FVector operator-(const FVector& o) const { return {X - o.X, Y - o.Y, Z - o.Z}; }
	FVector operator-() const { return {-X, -Y, -Z}; }
	FVector operator*(double s) const { return {X * s, Y * s, Z * s}; }
	FVector operator/(double s) const { return {X / s, Y / s, Z / s}; }
	FVector& operator+=(const FVector& o) { return *this = *this + o; }
	FVector& operator-=(const FVector& o) { return *this = *this - o; }
	double SizeSquared() const { return X * X + Y * Y + Z * Z; }
	double Size() const { return std::sqrt(SizeSquared()); }
	double Size2D() const { return std::hypot(X, Y); }
	FVector GetSafeNormal() const { const double s = Size(); return s > 1e-6 ? *this / s : FVector(); }
	FVector GetSafeNormal2D() const { return FVector(X, Y, 0.0).GetSafeNormal(); }
	FVector GetClampedToMaxSize(double most) const { const double s = Size(); return s > most && s > 0.0 ? *this * (most / s) : *this; }
	bool IsNearlyZero() const { return Size() < 1e-4; }
	FRotator Rotation() const;
	static double DotProduct(const FVector& a, const FVector& b) { return a.X * b.X + a.Y * b.Y + a.Z * b.Z; }
	static double Dist(const FVector& a, const FVector& b) { return (a - b).Size(); }
	static double DistSquared(const FVector& a, const FVector& b) { return (a - b).SizeSquared(); }
	static double Dist2D(const FVector& a, const FVector& b) { return (a - b).Size2D(); }
	static FVector VectorPlaneProject(const FVector& v, const FVector& n) { return v - n * DotProduct(v, n); }
};
inline const FVector FVector::ZeroVector{};
inline FVector operator*(double s, const FVector& v) { return v * s; }

struct FVector2D
{
	double X = 0.0, Y = 0.0;
	FVector2D() = default;
	FVector2D(double x, double y) : X(x), Y(y) {}
	FVector2D operator-(const FVector2D& o) const { return {X - o.X, Y - o.Y}; }
	double Size() const { return std::hypot(X, Y); }
};

struct FRotator
{
	double Pitch = 0.0, Yaw = 0.0, Roll = 0.0;
	FRotator() = default;
	FRotator(double p, double y, double r) : Pitch(p), Yaw(y), Roll(r) {}
	FRotator operator-(const FRotator& o) const { return {Pitch - o.Pitch, Yaw - o.Yaw, Roll - o.Roll}; }
	static double NormalizeAxis(double a) { a = std::fmod(a + 180.0, 360.0); return a < 0.0 ? a + 180.0 : a - 180.0; }
	/** Without the roll, which nothing here needs. */
	FVector RotateVector(const FVector& v) const
	{
		const double p = Pitch * 3.14159265358979 / 180.0, y = Yaw * 3.14159265358979 / 180.0;
		const double x = v.X * std::cos(p) - v.Z * std::sin(p), z = v.X * std::sin(p) + v.Z * std::cos(p);
		return {x * std::cos(y) - v.Y * std::sin(y), x * std::sin(y) + v.Y * std::cos(y), z};
	}
	FVector UnrotateVector(const FVector& v) const // level only
	{
		const double y = Yaw * 3.14159265358979 / 180.0;
		return {v.X * std::cos(y) + v.Y * std::sin(y), -v.X * std::sin(y) + v.Y * std::cos(y), v.Z};
	}
	FVector Vector() const { return RotateVector({1, 0, 0}); }
};
inline FRotator FVector::Rotation() const
{
	return {std::atan2(Z, std::hypot(X, Y)) * 180.0 / 3.14159265358979, std::atan2(Y, X) * 180.0 / 3.14159265358979, 0.0};
}

/** Turned about the upright axis only, as the frame of a body is. */
struct FTransform
{
	FRotator Turn;
	FVector At;
	FTransform() = default;
	FTransform(const FRotator& turn, const FVector& at) : Turn(turn), At(at) {}
	FVector GetLocation() const { return At; }
	FVector TransformPosition(const FVector& v) const { return At + Turn.RotateVector(v); }
	FVector InverseTransformPosition(const FVector& v) const { return Turn.UnrotateVector(v - At); }
	FVector InverseTransformVectorNoScale(const FVector& v) const { return Turn.UnrotateVector(v); }
};

template <typename KeyType, typename ValueType>
struct TPair
{
	KeyType Key;
	ValueType Value;
};

template <int N> struct TInlineAllocator {};
template <typename T, typename Allocator = void>
class TArray
{
public:
	int32 Num() const { return static_cast<int32>(Data.size()); }
	bool IsEmpty() const { return Data.empty(); }
	void Add(const T& v) { Data.push_back(v); }
	void AddUnique(const T& v) { if (!Contains(v)) { Data.push_back(v); } }
	void Reset() { Data.clear(); }
	void RemoveAt(int32 i) { Data.erase(Data.begin() + i); }
	void Insert(const T& v, int32 i) { Data.insert(Data.begin() + i, v); }
	T Pop() { T v = Data.back(); Data.pop_back(); return v; }
	bool IsValidIndex(int32 i) const { return i >= 0 && i < Num(); }
	T& Last() { return Data.back(); }
	template <typename U> bool Contains(const U& v) const { return std::find(Data.begin(), Data.end(), v) != Data.end(); }
	template <typename P> bool ContainsByPredicate(P&& p) const { return std::any_of(Data.begin(), Data.end(), p); }
	T& operator[](int32 i) { return Data.at(static_cast<size_t>(i)); }
	const T& operator[](int32 i) const { return Data.at(static_cast<size_t>(i)); }
	auto begin() { return Data.begin(); }
	auto end() { return Data.end(); }
	auto begin() const { return Data.begin(); }
	auto end() const { return Data.end(); }
private:
	std::vector<T> Data;
};
namespace Algo
{
template <typename Range, typename By> auto MinElementBy(Range& range, By&& by)
{
	auto best = range.begin();
	for (auto i = range.begin(); i != range.end(); ++i) { best = by(*i) < by(*best) ? i : best; }
	return &*best;
}
}

/** Nothing is destroyed during a fight, so both are plain pointers. */
template <typename T>
struct TObjectPtr
{
	T* P = nullptr;
	TObjectPtr() = default;
	TObjectPtr(T* p) : P(p) {}
	T* Get() const { return P; }
	T* operator->() const { return P; }
	T& operator*() const { return *P; }
	operator T*() const { return P; }
};
template <typename T>
struct TWeakObjectPtr
{
	T* P = nullptr;
	TWeakObjectPtr() = default;
	TWeakObjectPtr(T* p) : P(p) {}
	T* Get() const { return P; }
	bool IsValid() const { return P != nullptr; }
	void Reset() { P = nullptr; }
	T* operator->() const { return P; }
	T& operator*() const { return *P; }
	bool operator==(const TWeakObjectPtr& o) const { return P == o.P; }
	bool operator!=(const TWeakObjectPtr& o) const { return P != o.P; }
	bool operator<(const TWeakObjectPtr& o) const { return P < o.P; }
};
template <typename K, typename V>
struct TMap
{
	std::map<K, V> Data;
	V* Find(const K& k) { auto i = Data.find(k); return i == Data.end() ? nullptr : &i->second; }
	const V* Find(const K& k) const { auto i = Data.find(k); return i == Data.end() ? nullptr : &i->second; }
	V& FindOrAdd(const K& k) { return Data[k]; }
};

enum ECollisionChannel { ECC_Visibility };
class UPrimitiveComponent;
struct FHitResult
{
	FVector ImpactPoint;
	double Distance = 0.0;
	int32 Item = INDEX_NONE;
};
class UObject
{
public:
	uint32 GetUniqueID() const { return 1; }
	virtual ~UObject() = default;
};
class AActor;
struct FCollisionQueryParams
{
	FCollisionQueryParams(int, bool, const AActor* = nullptr) {}
	void AddIgnoredActor(const AActor*) {}
};
class UWorld : public UObject
{
public:
	double Time = 0.0;
	double GetTimeSeconds() const { return Time; }
	/** Only the city stops a line. Defined by the fight. */
	bool LineTraceSingleByChannel(FHitResult& Hit, const FVector& From, const FVector& To, ECollisionChannel, const FCollisionQueryParams&) const;
};
inline UWorld* GWorld = nullptr;
inline uint64 GFrameCounter = 0;
class AActor : public UObject
{
public:
	struct { bool bCanEverTick = false; } PrimaryActorTick;
	virtual void Tick(float) {}
	UWorld* GetWorld() const { return GWorld; }
	FVector Location;
	FRotator Rotation;
	double Born = 0.0;
	FVector GetActorLocation() const { return Location; }
	FRotator GetActorRotation() const { return Rotation; }
	double GetGameTimeSinceCreation() const { return GWorld->Time - Born; }
};
class AController;
class APawn : public AActor
{
public:
	AController* Controller = nullptr;
	AController* GetController() const { return Controller; }
	void FaceRotation(const FRotator& R, float) { Rotation.Yaw = R.Yaw; }
};
class AController : public AActor
{
public:
	APawn* Pawn = nullptr;
	FRotator Control;
	APawn* GetPawn() const { return Pawn; }
	FRotator GetControlRotation() const { return Control; }
	void SetControlRotation(const FRotator& R) { Control = R; }
	virtual void OnPossess(APawn* P) { Pawn = P; P->Controller = this; }
protected:
	using Super = AController;
};
template <typename T> bool IsValid(const T* p) { return p != nullptr; }
template <typename T> bool IsValid(const TObjectPtr<T>& p) { return p.P != nullptr; }
template <typename To, typename From> To* Cast(From* p) { return dynamic_cast<To*>(p); }
template <typename To, typename From> To* CastChecked(From* p) { return dynamic_cast<To*>(p); }
template <typename To, typename From> const To* Cast(const From* p) { return dynamic_cast<const To*>(p); }
