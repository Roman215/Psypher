#include "Games/ProgramLetters.h"

#include "Foundation/LittleEndian.h"
#include "Platforms/PlayStation4/Program.h"

#include <algorithm>
#include <array>
#include <bit>
#include <optional>

namespace Psypher
{
	namespace
	{
		using PlayStation4::FProgram;
		using FBytes = std::span<const uint8>;

		/** A table as the program keeps it: what its numbers are parts of, the pages of its picture, its grid, then a pointer for each high
		 * byte of a character, to the page of 256 glyphs or to nothing. */
		constexpr std::size_t HeaderSize = 16, PageCount = 256, PageLetters = 256, GlyphSize = 8;
		constexpr std::size_t TableSize = HeaderSize + PageCount * sizeof(uint64), Step = 8;
		constexpr uint8 MostPages = 16;

		/** What a table is for shows in its units, a letter's place in a line or in the picture, and in its cells. */
		constexpr uint32 ForLayout = 1024, ForDrawing = 2048;

		struct FFound
		{
			uint64 Address = 0;
			uint32 Units = 0;
			FBytes Bytes;

			bool Is(uint32 For, uint8 Cell) const { return Units == For && Bytes[9] == Cell; }
		};

		std::vector<FFound> FindTables(const FProgram& Program)
		{
			std::vector<FFound> Found;
			for (const FProgram::FSegment& Segment : Program.Segments())
			{
				const FBytes All = Segment.Bytes;
				for (std::size_t At = 0; At + TableSize <= All.size(); At += Step)
				{
					const FBytes Table = All.subspan(At, TableSize);
					const uint32 Units = LittleEndian::ReadU16(Table, 4);
					if (LittleEndian::ReadU32(Table, 0) != 0 || (Units != ForLayout && Units != ForDrawing) || LittleEndian::ReadU16(Table, 6) != Units
						|| Table[8] == 0 || MostPages < Table[8] || Table[9] == 0 || Table[10] == 0 || Table[13] == 0 || Table[14] == 0 || Table[15] != 0)
					{
						continue;
					}
					bool bAny = false, bAll = true;
					for (std::size_t Page = 0; bAll && Page < PageCount; ++Page)
					{
						const uint64 Letters = LittleEndian::ReadU64(Table, HeaderSize + Page * sizeof(uint64));
						bAny = bAny || Letters != 0;
						bAll = Letters == 0 || !Program.At(Letters, PageLetters * GlyphSize).empty();
					}
					if (bAny && bAll) { Found.push_back({Segment.Address + At, Units, Table}); }
				}
			}
			return Found;
		}

		FGlyphTable ReadTable(const FProgram& Program, FBytes Bytes)
		{
			FGlyphTable Table;
			Table.CellWidth = Bytes[9];
			Table.CellHeight = Bytes[10];
			Table.PadAcross = Bytes[11];
			Table.PadDown = Bytes[12];
			Table.Columns = Bytes[13];
			Table.Rows = Bytes[14];
			for (std::size_t Page = 0; Page < PageCount; ++Page)
			{
				const uint64 Address = LittleEndian::ReadU64(Bytes, HeaderSize + Page * sizeof(uint64));
				if (Address == 0) { continue; }
				const FBytes Letters = Program.At(Address, PageLetters * GlyphSize);
				Table.PageOf[Page] = static_cast<int16>(Table.Pages.size());
				std::array<FGlyph, PageLetters>& Into = Table.Pages.emplace_back();
				for (std::size_t Letter = 0; Letter < PageLetters; ++Letter)
				{
					const FBytes Each = Letters.subspan(Letter * GlyphSize, GlyphSize);
					Into[Letter] = {LittleEndian::ReadU16(Each, 0), Each[2], static_cast<int8>(Each[3]), static_cast<int8>(Each[4])};
				}
			}
			return Table;
		}

		/** Whether the program re-points the full-width punctuation as it starts: it has a list of the characters then. */
		bool RepointsPunctuation(const FProgram& Program)
		{
			std::vector<uint8> List;
			for (const uint16 Character : RepointedPunctuation())
			{
				List.push_back(static_cast<uint8>(Character));
				List.push_back(static_cast<uint8>(Character >> 8));
			}
			return std::ranges::any_of(Program.Segments(), [&List](const FProgram::FSegment& Segment)
			{ return !std::ranges::search(Segment.Bytes, List).empty(); });
		}

		/** The icons, each an animation's number and a width: their table begins with the same in every release of the PS4's. */
		std::optional<std::vector<FClassicIcon>> FindIcons(const FProgram& Program)
		{
			constexpr std::size_t Alike = 8, IconSize = 8;
			const std::span<const FClassicIcon> Known = GameClassicTextTables(EReleaseId::PlayStation4Europe).Icons;
			const auto Read = [](FBytes Bytes, std::size_t At) -> FClassicIcon
			{
				return {static_cast<uint16>(LittleEndian::ReadU32(Bytes, At)), std::bit_cast<float>(LittleEndian::ReadU32(Bytes, At + 4))};
			};
			for (const FProgram::FSegment& Segment : Program.Segments())
			{
				const FBytes All = Segment.Bytes;
				for (std::size_t At = 0; At + Known.size() * IconSize <= All.size(); At += Step)
				{
					std::size_t Same = 0;
					while (Same < Alike && LittleEndian::ReadU32(All, At + Same * IconSize) == Known[Same].Animation
						&& Read(All, At + Same * IconSize).Width == Known[Same].Width)
					{
						++Same;
					}
					if (Same < Alike) { continue; }
					std::vector<FClassicIcon> Icons;
					for (std::size_t Icon = 0; Icon < Known.size(); ++Icon) { Icons.push_back(Read(All, At + Icon * IconSize)); }
					return Icons;
				}
			}
			return std::nullopt;
		}
	}

	bool ProgramTakesByCross(std::span<const uint8> File)
	{
		// An instruction that puts 1 into the flag's field, and after it one that puts the language into its own, both by their
		// places from a register.
		constexpr std::array<uint8, 8> FlagRaised{0x28, 0x01, 0, 0, 1, 0, 0, 0};
		constexpr std::array<uint8, 4> LanguageField{0x14, 0x01, 0, 0};
		constexpr uint8 PutsNumber = 0xC7, PutsRegister = 0x89, WideRegister = 0x40;
		constexpr std::size_t Before = 2, After = 8;
		const auto FromRegister = [](uint8 Ways) { return (Ways & 0xC0) == 0x80; };
		for (std::size_t At = 0; At < File.size(); ++At)
		{
			At += static_cast<std::size_t>(std::ranges::search(File.subspan(At), FlagRaised).begin() - File.subspan(At).begin());
			if (At < Before || File.size() < At + FlagRaised.size() + After || File[At - 2] != PutsNumber || !FromRegister(File[At - 1])) { continue; }
			FBytes Next = File.subspan(At + FlagRaised.size(), After);
			if ((Next[0] & 0xF0) == WideRegister) { Next = Next.subspan(1); }
			if ((Next[0] == PutsNumber || Next[0] == PutsRegister) && FromRegister(Next[1])
				&& std::ranges::equal(Next.subspan(Before, LanguageField.size()), LanguageField))
			{
				return true;
			}
		}
		return false;
	}

	TResult<FLettering> ReadProgramLetters(std::span<const uint8> File, EReleaseId Release)
	{
		const auto Program = FProgram::Read(File);
		if (!Program) { return Program.Error(); }
		const std::vector<FFound> Tables = FindTables(*Program);
		const auto Of = [&Tables](auto Is) { return std::ranges::find_if(Tables, Is); };
		const auto Find = [&Of](uint32 Units, uint8 Cell) { return Of([=](const FFound& Table) { return Table.Is(Units, Cell); }); };
		constexpr uint8 WordsCell = 42, SmallCell = 32, WordsDrawn = 66, SmallDrawn = 46, FiguresDrawn = 82, NamesCell = 66;

		// The figures' letters are placed by a table like the words', which lies before the one they are drawn by.
		const auto Figures = Find(ForDrawing, FiguresDrawn);
		const auto FiguresPlaced = Of([&](const FFound& Table)
		{ return Table.Is(ForLayout, WordsCell) && Figures != Tables.end() && Table.Address + TableSize == Figures->Address; });
		const auto WordsPlaced = Of([&](const FFound& Table)
		{ return Table.Is(ForLayout, WordsCell) && FiguresPlaced != Tables.end() && Table.Address != FiguresPlaced->Address; });
		const std::array<decltype(Figures), 7> All{WordsPlaced, Find(ForDrawing, WordsDrawn), Find(ForLayout, SmallCell), Find(ForDrawing, SmallDrawn),
			FiguresPlaced, Figures, Find(ForLayout, NamesCell)};
		auto Icons = FindIcons(*Program);
		if (std::ranges::find(All, Tables.end()) != All.end() || !Icons)
		{
			return MakeError("its program has not got the letters where they are looked for");
		}
		FLettering::FTables Read;
		for (std::size_t Font = 0; Font < Read.Fonts.size(); ++Font)
		{
			Read.Fonts[Font] = {ReadTable(*Program, All[Font * 2]->Bytes), ReadTable(*Program, All[Font * 2 + 1]->Bytes)};
		}
		if (RepointsPunctuation(*Program)) { RepointPunctuation(Read.Fonts); }
		Read.Names = ReadTable(*Program, All.back()->Bytes);
		Read.Icons = std::move(*Icons);
		return FLettering(Release, std::move(Read));
	}
}
