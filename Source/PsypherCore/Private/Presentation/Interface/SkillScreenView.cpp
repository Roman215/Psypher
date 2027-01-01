#include "Presentation/Interface/SkillScreenView.h"

#include "Presentation/Interface/InterfaceLines.h"
#include "Presentation/ShapeDraw.h"
#include "Presentation/SpriteSubmission.h"
#include "Presentation/ViewDraw.h"
#include "Simulation/Player/Skills.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace Psypher::Presentation
{
	namespace
	{
		using Simulation::FMatrix44;

		/** The lines an item's level is told by: its level of its highest, and mastered. */
		constexpr std::size_t LevelLine = 0x205, MasteredLine = 0x209;
		constexpr int32 WordsOrder = 1;
		constexpr float WordsScale = 1.05f;
		constexpr float NameBelow = 102.0f, LevelBelow = 137.0f;
		/** The words of the item the cursor is on, and of the others. */
		constexpr std::array<uint8, 3> ChosenWords{0xFF, 0xFF, 0xFF}, OtherWords{0x80, 0x80, 0x80};
		/** The light lines' colour, each character's. */
		constexpr std::array<std::array<uint8, 3>, 5> LineColours{{{0x20, 0x55, 0xD0}, {0x2E, 0x83, 0x9B},
			{0x17, 0x6D, 0x1A}, {0x4D, 0x16, 0x66}, {0xB9, 0x22, 0x36}}};
		/** How much brighter a light line is at the farthest zoom than at the nearest. */
		constexpr float LineZoomAlpha = 150.0f;

		FMatrix44 ScaledView(float Scale, float X, float Y)
		{
			FMatrix44 Matrix = FMatrix44::Identity();
			Matrix.Rows[0][0] = Scale;
			Matrix.Rows[1][1] = Scale;
			Matrix.Rows[3][0] = X;
			Matrix.Rows[3][1] = Y;
			return Matrix;
		}

		std::array<uint8, 4> WordsColour(const FSkillItem& Item)
		{
			const std::array<uint8, 3>& Colour = Item.bChosen ? ChosenWords : OtherWords;
			return {Colour[0], Colour[1], Colour[2], static_cast<uint8>(Item.LevelAlpha)};
		}
	}

	FSkillScreenView::FItemWords::FItemWords(const FInterfaceArtwork& Artwork)
		: Name(Artwork, EGameFont::A), Level(Artwork, EGameFont::C)
	{
		for (FTextWidget* Text : {&Name, &Level})
		{
			Text->Across = ETextAlignment::Centre;
			Text->Down = ETextAlignment::Centre;
			Text->SetScale(WordsScale);
			Text->View = FSkillScreen::TreeView;
			Text->Layer = WordsOrder;
		}
		Name.bShadow = true;
	}

	FSkillScreenView::FSkillScreenView(const FInterfaceArtwork& InArtwork, const FSkillScreenArtwork& InArt,
		const FSkillScreen& InScreen, const FRefinedParameters& Parameters, const FRefinedPlayer& Player)
		: Artwork(InArtwork), Art(InArt), Screen(InScreen),
		  Page(InArtwork, InArt.Common, InArt.NameFont, InScreen, Parameters, Player)
	{
		for (const FSkillItem& Item : Screen.Items())
		{
			FItemWords& Made = *Words.emplace_back(std::make_unique<FItemWords>(Artwork));
			if (Item.First != nullptr && static_cast<std::size_t>(Item.First->Name) < Artwork.AbilityLines.size())
			{
				Made.Name.SetText(Artwork.AbilityLines[static_cast<std::size_t>(Item.First->Name)]);
			}
		}
	}

	void FSkillScreenView::Draw(FDisplayList& List)
	{
		if (Screen.Hidden())
		{
			return;
		}
		SetViews(List);
		// As the screen posed them: the cursor, the background, the items, then the page.
		QueueParts(List, Screen.CursorParts());
		QueueParts(List, Screen.BackgroundParts());
		QueueSprite(List, Screen.BackgroundPicture());
		const std::vector<FSkillItem>& Items = Screen.Items();
		for (std::size_t Index = 0; Index < std::min(Items.size(), Words.size()); ++Index)
		{
			QueueItem(List, Items[Index], *Words[Index]);
		}
		Page.Draw(List);
	}

	void FSkillScreenView::SetViews(FDisplayList& List) const
	{
		const float Scale = Screen.ViewScale();
		const std::array<float, 2>& Offset = Screen.ViewOffset();
		SetView(List.Settings[FSkillScreen::TreeView], ScaledView(Scale, Scale * Offset[0], Scale * Offset[1]));
		const std::array<float, 2>& Rates = Screen.ScrollRates();
		const std::array<int16, 2> Backgrounds{FSkillScreen::FarView, FSkillScreen::NearView};
		for (std::size_t Index = 0; Index < Backgrounds.size(); ++Index)
		{
			// A background nearer the tree grows and slides more with it.
			const float Rate = Rates[Index];
			const float Grown = Rate * (Scale - 1.0f) + 1.0f;
			SetView(List.Settings[Backgrounds[Index]],
				ScaledView(Grown, Grown * Rate * Offset[0], Grown * Rate * Offset[1]));
		}
		SetView(List.Settings[FSkillScreen::PageView], FMatrix44::Identity());
	}

	std::optional<uint32> FSkillScreenView::PictureOf(const FScreenSprite& Sprite) const
	{
		const FSpriteAnimationSet* Set = Sprite.Picture().Set;
		if (Set == nullptr)
		{
			return std::nullopt;
		}
		if (Art.Common.Sprites == Set)
		{
			return Art.Common.Picture;
		}
		for (const std::array<FSpriteSheet, 5>* Sheets : {&Art.Skills, &Art.Abilities})
		{
			for (const FSpriteSheet& Sheet : *Sheets)
			{
				if (Sheet.Sprites == Set)
				{
					return Sheet.Picture;
				}
			}
		}
		return std::nullopt;
	}

	void FSkillScreenView::QueueSprite(FDisplayList& List, const FScreenSprite& Sprite) const
	{
		if (!Sprite.Posable())
		{
			return;
		}
		if (const std::optional<uint32> Picture = PictureOf(Sprite))
		{
			QueueSpriteDraws(List, Sprite.Picture(), {}, *Picture);
		}
	}

	void FSkillScreenView::QueueParts(FDisplayList& List, const std::vector<FSkillSprite>& Parts) const
	{
		for (const FSkillSprite& Part : Parts)
		{
			if (0 <= Part.State && !Part.bCulled && Part.Record != nullptr)
			{
				QueueSprite(List, Part.Picture);
			}
		}
	}

	void FSkillScreenView::QueueItem(FDisplayList& List, const FSkillItem& Item, FItemWords& ItsWords) const
	{
		QueueParts(List, Item.Parts);
		for (const FSkillLink& Link : Item.Links)
		{
			if (!Link.bSeen)
			{
				continue;
			}
			QueueLightLine(List, Link);
			for (const FSkillPoint& Point : Link.Points)
			{
				if (!Point.bCulled)
				{
					QueueSprite(List, Point.Picture);
				}
			}
		}
		const float X = Item.Node->X, Y = Item.Node->Y;
		if (Item.bNamed)
		{
			ItsWords.Name.Position = {X, Y + NameBelow};
			ItsWords.Name.Colour.Now = WordsColour(Item);
			ItsWords.Name.Draw(List);
			if (Item.Standing == ESkillStanding::Raisable || Item.Standing == ESkillStanding::Highest)
			{
				QueueSprite(List, Item.Plate);
				if (Item.bMasteredTold)
				{
					ItsWords.Level.SetText(Artwork.Line(MasteredLine));
				}
				else
				{
					const std::array<FLineFilling, 2> Figures{Item.LevelTold, Item.HighestTold};
					ItsWords.Level.SetText(FillLine(Artwork.Line(LevelLine), Figures));
				}
				ItsWords.Level.Position = {X, Y + LevelBelow};
				ItsWords.Level.Colour.Now = WordsColour(Item);
				ItsWords.Level.Draw(List);
			}
		}
		if (Item.Standing == ESkillStanding::Learnable)
		{
			QueueSprite(List, Item.Mark);
		}
		QueueSprite(List, Item.Flash);
		QueueSprite(List, Item.Glow);
	}

	void FSkillScreenView::QueueLightLine(FDisplayList& List, const FSkillLink& Link) const
	{
		const std::vector<FLightLineVertex>& Strip = Link.Strip;
		if (Strip.size() <= 3 || std::abs(Link.Light) < std::numeric_limits<float>::epsilon())
		{
			return;
		}
		// Lit through, the whole strip; else as far as the light has reached, which falls short by a third of the
		// segments before the one it reaches into.
		std::size_t Count = Strip.size() + Strip.size() / 2;
		if (Link.Light < 1.0f)
		{
			if (Link.Reach < 4)
			{
				return;
			}
			Count = static_cast<std::size_t>(Link.Reach) + 2;
		}
		const int32 Character = std::clamp(Screen.TreeCharacter(), 0, static_cast<int32>(LineColours.size()) - 1);
		const std::array<uint8, 3>& Colour = LineColours[static_cast<std::size_t>(Character)];
		const int32 ZoomAlpha = static_cast<int32>((1.0f - Link.ZoomShare) * LineZoomAlpha +
			static_cast<float>(Screen.LineAlpha())) & 0xFF;
		const uint8 Alpha = static_cast<uint8>(static_cast<int32>(static_cast<float>(Link.Alpha) *
			static_cast<float>(ZoomAlpha) / 255.0f));
		// Each segment's four vertices as its two triangles.
		constexpr std::array<std::size_t, 6> Corners{0, 1, 2, 1, 2, 3};
		std::vector<FShapeVertex> Vertices;
		Vertices.reserve(Count);
		for (std::size_t Segment = 0; Vertices.size() < Count && Segment + 3 < Strip.size(); Segment += 4)
		{
			for (std::size_t Corner : Corners)
			{
				if (Vertices.size() == Count)
				{
					break;
				}
				const FLightLineVertex& From = Strip[Segment + Corner];
				Vertices.push_back({{From.X, From.Y, 0.0f}, {Colour[0], Colour[1], Colour[2], Alpha}, {From.U, From.V}});
			}
		}
		FShapeDrawItem Item;
		Item.Kind = static_cast<uint32>(EShapeKind::TriangleStrip);
		Item.Blend = 1;
		Item.Flags = ShapeDrawFlags::Normalized;
		Item.Vertices = Vertices;
		Item.Texture = FTextureReference{Art.LightLine, 0};
		List.Queue(static_cast<uint32>(FSkillScreen::TreeView), 0, 0, Item);
	}
}
