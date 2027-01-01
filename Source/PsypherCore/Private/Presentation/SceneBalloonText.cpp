#include "Presentation/SceneBalloon.h"

#include "Presentation/Data/BalloonInkData.h"
#include "Presentation/DisplayList.h"
#include "Presentation/TextDraw.h"

namespace Psypher::Presentation
{
	void FSceneBalloon::QueueText(FDisplayList& List, std::array<float, 2> BoxOrigin, uint8 Theme,
		const FSceneBalloonStyle& Style, std::optional<uint32> FontPicture, Simulation::EMultiplyAdd Arithmetic)
	{
		RevealFinished = Text.RevealEnd <= Text.RevealClock;
		if (Text.Quads.empty()) { return; }
		std::vector<FTextGlyph> Glyphs;
		Glyphs.reserve(Text.Quads.size());
		for (const auto& Quad : Text.Quads)
		{
			Glyphs.push_back(RevealedGlyph(Quad, Text.RevealClock, {Text.LineWidths[static_cast<uint16>(Quad.Line)] * -0.5f, 0.0f}));
		}
		const int32 Selected = Style.ThemeOverride > 0 ? Style.ThemeOverride : Theme;
		const auto& Ink = BalloonInkData::Themes[Selected >= 0 && static_cast<std::size_t>(Selected) < std::size(BalloonInkData::Themes) ? Selected : 1];
		const auto Kind = Flags & 0xf00;
		FTextDrawItem Item;
		Item.Glyphs = Glyphs;
		Item.Picture = FontPicture;
		Item.World.Rows[0][0] = Item.World.Rows[1][1] = Scale;
		Item.World.Rows[3][0] = Simulation::MultiplyAdd(Text.Width * Scale, 0.5f, BoxOrigin[0], Arithmetic);
		Item.World.Rows[3][1] = BoxOrigin[1] + Style.TextOffsetY;
		if (Kind != 0) { Item.Colour = Kind == 0x200 ? Ink.AlternateLetter : Ink.Letter; }
		if (Flags & 0x80) { Item.Colour[3] = Opacity; }
		const int32 Layer = Flags & 4 ? 3 : 2;
		if (Kind != 0 && !(Flags & 0x40))
		{
			auto Shadow = Item;
			Shadow.World.Rows[3][0] += Ink.Offset[0];
			Shadow.World.Rows[3][1] += Ink.Offset[1];
			Shadow.Colour = Kind == 0x200 ? Ink.AlternateShadow : Ink.Shadow;
			Shadow.Colour[3] = static_cast<uint8>(Item.Colour[3] * Shadow.Colour[3] / 255);
			List.Queue(Style.TextView, Layer, 0, Shadow);
		}
		List.Queue(Style.TextView, Layer, 0, Item);
	}
}
