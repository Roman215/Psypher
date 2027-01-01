#include "Games/ProgramLetters.h"

#include "Foundation/LittleEndian.h"
#include "Support/GameFiles.h"

#include <array>
#include <bit>
#include <map>
#include <vector>

using namespace Psypher;

namespace
{
	/** A program made by hand: one part, and in it the letters' tables and the buttons of whatever languages it is given. */
	struct FMadeProgram
	{
		using FLetters = std::vector<uint16>;

		static constexpr uint64 LoadedAt = 0x400000;
		static constexpr std::size_t HeaderSize = 0x40, PartSize = 56, PageSize = 256 * 8;

		std::vector<uint8> Part = std::vector<uint8>(0x40);

		std::size_t Room(std::size_t Size)
		{
			const std::size_t At = (Part.size() + 15) / 16 * 16;
			Part.resize(At + Size);
			return At;
		}

		/** A table of so many characters, each in the cell of its turn. */
		void AddTable(uint16 Units, uint8 Cell, uint8 Margin, uint8 Grid, const FLetters& Letters)
		{
			std::map<std::size_t, std::size_t> Pages;
			for (std::size_t Turn = 0; Turn < Letters.size(); ++Turn)
			{
				const std::size_t Page = Letters[Turn] >> 8;
				if (!Pages.contains(Page)) { Pages[Page] = Room(PageSize); }
				const std::size_t Glyph = Pages[Page] + (Letters[Turn] & 0xFF) * 8;
				LittleEndian::WriteU16(Part, Glyph, static_cast<uint16>(Turn + 1));
				Part[Glyph + 2] = 20;
			}
			const std::size_t At = Room(16 + PageSize);
			LittleEndian::WriteU16(Part, At + 4, Units);
			LittleEndian::WriteU16(Part, At + 6, Units);
			const std::array<uint8, 7> Grids{1, Cell, Cell, Margin, Margin, Grid, Grid};
			std::ranges::copy(Grids, Part.begin() + static_cast<std::ptrdiff_t>(At + 8));
			for (const auto& [Page, Glyphs] : Pages) { LittleEndian::WriteU32(Part, At + 16 + Page * 8, static_cast<uint32>(LoadedAt + Glyphs)); }
		}

		void AddButtons()
		{
			const std::span<const FClassicIcon> Icons = GameClassicTextTables(EReleaseId::PlayStation4Europe).Icons;
			std::size_t At = Room(Icons.size() * 8);
			for (const FClassicIcon& Icon : Icons)
			{
				LittleEndian::WriteU32(Part, At, Icon.Animation);
				LittleEndian::WriteU32(Part, At + 4, std::bit_cast<uint32>(Icon.Width));
				At += 8;
			}
		}

		std::vector<uint8> File() const
		{
			std::vector<uint8> Made(HeaderSize + PartSize);
			constexpr std::array<uint8, 4> Mark{0x7F, 'E', 'L', 'F'};
			std::ranges::copy(Mark, Made.begin());
			LittleEndian::WriteU32(Made, 0x20, HeaderSize);
			LittleEndian::WriteU16(Made, 0x36, PartSize);
			LittleEndian::WriteU16(Made, 0x38, 1);
			LittleEndian::WriteU32(Made, HeaderSize, 1);
			LittleEndian::WriteU32(Made, HeaderSize + 8, static_cast<uint32>(Made.size()));
			LittleEndian::WriteU32(Made, HeaderSize + 16, static_cast<uint32>(LoadedAt));
			LittleEndian::WriteU32(Made, HeaderSize + 32, static_cast<uint32>(Part.size()));
			Made.insert(Made.end(), Part.begin(), Part.end());
			return Made;
		}
	};

	FMadeProgram::FLetters WithLatin(uint16 First, int32 Count)
	{
		FMadeProgram::FLetters Made;
		for (uint16 Letter = 'A'; Letter <= 'Z'; ++Letter) { Made.push_back(Letter); }
		for (int32 Each = 0; Each < Count; ++Each) { Made.push_back(static_cast<uint16>(First + Each)); }
		return Made;
	}
}

TEST_CASE("Of a program with the letters of two languages the Chinese ones are read, wherever they lie", "[Games][Text]")
{
	constexpr uint16 Ideograph = 0x4E00, Hangul = 0xAC00;
	FMadeProgram Program;
	const auto Latin = WithLatin(0, 0), Korean = WithLatin(Hangul, 600), Chinese = WithLatin(Ideograph, 900);
	Program.AddTable(2048, 82, 10, 24, Latin);
	for (const auto* const Words : {&Korean, &Chinese})
	{
		Program.AddTable(1024, 42, 5, 24, *Words);
		Program.AddTable(2048, 46, 0, 44, *Words);
		Program.AddTable(2048, 66, 10, 31, *Words);
		Program.AddTable(1024, 32, 0, 32, *Words);
	}
	Program.AddTable(1024, 66, 0, 15, Latin);
	Program.AddTable(1024, 42, 5, 24, Latin);

	// Without the buttons it is refused, and says what it has.
	const auto Refused = ReadProgramLetters(Program.File(), EReleaseId::PlayStation4HongKong);
	REQUIRE_FALSE(Refused);
	CHECK(Refused.Error().Message.find("no buttons; 2048/82+10 24x24x1 26/0; 1024/42+5 24x24x1 626/0;") != std::string::npos);
	CHECK(Refused.Error().Message.find("2048/66+10 31x31x1 926/900") != std::string::npos);

	Program.AddButtons();
	const auto Read = ReadProgramLetters(Program.File(), EReleaseId::PlayStation4HongKong);
	REQUIRE(Read);
	for (const auto& [Font, Placed, Drawn] : {std::tuple{EGameFont::A, 42, 66}, std::tuple{EGameFont::B, 32, 46}, std::tuple{EGameFont::C, 42, 82}})
	{
		CAPTURE(Placed, Drawn);
		const FGameFontTables& Of = Read->Font(Font);
		CHECK(Of.Layout.CellWidth == Placed);
		CHECK(Of.Drawing.CellWidth == Drawn);
		for (const FGlyphTable* const Table : {&Of.Layout, &Of.Drawing})
		{
			CHECK(Table->Find(Hangul) == nullptr);
			CHECK((Table->Find(Ideograph) != nullptr) == (Font != EGameFont::C));
		}
	}
	CHECK(Read->Names().CellWidth == 66);
	CHECK(Read->Names().Find('A') != nullptr);
}
