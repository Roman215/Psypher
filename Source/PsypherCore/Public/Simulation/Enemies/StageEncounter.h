#pragma once

#include "Simulation/ArrangementEncounter.h"
#include "Simulation/Objects/RefinedObject.h"
#include "Simulation/StageCamera.h"
#include "Simulation/StageLayers.h"

#include <deque>
#include <functional>
#include <memory>
#include <vector>

namespace Psypher
{
	class FRefinedObjects;
	struct FSpriteAnimationSet;

	/** The animations a character of a type and variant is made with; none for one the stage cannot make. */
	using FCharacterBodies = std::function<const FSpriteAnimationSet*(int32 Type, int32 Variant)>;

	/** The stage an arrangement's encounter plays on, as its round and map give it. */
	struct FStageEncounterSetting
	{
		/** The map's stage (none for a stage entered without one) and the portals among its children. */
		const FMapStageFields* Map = nullptr;
		std::vector<FMapPortalFields> Portals;
		/** The round's level (its entry's first half word), which its enemies' levels are reckoned from. */
		uint16 StageLevel = 1;
		/** The round's chapter and its two flags (the first raised on a map stage that loops or is a battle's). */
		int32 Round = 0;
		bool bRoundFlag0 = false, bRoundFlag1 = false;
		/** A lesson's round: a battleground's foes wait there for the lesson to begin the battle. */
		bool bLessonKept = false;
		/** What its battle is scored by (none: nothing is). */
		const FScoreTable* Scores = nullptr;
		/** The save lets a round's boss carry what its arrangement gives it (the record's round is the one played). */
		bool bBossDropAllowed = true;
		/** The animations its speakers (the arrangement's NPCs, numbered apart from its characters) are made with, and
		 * the scene each one's talk plays. */
		FCharacterBodies SpeakerBodies;
		std::function<std::string(const FCharacterFields& Speaker)> SpeakerScene;
		/** What the round remembers, which it reads and writes (none: its own). */
		FStageProgress* Progress = nullptr;
		/** Told once its battle is over and scored, with the grade it was won at (none: a round's boss's has none). */
		std::function<void(std::optional<int32> Grade)> Won;
		/** Whether every battle of its area has been won with the best grade (none: nobody asks). */
		std::function<bool()> IsAreaMastered;
	};

	/**
	 * A stage's enemy arrangement as its task runs it beside the object manager. Its waves are prepared as the stage
	 * starts; once the player is on the stage its entry batches are issued and their queued bodies placed, and its
	 * battle may begin. Each frame its logic pass runs before the objects' (held by no pause): its scrolls opened by the
	 * player's crossing and their waves issued in time. Each ordinal is made by the factory as the arrangement makes an
	 * actor (an enemy, a chest, a thing that breaks, a butterfly: at the round's level, an enemy marked a middle or the
	 * round's boss and held until the player comes near), placed by its entrance, given its drops and counted; its
	 * defeat is counted back as the felling blow lands, and the treasure it holds, once found, raises its row's save
	 * flag.
	 */
	class FStageEncounter
	{
	public:
		PSYPHERCORE_API FStageEncounter(FRefinedObjects& Objects, FArrangementEncounter Encounter,
			FStageEncounterSetting Setting, FCharacterBodies Bodies);
		FStageEncounter(const FStageEncounter&) = delete;
		FStageEncounter& operator=(const FStageEncounter&) = delete;

		/** The player has entered: the entry batches issued, the player's place kept as the crossing's start, the queued
		 * bodies placed, the battle begun when the map asks for one. Once only, and only with a player on the stage. */
		PSYPHERCORE_API void Enter();
		/** Its battle begun now, as a lesson asks (none twice). */
		PSYPHERCORE_API void StartBattle();
		/** Its logic pass, before the objects': the managers' step, the scrolls opened, their waves issued; then, while
		 * the stage plays, the player's place kept as the next crossing's start. */
		PSYPHERCORE_API void Logic();
		/** The character lane's visible corners as its last drawing left them, which a placement reads. */
		void SetLaneCorners(const FStageCameraBounds& Corners) { LaneCorners = Corners; }

		const FArrangementEncounter& State() const { return Encounter; }
		/** Its battle's score, counted as the battle goes. */
		FEncounterScore& Score() { return Encounter.Score; }
		/** A battle's stage has begun its battle (a round's boss's is not scored on the map), and its results are not up
		 * yet: its score stands on the round's map. */
		bool ShowsScore() const { return bScoreShown; }
		/** What the score comes to as it stands, and the scores its grades ask for, the best first (none: it has none). */
		PSYPHERCORE_API uint32 RunningScore() const;
		PSYPHERCORE_API std::span<const uint32> ScoresAsked() const;
		/** The frames left of the time it is to be won in. */
		uint32 TimeLeft() const { return Ticks < Encounter.ScoreTimeLimit ? Encounter.ScoreTimeLimit - Ticks : 0; }
		/** The events the encounter has raised (its battle started, its display, its end), oldest first. */
		const std::vector<EEncounterEvent>& Events() const { return Raised; }
		/** The bodies it has made and keeps, in the order made: an ended one until it is collected. */
		const std::vector<std::unique_ptr<FRefinedObject>>& Issued() const { return Made; }
		/** The bodies whose end has played out let go, once the frame's objects have finished. */
		PSYPHERCORE_API void CollectEnded();
		/** The round's remembered counts and the save's flags it reads and writes. */
		FStageProgress& Progress() { return Setting.Progress != nullptr ? *Setting.Progress : OwnProgress; }
		/** The stage's age: the logic passes since it began. */
		uint32 StageTicks() const { return Ticks; }

	private:
		/** A body's link back to its wave; it counts its defeat once. */
		struct FLink final : IArrangementLink
		{
			FStageEncounter* Owner = nullptr;
			std::size_t Wave = 0;
			bool bCounted = false;
			void Defeated(FRefinedObject& Body) override;
			void MarkTreasure() override;
		};
		struct FQueued
		{
			FRefinedObject* Body;
			std::size_t Wave;
			uint32 Ordinal;
		};

		/** The frame the encounter's routines read: the stage's age and type, the crossing, the round, and how she does. */
		FEncounterFrame Frame() const;
		/** How far the story is, among the levels its scores are asked by. */
		std::size_t ScoreLevel() const;
		void OpenResults();
		/** An ordinal of a wave issued: its body made, placed or queued, its drops given, the issue counted. */
		void Issue(std::size_t Wave, uint32 Ordinal);
		/** A body made by the factory as the arrangement makes one; none for a character the stage cannot make. */
		FRefinedObject* Make(std::size_t Wave, uint32 Ordinal);
		/** A body placed by its entrance: its destination, the way it faces, its mode and where it starts. */
		void Place(FRefinedObject& Body, std::size_t Wave, uint32 Ordinal);
		/** One of the arrangement's NPCs; none for a kind that is no ordinary speaker. */
		std::unique_ptr<FRefinedObject> MakeSpeaker(const FCharacterFields& Character, const FSpriteAnimationSet& Body);
		void Count(FLink& Link, FRefinedObject& Body);
		FEncounterNotify Notify();

		FRefinedObjects& Objects;
		FArrangementEncounter Encounter;
		FStageEncounterSetting Setting;
		FCharacterBodies BodySets;
		FStageProgress OwnProgress;
		std::deque<FLink> Links;
		std::vector<FQueued> Queue;
		std::vector<std::unique_ptr<FRefinedObject>> Made;
		std::vector<EEncounterEvent> Raised;
		FStageCameraBounds LaneCorners{0.0f, 0.0f, 0.0f, 0.0f};
		/** The player's place as the last crossing ended. */
		std::array<float, 2> Origin{};
		uint32 Ticks = 0;
		bool bEntered = false, bScoreShown = false;
	};
}
