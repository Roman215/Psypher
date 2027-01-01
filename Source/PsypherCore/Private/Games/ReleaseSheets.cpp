#include "Games/ReleaseSheets.h"

#include "Formats/MessageSheet.h"
#include "Games/Mods.h"
#include "Text/GameTables.h"
#include "Text/TextDecoding.h"

#include <algorithm>
#include <array>
#include <utility>

namespace Psypher
{
	namespace
	{
		/** Lines that follow one another in both: the first's later number, its number in the first game, how many. */
		struct FRun
		{
			uint16 Later, First, Count;
		};
		/** A sheet of the first game whose lines are numbered otherwise, known by its name and how many it has; and how many later. */
		struct FFirstSheet
		{
			std::string_view Path;
			std::size_t Count, LaterCount;
			std::span<const FRun> Runs;
		};

		constexpr FRun SystemRuns[] = {{0, 0, 0xA2}, {0xA9, 0xA2, 0x17A}, {0x224, 0x21C, 0xB}, {0x230, 0x227, 0xB}, {0x23D, 0x232, 0x477}};
		constexpr FRun ItemRuns[] = {{0, 0, 0x9EA}, {0xA1D, 0x9EA, 0x1C}};
		/** Of Classic's, the lines up to the paged texts and after them; each such text's first page; then the others, which the first game
		 * has behind all of those, in the order it has them. */
		constexpr FRun ClassicRuns[] = {{0, 0, 0x2D5}, {0x3CA, 0x31A, 0x453}, {0x825, 0x76D, 0x28},
			{0x2F8, 0x2D5, 1}, {0x2FE, 0x2D6, 1}, {0x304, 0x2D7, 1}, {0x30A, 0x2D8, 1}, {0x310, 0x2D9, 1}, {0x316, 0x2DA, 1}, {0x31C, 0x2DB, 1},
			{0x322, 0x2DC, 1}, {0x328, 0x2DD, 1}, {0x32E, 0x2DE, 1}, {0x334, 0x2DF, 1}, {0x340, 0x2E0, 1}, {0x352, 0x2E1, 1}, {0x358, 0x2E2, 1},
			{0x33A, 0x2E3, 1}, {0x346, 0x2E4, 1}, {0x34C, 0x2E5, 1}, {0x35E, 0x2E6, 1}, {0x364, 0x2E7, 1}, {0x36A, 0x2E8, 1}, {0x370, 0x2E9, 1},
			{0x376, 0x2EA, 1}, {0x37C, 0x2EB, 1}, {0x382, 0x2EC, 1}, {0x388, 0x2ED, 1}, {0x38E, 0x2EE, 1}, {0x394, 0x2EF, 1}, {0x39A, 0x2F0, 1},
			{0x3A0, 0x2F1, 1}, {0x3A6, 0x2F2, 1}, {0x3AC, 0x2F3, 1}, {0x3B2, 0x2F4, 1}, {0x3B8, 0x2F5, 1}, {0x3BE, 0x2F6, 1}, {0x3C4, 0x2F7, 1},
			{0x389, 0x2F8, 2}, {0x39B, 0x2FA, 2}, {0x3A1, 0x2FC, 2}, {0x3A7, 0x2FE, 2}, {0x3AD, 0x300, 2}, {0x3B3, 0x302, 2}, {0x3B9, 0x304, 1},
			{0x3BF, 0x305, 3}, {0x3C2, 0x30C, 1}, {0x3C5, 0x308, 4}, {0x30B, 0x30D, 1}, {0x305, 0x30E, 1}, {0x311, 0x30F, 1}, {0x317, 0x310, 1},
			{0x323, 0x311, 2}, {0x335, 0x313, 1}, {0x33B, 0x314, 1}, {0x31D, 0x315, 1}, {0x329, 0x316, 2}, {0x32F, 0x318, 1}, {0x341, 0x319, 1}};

		constexpr std::array FirstSheets{
			FFirstSheet{"MSGSHEET/SYSTEMMSG.FMS", 1705, 1779, SystemRuns},
			FFirstSheet{"MSGSHEET/ITEMLIST.FMS", 2566, 2620, ItemRuns},
			FFirstSheet{"SYSMSG.TXT", 1941, 2186, ClassicRuns},
		};

		/** The Japanese game's Classic sheets are as they were in its first years, in that country's own code. */
		std::string FromShiftJis(const std::string& Line)
		{
			std::string Text;
			for (int32 Position = 0; static_cast<std::size_t>(Position) < Line.size(); ++Position)
			{
				const uint16 Character = TextDecoding::DecodeCharacter(Line, Position, ETextDecoding::ShiftJis, &GameShiftJisTable());
				if (Character < 0x80) { Text += static_cast<char>(Character); }
				else if (Character < 0x800) { Text += {static_cast<char>(0xC0 | Character >> 6), static_cast<char>(0x80 | (Character & 0x3F))}; }
				else
				{
					Text += {static_cast<char>(0xE0 | Character >> 12), static_cast<char>(0x80 | (Character >> 6 & 0x3F)),
						static_cast<char>(0x80 | (Character & 0x3F))};
				}
			}
			return Text;
		}
	}

	TResult<std::vector<std::string>> ReadSheetLines(EReleaseId Release, std::string_view Path, std::span<const uint8> Bytes)
	{
		const bool bClassic = FoldedPath(Path).ends_with(".TXT");
		auto Sheet = bClassic ? ReadClassicMessageSheet(Bytes) : ReadMessageSheet(Bytes, Release == EReleaseId::PlayStation3America
			? EPlatform::PlayStation3 : EPlatform::PlayStation4);
		if (!Sheet) { return Sheet.Error(); }
		if (bClassic && Release == EReleaseId::PlayStation4Japan) { std::ranges::transform(Sheet->Messages, Sheet->Messages.begin(), FromShiftJis); }
		return std::move(Sheet->Messages);
	}

	void GiveLaterNumbers(EReleaseId Release, std::string_view Path, std::vector<std::string>& Lines)
	{
		// Whether the Chinese game has the first numbers or the later is not known; how many lines it has tells.
		if (Release != EReleaseId::PlayStation4Japan && Release != EReleaseId::PlayStation4HongKong) { return; }
		const std::string Folded = FoldedPath(Path);
		const auto Sheet = std::ranges::find_if(FirstSheets, [&](const FFirstSheet& Each) { return Each.Path == Folded && Each.Count == Lines.size(); });
		if (Sheet == FirstSheets.end()) { return; }
		std::vector<std::string> Later(Sheet->LaterCount);
		for (const FRun& Run : Sheet->Runs)
		{
			std::move(Lines.begin() + Run.First, Lines.begin() + Run.First + Run.Count, Later.begin() + Run.Later);
		}
		Lines = std::move(Later);
	}
}
