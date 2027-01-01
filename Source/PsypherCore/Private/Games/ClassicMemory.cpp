#include "Games/ClassicMemory.h"

#include "Games/ClassicChapter.h"
#include "Games/ClassicScenes.h"
#include "Simulation/Classic/ClassicPlayer.h"
#include "Simulation/Classic/ClassicSave.h"

#include <algorithm>
#include <bit>

namespace Psypher
{
	using namespace Simulation;

	namespace
	{
		/** Nothing of the game's lies at the memory's beginning, where a pointer that is null leads. */
		constexpr uint32 LowEnd = 0x1000;

		/** The game's own object, and where a pointer to it lies; what it has of its own. */
		constexpr uint32 CorePointer = 0x3FD478, Core = 0x19860D0;
		constexpr uint32 FlagsPointer = Core + 0x44, BodyPointer = Core + 0x90, StateBits = Core + 0x98;
		/** The battle: its steps and the life lost in it, what the last one was reckoned, and whether its clock runs and a boss has come. */
		constexpr uint32 BattleSteps = 0x19865B8, BattleLost = BattleSteps + 4, ScoreForTime = BattleSteps + 8, ScoreForWounds = BattleSteps + 0xC,
			ScoreBefore = BattleSteps + 0x10, ScoreWhole = BattleSteps + 0x14, ClockRuns = 0x19865F8, BossCame = 0x19865F9;
		constexpr uint32 StagePointer = 0x19867B4;
		/** How far the game was as it was last kept. */
		constexpr uint32 KeptWords = 0x19A2718, KeptBits = KeptWords + 0x804;

		/** What the console's game makes as it goes, wherever there is room: here at places of the port's choosing. */
		constexpr uint32 Flags = 0x1C00000, FlagsWords = Flags + 0x10, FlagsBits = Flags + 0x20;
		constexpr uint32 LiveWords = 0x1C01000, LiveBits = 0x1C02000;
		constexpr uint32 Body = 0x1C04000, BodyEnd = Body + 0x800, Stage = 0x1C05000, StageEnd = Stage + 0xA8;

		constexpr uint32 BodyLife = Body + 0x468, BodyMostLife = Body + 0x46C, BodyStock = Body + 0x470, BodyMostStock = Body + 0x472, BodyLifeLevel = Body + 0x4AC,
			BodyStrengthLevel = Body + 0x4AD, BodyDoes = Body + 0x758, BodyWears = Body + 0x78C, BodyPow = Body + 0x7CC;
		/** The charms that are worn, a bit for each from the first on. */
		constexpr int32 FirstWorn = 0x20, Worn = 32;
		constexpr uint32 StageKind = Stage + 0x90, StageKnown = Stage + 0xA4;

		constexpr std::size_t WordCount = 0x200, BitCount = 0x1000;

		namespace StateBit
		{
			constexpr uint32 Ring = 1, Stands = 2, Home = 8, Scene = 0x10, DoorsOpen = 0x20, Archive = 0x40, StaffRoll = 0x80, Lessons = 0x200, ToldOnce = 0x400,
				NoPause = 0x1000, Visits = 0x2000, Sends = 0x4000;
		}
	}

	FClassicMemory::FClassicMemory()
	{
		const auto Known = [this](uint32 From, uint32 To) { Parts.push_back({From, std::vector<uint8>(To - From)}); };
		Known(0, LowEnd);
		Known(CorePointer, CorePointer + 4);
		Known(FlagsPointer, FlagsPointer + 4);
		Known(BodyPointer, StateBits + 4);
		Known(BattleSteps, ScoreWhole + 4);
		Known(ClockRuns, BossCame + 1);
		Known(StagePointer, StagePointer + 4);
		Known(KeptWords, KeptWords + WordCount * 4);
		Known(KeptBits, KeptBits + BitCount / 8);
		Known(Flags, FlagsBits + 4);
		Known(LiveWords, LiveWords + WordCount * 4);
		Known(LiveBits, LiveBits + BitCount / 8);
		Known(Body, BodyEnd);
		Known(Stage, StageEnd);
		Put(CorePointer, Core);
		Put(FlagsPointer, Flags);
		Put(FlagsWords, LiveWords);
		Put(FlagsBits, LiveBits);
	}

	const FClassicMemory::FPart* FClassicMemory::PartOf(uint32 Address) const
	{
		const auto Found = std::ranges::find_if(Parts, [Address](const FPart& Part) { return Part.At <= Address && Address - Part.At < Part.Bytes.size(); });
		return Found != Parts.end() ? &*Found : nullptr;
	}

	uint32 FClassicMemory::Read(uint32 Address, std::span<uint8> Into) const
	{
		const FPart* const Part = PartOf(Address);
		if (Part == nullptr) { return 0; }
		const std::span<const uint8> From = std::span<const uint8>(Part->Bytes).subspan(Address - Part->At);
		const std::size_t Count = std::min(From.size(), Into.size());
		std::ranges::copy(From.first(Count), Into.begin());
		return static_cast<uint32>(Count);
	}

	void FClassicMemory::Put(uint32 Address, uint32 Value, std::size_t Bytes)
	{
		FPart& Part = const_cast<FPart&>(*PartOf(Address));
		for (std::size_t Byte = 0; Byte < Bytes; ++Byte) { Part.Bytes[Address - Part.At + Byte] = static_cast<uint8>(Value >> (8 * Byte)); }
	}

	void FClassicMemory::PutFlags(uint32 Words, uint32 Bits, const FClassicFlags& Told)
	{
		for (std::size_t Word = 0; Word < WordCount; ++Word) { Put(Words + static_cast<uint32>(Word * 4), static_cast<uint32>(Told.Word(static_cast<int32>(Word)))); }
		for (std::size_t Byte = 0; Byte < BitCount / 8; ++Byte)
		{
			uint32 Value = 0;
			for (std::size_t Bit = 0; Bit < 8; ++Bit) { Value |= (Told.Bit(static_cast<int32>(Byte * 8 + Bit)) ? 1u : 0u) << Bit; }
			Put(Bits + static_cast<uint32>(Byte), Value, 1);
		}
	}

	void FClassicMemory::PutBody(const FNow& Now)
	{
		const FClassicPlayer* const Her = Now.Chapter != nullptr ? Now.Chapter->Her() : nullptr;
		if (Her == nullptr)
		{
			// In her room it is Alice, who has a player's body as it is made: whole, all her power hers, nothing learnt or worn.
			const FClassicWorld* const Room = Now.Chapter == nullptr && Now.Scenes != nullptr ? Now.Scenes->World() : nullptr;
			const FClassicActor* const Alice = Room != nullptr ? Room->Find("player") : nullptr;
			Put(BodyPointer, Alice != nullptr ? Body : 0);
			std::ranges::fill(const_cast<FPart&>(*PartOf(Body)).Bytes, uint8{0});
			if (Alice == nullptr) { return; }
			Put(BodyLife, 1);
			Put(BodyMostLife, 1);
			Put(BodyDoes, Alice->State(), 1);
			Put(BodyPow, std::bit_cast<uint32>(FClassicPlayer::MostPow));
			return;
		}
		Put(BodyPointer, Body);
		Put(BodyLife, static_cast<uint32>(Her->Life()));
		Put(BodyMostLife, static_cast<uint32>(Her->MostLife()));
		Put(BodyStock, static_cast<uint32>(Her->Stock()), 2);
		Put(BodyMostStock, static_cast<uint32>(Her->MostStock()), 2);
		Put(BodyLifeLevel, static_cast<uint32>(Her->LifeLevel()), 1);
		Put(BodyStrengthLevel, static_cast<uint32>(Her->StrengthLevel()), 1);
		Put(BodyDoes, Her->State(), 1);
		uint32 Wears = 0;
		for (int32 Charm = 0; Charm < Worn; ++Charm) { Wears |= (Her->IsUnder(FirstWorn + Charm) ? 1u : 0u) << Charm; }
		Put(BodyWears, Wears);
		Put(BodyPow, std::bit_cast<uint32>(Her->Pow()));
	}

	void FClassicMemory::PutBattle(const FClassicChapter* Chapter)
	{
		const FClassicRound* const Battle = Chapter != nullptr ? Chapter->Round() : nullptr;
		Put(BattleSteps, Battle != nullptr ? static_cast<uint32>(Battle->StepsTaken()) : 0);
		Put(BattleLost, Battle != nullptr ? static_cast<uint32>(Battle->LifeLost()) : 0);
		Put(ClockRuns, Battle != nullptr && Battle->IsClockRunning() ? 1 : 0, 1);
		Put(BossCame, Battle != nullptr && Battle->HasBossCome() ? 1 : 0, 1);
		// What a battle was reckoned stays until the next is.
		if (Chapter == nullptr || !Chapter->Score()) { return; }
		const FClassicScore& Score = *Chapter->Score();
		Put(ScoreForTime, static_cast<uint32>(Score.ForTime));
		Put(ScoreForWounds, static_cast<uint32>(Score.ForWounds));
		Put(ScoreBefore, static_cast<uint32>(Score.FromBefore));
		Put(ScoreWhole, static_cast<uint32>(Score.Whole));
	}

	void FClassicMemory::Follow(const FNow& Now)
	{
		PutFlags(LiveWords, LiveBits, Now.Game.Flags);
		PutFlags(KeptWords, KeptBits, Now.Game.KeptFlags);
		PutBody(Now);
		PutBattle(Now.Chapter);

		const FClassicChapter::FSituation Is = Now.Chapter != nullptr ? Now.Chapter->Situation() : FClassicChapter::FSituation();
		const auto If = [](bool bIt, uint32 Bit) { return bIt ? Bit : 0u; };
		Put(StateBits, If(Is.bRingOpen, StateBit::Ring) | If(Now.bStands, StateBit::Stands) | If(Is.bHome, StateBit::Home)
			| If(Now.Scenes != nullptr && Now.Scenes->TellsStory(), StateBit::Scene) | If(Is.bDoorsOpen, StateBit::DoorsOpen) | If(Now.bArchive, StateBit::Archive)
			| If(Now.bStaffRoll, StateBit::StaffRoll) | If(Is.bLessons, StateBit::Lessons) | If(Is.bToldOnce, StateBit::ToldOnce) | If(Is.bNoPause, StateBit::NoPause)
			| If(Is.bVisits, StateBit::Visits) | If(Now.bSends, StateBit::Sends));

		const FClassicZoneWalk* const Walk = Now.Chapter != nullptr ? Now.Chapter->Walk() : nullptr;
		Put(StagePointer, Walk != nullptr ? Stage : 0);
		if (Walk == nullptr) { return; }
		constexpr uint32 Won = 1, Mapped = 2, Been = 4;
		const FZoneStage& Here = Walk->Now();
		Put(StageKind, static_cast<uint32>(Here.Kind));
		Put(StageKnown, If(Walk->IsWon(Here), Won) | If(Is.bKnowsMap, Mapped) | If(Walk->HasBeen(Here), Been));
	}
}
