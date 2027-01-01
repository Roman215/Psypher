#pragma once

#include <cstddef>
#include <deque>
#include <optional>
#include <set>
#include <utility>

#include "Simulation/Objects/LeftThing.h"
#include "Simulation/StageClearRecord.h"
#include "Simulation/StageLayers.h"

namespace Psypher
{
	class FRefinedObjects;
	class FRoundStages;
	class FSaveArchive;

	/** Where she left a round for the town, which its way out leads back to. */
	struct FRoundLeft
	{
		int32 Round = 0;
		std::size_t Stage = 0, Door = 0;
	};

	/**
	 * What a round remembers from stage to stage: what its stages' rules and arrangements have left (the save's flags, the
	 * grades of its battles), the battles won since it was entered, and what lies about each stage as it was left.
	 */
	class FRoundMemory
	{
	public:
		/** The most things it keeps in the original (ELeftThings); past them the oldest goes. */
		static constexpr std::size_t MostLeft = 64;

		FStageProgress Progress;
		FStageGrades Grades;

		/** The number of the travellers' town among the rounds, where she may go from any of the story's. */
		static constexpr int32 Town = 9;
		std::optional<FRoundLeft> CameFrom;

		/** What may be kept of the stage's things, kept; the stage is being left. */
		PSYPHERCORE_API void Keep(const FRefinedObjects& Objects, std::size_t Stage);
		/** What was left on a stage, made again where it lay; the round keeps the rest. */
		PSYPHERCORE_API void Return(FRefinedObjects& Objects, std::size_t Stage, int32 Level);
		const std::deque<FLeftThing>& Left() const { return Things; }

		/** A stage grows what it grows of itself the first time the round comes to it. */
		bool GrowsNow(std::size_t Stage) { return Grown.insert(Stage).second; }

		/** A battle won since the round was entered, whose stage is quiet from then on. */
		bool HasWon(int32 Battle) const { return 0 <= Battle && (Won & StageClearBit(static_cast<uint32>(Battle), Shift)) != 0; }
		uint32 WonBattles() const { return Won; }
		/** A battle won, its grade kept when it is the best yet. */
		PSYPHERCORE_API void Win(int32 Player, int32 Round, int32 Battle, std::optional<int32> Grade);

		/** Every battle of a round that is graded has been won with the best grade: the bosses' are not. */
		PSYPHERCORE_API bool IsMastered(int32 Player, int32 Round, const FRoundStages& Stages) const;
		/** Games saved by the port's first versions have grades of the bosses' battles too. */
		PSYPHERCORE_API void ForgetBossGrades(int32 Player, int32 Round, const FRoundStages& Stages);

		/** A check point stood at: its kind's first is then one to come back to as well. False for one known already. */
		PSYPHERCORE_API bool ReachCheckPoint(int32 Player, int32 Round, uint16 Index);
		PSYPHERCORE_API bool HasCheckPoint(int32 Player, int32 Round, uint16 Index) const;

		/** The round entered anew: its battles are to be fought again, its stages grow again, nothing lies about them. */
		PSYPHERCORE_API void Begin();
		/** The round back from a lesson, as it was put by when the lesson turned her aside; the save's flags and grades,
		 * which the save keeps, as they are now. */
		PSYPHERCORE_API void GiveBack(FRoundMemory Kept);
		/** What a round kept elsewhere had won, grown and left lying, the oldest first. */
		void TakeKept(uint32 InWon, std::set<std::size_t> InGrown, std::deque<FLeftThing> InThings)
		{
			Won = InWon;
			Grown = std::move(InGrown);
			Things = std::move(InThings);
		}
		/** The round's own written to a saved game, or read from one; the flags and grades are the save's. */
		void Exchange(FSaveArchive& Archive);

		ERoundMaskShift Shift = ERoundMaskShift::LowFiveBits;

	private:
		std::deque<FLeftThing> Things;
		std::set<std::size_t> Grown;
		uint32 Won = 0;
	};
}
