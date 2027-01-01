#pragma once

#include "Foundation/Types.h"

#include <array>
#include <optional>

namespace Psypher
{
	class FRefinedObject;

	/** The sides a query takes, as seen from the body asking (any: no test of the side). */
	enum class EQuerySide : uint8 { Hostile, Friendly, Players, Enemies, Any };
	/** Whether a query takes bodies ahead of the body asking, behind it, or either. */
	enum class EQueryFacing : uint8 { Ahead, Behind, Either };
	/** Which body a query names: the nearest, the farthest, or the one with the least of its hit points left; and the
	 * order of the bodies it lists (nearest first, farthest first, or the most of its hit points left first). */
	enum class EQueryOrder : uint8 { Nearest, Farthest, MostHurt };
	/** How a query measures distance: across, down, or straight. */
	enum class EQueryDistance : uint8 { Across, Down, Straight };

	/**
	 * A search of the object manager's bodies as the original's actor query asks one: which bodies (their side, type,
	 * variant, action and level, and those of the checks below they need not pass), within what distance of a point,
	 * and in what order.
	 */
	struct FActorQuery
	{
		/** The checks a body need not pass to be taken, as flags. */
		enum EAdmits : uint32
		{
			/** A body that strikes for its owner (a shot); one at no hit points; one out of enemies' sight. */
			Owned = 1u << 0, Dead = 1u << 1, Hidden = 1u << 2,
			/** One off the ground; one knocked down; one its last draw pass found beyond the character lane. */
			Airborne = 1u << 3, Down = 1u << 4, OffView = 1u << 5,
			/** The action names the one action not taken, rather than the only one. */
			NotAction = 1u << 6,
			/** One under status 5; one held by an attached task; one under status 3. */
			Status5 = 1u << 7, Attached = 1u << 8, Status3 = 1u << 9,
		};

		/** The body asking (never itself taken): sides and facing are its, distances from its place unless a point is
		 * given. None: any side, no facing, no distance without a point. */
		const FRefinedObject* Source = nullptr;
		std::optional<std::array<float, 2>> Point;
		/** Bodies taken only nearer than this (100000 or more: any distance). */
		float Radius = 100000.0f;
		EQueryDistance Distance = EQueryDistance::Across;
		EQuerySide Side = EQuerySide::Hostile;
		/** The character type and variant, the action and the level taken (-1: any). */
		int32 Type = -1, Variant = -1, Action = -1, Level = -1;
		EQueryFacing Facing = EQueryFacing::Either;
		uint32 Admits = 0;
		EQueryOrder Order = EQueryOrder::Nearest;
		/** With the order by hit points, list the most hurt first instead (a fix; the original never asks it). */
		bool bMostHurtFirst = false;
	};
}
