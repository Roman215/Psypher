#include "Games/ProgramLetters.h"

#include "Foundation/LittleEndian.h"
#include "Platforms/PlayStation4/Program.h"

#include <algorithm>
#include <array>
#include <bit>
#include <optional>
#include <string>
#include <utility>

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

		/** What a table is for shows in its units: a letter's place in a line, or in the picture. */
		constexpr uint32 ForLayout = 1024, MostUnits = 8192;

		struct FFound
		{
			uint32 Units = 0;
			FBytes Bytes;
			/** Its characters, each with its cell. A font's two tables have the same ones in the same cells, and no other font has. */
			std::vector<std::array<uint16, 2>> Letters;

			uint8 Cell() const { return Bytes[9]; }
			bool IsPadded() const { return Bytes[11] != 0; }
			/** How many of them are Chinese characters. */
			std::ptrdiff_t Ideographs() const
			{
				return std::ranges::count_if(Letters, [](const std::array<uint16, 2>& Each) { return 0x4E00 <= Each[0] && Each[0] < 0xA000; });
			}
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
					if (LittleEndian::ReadU32(Table, 0) != 0 || Units < ForLayout || MostUnits < Units || !std::has_single_bit(Units)
						|| LittleEndian::ReadU16(Table, 6) != Units || Table[8] == 0 || MostPages < Table[8] || Table[9] == 0 || Table[10] == 0
						|| Table[13] == 0 || Table[14] == 0 || Table[15] != 0)
					{
						continue;
					}
					FFound Made{Units, Table, {}};
					bool bAll = true;
					for (std::size_t Page = 0; bAll && Page < PageCount; ++Page)
					{
						const uint64 Address = LittleEndian::ReadU64(Table, HeaderSize + Page * sizeof(uint64));
						if (Address == 0) { continue; }
						const FBytes Letters = Program.At(Address, PageLetters * GlyphSize);
						bAll = !Letters.empty();
						for (std::size_t Letter = 0; bAll && Letter < PageLetters; ++Letter)
						{
							const uint16 Cell = LittleEndian::ReadU16(Letters, Letter * GlyphSize);
							if (Cell != 0) { Made.Letters.push_back({static_cast<uint16>(Page * PageLetters + Letter), Cell}); }
						}
					}
					if (bAll && !Made.Letters.empty()) { Found.push_back(std::move(Made)); }
				}
			}
			return Found;
		}

		/** A font's tables: the one that places its letters and the one they are drawn by. */
		struct FPair
		{
			const FFound* Placed = nullptr;
			const FFound* Drawn = nullptr;
		};

		/** The fonts a release draws with, and the letters of the skills' names. */
		struct FFonts
		{
			FPair Words, Small, Figures;
			const FFound* Names = nullptr;

			bool AreThere() const { return Words.Drawn != nullptr && Small.Drawn != nullptr && Figures.Drawn != nullptr && Names != nullptr; }
		};

		/**
		 * Which table is whose. The small letters' cells have no margin, the others' have; the figures are drawn the largest. A program
		 * that holds the letters of more than one language has them more than once: those with the most Chinese characters count then, the
		 * first of those alike.
		 */
		FFonts SortTables(const std::vector<FFound>& Tables)
		{
			std::vector<FPair> Pairs;
			for (const FFound& Drawn : Tables)
			{
				if (Drawn.Units == ForLayout) { continue; }
				FPair Made{nullptr, &Drawn};
				for (const FFound& Placed : Tables)
				{
					if (Placed.Units == ForLayout && Placed.IsPadded() == Drawn.IsPadded() && (Made.Placed == nullptr || Placed.Cell() < Made.Placed->Cell())
						&& Placed.Letters == Drawn.Letters)
					{
						Made.Placed = &Placed;
					}
				}
				if (Made.Placed != nullptr) { Pairs.push_back(Made); }
			}
			int32 Largest = 0;
			for (const FPair& Each : Pairs)
			{
				if (Each.Drawn->IsPadded()) { Largest = std::max<int32>(Largest, Each.Drawn->Cell()); }
			}
			FFonts Fonts;
			for (const FPair& Each : Pairs)
			{
				FPair& Is = !Each.Drawn->IsPadded() ? Fonts.Small : Each.Drawn->Cell() == Largest ? Fonts.Figures : Fonts.Words;
				if (Is.Drawn == nullptr || Is.Drawn->Ideographs() < Each.Drawn->Ideographs()) { Is = Each; }
			}
			for (const FFound& Each : Tables)
			{
				if (Each.Units != ForLayout || Each.IsPadded() || std::ranges::find(Pairs, &Each, &FPair::Placed) != Pairs.end()) { continue; }
				if (Fonts.Names == nullptr || Fonts.Names->Ideographs() < Each.Ideographs()) { Fonts.Names = &Each; }
			}
			return Fonts;
		}

		/** What there is of them, for a player to send: each table's units, cell, margin, grid, pictures, characters, and the Chinese of these. */
		std::string WhatIsThere(const FProgram& Program, const std::vector<FFound>& Tables, bool bIcons)
		{
			std::string Told = bIcons ? "buttons" : "no buttons";
			for (const FFound& Each : Tables)
			{
				Told += "; " + std::to_string(Each.Units) + '/' + std::to_string(Each.Cell()) + '+' + std::to_string(Each.Bytes[11]) + ' ' + std::to_string(Each.Bytes[13])
					+ 'x' + std::to_string(Each.Bytes[14]) + 'x' + std::to_string(Each.Bytes[8]) + ' ' + std::to_string(Each.Letters.size()) + '/' + std::to_string(Each.Ideographs());
			}
			if (Tables.empty())
			{
				for (const FProgram::FSegment& Each : Program.Segments()) { Told += "; " + std::to_string(Each.Address) + '+' + std::to_string(Each.Bytes.size()); }
			}
			return Told;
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
		const FFonts Fonts = SortTables(Tables);
		auto Icons = FindIcons(*Program);
		if (!Fonts.AreThere() || !Icons)
		{
			return MakeError("its program has not got the letters where they are looked for. To have this mended, please report it with this line: "
				+ WhatIsThere(*Program, Tables, Icons.has_value()));
		}
		FLettering::FTables Read;
		for (const auto& [Font, Pair] : {std::pair{EGameFont::A, Fonts.Words}, std::pair{EGameFont::B, Fonts.Small}, std::pair{EGameFont::C, Fonts.Figures}})
		{
			Read.Fonts[static_cast<std::size_t>(Font)] = {ReadTable(*Program, Pair.Placed->Bytes), ReadTable(*Program, Pair.Drawn->Bytes)};
		}
		if (RepointsPunctuation(*Program)) { RepointPunctuation(Read.Fonts); }
		Read.Names = ReadTable(*Program, Fonts.Names->Bytes);
		Read.Icons = std::move(*Icons);
		return FLettering(Release, std::move(Read));
	}
}
