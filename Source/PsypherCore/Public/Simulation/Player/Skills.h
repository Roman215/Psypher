#pragma once

#include "Foundation/Types.h"

#include <array>

namespace Psypher
{
	/** A skill bound to a logical input in the skill menu, as the save keeps it (no skill and no input: an empty one). */
	struct FSkillShortcut
	{
		int32 Skill = -1;
		/** The logical input that uses it, by the game's number. */
		int32 Input = -1;
		/** It is used only in the air. */
		bool bAirOnly = false;
	};

	/** The save's shortcuts: twenty for each of the five characters. */
	using FSkillShortcuts = std::array<std::array<FSkillShortcut, 20>, 5>;

	/**
	 * One level of a skill as the game's table holds it: what using it costs, the values its effects read, the bonuses it
	 * gives while learned, and where it may be used.
	 */
	struct FSkillRecord
	{
		/** 0 a skill used from a shortcut (an attack or a spell), 1 an ability always in force once learned. */
		int32 Kind = 0;
		/** Its name and its description, messages of the abilities' sheet; and of the same, what this level brings
		 * (one that begins with a dash: nothing to tell), the skill menu's help for it, and where the skill is found. */
		int32 Name = 0, Description = 0, LevelNote = 0, MenuHelp = 0, FoundNote = 0;
		int32 Level = 0, MaxLevel = 0;
		/** What it takes to learn this level: the phozons of her stock (an ability's first level: her skill points), and
		 * a skill's first level's prisms. */
		int32 StockCost = 0, PrismCost = 0;
		/** What a use takes from the POW gauge and from her phozon points. */
		int32 PowCost = 0, PhozonCost = 0;
		/** The values its effects read (a share, a count, a time). */
		int32 Values[3] = {};
		/** What it adds while learned, every level up to the learned one counted. */
		int32 Bonuses[2] = {};
		/** It may be used only on the ground, or only in the air. */
		bool bGroundOnly = false, bAirOnly = false;
		/** A skill always in force once learned, that is not used. */
		bool bPassive = false;
		/** How its use plays: 0 a strike of her own body, 1 a spell, 2 a blessing on herself, 3 her finishing art. */
		int32 Use = 0;
		/** An ability's icon on her tree: the tracks of its own it shows; the mark it bears while open to be learned
		 * (0 none). */
		int32 IconTrack = 0, Mark = 0;
	};

	namespace Skills
	{
		/** The skills: each of the five characters has 22 from its number times 22, and 16 from 110 plus 16 times it. */
		constexpr int32 Count = 190;

		/** A skill's record at a level (held to its highest), or none for a level below 1 or a number past the last. */
		PSYPHERCORE_API const FSkillRecord* LevelRecord(int32 Skill, int32 Level);
		/** The highest level a skill may be learned to. */
		PSYPHERCORE_API int32 MaxLevel(int32 Skill);
		/** Whether a skill is one of a character's (its 22 or its 16); characters past the fifth have none. */
		PSYPHERCORE_API bool IsCharacterSkill(int32 Character, int32 Skill);
	}
}
