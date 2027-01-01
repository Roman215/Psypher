#pragma once

#include "Presentation/Interface/TextWidget.h"
#include "Text/GameTables.h"

#include <algorithm>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace Psypher::Tests
{
	/** The interface's letters without its pictures. */
	struct FInterfaceLetters
	{
		std::vector<std::string> Lines;
		Presentation::FInterfaceArtwork Artwork;

		explicit FInterfaceLetters(EReleaseId Release = EReleaseId::PlayStation4Europe, std::vector<std::string> InLines = {})
			: Lines(std::move(InLines))
		{
			for (std::size_t Font = 0; Font < Artwork.Fonts.size(); ++Font)
			{
				Artwork.Fonts[Font] = {&GameFontTables(Release, static_cast<EGameFont>(Font)), 0u};
			}
			Artwork.Letters = Release;
			Artwork.Lines = Lines;
		}
	};

	/** The texts a frame draws in a view, in their order. */
	inline std::vector<Presentation::FTextDrawItem> TextsOf(const Presentation::FDisplayFrame& Frame, int32 View)
	{
		std::vector<Presentation::FTextDrawItem> Found;
		for (const Presentation::FDisplayItem& Item : Frame.Views()[static_cast<std::size_t>(View)].Items)
		{
			if (const auto* Text = std::get_if<Presentation::FTextDrawItem>(&Item))
			{
				Found.push_back(*Text);
			}
		}
		return Found;
	}

	/** How many of the texts a frame draws in a view say Words, told by the letters' places on the font's page. */
	inline std::size_t CountTexts(const Presentation::FDisplayFrame& Frame, int32 View, std::string_view Words, EGameFont Font,
		EReleaseId Release)
	{
		const FInterfaceLetters Letters(Release);
		Presentation::FTextWidget Written(Letters.Artwork, Font);
		Written.View = View;
		Written.SetText(Words);
		Presentation::FDisplayList List;
		Written.Draw(List);
		const Presentation::FDisplayFrame Own = List.FinishFrame();
		const std::span<const Presentation::FTextGlyph> Wanted = TextsOf(Own, View).front().Glyphs;
		const std::vector<Presentation::FTextDrawItem> Texts = TextsOf(Frame, View);
		return static_cast<std::size_t>(std::ranges::count_if(Texts, [Wanted](const Presentation::FTextDrawItem& Text)
		{
			return std::ranges::equal(Text.Glyphs, Wanted, [](const auto& Left, const auto& Right)
			{
				return Left.Page == Right.Page && Left.Texels == Right.Texels;
			});
		}));
	}
}
