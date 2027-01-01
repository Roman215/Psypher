#include "Simulation/Classic/ClassicTrophies.h"

#include "Simulation/Classic/ClassicCook.h"
#include "Simulation/Classic/ClassicFlags.h"
#include "Simulation/Classic/ClassicSpells.h"
#include "Simulation/Objects/Attic.h"

#include <algorithm>
#include <array>
#include <utility>

namespace Psypher::Simulation
{
	namespace
	{
		/** The chapters turned to that a trophy is for: what is before each is told then. */
		constexpr std::array TurnsToldOf{1, 4, 7};
		constexpr int32 HighestLevel = 98, LevelAsked = 50, DegreeAsked = 9, ChainAsked = 100;
		constexpr int32 BlowsAsked = 5, PhozonsAsked = 1000;
		constexpr std::array<int32, Trophy::TextSteps> TextsAsked{1, 10, 30, 50, ClassicBit::Texts};
	}

	FTrophySet FClassicTrophyAsks::Take() { return std::exchange(Asked, {}); }

	void FClassicTrophyAsks::TurnChapter(int32 Book, int32 Chapter)
	{
		const auto Turn = std::ranges::find(TurnsToldOf, Chapter);
		if (Turn == TurnsToldOf.end() || Book < 0 || AtticBooks::Stories <= Book) { return; }
		Ask(Trophy::FirstTale + Book * Trophy::TaleParts + static_cast<int32>(Turn - TurnsToldOf.begin()));
	}

	void FClassicTrophyAsks::EndBook(int32 Book)
	{
		if (Book < 0) { return; }
		if (Book < AtticBooks::Stories) { return Ask(Trophy::FirstTale + (Book + 1) * Trophy::TaleParts - 1); }
		Ask(Trophy::Armageddon);
		if (Book != AtticBooks::Endings) { return; }
		Ask(Trophy::Rebirth);
		// The script has asked for this as it chose between the two endings.
		if (Flags.Bit(ClassicBit::Ended)) { Ask(Trophy::Future); }
	}

	void FClassicTrophyAsks::WinLastBattle(int32 Battle, int32 Who)
	{
		if (Battle < 1 || ClassicWord::Battles < Battle || FClassicFlags::Meant[static_cast<std::size_t>(Battle - 1)] != Who) { return; }
		Ask(Trophy::Beast + Battle - 1);
	}

	void FClassicTrophyAsks::Grow(int32 Who, uint8 Body, int32 LifeLevel, int32 StrengthLevel)
	{
		// In her dress, or without arms, they have none at any level.
		const std::size_t All = ClassicSpellsOf(Body, HighestLevel).size();
		if (All != 0 && ClassicSpellsOf(Body, StrengthLevel).size() == All) { Ask(Trophy::FirstSkills + Who); }
		if (LevelAsked <= std::min(LifeLevel, StrengthLevel) + 1) { Ask(ClassicTrophy::BothLevels); }
	}

	void FClassicTrophyAsks::Mix(int32 Degree)
	{
		if (Degree == DegreeAsked) { Ask(Trophy::BestGrade); }
	}

	void FClassicTrophyAsks::Strike(int32 Chain)
	{
		if (ChainAsked <= Chain) { Ask(Trophy::LongChain); }
	}

	void FClassicTrophyAsks::Eat()
	{
		for (const EClassicKitchen Kitchen : {EClassicKitchen::Restaurant, EClassicKitchen::Cafe})
		{
			const std::span<const FClassicRecipe> All = ClassicRecipes(Kitchen);
			for (std::size_t Recipe = 0; Recipe < All.size(); ++Recipe)
			{
				// What is only sold to be taken away is eaten at no table.
				if (All[Recipe].Eats != 0 && Flags.Word(ClassicRecipeEaten(Kitchen, Recipe)) == 0) { return; }
			}
		}
		Ask(Trophy::EveryDish);
	}

	void FClassicTrophyAsks::StruckByMandragora()
	{
		Counts.MandragoraBlows = std::min(Counts.MandragoraBlows + 1, BlowsAsked);
		if (Counts.MandragoraBlows == BlowsAsked) { Ask(Trophy::Mandragoras); }
	}

	void FClassicTrophyAsks::TakePhozon()
	{
		Counts.Phozons = std::min(Counts.Phozons + 1, PhozonsAsked);
		if (Counts.Phozons == PhozonsAsked) { Ask(Trophy::Phozons); }
	}

	void FClassicTrophyAsks::FindText()
	{
		const int32 Found = Flags.CountTexts();
		for (std::size_t Step = 0; Step < TextsAsked.size(); ++Step)
		{
			if (TextsAsked[Step] <= Found) { Ask(Trophy::FirstText + static_cast<int32>(Step)); }
		}
	}
}
