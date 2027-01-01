#pragma once

#include "Simulation/Combat/CombatTables.h"
#include "Simulation/Random/MersenneTwister.h"

#include <array>
#include <vector>

namespace Psypher
{
	class FRefinedEnemy;
	class FRefinedObject;
	class FRefinedObjects;

	/**
	 * The object manager's battle director: every fifth frame of the stage's count it sets the enemies hostile to the
	 * player on her, then on each body fighting at her side, and those bodies on the enemies. Melee and ranged enemies each fill a budget of the difficulty's by their class's cost; one over it
	 * displaces a farther one of no less cost, or waits, held back at a place beside her on the side and at the
	 * distance fewest enemies stand.
	 */
	class FBattleDirector
	{
	public:
		/** Its first pass, which runs before the objects'. */
		PSYPHERCORE_API void Step(FRefinedObjects& Objects);

		/** The enemies casting a spell (in their action 100): while one does, no other starts one. */
		int32 Casting = 0;

		/** An enemy may take up an item: a slot of the difficulty's is free (none held, its rest out). */
		PSYPHERCORE_API bool ItemSlotFree(EDifficulty Difficulty) const;
		/** An enemy takes the free slots for an action (each held a moment before it is watched). */
		PSYPHERCORE_API void TakeItemSlot(FRefinedObject& Holder, uint16 Action, EDifficulty Difficulty);
		/** A shot an enemy holding a slot looses, of an attack that keeps the slot, is held with it (none let go while it
		 * is about). */
		PSYPHERCORE_API void KeepItemShot(const FRefinedObject& Holder, const FRefinedObject& Shot, EDifficulty Difficulty);
		/** A body fights at the player's side from now on: enemies are set on it as on her, and it on them. */
		void FightBeside(FRefinedEnemy& Ally);
		/** A body is gone from the stage: the slots let go of it. */
		void Forget(const FRefinedObject& Gone);

	private:
		/** The enemies hostile to a target set on it, within the budgets. */
		void AssignTargets(FRefinedObjects& Objects, FRefinedObject& Target);
		/** The bodies at her side hostile to an enemy set on it, each on the nearest it has been given, with no budget. */
		void AssignAllies(FRefinedObjects& Objects, FRefinedEnemy& Enemy);
		/** Counts the enemies on each side of a target and in each band of distance; the dead and the down let go. */
		void CountPlaces(FRefinedObjects& Objects, const FRefinedObject& Target);
		/** A place for a held-back enemy to wait at, beside its target where fewest enemies stand. */
		void PlaceToWait(FRefinedEnemy& Enemy, const FRefinedObject& Target, Simulation::FMersenneTwister& Random);

		/** The bodies fighting at the player's side. */
		std::vector<FRefinedEnemy*> Allies;

		static constexpr int32 BandCount = 5;
		/** Enemies on each side of the target (0 its left, 1 its right), and in each band of 150 from it. */
		std::array<int32, 2> Sides{};
		std::array<std::array<int32, BandCount>, 2> Bands{};

		/**
		 * The slots for enemies taking up items: the enemy, the action it holds the slot for, and the frames before the
		 * slot is watched (or, once let go, before another may take it). Let go once the enemy is gone or in another
		 * action, with the difficulty's rest.
		 */
		struct FItemSlot
		{
			const FRefinedObject* Holder = nullptr;
			/** The holder's shot that keeps the slot while it is about. */
			const FRefinedObject* Shot = nullptr;
			uint16 Action = 0;
			int32 Frames = 0;
		};
		std::array<FItemSlot, 2> ItemSlots{};
		/** The slots' frames counted, each slot let go as it runs out. */
		void WatchItemSlots(EDifficulty Difficulty);
	};
}
