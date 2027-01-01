#include "Presentation/Classic/ClassicNarration.h"

#include "Presentation/Classic/ClassicShow.h"
#include "Presentation/Interface/Widget.h"
#include "Presentation/TextDraw.h"

namespace Psypher::Presentation
{
	namespace
	{
		constexpr float LetterScale = 0.65f;
		constexpr std::string_view Between = "\n\n       \n";
	}

	FClassicNarration::FClassicNarration(const FLettering& InLetters, ELanguage Language, uint32 FontPicture)
		: Letters(InLetters)
		, Font(FontPicture)
		, Pace(Language == ELanguage::English ? 0.4f : 0.52f)
	{
		const FGameFontTables& Tables = Letters.Font(EGameFont::A);
		Settings.Layout = &Tables.Layout;
		Settings.Drawing = &Tables.Drawing;
		Settings.bTrimCells = Letters.TrimsCells();
		Settings.Flags = ETextFlags::Proportional;
		Settings.Decoding = ETextDecoding::Utf8;
		Settings.QuarterSine = GameQuarterSine();
	}

	void FClassicNarration::Tell(std::span<const std::string> Messages)
	{
		std::string Words;
		for (std::size_t Index = 0; Index < Messages.size(); ++Index)
		{
			if (Index != 0) { Words += Between; }
			// A message begins with the pace it would have in a balloon.
			const std::string_view Message = Messages[Index];
			const std::size_t PaceEnd = Message.find(')');
			Words += PaceEnd == std::string_view::npos ? Message : Message.substr(PaceEnd + 1);
		}
		Text = LayOutText(Words, Settings);
		Clock = 0.0f;
	}

	void FClassicNarration::Draw(FDisplayList& List) const
	{
		DrawClassicFade(List, ClassicViews::Narration, {0, 0, 0, 255});
		std::vector<FTextGlyph> Glyphs;
		Glyphs.reserve(Text.Quads.size());
		for (const FGlyphQuad& Quad : Text.Quads)
		{
			Glyphs.push_back(RevealedGlyph(Quad, Clock, {Text.LineWidths[static_cast<std::size_t>(Quad.Line)] * -0.5f, Text.Height * -0.5f}));
			Glyphs.back().Flags = 0;
		}
		FTextDrawItem Item;
		Item.World = WidgetMatrix({}, {LetterScale, LetterScale}, 0.0f);
		Item.Glyphs = Glyphs;
		Item.Picture = Font;
		List.Queue(ClassicViews::Narration, 0, 0, Item);
	}
}
