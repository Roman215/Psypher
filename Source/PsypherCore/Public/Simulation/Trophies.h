#pragma once

#include "Foundation/Types.h"

#include <bitset>
#include <cstddef>

namespace Psypher
{
	struct FInventoryProgress;

	/** The game's trophies, by their numbers in its list. */
	namespace Trophy
	{
		constexpr std::size_t Count = 48;

		/** Every other one earned. */
		constexpr int32 Every = 0;
		/** Four a character: the prologue, the third chapter, the sixth and the whole of the tale behind her. */
		constexpr int32 FirstTale = 1, TaleParts = 4;
		/** The last battles' foes, each fought by the one it is for. */
		constexpr int32 Beast = 21, King = 22, Fire = 23, Cauldron = 24, Serpent = 25;
		/** The last battles fought and told; the first ending; the second. */
		constexpr int32 Armageddon = 26, Rebirth = 27, Future = 28;
		/** Every battle of an area won with the best grade. */
		constexpr int32 AreaMastered = 29;
		/** All of a character's skills, by the character. */
		constexpr int32 FirstSkills = 30;
		constexpr int32 BestGrade = 35, LongChain = 36, EveryDish = 37, Mandragoras = 38, Phozons = 39;
		/** A coin given as the story's players take their bow. */
		constexpr int32 Coin = 40;
		/** All of any character's abilities; and the Churning Rift fought through. */
		constexpr int32 Abilities = 41, Rift = 42;
		/** The first text, ten, thirty, fifty, and all of them. */
		constexpr int32 FirstText = 43, TextSteps = 5;
	}

	using FTrophySet = std::bitset<Trophy::Count>;

	/**
	 * The trophies asked for as the game is played. What one is for is told of each time it is done; whether the trophy is
	 * held already is not looked to here.
	 */
	class FTrophyAsks
	{
	public:
		/** A character's tale has turned to a chapter, or past the end of the last. */
		PSYPHERCORE_API void TurnChapter(int32 Character, int32 Chapter, bool bOver);
		/** The last battles told to their end, but out of their order; an ending told, the first (0) or the second (1). */
		void TellLastBattles() { Ask(Trophy::Armageddon); }
		PSYPHERCORE_API void TellEnding(int32 Ending);
		void GiveCoin() { Ask(Trophy::Coin); }
		/** A foe dies in a round that a character plays. */
		PSYPHERCORE_API void FellFoe(int32 Round, int32 Character, int32 Type, int32 Variant);
		void MasterArea() { Ask(Trophy::AreaMastered); }
		/** A character has learned a skill, or an ability. */
		PSYPHERCORE_API void Learn(int32 Character, bool bAbility, const FInventoryProgress& Progress);
		/** Something mixed to a grade; a strike added to a chain; a dish eaten at a table. */
		PSYPHERCORE_API void Mix(int32 Grade);
		PSYPHERCORE_API void Strike(int32 Chain);
		PSYPHERCORE_API void Eat(const FInventoryProgress& Progress);
		/** A mandragora has struck, or a foe's phozon has been taken; the game counts both. */
		PSYPHERCORE_API void StruckByMandragora(FInventoryProgress& Progress);
		PSYPHERCORE_API void TakePhozon(FInventoryProgress& Progress);
		/** A text found: so many are. */
		PSYPHERCORE_API void FindText(int32 Found);

		/** The dishes the other characters have eaten, by their recipes: those count too. */
		std::bitset<61> EatenByOthers;

		/** Those asked for since they were last taken. */
		PSYPHERCORE_API FTrophySet Take();

	private:
		void Ask(int32 Number) { Asked.set(static_cast<std::size_t>(Number)); }

		FTrophySet Asked;
	};
}
