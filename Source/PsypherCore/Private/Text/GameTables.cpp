#include "Text/GameTables.h"

#include "Text/Data/ClassicTextData.h"
#include "Text/Data/GlyphTableData.h"
#include "Text/Data/QuarterSineData.h"
#include "Text/Data/ShiftJisData.h"
#include "Text/Data/SkillFontData.h"
#include "Text/PortLines.h"
#include "Text/TextDecoding.h"

#include <algorithm>
#include <array>
#include <vector>

namespace Psypher
{
	namespace
	{
		constexpr std::size_t FontCount = 3;
		/** The releases whose tables the port knows itself. */
		constexpr std::size_t KnownCount = 2;

		std::size_t KnownPlace(EReleaseId Release)
		{
			return static_cast<std::size_t>(FLettering::Carries(Release) ? Release : EReleaseId::PlayStation4Europe);
		}

		/** The characters the PS4's start-up re-points, each to the glyph of the character beside it. */
		constexpr std::array<std::array<uint16, 2>, 18> PunctuationAliases = {{
			{0xFF1A, ':'}, {0xFF1B, ';'}, {0xFF1F, '?'}, {0xFF01, '!'}, {0x201C, '"'}, {0x201D, '"'},
			{0x2019, '\''}, {0xFF08, '('}, {0xFF09, ')'}, {0xFF3B, '['}, {0xFF3D, ']'}, {0xFF5B, '{'},
			{0xFF5D, '}'}, {0x300A, 0xAB}, {0x300B, 0xBB}, {0xFF1C, '<'}, {0xFF1E, '>'}, {0x00A0, ' '},
		}};

		FGlyphTable MakeTable(const GameTableData::FGlyphTableEntry& Entry)
		{
			FGlyphTable Table;
			Table.CellWidth = Entry.CellWidth;
			Table.CellHeight = Entry.CellHeight;
			Table.PadAcross = Entry.PadAcross;
			Table.PadDown = Entry.PadDown;
			Table.Columns = Entry.Columns;
			Table.Rows = Entry.Rows;
			for (const uint8 Page : Entry.Pages)
			{
				Table.PageOf[Page] = static_cast<int16>(Table.Pages.size());
				Table.Pages.emplace_back();
			}
			for (const GameTableData::FGlyphEntry& Glyph : Entry.Glyphs)
			{
				*Table.Find(Glyph.Character) = {Glyph.Cell, Glyph.Width, Glyph.Offset, Glyph.Rise};
			}
			return Table;
		}

		void AliasPunctuation(FGlyphTable& Table)
		{
			for (const std::array<uint16, 2>& Alias : PunctuationAliases)
			{
				*Table.Find(Alias[0]) = *Table.Find(Alias[1]);
			}
		}

		using FReleaseFonts = std::array<FGameFontTables, FontCount>;

		std::array<FReleaseFonts, KnownCount> MakeFonts()
		{
			std::array<FReleaseFonts, KnownCount> Fonts;
			for (std::size_t Release = 0; Release < KnownCount; ++Release)
			{
				for (std::size_t Font = 0; Font < FontCount; ++Font)
				{
					Fonts[Release][Font].Layout = MakeTable(GameTableData::GlyphTables[Release][Font * 2]);
					Fonts[Release][Font].Drawing = MakeTable(GameTableData::GlyphTables[Release][Font * 2 + 1]);
				}
			}
			RepointPunctuation(Fonts[static_cast<std::size_t>(EReleaseId::PlayStation4Europe)]);
			return Fonts;
		}

		std::vector<float> MakeQuarterSine()
		{
			std::vector<float> Quarter;
			Quarter.reserve(QuarterSineSize);
			uint32 Millionths = 0;
			Quarter.push_back(0.0f);
			for (const uint8 Step : GameTableData::QuarterSineSteps)
			{
				Millionths += Step;
				Quarter.push_back(static_cast<float>(static_cast<double>(Millionths) / 1e6));
			}
			return Quarter;
		}

		/** A release's Classic lettering tables, with the storage their spans see. */
		struct FClassicTables
		{
			std::vector<std::array<uint8, 4>> Palette;
			std::vector<std::array<uint8, 2>> Tempos;
			std::vector<FClassicPopStep> Pop;
			std::vector<FClassicIcon> Icons;
			FClassicTextTables Tables;
		};

		FClassicTables MakeClassicTables(EReleaseId Release)
		{
			FClassicTables Made;
			for (const auto& Colour : GameTableData::ClassicPalette)
			{
				Made.Palette.push_back({Colour[0], Colour[1], Colour[2], Colour[3]});
			}
			for (const auto& Tempo : GameTableData::ClassicTempos)
			{
				Made.Tempos.push_back({Tempo[0], Tempo[1]});
			}
			for (const GameTableData::FClassicPopStep& Step : GameTableData::ClassicPop)
			{
				Made.Pop.push_back({static_cast<float>(Step.Across), static_cast<float>(Step.Up), Step.Steps});
			}
			for (const GameTableData::FClassicIconEntry& Icon : GameTableData::ClassicIcons[static_cast<std::size_t>(Release)])
			{
				Made.Icons.push_back({Icon.Animation, static_cast<float>(Icon.Width)});
			}
			Made.Tables.Palette = Made.Palette;
			Made.Tables.Sizes = GameTableData::ClassicLetterSizes;
			Made.Tables.Tempos = Made.Tempos;
			Made.Tables.Pop = Made.Pop;
			Made.Tables.Icons = Made.Icons;
			return Made;
		}

		FShiftJisTable MakeShiftJis()
		{
			FShiftJisTable Table;
			for (std::size_t Index = 0; Index < std::size(GameTableData::ShiftJisLeads); ++Index)
			{
				const uint16* const Characters = GameTableData::ShiftJisCharacters[Index];
				Table.TrailsOf[GameTableData::ShiftJisLeads[Index]].assign(Characters, Characters + 256);
			}
			return Table;
		}
	}

	std::array<uint16, 18> RepointedPunctuation()
	{
		std::array<uint16, PunctuationAliases.size()> Characters{};
		std::ranges::transform(PunctuationAliases, Characters.begin(), [](const std::array<uint16, 2>& Alias) { return Alias[0]; });
		return Characters;
	}

	void RepointPunctuation(std::array<FGameFontTables, 3>& Fonts)
	{
		for (std::size_t Font = 0; Font < FontCount; ++Font)
		{
			if (Font != static_cast<std::size_t>(EGameFont::C))
			{
				AliasPunctuation(Fonts[Font].Layout);
			}
			AliasPunctuation(Fonts[Font].Drawing);
		}
	}

	const FGlyphTable& SkillFontTable()
	{
		static const FGlyphTable Table = MakeTable(GameTableData::SkillFont);
		return Table;
	}

	const FGameFontTables& GameFontTables(EReleaseId Release, EGameFont Font)
	{
		static const std::array<FReleaseFonts, KnownCount> Fonts = MakeFonts();
		return Fonts[KnownPlace(Release)][static_cast<std::size_t>(Font)];
	}

	std::span<const float> GameQuarterSine()
	{
		static const std::vector<float> Quarter = MakeQuarterSine();
		return Quarter;
	}

	const FShiftJisTable& GameShiftJisTable()
	{
		static const FShiftJisTable Table = MakeShiftJis();
		return Table;
	}

	const FClassicTextTables& GameClassicTextTables(EReleaseId Release)
	{
		static const std::array<FClassicTables, KnownCount> Tables = {
			MakeClassicTables(EReleaseId::PlayStation3America), MakeClassicTables(EReleaseId::PlayStation4Europe)};
		return Tables[KnownPlace(Release)].Tables;
	}

	std::shared_ptr<const FLettering::FHeld> FLettering::Hold(FTables Read)
	{
		const auto Made = std::make_shared<FHeld>();
		Made->Read = std::move(Read);
		Made->Classic = GameClassicTextTables(EReleaseId::PlayStation4Europe);
		Made->Classic.Icons = Made->Read.Icons;
		return Made;
	}

	FLettering::FLettering(EReleaseId Release)
	{
		const auto Known = [](EReleaseId Of)
		{
			FTables Made;
			for (std::size_t Font = 0; Font < FontCount; ++Font) { Made.Fonts[Font] = GameFontTables(Of, static_cast<EGameFont>(Font)); }
			Made.Names = SkillFontTable();
			const std::span<const FClassicIcon> Icons = GameClassicTextTables(Of).Icons;
			Made.Icons.assign(Icons.begin(), Icons.end());
			return Hold(std::move(Made));
		};
		static const std::array<std::shared_ptr<const FHeld>, KnownCount> All{Known(EReleaseId::PlayStation3America), Known(EReleaseId::PlayStation4Europe)};
		Held = All[KnownPlace(Release)];
	}

	FLettering::FLettering(EReleaseId Release, FTables Read) : Held(Hold(std::move(Read))),
		Stance(Release == EReleaseId::PlayStation4Japan ? EStance::Japanese : Release == EReleaseId::PlayStation4HongKong ? EStance::Chinese : EStance::Western) {}

	std::string_view FLettering::PortLine(ELanguage Language, int32 Line) const
	{
		const std::string_view Words = PortLineIn(Language, Line);
		if (Language != ELanguage::Chinese) { return Words; }
		const std::string Text(Words);
		for (int32 Position = 0; static_cast<std::size_t>(Position) < Text.size(); ++Position)
		{
			const uint16 Character = TextDecoding::DecodeCharacter(Text, Position, ETextDecoding::Utf8, nullptr);
			if (Character <= ' ') { continue; }
			for (const EGameFont Which : {EGameFont::A, EGameFont::B})
			{
				const FGlyph* const Letter = Font(Which).Drawing.Find(Character);
				if (Letter == nullptr || Letter->Cell == 0) { return PortLineIn(ELanguage::English, Line); }
			}
		}
		return Words;
	}
}
