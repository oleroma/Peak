// The smallest thing that can check rules. Every *Tests.cpp here becomes its own program.
#pragma once

#include <cmath>
#include <cstdio>

inline int Failures = 0;
inline int Checks = 0;

inline void Expect(bool ok, const char* what, int line)
{
	++Checks;
	if (!ok)
	{
		++Failures;
		std::printf("  FAILED line %d: %s\n", line, what);
	}
}
#define EXPECT(cond) Expect((cond), #cond, __LINE__)

inline void ExpectNear(double value, double wanted, double tolerance, const char* what, int line)
{
	++Checks;
	if (!(std::fabs(value - wanted) <= tolerance))
	{
		++Failures;
		std::printf("  FAILED line %d: %s = %.4f, wanted %.4f +- %.4f\n", line, what, value, wanted, tolerance);
	}
}
#define EXPECT_NEAR(value, wanted, tolerance) ExpectNear((value), (wanted), (tolerance), #value, __LINE__)

/** Prints the total and gives the exit code. */
inline int Report()
{
	std::printf("%d checks, %d failed\n", Checks, Failures);
	return Failures == 0 ? 0 : 1;
}
