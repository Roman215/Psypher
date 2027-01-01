#include "Presentation/Interface/TextWidget.h"

#include "Presentation/SpriteSubmission.h"
#include "Presentation/StageItemPose.h"
#include "Presentation/TextDraw.h"

#include <algorithm>
#include <cmath>

namespace Psypher::Presentation
{
	using namespace Simulation;

	namespace
	{
		constexpr float ShadowOffset = 1.0f;

		/** The colours @c(n) names. */
		constexpr std::array<uint8, 4> Palette[] = {{0x00, 0x00, 0x00, 0xFF}, {0x00, 0x00, 0xFF, 0xFF},
			{0xFF, 0x00, 0x00, 0xFF}, {0xFF, 0x00, 0xFF, 0xFF}, {0x00, 0xFF, 0x00, 0xFF}, {0x00, 0xFF, 0xFF, 0xFF},
			{0xFF, 0xFF, 0x00, 0xFF}, {0xFF, 0xFF, 0xFF, 0xFF}, {0x80, 0x00, 0x80, 0xFF}, {0x88, 0xFF, 0x88, 0xFF},
			{0xB0, 0xFF, 0xFF, 0xFF}, {0xE0, 0x80, 0xFF, 0xFF}, {0xFF, 0xA0, 0xA0, 0xFF}, {0x80, 0xE0, 0xFF, 0xFF},
			{0xFF, 0xC8, 0x70, 0xFF}, {0xFF, 0xFF, 0x80, 0xFF}, {0xFF, 0x66, 0x66, 0xFF}, {0x66, 0x66, 0xFF, 0xFF}};

		/** How far a letter's line stands from the text's place, of its length. */
		float ShareBefore(ETextAlignment Alignment)
		{
			return Alignment == ETextAlignment::Centre ? -0.5f : Alignment == ETextAlignment::End ? -1.0f : 0.0f;
		}
	}

	void FTextWidget::SetText(std::string_view Text)
	{
		if (Shown != Text && Artwork.Font(Face).Tables != nullptr)
		{
			Shown = Text;
			LayOut();
		}
	}

	void FTextWidget::LayOut()
	{
		LaidOutFor = Artwork.LayoutCount;
		const FInterfaceArtwork::FFont& Font = Artwork.Font(Face);
		FTextSettings Settings;
		Settings.Layout = &Font.Tables->Layout;
		Settings.Drawing = &Font.Tables->Drawing;
		Settings.Flags = ETextFlags::Proportional | ETextFlags::KeepFullStop | ETextFlags::StartRevealed;
		Settings.Decoding = ETextDecoding::Utf8;
		Settings.WidthFactor = Artwork.Letters.Width(Face);
		Settings.bTrimCells = Artwork.Letters.TrimsCells();
		Settings.Style.Spacing = LetterSpace;
		Settings.Style.LineGap = LineGap;
		Settings.Style.Step = LetterStep;
		Settings.QuarterSine = GameQuarterSine();
		Settings.Palette = Palette;
		Settings.Icons = Artwork.Icons.Places(Face);
		std::string Letters = ReplaceWords(Shown, Artwork);
		Layout = LayOutText(Letters, Settings);
		Icons.clear();
		for (const FGlyphQuad& Quad : Layout.Quads)
		{
			if ((Quad.Kind & EGlyphQuadKind::Icon) == 0)
			{
				continue;
			}
			const FTextIcons::FIcon& Icon = Artwork.Icons.All()[Quad.Icon];
			FSprite& Sprite = Icons.emplace_back();
			Sprite.Set = Icon.Sheet.Sprites;
			Sprite.Flags |= SpriteFlags::Playing;
			Sprite.SetAnimation(Icon.Animation, 0.0f, nullptr);
			if (0 <= Icon.Grade)
			{
				ApplyItemGrade(Sprite, Icon.Grade);
			}
		}
	}

	void FTextWidget::SetSize(float Height)
	{
		if (const FGameFontTables* Tables = Artwork.Font(Face).Tables)
		{
			// A cell's letter is what its padding and its edges leave.
			SetScale(Height / static_cast<float>(Tables->Layout.CellHeight - 2 - 2 * Tables->Layout.PadDown));
		}
	}

	void FTextWidget::SetLetters(float Width, float Height)
	{
		SetSize(Height);
		if (const FGameFontTables* Tables = Artwork.Font(Face).Tables)
		{
			Scale[0] = Width / static_cast<float>(Tables->Layout.CellWidth - 2 - 2 * Tables->Layout.PadAcross);
		}
	}

	std::array<float, 2> FTextWidget::LineStart(int32 Line) const
	{
		return {Layout.LineWidths[static_cast<std::size_t>(Line)] * ShareBefore(Across), Layout.Height * ShareBefore(Down)};
	}

	bool FTextWidget::CutTo(FTextGlyph& Glyph, const std::array<float, 4>& Box)
	{
		// Along each axis a letter's place in its page goes with its corners.
		const auto Was = Glyph.Corners;
		for (const std::size_t Axis : {0u, 1u})
		{
			const std::size_t First = 0, Last = 2;
			const float Long = Was[Last][Axis] - Was[First][Axis];
			const float Texels = Glyph.Texels[Last][Axis] - Glyph.Texels[First][Axis];
			if (Long <= 0.0f || Box[Axis + 2] <= Was[First][Axis] || Was[Last][Axis] <= Box[Axis])
			{
				return false;
			}
			for (std::size_t Corner = 0; Corner < Glyph.Corners.size(); ++Corner)
			{
				const float Held = std::clamp(Was[Corner][Axis], Box[Axis], Box[Axis + 2]);
				Glyph.Texels[Corner][Axis] += (Held - Was[Corner][Axis]) / Long * Texels;
				Glyph.Corners[Corner][Axis] = Held;
			}
		}
		return true;
	}

	void FTextWidget::DrawIcons(FDisplayList& List, const FPlaced& At)
	{
		const std::span<const FTextIcon> Places = Artwork.Icons.Places(Face);
		for (const FGlyphQuad& Quad : Layout.Quads)
		{
			if ((Quad.Kind & EGlyphQuadKind::Icon) == 0)
			{
				continue;
			}
			const FTextIcon& Place = Places[Quad.Icon];
			const std::array<float, 2> Start = LineStart(Quad.Line);
			FSprite& Sprite = Icons[Quad.IconSlot];
			Sprite.Matrix = Multiply(WidgetMatrix({Start[0] + Place.X + Quad.PenX, Start[1] + Place.Y + Quad.PenY},
				{Quad.ScaleX * Place.Scale, Quad.ScaleY * Place.Scale}, 0.0f), At.World);
			const uint8 Alpha = RevealClock < 0.0f || RevealedGlyph(Quad, RevealClock, {}).Colour[3] != 0 ? At.Colour[3] : 0;
			Sprite.Colours[0] = {255, 255, 255, Alpha};
			Sprite.DisplayList = static_cast<int16>(At.View);
			Sprite.Priority = At.Layer;
			Sprite.Pose();
			QueueSpriteDraws(List, Sprite, {}, Artwork.Icons.All()[Quad.Icon].Sheet.Picture);
		}
	}

	void FTextWidget::DrawOwn(FDisplayList& List, const FPlaced& At)
	{
		if (Layout.Quads.empty())
		{
			return;
		}
		FPlaced Fitted = At;
		// Its width on the view, held within the most it may have.
		const float Scaled = std::hypot(At.World.Rows[0][0], At.World.Rows[0][1]) * Layout.Width;
		if (MostWidth != 0.0f && MostWidth < Scaled)
		{
			Fitted.World = Multiply(WidgetMatrix({}, {MostWidth / Scaled, 1.0f}, 0.0f), At.World);
		}
		DrawIcons(List, Fitted);
		std::vector<FTextGlyph> Glyphs;
		Glyphs.reserve(Layout.Quads.size());
		for (const FGlyphQuad& Quad : Layout.Quads)
		{
			if ((Quad.Kind & EGlyphQuadKind::Icon) != 0)
			{
				continue;
			}
			const std::array<float, 2> Start = LineStart(Quad.Line);
			if (0.0f <= RevealClock)
			{
				FTextGlyph& Glyph = Glyphs.emplace_back(RevealedGlyph(Quad, RevealClock, Start));
				Glyph.Flags = 0;
				continue;
			}
			FTextGlyph& Glyph = Glyphs.emplace_back();
			for (std::size_t Corner = 0; Corner < Glyph.Corners.size(); ++Corner)
			{
				Glyph.Corners[Corner] = {Quad.Corners[2 * Corner] + Start[0], Quad.Corners[2 * Corner + 1] + Start[1]};
				Glyph.Texels[Corner] = {Quad.TexCoords[2 * Corner], Quad.TexCoords[2 * Corner + 1]};
			}
			Glyph.Colour = Quad.Colour;
			Glyph.Page = Quad.Page;
		}
		if (Cut)
		{
			std::erase_if(Glyphs, [this](FTextGlyph& Glyph) { return !CutTo(Glyph, *Cut); });
		}
		FTextDrawItem Item;
		Item.World = Fitted.World;
		Item.Colour = Fitted.Colour;
		Item.Blend = Blend;
		Item.Glyphs = Glyphs;
		Item.Picture = Artwork.Font(Face).Picture;
		if (bShadow)
		{
			FTextDrawItem Shadow = Item;
			Shadow.World.Rows[3][0] += ShadowOffset;
			Shadow.World.Rows[3][1] += ShadowOffset;
			Shadow.Colour = {0, 0, 0, Item.Colour[3]};
			List.Queue(static_cast<uint32>(At.View), At.Layer, 0, Shadow);
		}
		List.Queue(static_cast<uint32>(At.View), At.Layer, 0, Item);
	}

	void FTextWidget::StepOwn()
	{
		if (LaidOutFor != Artwork.LayoutCount && !Shown.empty())
		{
			LayOut();
		}
		for (FSprite& Icon : Icons)
		{
			Icon.Step(nullptr);
		}
	}
}
