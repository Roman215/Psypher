#include "Simulation/Story/Story.h"

#include "Simulation/Player/RefinedPlayer.h"

#include <algorithm>

namespace Psypher
{
	namespace
	{
		constexpr std::size_t RoundsOfEach = 9;
		/** A chapter's three events, its last number. */
		constexpr int32 EventsOfEach = 3, LastEvent = 22;

		/** Skills a chapter brings whoever might have missed them: each book's, from a chapter on (past the last: its end),
		 * the latest first. */
		struct FBrought
		{
			int32 Book, From, Item;
		};
		constexpr int32 AfterTheEnd = FStory::LastChapter + 1;
		constexpr FBrought Brought[]{{PlayerCharacter::Gwendolyn, AfterTheEnd, 0x1AF},
			{PlayerCharacter::Cornelius, AfterTheEnd, 0x1CB}, {PlayerCharacter::Cornelius, 2, 0x1C8},
			{PlayerCharacter::Mercedes, AfterTheEnd, 0x1E1}, {PlayerCharacter::Mercedes, 6, 0x1F2},
			{PlayerCharacter::Oswald, AfterTheEnd, 0x201}, {PlayerCharacter::Velvet, AfterTheEnd, 0x20F},
			{PlayerCharacter::Velvet, 2, 0x213}};
	}

	const FRoundInfoEntry* FStory::EntryAt(int32 Number, int32 InChapter) const
	{
		const std::size_t Record = static_cast<std::size_t>(Book) * RoundsOfEach + static_cast<std::size_t>(Number - 1);
		if (Book < 0 || Number < 1 || static_cast<int32>(RoundsOfEach) < Number || Rounds.size() <= Record || InChapter < 0
			|| Rounds[Record].size() <= static_cast<std::size_t>(InChapter))
		{
			return nullptr;
		}
		return &Rounds[Record][static_cast<std::size_t>(InChapter)];
	}

	EAreaStands FStory::Area(int32 Number) const
	{
		const FRoundInfoEntry* Entry = Round(Number);
		return Entry != nullptr ? static_cast<EAreaStands>(Entry->Kind) : EAreaStands::Closed;
	}

	int32 FStory::AreaOf(int32 InChapter) const
	{
		for (int32 Number = 1; Number <= static_cast<int32>(RoundsOfEach); ++Number)
		{
			const FRoundInfoEntry* Entry = EntryAt(Number, InChapter);
			if (Entry != nullptr && Entry->Kind == static_cast<uint32>(EAreaStands::Story))
			{
				return Number;
			}
		}
		return NoArea;
	}

	bool FStory::TownIsBase() const
	{
		return Book == PlayerCharacter::Velvet || (Book == PlayerCharacter::Cornelius && (Played == 5 || Played == 6));
	}

	bool FStory::ValentineIsCapital() const
	{
		return Book == PlayerCharacter::Velvet || (Book == PlayerCharacter::Cornelius && 4 < Played);
	}

	void FStory::EnterStage()
	{
		if (StandsHere() && Stands == EAct::Begun)
		{
			Stands = EAct::Entered;
		}
	}

	void FStory::ComeToPlace(int32 Number, int32 StageNumber)
	{
		// The Churning Rift's stages are one place, and Valentine's ruin is its capital once the story has come to it as that.
		constexpr int32 RiftPlace = 100, CapitalPlace = 101, Ruin = 4, RuinAtNight = 54;
		const bool bCapital = (StageNumber == Ruin || StageNumber == RuinAtNight) && ValentineIsCapital();
		PlaceShown = Number == Rift ? RiftPlace : bCapital ? CapitalPlace : StageNumber;
	}

	void FStory::Tell(const FStoryTold& Scene)
	{
		if (UpTo.Chapter < Scene.Chapter)
		{
			UpTo = {Scene.Chapter, 0};
		}
		UpTo.Act = std::max(UpTo.Act, Scene.Act);
	}

	int32 FStory::AreaEvent() const { return Played == 0 ? 0 : Played * EventsOfEach - 1; }
	int32 FStory::BossEvent() const { return Played == 0 ? EventsOfEach : Played * EventsOfEach; }
	int32 FStory::WonEvent() const { return Played * EventsOfEach + 1; }

	bool FStory::Run(int32 Event)
	{
		if (Event < 1 || LastEvent < Event)
		{
			return false;
		}
		if (Event % EventsOfEach == 1 && Event != LastEvent)
		{
			++Played;
			ActShown = 1;
			if (Furthest < Played)
			{
				Furthest = Played;
				Stands = EAct::Begun;
			}
			return true;
		}
		if (StandsHere())
		{
			Stands = Event == LastEvent ? EAct::Over : Event % EventsOfEach == 2 ? EAct::InArea : EAct::AtBoss;
		}
		if (Event == LastEvent)
		{
			constexpr int32 LastAct = 6;
			ActShown = LastAct;
		}
		return false;
	}

	std::optional<int32> FStory::BringsSkill(const FEncounterAcquisitions& Learned) const
	{
		const int32 Come = bLastBattles || (Played == LastChapter && Stands == EAct::Over) ? AfterTheEnd : Furthest;
		for (const FBrought& Skill : Brought)
		{
			if (Skill.Book == Book && Skill.From <= Come && !Learned.Contains(Skill.Item))
			{
				return Skill.Item;
			}
		}
		return std::nullopt;
	}
}
