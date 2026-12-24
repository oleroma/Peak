// How much of a person somebody sees: the share of the outline that is not behind anything, arms included.
// It is measured on the same capsules that bullets hit, so whatever can be seen can be shot and the other way round.
#pragma once

#include <algorithm>
#include <vector>

#include "Anatomy.h"

namespace PeakCore
{
/** One stretch of the outline at one height, from its left end to its right end as the watcher sees it. */
struct OutlinePiece
{
	Vec3 Left, Right;
	double From = 0.0; // the left end, across the view
	double Width = 0.0;
	double Height = 0.0;
};

/** The gun, in the body frame. */
struct HeldGun
{
	static constexpr double Radius = 3.0;
	Vec3 Grip, Muzzle;
};

/** Cuts the outline into level strips. The eye is in the body frame. Phase is where in its strip each cut lies. */
inline std::vector<OutlinePiece> OutlineStrips(const std::vector<BodyCapsule<Zone>>& zones, const Vec3& eye, int strips, double phase = .5)
{
	const Vec3 towards = Normalized({eye.x, eye.y, 0}, {1, 0, 0}), across{-towards.y, towards.x, 0};
	double low = 1e9, high = -1e9;
	for (const auto& part : zones)
	{
		low = std::min({low, part.A.z - part.Radius, part.B.z - part.Radius});
		high = std::max({high, part.A.z + part.Radius, part.B.z + part.Radius});
	}
	struct Span { double From, To, DepthFrom, DepthTo; };
	std::vector<OutlinePiece> pieces;
	std::vector<Span> spans;
	for (int strip = 0; strip < strips; ++strip)
	{
		const double z = Lerp(low, high, (strip + phase) / strips);
		spans.clear();
		for (const auto& part : zones)
		{
			// The capsule seen flat: a few balls along it are close enough, and never miss a level one.
			constexpr int Balls = 7;
			Span span{1e9, -1e9, 0, 0};
			for (int i = 0; i < Balls; ++i)
			{
				const Vec3 at = part.A + (part.B - part.A) * (i / (Balls - 1.0));
				const double up = z - at.z, half = part.Radius * part.Radius - up * up;
				if (half <= 0.0)
				{
					continue;
				}
				const double side = Dot(at, across), wide = std::sqrt(half), depth = Dot(at, towards);
				if (side - wide < span.From) { span.From = side - wide; span.DepthFrom = depth; }
				if (side + wide > span.To) { span.To = side + wide; span.DepthTo = depth; }
			}
			if (span.To > span.From)
			{
				spans.push_back(span);
			}
		}
		std::sort(spans.begin(), spans.end(), [](const Span& a, const Span& b) { return a.From < b.From; });
		for (size_t i = 0; i < spans.size();)
		{
			Span whole = spans[i];
			for (++i; i < spans.size() && spans[i].From <= whole.To; ++i)
			{
				if (spans[i].To > whole.To)
				{
					whole.To = spans[i].To;
					whole.DepthTo = spans[i].DepthTo;
				}
			}
			const auto point = [&](double side, double depth) { return across * side + towards * depth + Vec3{0, 0, z}; };
			pieces.push_back({point(whole.From, whole.DepthFrom), point(whole.To, whole.DepthTo), whole.From, whole.To - whole.From, (high - low) / strips});
		}
	}
	return pieces;
}

/**
 * 0 hidden, 1 all of it. Sees(point) tells whether the watcher's line to a point of the body is free. Where an edge cuts
 * a strip, the cut is searched for, so the share grows with every degree of a lean instead of from point to point.
 * Edges are mostly upright, so the search begins where the last strip was cut: that saves half of the lines.
 */
template <typename SeesFunction>
double ExposedOutline(const std::vector<BodyCapsule<Zone>>& zones, const Vec3& eye, SeesFunction&& sees, const HeldGun* gun = nullptr, int strips = 18, double phase = .5)
{
	constexpr double NoEdge = 1e9, Close = 1.0; // cm
	double all = 0.0, shown = 0.0, edge = NoEdge;
	// The last strip that was all in view or all hidden, for edges that lie level, like a window sill.
	const OutlinePiece* below = nullptr;
	bool belowSeen = false;
	const std::vector<OutlinePiece> pieces = OutlineStrips(zones, eye, strips, phase);
	for (const OutlinePiece& piece : pieces)
	{
		const auto at = [&](double t) { return piece.Left * (1.0 - t) + piece.Right * t; };
		// How much is free between a point that shows and one that does not.
		const auto cut = [&](double seen, double hidden)
		{
			const double from = seen;
			const auto look = [&](double t) { (sees(at(t)) ? seen : hidden) = t; };
			const double guess = (edge - piece.From) / piece.Width, off = Close / piece.Width * (hidden > seen ? 1.0 : -1.0);
			const double low = std::min(seen, hidden), high = std::max(seen, hidden);
			if (guess - std::fabs(off) > low && guess + std::fabs(off) < high)
			{
				look(guess - off);
				if (seen == guess - off)
				{
					look(guess + off);
				}
			}
			// The first cut is a guess for all the others, so it has to be a good one.
			const double enough = edge == NoEdge ? .4 : 2.0 * Close + .01;
			while (std::fabs(seen - hidden) * piece.Width > enough)
			{
				look((seen + hidden) * .5);
			}
			const double middle = (seen + hidden) * .5;
			edge = piece.From + middle * piece.Width;
			return std::fabs(middle - from);
		};
		all += piece.Width * piece.Height;
		const bool left = sees(at(0.0)), right = sees(at(1.0));
		if (left != right)
		{
			shown += piece.Height * piece.Width * cut(left ? 0.0 : 1.0, left ? 1.0 : 0.0);
			below = nullptr;
		}
		else if (piece.Width < 14.0)
		{
			shown += left ? piece.Width * piece.Height : 0.0;
		}
		else if (sees(at(.5)) == left)
		{
			shown += left ? piece.Width * piece.Height : 0.0;
			if (below && belowSeen != left)
			{
				const Vec3 from = (below->Left + below->Right) * .5, to = at(.5);
				double low = 0.0, high = 1.0;
				for (int step = 0; step < 3; ++step)
				{
					const double middle = (low + high) * .5;
					(sees(from * (1.0 - middle) + to * middle) == belowSeen ? low : high) = middle;
				}
				// Counted by strips, the edge would lie half way between them.
				shown += ((low + high) * .5 - .5) * (belowSeen ? 1.0 : -1.0) * piece.Height * (below->Width + piece.Width) * .5;
			}
			below = &piece;
			belowSeen = left;
		}
		else
		{
			// A post in front of the middle, or a gap that shows only the middle.
			shown += piece.Height * piece.Width * (left ? cut(0.0, .5) + cut(1.0, .5) : cut(.5, 0.0) + cut(.5, 1.0));
		}
	}
	if (gun)
	{
		// Too thin for the strips. Its area as seen, by how much of its length shows.
		constexpr int Points = 5;
		const Vec3 along = gun->Muzzle - gun->Grip, line = Normalized((gun->Grip + gun->Muzzle) * .5 - eye);
		const double area = 2.0 * HeldGun::Radius * Length(along - line * Dot(along, line)) + Pi * HeldGun::Radius * HeldGun::Radius;
		all += area;
		for (int i = 0; i < Points; ++i)
		{
			shown += sees(gun->Grip + along * (i / (Points - 1.0))) ? area / Points : 0.0;
		}
	}
	return all > 0.0 ? Clamp(shown / all, 0.0, 1.0) : 0.0;
}
}
