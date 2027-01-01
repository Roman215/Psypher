#pragma once

#include "Simulation/ArrangementWave.h"
#include "Simulation/ArrangementDrops.h"
#include "Simulation/EncounterScore.h"
#include "Games/RefinedSpriteResource.h"
#include "Simulation/StageLayers.h"

namespace Psypher
{
	struct FEncounterCrossing
	{
		float PreviousX = 0, PlayerX = 0, Width = 0;
		bool Loop = false;
	};

	struct FEncounterScroll
	{
		FScrollFields Definition;
		uint32 Remaining = 0, Enemies = 0, DelayTicks = 0, Step = 0;
		bool Counted = false, Enabled = true, FirstChild = false;
		int32 Previous = -1, DeathTarget = -1;
		std::size_t FirstWave = 0, EndWave = 0;
		PSYPHERCORE_API bool Ready(const FEncounterCrossing& Crossing, const FEncounterScroll* PreviousScroll,
			bool DelayEnabled, const FArrangementWave* Target, const FRefinedParameters& Parameters);
	};

	enum class EEncounterEvent
	{
		StartBattle, StartBattleDisplay, RefreshMusic, FinishOverlay, BossEffect, TallyRewards, FinishScene,
		DeliverRewards, RequestClearMusic, OpenResults, StartShootingResults, EndBattleDisplay, AdvanceRound
	};
	enum class EEncounterWait { ResultsScreenOpen, ShootingResultsComplete };
	using FEncounterNotify = std::function<void(EEncounterEvent)>;
	struct FEncounterFrame
	{
		FArrangementTick Timing;
		FEncounterCrossing Crossing;
		int32 Round = 0;
		bool RoundFlag0 = false;
		FEncounterDropContext Drops;
		FEncounterScoreContext Scoring;
		/** Present when the stage scene is in its active play step. */
		std::optional<FEncounterPerformance> Performance;
		/** Queried after the current pass's requests so a newly opened result screen can hold the battle. */
		std::function<bool(EEncounterWait)> ReadResults;
	};

	/** Character and scroll indices follow arrangement tree order. Keep the encounter at a stable
	 * address after binding its actors. Round progress survives construction of the next encounter. */
	struct PSYPHERCORE_API FArrangementEncounter
	{
		std::vector<FEncounterScroll> Scrolls;
		std::vector<FArrangementWave> Waves;
		std::vector<std::size_t> WaveScroll;
		uint32 Groups = 0, Enemies = 0, Bosses = 0, InitialBosses = 0, MiddleBosses = 0, InitialMiddleBosses = 0;
		uint32 Step = 0, StepAge = 0;
		uint32 BattleTicks = 0;
		bool StepEntered = false, ClearInProgress = false;
		int32 BossType = -1;
		bool DelayEnabled = false, BlockActivation = false, MiddleBossIssued = false;
		FEncounterScore Score;
		/** The last battle of the five is the Last Dragon's, which some of the stage's rules know. */
		bool AgainstLastDragon() const { return BossType == 40; }
		bool HasRoundBoss(int32 Round) const { return Round == 10 ? AgainstLastDragon() : InitialBosses != 0; }
		uint32 ScoreTimeLimit = 0;
		/** A battle is on, has just been won, or is held back until it is let begin: the stage's doors stay shut. */
		bool HoldsDoors() const { return BlockActivation || Step != 0; }

		static FArrangementEncounter Prepare(const FItemTree& Tree, FArrangementPreparation Context,
			const FStageProgress& Progress, const FRefinedParameters& Parameters,
			EBelialScoreTime Belial, uint8 Difficulty = 0, bool bInLesson = false);
		using FEmit = std::function<void(std::size_t Wave, uint32 Ordinal)>;
		void IssueOnEntry(const FEmit& Emit);
		/** Run once after queued placements. The round's second flag suppresses battles in rounds one to eight. */
		void Begin(const FEncounterFrame& Frame, const FMapStageFields* Map, bool RoundFlag1,
			bool bLessonKept, const FEncounterNotify& Notify = {});
		void StartBattle(const FEncounterFrame& Frame, const FEncounterNotify& Notify = {});
		void Advance(const FEncounterFrame& Frame, FStageProgress& Progress, const FRefinedParameters& Parameters,
			const FEmit& Emit, const FEncounterNotify& Notify = {});
		void ActorIssued(std::size_t Index);
		void ActorDefeated(std::size_t Index, int32 ActorType, bool& AlreadyCounted, const FEncounterFrame& Frame,
			FStageProgress& Progress, const FRefinedParameters& Parameters, const FEncounterNotify& Notify = {});
	private:
		uint8 ScoreDifficulty = 0;
		void SetStep(uint32 Next);
		void AdvanceManager(const FEncounterFrame& Frame, const FEncounterNotify& Notify);
		void Finish(const FEncounterFrame& Frame, FStageProgress& Progress, const FEncounterNotify& Notify);
	};
}
