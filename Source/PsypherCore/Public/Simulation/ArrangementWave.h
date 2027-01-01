#pragma once

#include "Formats/ItemTree.h"
#include "Formats/RefinedParameters.h"

#include <functional>
#include <optional>

namespace Psypher
{
	struct FArrangementReplacement
	{
		int32 ObjectType = -1, Variant = 0;
		uint32 Count = 0;
	};

	struct FArrangementPreparation
	{
		/** The scene owner's current round, player identity, progression query and stage type. */
		int32 Round = 0, Player = 0, Progress = 0, StageType = 0;
		const FMapStageFields* Map = nullptr;
		/** Saved is the flag for this item; Expanded is the save's expanded-encounter flag. */
		bool Saved = false, Expanded = false, Type16Enabled = false, RoundFlag0 = false;
		uint8 Remembered = 0;
	};

	struct FArrangementTick
	{
		uint32 StageTicks = 0;
		int32 StageType = 0;
		float CameraRight = 0, ScrollSpeed = 0;
		bool DelayOrdinary = false, OtherActorsPresent = false;
	};

	/** One runtime character item. Its definition stays at a stable address while bound actors use it. */
	struct FArrangementWave
	{
		FCharacterFields Character;
		FArrangementReplacement Replacement{-1,-1,0};
		/** Total before remembered kills; issue count after re-entry and variant substitution. */
		uint32 Total = 0, RemainingAtEntry = 0;
		uint32 Step = 0, StepAge = 0, Issued = 0, Outstanding = 0, IntervalLeft = 0;
		bool IssuedOnEntry = false;

		using FEmit = std::function<void(uint32 Ordinal)>;
		static PSYPHERCORE_API FArrangementWave Prepare(const FCharacterFields& Definition,
			const FArrangementPreparation& Context, const FRefinedParameters& Parameters);
		PSYPHERCORE_API bool UsesQueuedEntry() const;
		PSYPHERCORE_API bool CountsAsEnemy() const;
		PSYPHERCORE_API void IssueOnEntry(const FEmit& Emit);
		/** The active item's ordinary logic pass repeats a changed step before advancing its age. */
		PSYPHERCORE_API void Advance(const FArrangementTick& Tick, const FRefinedParameters& Parameters, const FEmit& Emit);
	private:
		void StepLogic(const FArrangementTick& Tick, const FRefinedParameters& Parameters, const FEmit& Emit);
		void IssueBatch(const FEmit& Emit);
	};

	PSYPHERCORE_API bool UsesQueuedActorEntry(const FCharacterFields& Character);
	/** The variant some of a wave's characters are in a second game, its class's stronger one; none where there is none. */
	PSYPHERCORE_API std::optional<int32> SecondGameVariant(int32 Type, int32 Variant);
}
