#pragma once

#include "Foundation/Types.h"
#include "Games/GameId.h"
#include "Text/ClassicText.h"
#include "Text/GlyphTable.h"
#include "Text/TextLayout.h"

#include <array>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

namespace Psypher
{
	/** The game's three fonts, each an atlas picture of the shared archive (HD_font_a, _b and _c). */
	enum class EGameFont : uint8
	{
		A,
		B,
		C,
	};

	/** A font's two glyph tables: the one whose metrics place the letters, the one whose grid finds them in the atlas. */
	struct FGameFontTables
	{
		FGlyphTable Layout;
		FGlyphTable Drawing;
	};

	/**
	 * What a release's text is drawn with, held by all that draw it: its three fonts, the font of names, the inline icons of Classic's
	 * lettering, and how its first language has the letters stand.
	 */
	class FLettering
	{
	public:
		/** What of it is in a release's program. */
		struct FTables
		{
			std::array<FGameFontTables, 3> Fonts;
			FGlyphTable Names;
			std::vector<FClassicIcon> Icons;
		};

		/** Whether the port knows a release's tables itself. */
		static bool Carries(EReleaseId Release) { return Release == EReleaseId::PlayStation3America || Release == EReleaseId::PlayStation4Europe; }
		/** A release's, of those the port knows itself (those of the PS4's European one for another). */
		PSYPHERCORE_API FLettering(EReleaseId Release = EReleaseId::PlayStation4Europe);
		/** Those read from a release's program. */
		PSYPHERCORE_API FLettering(EReleaseId Release, FTables Read);

		const FGameFontTables& Font(EGameFont Which) const { return Held->Read.Fonts[static_cast<std::size_t>(Which)]; }
		/** The skills screen's font of names. */
		const FGlyphTable& Names() const { return Held->Read.Names; }
		/** Classic's lettering, its icons the release's own. */
		const FClassicTextTables& Classic() const { return Held->Classic; }
		/** Every letter of the worded fonts, and of Classic's lettering, is drawn so much narrower; the figures' never are. */
		float Width(EGameFont Which = EGameFont::A) const
		{
			return Which == EGameFont::C || Stance == EStance::Japanese ? 1.0f : Stance == EStance::Chinese ? 0.8f : 0.9f;
		}
		/** Classic's lettering stands so many units lower. */
		float Lower() const { return Stance == EStance::Chinese ? 1.0f : 0.0f; }
		/** A letter is cut from its cell two texels short of the far corner. */
		bool TrimsCells() const { return Stance != EStance::Japanese; }

		/** One of the port's own lines in a language, or in English where these fonts have not got all its letters: nobody has compared
		 * the Chinese ones with the game's yet. */
		PSYPHERCORE_API std::string_view PortLine(ELanguage Language, int32 Line) const;

	private:
		struct FHeld
		{
			FTables Read;
			FClassicTextTables Classic;
		};
		static std::shared_ptr<const FHeld> Hold(FTables Read);
		enum class EStance : uint8 { Western, Japanese, Chinese };

		std::shared_ptr<const FHeld> Held;
		EStance Stance = EStance::Western;
	};

	/**
	 * A font's glyph tables as a release's program has them once started, each release's matching its own atlases.
	 * The PS4's start-up gives 18 punctuation characters (the full-width forms, the curly quotes, the double angle
	 * brackets and the no-break space) the glyphs of their ASCII counterparts in every table but font C's layout table,
	 * which keeps their own wider metrics.
	 */
	PSYPHERCORE_API const FGameFontTables& GameFontTables(EReleaseId Release, EGameFont Font);

	/** The characters the western releases re-point, and the fonts' tables with it done. */
	PSYPHERCORE_API std::array<uint16, 18> RepointedPunctuation();
	PSYPHERCORE_API void RepointPunctuation(std::array<FGameFontTables, 3>& Fonts);

	/** The skills screen's font of names (its own picture, two pages of its grid); the same in both releases. */
	PSYPHERCORE_API const FGlyphTable& SkillFontTable();

	/** The quarter sine wave the game looks its angles up in, QuarterSineSize values; the same in both releases. */
	PSYPHERCORE_API std::span<const float> GameQuarterSine();

	/** The Shift-JIS table the game decodes with; the same in both releases. */
	PSYPHERCORE_API const FShiftJisTable& GameShiftJisTable();

	/** The Classic lettering's tables as a release's program has them: the same but for its inline icons, each
	 * release's own (its interface sprite's animations, and one icon's width). */
	PSYPHERCORE_API const FClassicTextTables& GameClassicTextTables(EReleaseId Release);
}
