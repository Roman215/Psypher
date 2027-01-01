#include "Simulation/Player/Skills.h"

#include "Simulation/Data/SkillTableData.h"

#include <algorithm>
#include <array>

namespace Psypher
{
	namespace
	{
		constexpr int32 RecordWords = 23;
		constexpr int32 RecordCount = static_cast<int32>(sizeof(SkillTableData::RecordWords) / sizeof(uint32)) / RecordWords;

		/** The table's words made records once. */
		std::array<FSkillRecord, RecordCount> MakeRecords()
		{
			std::array<FSkillRecord, RecordCount> Out{};
			for (int32 Index = 0; Index < RecordCount; ++Index)
			{
				const uint32* Words = &SkillTableData::RecordWords[Index * RecordWords];
				const auto Word = [Words](int32 Offset) { return static_cast<int32>(Words[Offset / 4]); };
				FSkillRecord& Record = Out[static_cast<std::size_t>(Index)];
				Record.Kind = Word(0x00);
				Record.Name = Word(0x04);
				Record.Description = Word(0x0C);
				Record.LevelNote = Word(0x10);
				Record.Level = Word(0x14);
				Record.MaxLevel = Word(0x18);
				Record.StockCost = Word(0x20);
				Record.PrismCost = Word(0x24);
				Record.PowCost = Word(0x28);
				Record.PhozonCost = Word(0x2C);
				Record.Values[0] = Word(0x30);
				Record.Values[1] = Word(0x34);
				Record.Values[2] = Word(0x38);
				Record.Bonuses[0] = Word(0x3C);
				Record.Bonuses[1] = Word(0x40);
				// The word at 0x44 holds four flags, one a byte.
				const uint32 Flags = Words[0x44 / 4];
				Record.bGroundOnly = (Flags & 0xFFu) != 0;
				Record.bAirOnly = ((Flags >> 8) & 0xFFu) != 0;
				Record.bPassive = ((Flags >> 24) & 0xFFu) != 0;
				Record.Use = Word(0x48);
				Record.IconTrack = Word(0x4C);
				Record.MenuHelp = Word(0x50);
				Record.FoundNote = Word(0x54);
				Record.Mark = Word(0x58);
			}
			return Out;
		}

		const std::array<FSkillRecord, RecordCount>& Records()
		{
			static const std::array<FSkillRecord, RecordCount> Table = MakeRecords();
			return Table;
		}
	}

	const FSkillRecord* Skills::LevelRecord(int32 Skill, int32 Level)
	{
		if (static_cast<uint32>(Skill) >= static_cast<uint32>(Count) || Level < 1)
		{
			return nullptr;
		}
		const int32 First = SkillTableData::FirstRecord[Skill];
		const int32 Highest = Records()[static_cast<std::size_t>(First)].MaxLevel;
		return &Records()[static_cast<std::size_t>(First - 1 + std::min(Level, Highest))];
	}

	int32 Skills::MaxLevel(int32 Skill)
	{
		if (static_cast<uint32>(Skill) >= static_cast<uint32>(Count))
		{
			return 0;
		}
		return Records()[static_cast<std::size_t>(SkillTableData::FirstRecord[Skill])].MaxLevel;
	}

	bool Skills::IsCharacterSkill(int32 Character, int32 Skill)
	{
		if (static_cast<uint32>(Character) >= 5u)
		{
			return false;
		}
		return static_cast<uint32>(Skill - Character * 22) < 22u || static_cast<uint32>(Skill - 110 - Character * 16) < 16u;
	}
}
