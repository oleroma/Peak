#pragma once
#include "PeakTypes.h"

/** The real city, with lines of sight through its real boxes. */
class APeakCity : public AActor
{
public:
	APeakCity();
	const PeakCore::CityLayout& Layout() const { return City; }
	const PeakCore::LowWalls& Walls() const { return LowOnes; }
	bool Inspect(const FHitResult& Hit, const FVector& Direction, PeakCore::Surface& OutSurface, double& OutThicknessCm) const;
	/** The first box on the way, or false. Fraction is 0 to 1. */
	bool FirstHit(const FVector& From, const FVector& To, double& Fraction, int32& Box) const;
	PeakCore::BlockIndex Ground;
	mutable uint64 Traces = 0;

private:
	PeakCore::CityLayout City;
	PeakCore::LowWalls LowOnes;
	static constexpr double Cell = 200.0;
	std::map<std::tuple<int, int, int>, std::vector<int32>> Cells;
	mutable std::vector<uint64> Asked; // by box, the last line that looked at it
	mutable uint64 Line = 0;
};
