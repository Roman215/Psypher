#pragma once

#include "Foundation/Types.h"

#include <array>

namespace Psypher
{
	class FRefinedObject;

	/** How fast a move goes: its top speed, and how much it gains and loses a frame. */
	struct FMoveSpeeds
	{
		float Speed = 0.0f, Acceleration = 0.0f, Deceleration = 0.0f;
	};

	/** The poses a move plays, by their place in its order (requests from 10000, each mapped by the mover's class). */
	namespace MovePose
	{
		enum : std::size_t
		{
			/** Setting off toward a point ahead, running or walking; turning first to one behind. */
			RunStart, Run, RunStop, BackTurn, Back, BackStop, BackStopInWindow, RunTurn, WalkTurn, BackStart,
			WalkStart, Walk, WalkStop, WalkStopInWindow, Count
		};
	}

	/**
	 * A move an object makes on its own (the original's move order): toward a point, or to a distance from another
	 * object it keeps up with, walking or running by the distance left, stepping back when the point lies away from
	 * the object it watches, and the poses it plays for each.
	 */
	struct FMoveOrder
	{
		/** A speed the order leaves to the mover's class. */
		static constexpr float ClassSpeed = 100000.0f;

		/** Toward an object (its place kept up as it moves) rather than a fixed point. */
		bool bFollows = true;
		std::array<float, 2> Point{};
		const FRefinedObject* Target = nullptr;
		/** The distance to stop at from the target, beyond both bodies' widths unless the order is exact. */
		float Distance = 0.0f;
		/** From this far from its point the mover runs. */
		float RunFrom = 300.0f;
		/** The frames the move may take. */
		uint32 FrameLimit = 300;
		/** The height a floating mover keeps above the floor. */
		float Height = 0.0f;
		FMoveSpeeds Walk{ClassSpeed, ClassSpeed, ClassSpeed}, Run{ClassSpeed, ClassSpeed, ClassSpeed};
		uint32 Flags = 0;
		std::array<int32, MovePose::Count> Poses{10013, 10014, 10015, 10008, 10009, 10010, 10011, 10012, 10002, 10007,
			10003, 10004, 10005, 10006};

		/** The order's flags. */
		static constexpr uint32 NeverRuns = 1u << 0, NeverStepsBack = 1u << 1, Exact = 1u << 2;
		/** It stops only where its pose's loop ends; it stops once it no longer faces its target. */
		static constexpr uint32 FinishesLoop = 1u << 3, KeepsFacing = 1u << 4;
	};
}
