#pragma once

#include <array>
#include <cstddef>
#include <deque>
#include <optional>
#include <vector>

#include "Simulation/RoundMemory.h"
#include "Simulation/RoundStages.h"
#include "Simulation/StageLayers.h"

namespace Psypher
{
	class FRefinedObjects;
	class FRefinedPlayer;
	struct FStageCameraLayout;

	/** The kinds of a stage's portals, by how she goes through them. */
	namespace PortalKind
	{
		/** A door up to which she stands, the stage's edges, a pit she falls into, a point she drops from. */
		constexpr int32 Door = 0, LeftEdge = 1, RightEdge = 2, Pit = 3, Point = 4;
	}

	/** What lies behind a portal of the round's map. */
	namespace PortalLeads
	{
		/** Another map stage; the world, the round left; the travellers' town; the check points she has reached; the
		 * end of a lesson; the round from its beginning. */
		constexpr int32 Stage = 0, World = 1, Town = 2, CheckPoints = 3, EndOfLesson = 4, RoundAgain = 5;
	}

	/** Where the exit taken from a stage leads. */
	struct FStageLeaving
	{
		/** Another stage of the round, the travellers' town, back from it, the world, the round from its beginning, or the
		 * base of the round the story has come to; after her death the same stage again, or the one she came from; the
		 * lessons' round left at a lesson's end; the round over with its boss; a book opened in the attic; a saved game taken
		 * up, the title, and the attic; a last battle left for another to be sent to it; a scene played out of the archive, and
		 * the same stage again. */
		enum class EWay : uint8
		{
			Stage, Town, Back, World, Again, Base, StageAgain, StageBefore, Lesson, Won, Book, Loaded, ToTitle, ToAttic,
			Fighter, Archive
		};
		EWay Way = EWay::Stage;
		/** She takes back what she had as she came onto the stage, and the round what it remembered. */
		bool Retries() const { return Way == EWay::StageAgain || Way == EWay::StageBefore || Way == EWay::Archive; }
		/** The round's door she left by, and its kind. */
		std::optional<std::size_t> Door;
		int32 PortalType = 0;
		/** The door she goes to instead of the one beyond: a check point travelled to. */
		std::optional<std::size_t> To;
		/** Left at her death: the screen fades out rather than wipes, and she comes back unhurt a while. A retry asked of
		 * the pause menu is not. */
		bool bFelled = false;
	};

	/** An exit of a stage: its portal, and the round map's door it is. */
	struct FStageExit
	{
		/** Its item in the stage's tree. */
		int32 Item = 0;
		const FPortalFields* Portal = nullptr;
		/** The round's door it is, by its number; none, and it leads nowhere. */
		std::optional<std::size_t> Door;
	};

	/**
	 * The exits of a map stage as it is played: its portals, each bound by its label to the round map's door that says where it
	 * leads. One is open while its layer shows and it leads somewhere; she is at it when she stands near enough, and at an
	 * edge of the stage only while she walks against it.
	 */
	class FStageExits
	{
	public:
		/** The round, its memory and the stage's layers must outlive it. */
		PSYPHERCORE_API FStageExits(const FRoundStages& InRound, std::size_t InStage, FRoundMemory& InMemory,
			const FStageLayers& InLayers, int32 InPlayer, int32 InNumber);

		const FRoundStages& Round;
		const std::size_t Stage;
		FRoundMemory& Memory;
		/** The player whose save it is, and the round's number. */
		const int32 Player, Number;
		/** She knew one of the round's check points as she came onto the stage: its map offers the way to them. */
		const bool bKnewCheckPoints;
		/** The round's second flag stood as she came onto the stage (its battle won before): the ways out of a stage
		 * flown through are shut. */
		bool bRoundFlag1 = false;
		/** A check point's index on a door that is none. */
		static constexpr uint16 NoCheckPoint = 0xFFFF;

		const std::vector<FStageExit>& All() const { return Exits; }
		const FRoundStages::FStage& MapStage() const { return Round.Stages()[Stage]; }
		const FMapPortalFields* Door(const FStageExit& Exit) const { return Exit.Door ? Round.Doors()[*Exit.Door].Fields : nullptr; }
		/** The map stage behind an exit (none for one that leads elsewhere). */
		const FRoundStages::FStage* Behind(const FStageExit& Exit) const;

		/** It leads somewhere, and nothing closes it. */
		PSYPHERCORE_API bool Leads(const FStageExit& Exit) const;
		/** It stands open on the stage: shown by its layers, not hidden, and leading somewhere. */
		PSYPHERCORE_API bool Open(const FStageExit& Exit) const;
		/** She is told of it: what lies behind it is no hidden stage, or one she has been to. */
		PSYPHERCORE_API bool Told(const FStageExit& Exit) const;
		/** It is a key's door, and has not been opened yet. */
		PSYPHERCORE_API bool Locked(const FStageExit& Exit) const;
		/** A light stands at it: the warps', the town's and the check points'. */
		bool Lit(const FStageExit& Exit) const;
		/** The exit she is at, the first in the stage's order (none: she is at none, or a battle holds them shut). */
		PSYPHERCORE_API const FStageExit* Reached(const FRefinedPlayer& StagePlayer) const;
		/** A check point she stands at is one she may come back to from now on; whether it was not one before. */
		PSYPHERCORE_API bool Register(const FStageExit& Exit);
		/** A map stage's first door to the check points. */
		PSYPHERCORE_API std::optional<std::size_t> CheckPointOn(std::size_t MapStage) const;
		/** Any of a map stage's doors to the check points is one she knows. */
		PSYPHERCORE_API bool KnowsCheckPointOn(std::size_t MapStage) const;
		/** The exit she comes out of, by the map's door (none: the stage has no such portal). */
		PSYPHERCORE_API const FStageExit* Of(std::size_t MapDoor) const;
		/** The way on from a stage flown through (none for any other stage). */
		const FStageExit* FlightsEnd() const;
		/** The exit of a portal by its label (none: the stage has no such portal, or it leads nowhere). */
		const FStageExit* Labelled(std::string_view Label) const;
		/** The one she comes out of when none is given: the one marked so, or the first she can stand at. */
		PSYPHERCORE_API const FStageExit* First() const;

		/** A place is near enough to a portal to be at it, on a stage that may loop. */
		PSYPHERCORE_API static bool Near(const FPortalFields& Portal, const FStageCameraLayout& Stage, std::array<float, 2> Place);
		/** The portals their layers have moved taken where they now stand. */
		PSYPHERCORE_API void Reposition();

	private:
		const FStageLayers& Layers;
		std::vector<FStageExit> Exits;
		/** The portals as their layers have moved them. */
		std::deque<FPortalFields> Moved;
	};
}
