#include "Presentation/Interface/TitleWords.h"

#include <algorithm>
#include <cstddef>

namespace Psypher::Presentation
{
	float FTitleLetters::WidthOf(std::string_view Word) const
	{
		float Wide = 0.0f;
		for (const char Letter : Word) { Wide += static_cast<float>(Font.Find(static_cast<uint8>(Letter))->Width) * Across; }
		return Wide;
	}

	void FTitleLetters::Write(FSpriteAnimationSet& Into, FSpritePart Like, std::string_view Word, const std::array<float, 2>& Middle) const
	{
		const FSpritePointFan Corners = Into.PositionFans[Like.Positions];
		const auto [Left, Right] = std::ranges::minmax(Corners, {}, &FSpritePoint::X);
		const auto [Top, Foot] = std::ranges::minmax(Corners, {}, &FSpritePoint::Y);
		float Pen = Middle[0] - WidthOf(Word) * 0.5f;
		for (const char Letter : Word)
		{
			const FGlyph& Glyph = *Font.Find(static_cast<uint8>(Letter));
			const float Width = static_cast<float>(Glyph.Width), Height = static_cast<float>(Font.CellHeight);
			const float U = static_cast<float>(Font.CellWidth * (Glyph.Cell % Font.Columns));
			const float V = static_cast<float>(Glyph.Cell / Font.Columns * Font.CellHeight);
			const float Above = Middle[1] + (static_cast<float>(Glyph.Rise) - CapitalMiddle - Height * 0.5f) * Down;
			FSpritePointFan Places{}, Texels{};
			for (std::size_t Corner = 0; Corner < Corners.size(); ++Corner)
			{
				const float ToRight = (Corners[Corner].X - Left.X) / (Right.X - Left.X);
				const float ToFoot = (Corners[Corner].Y - Top.Y) / (Foot.Y - Top.Y);
				Places[Corner] = {Pen + ToRight * Width * Across, Above + ToFoot * Height * Down};
				Texels[Corner] = {U + ToRight * Width, V + ToFoot * Height};
			}
			FSpritePart Part = Like;
			Part.Texture = 0;
			Part.Positions = static_cast<uint16>(Into.PositionFans.size());
			Part.TextureCoordinates = static_cast<uint16>(Into.TextureFans.size());
			Into.PositionFans.push_back(Places);
			Into.TextureFans.push_back(Texels);
			Into.Parts.push_back(Part);
			Pen += Width * Across;
		}
	}
}
