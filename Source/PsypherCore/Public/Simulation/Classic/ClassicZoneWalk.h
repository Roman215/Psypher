#pragma once

#include "Formats/ClassicZone.h"

#include <array>
#include <optional>
#include <string>

namespace Psypher { class FSaveArchive; }

namespace Psypher::Simulation
{
	class FClassicPad;

	/** Where in a book's chapter its character is, as it is kept: the zone, the place and the stage, and what is known of its stages. */
	struct FClassicZonePlace
	{
		std::string File;
		std::array<float, 2> Place{};
		/** None: the zone's beginning. */
		std::optional<int32> Stage;
		/** The stages that are won, of those the ones won with the best rank, and those she has been to, by their numbers. */
		uint32 Won = 0, Best = 0, Been = 0;

		PSYPHERCORE_API void Exchange(FSaveArchive& Archive);
	};

	/** A chapter's zone as it is walked: the stage she is in, those she has won and seen, and the doors that lead from one to another. */
	class FClassicZoneWalk
	{
	public:
		/** How the one who walks there stands before a door. */
		struct FWalker
		{
			float X = 0.0f;
			/** Below 0: she faces left. */
			float Side = 1.0f;
			/** How fast she goes across. */
			float Speed = 0.0f;
			bool bStands = true;
			/** She sings, speaks or does what else no door can break. */
			bool bBusy = false;
		};

		struct FAround
		{
			/** Nobody else reads the pad. */
			bool bPadFree = true;
			/** A home or a town: its doors stand open, and its map is not asked for. */
			bool bHome = false;
			/** The doors stand open though the battle is not won. */
			bool bOpen = false;
			/** The middle of what is seen, and the area's width when places go round it (else 0). */
			float View = 0.0f;
			float Width = 0.0f;
		};

		/** What a step has come to. */
		struct FTold
		{
			std::optional<int32> Sound;
			/** She stands at a door with the way up held: what else is open over the stage is closed, and nobody else reads the pad. */
			bool bAtDoor = false;
			/** The way she has taken. */
			std::optional<FZoneDoor::FWay> Taken;
		};

		/** `Kept` tells the stage and what is known of the zone. */
		PSYPHERCORE_API FClassicZoneWalk(FClassicZone InZone, const FClassicZonePlace& Kept);

		const FClassicZone& Zone() const { return Read; }
		/** The stage she is in. */
		const FZoneStage& Now() const { return *Read.Find(Number); }
		/** Where in it she comes to stand: at the door she came by (none: she did by no door yet, and stands where its script has her). */
		PSYPHERCORE_API std::optional<float> ComesTo() const;
		/** She is there. */
		PSYPHERCORE_API void Arrive();
		/** With the best rank, or not. */
		PSYPHERCORE_API void Win(bool bBest = false);
		/** The zone begins in it. */
		bool IsBeginning() const { return Read.Beginning()->Number == Number; }
		bool IsWon(const FZoneStage& Stage) const { return Has(Won, Stage); }
		bool HasBeen(const FZoneStage& Stage) const { return Has(Been, Stage); }
		/** Every battle of the zone that is ranked has been won with the best rank. */
		PSYPHERCORE_API bool IsMastered() const;
		/** The map has it: a stage whose ground goes round, and no way out of the zone. */
		static bool IsOnMap(const FZoneStage& Stage) { return Stage.Way == FZoneStage::EWay::Stage && (Stage.Flags & ZoneStageFlags::GoesRound) != 0; }

		/** A step before its doors. */
		PSYPHERCORE_API FTold Step(const FWalker& She, const FClassicPad& Pad, const FAround& Around);
		/** The zone's map is shown large. */
		bool ShowsMap() const { return bShowsMap; }
		/** On through a door that was taken. */
		PSYPHERCORE_API void Go(const FZoneDoor::FWay& Way);

		/** What is kept of it, but for her place. */
		PSYPHERCORE_API void Keep(FClassicZonePlace& Into) const;

	private:
		static bool Has(uint32 Bits, const FZoneStage& Stage);
		static void Set(uint32& Bits, int32 Number);
		/** The doors one after another; the way taken at once, through one at an end. */
		void Look(const FWalker& She, const FClassicPad& Pad, const FAround& Around, FTold& Told);

		FClassicZone Read;
		int32 Number = 0;
		/** The door she came by last (none yet). */
		std::optional<int32> By;
		uint32 Won = 0, Best = 0, Been = 0;
		/** The map has been asked for; and is shown in this step. */
		bool bMapOn = false, bShowsMap = false;
		/** She is near enough to a door that its sound has been heard. */
		bool bNear = false;
		/** The door she holds the way up at. */
		std::optional<std::size_t> At;
	};
}
