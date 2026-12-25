// Which models of Assets/manifest/props.json are drawn in place of which generated furniture. They fill the same box and
// face the same way, so the places in CityLayout.h and everything that stops people and bullets stay as they are.
#pragma once

#include "PropModels.h"

namespace PeakCore
{
/** A point of the real model times Scale, turned about z where HalfTurn says so, plus Offset is a point of the generated one. */
struct PropRig
{
	PropKind Kind;
	const char* Asset;
	bool HalfTurn = false;
	Vec3 Offset{0, 0, 0};
	Vec3 Scale{1, 1, 1};
	PropPaint Only = PropPaint::Count; // drawn for this paint alone. Count stands for any
};

/** The first line that fits a kind and its paint counts. */
inline constexpr int PropRigCount = 23;
inline const PropRig& GetPropRig(int index)
{
	static const PropRig Rigs[PropRigCount] = {
		{PropKind::Sofa, "Props/SofaLeather", false, {0, 0, 0}, {0.98, 1.03, 1.02}, PropPaint::Olive},
		{PropKind::Sofa, "Props/SofaLeather", false, {0, 0, 0}, {0.98, 1.03, 1.02}, PropPaint::Mustard},
		{PropKind::Sofa, "Props/Sofa", false, {0, 0, 0}, {0.98, 1.03, 1.02}},
		{PropKind::Armchair, "Props/Armchair", true, {0, 65, 0}, {1, 0.93, 1.06}},
		{PropKind::Bed, "Props/Bed", false, {0, 0, 0}, {1.03, 1, 1}},
		{PropKind::NightTable, "Props/Nightstand", true},
		{PropKind::DiningChair, "Props/Chair"},
		{PropKind::OfficeChair, "Props/OfficeChair"},
		{PropKind::Desk, "Props/OfficeDesk"},
		{PropKind::FoldingTable, "Props/FoldingTable"},
		{PropKind::PoolTable, "Props/PoolTable"},
		{PropKind::Bookcase, "Props/Bookcase", false, {0, 0, 0}, {1.08, 1.07, 1}},
		{PropKind::Cupboard, "Props/SteelCupboard", true, {0, 25, 0}, {1.07, 1, 1.02}, PropPaint::Steel}, // the others are wardrobes
		{PropKind::Filing, "Props/FilingCabinet", true},
		{PropKind::Fridge, "Props/Fridge", false, {0, -30, 0}},
		{PropKind::Plant, "Props/Plant", false, {0, 0, 0}, {1.05, 1.05, 1.05}},
		{PropKind::Crate, "Props/Crate"},
		{PropKind::ShopShelf, "Props/ShopShelf"},
		{PropKind::Extinguisher, "Props/Extinguisher", false, {0, 0, 62}, {0.95, 0.95, 0.95}},
		{PropKind::SlabPiece, "Props/ConcreteSlabA", false, {0, 0, 0}, {1 / 75.0, 1 / 55.0, 1 / 17.0}},
		{PropKind::SlabPieceB, "Props/ConcreteSlabB", false, {0, 0, 0}, {1 / 75.0, 1 / 55.0, 1 / 17.0}},
		{PropKind::SlabPieceC, "Props/ConcreteSlabC", false, {0, 0, 0}, {1 / 75.0, 1 / 55.0, 1 / 17.0}},
		{PropKind::Crumbs, "Props/ConcreteCrumbs"}};
	return Rigs[index];
}

/** The line for this kind in this paint, -1 when only the generated model will do. */
inline int FindPropRig(PropKind kind, PropPaint paint)
{
	for (int index = 0; index < PropRigCount; ++index)
	{
		const PropRig& rig = GetPropRig(index);
		if (rig.Kind == kind && (rig.Only == PropPaint::Count || rig.Only == paint))
		{
			return index;
		}
	}
	return -1;
}
}
