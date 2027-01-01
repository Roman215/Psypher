#include "Presentation/Interface/TitleView.h"

#include "Presentation/Interface/PortMark.h"
#include "Presentation/Interface/TitleWords.h"
#include "Text/PortLines.h"

#include <algorithm>
#include <cstddef>
#include <utility>

namespace Psypher::Presentation
{
	namespace
	{
		constexpr int32 View = 0x3D;
		/** The track of the standing picture that the game hides. */
		constexpr int32 HiddenWhileStanding = 0x1E;

		/** The game's own menu of five, from the top. */
		namespace Place
		{
			constexpr int32 New = 0, Cleared = 1, Load = 2, Install = 3, Classic = 4, Count = 5;
		}
		/** What each is among the title's animations. */
		constexpr std::array<int32, Place::Count> ItemOf{0, 4, 1, 2, 3};
		/** An item's track is its place, but that the cleared one's follows the loading's while it is chosen. */
		int32 TrackOf(int32 Of, int32 Chosen)
		{
			return Chosen == Place::Cleared && Of == Place::Cleared ? Place::Load
				: Chosen == Place::Cleared && Of == Place::Load ? Place::Cleared : Of;
		}

		/** Whose place in the game's menu an item takes. */
		int32 PlaceOf(ETitleItem Item)
		{
			switch (Item)
			{
			case ETitleItem::Continue:
			case ETitleItem::NewGame: return Place::New;
			case ETitleItem::NewFromCleared: return Place::Cleared;
			case ETitleItem::Load: return Place::Load;
			case ETitleItem::Options: return Place::Install;
			default: return Place::Classic;
			}
		}

		int32 AnimationOf(int32 Chosen, bool bTaken)
		{
			return FTitleScreen::FirstItem + ItemOf[static_cast<std::size_t>(Chosen)] * FTitleScreen::OfEachItem
				+ (bTaken ? FTitleScreen::Taken : FTitleScreen::Resting) * FTitleScreen::OfEachStage + FTitleScreen::WithAll;
		}

		/** An item's parts: four halves of its bar, in the English sheet a glow too, its word, and two lines. */
		constexpr uint16 BarParts = 4, GlowParts = 1, FromWord = 3;
		bool IsItem(const FSpriteFrame& Frame) { return Frame.Parts == BarParts + FromWord || Frame.Parts == BarParts + GlowParts + FromWord; }

		/** The words' letters by those of the font: how much narrower and lower, and how far under its cell's middle a
		 * capital's own middle is. */
		constexpr float LetterAcross = 0.587f, LetterDown = 0.66f, CapitalMiddle = 10.5f;

		/** A colour of the violet bar turned to red. */
		FSpriteColour Reddened(FSpriteColour Colour)
		{
			return {Colour.B, static_cast<uint8>(Colour.G * 3 / 4), static_cast<uint8>(Colour.G * 3 / 4), Colour.A};
		}

		/** A colour of the first bar turned to gold. */
		FSpriteColour Goldened(FSpriteColour Colour)
		{
			const uint8 Most = std::max({Colour.R, Colour.G, Colour.B});
			return {Most, static_cast<uint8>(Most * 3 / 4), static_cast<uint8>(Most / 4), Colour.A};
		}
	}

	float TitleRowMiddle(int32 InRows, int32 Row, int32 Chosen)
	{
		constexpr float Last = 179.0f, Apart = 21.0f, Span = 103.0f;
		const float First = Last - Span - Apart * static_cast<float>(InRows - Place::Count);
		if (Chosen < Row)
		{
			return Last - Apart * static_cast<float>(InRows - 1 - Row);
		}
		// The rows part about the one chosen, which stands midway; less so at either end.
		const float FromTop = First + Apart * static_cast<float>(Row);
		if (Row < Chosen)
		{
			return FromTop;
		}
		constexpr float AtTop = 5.5f, AtFoot = 4.5f, Between = 9.5f;
		return Row == 0 ? First + AtTop : Row == InRows - 1 ? Last - AtFoot : FromTop + Between;
	}

	FTitleView::FTitleView(const FSpriteSheet& Sheet, const FGlyphTable& Font, uint32 Letters, ELanguage Language)
		: Bars(*Sheet.Sprites), Words(*Sheet.Sprites), Picture(Root.Carry<FSpriteWidget>(Sheet, -1)),
		Logo(Root.Carry<FSpriteWidget>(Sheet, -1)), Rows([&]
		{
			// The menu sounds once for all its rows, which its screen sees to.
			const FSpriteSheet Own{Sheet.Sprites, Sheet.Picture}, Dressed{&Bars, Sheet.Picture}, Written{&Words, Letters};
			std::array<FRow, 7> Made;
			for (std::size_t Item = 0; Item < Made.size(); ++Item)
			{
				const ETitleItem Which = static_cast<ETitleItem>(Item);
				const bool bDressed = Which == ETitleItem::Continue || Which == ETitleItem::Options || Which == ETitleItem::Exit;
				FRow& Row = Made[Item];
				Row.Place = &Root.Carry<FWidget>();
				Row.Bar = &Row.Place->Carry<FSpriteWidget>(bDressed ? Dressed : Own, -1);
				Row.Word = bDressed ? &Row.Place->Carry<FSpriteWidget>(Written, -1) : nullptr;
			}
			return Made;
		}()), Rest(FSpriteSheet{Sheet.Sprites, Sheet.Picture}, -1)
	{
		Root.View = Rest.View = View;
		Dress(Font, Place::New, PortLineIn(Language, PortLine::TitleContinue), Goldened);
		Dress(Font, Place::Install, PortLineIn(Language, PortLine::TitleOptions));
		Dress(Font, Place::Classic, PortLineIn(Language, PortLine::TitleExit), Reddened);
	}

	std::vector<std::size_t> FTitleView::FramesOf(int32 Of) const
	{
		std::vector<std::size_t> Found;
		for (int32 Chosen = 0; Chosen < Place::Count; ++Chosen)
		{
			for (const bool bTaken : {false, true})
			{
				const std::size_t Number = static_cast<std::size_t>(AnimationOf(Chosen, bTaken));
				if (Bars.Animations.size() <= Number)
				{
					continue;
				}
				const FSpriteAnimation& Animation = Bars.Animations[Number];
				const int32 Track = TrackOf(Of, Chosen);
				if (Animation.Tracks <= Track)
				{
					continue;
				}
				const FSpriteSequence& Sequence = Bars.Sequences[static_cast<std::size_t>(Animation.FirstSequence + Track)];
				for (std::size_t Key = Sequence.FirstKey; Key < static_cast<std::size_t>(Sequence.FirstKey + Sequence.Keys); ++Key)
				{
					const std::size_t Frame = Bars.Keys[Key].Frame;
					if (IsItem(Bars.Frames[Frame]) && std::ranges::find(Found, Frame) == Found.end())
					{
						Found.push_back(Frame);
					}
				}
			}
		}
		return Found;
	}

	void FTitleView::Dress(const FGlyphTable& Font, int32 Of, std::string_view Word, FSpriteColour (*Recolour)(FSpriteColour))
	{
		const FTitleLetters Letters{Font, LetterAcross, LetterDown, CapitalMiddle};
		for (const std::size_t Frame : FramesOf(Of))
		{
			const std::size_t First = Bars.Frames[Frame].FirstPart, WordPart = First + Bars.Frames[Frame].Parts - FromWord;
			FSpritePart& Written = Bars.Parts[WordPart];
			Written.Flags |= SpritePartFlags::Hidden;
			for (std::size_t Part = First; Recolour != nullptr && Part < WordPart; ++Part)
			{
				FSpriteColourFan Fan = Bars.ColourFans[Bars.Parts[Part].Colours];
				std::ranges::transform(Fan, Fan.begin(), Recolour);
				Bars.Parts[Part].Colours = static_cast<uint16>(Bars.ColourFans.size());
				Bars.ColourFans.push_back(Fan);
			}

			// The letters take the word's place.
			const FSpritePart Model = Words.Parts[WordPart];
			const FSpritePointFan& Corners = Words.PositionFans[Model.Positions];
			const auto [Left, Right] = std::ranges::minmax(Corners, {}, &FSpritePoint::X);
			const auto [Top, Foot] = std::ranges::minmax(Corners, {}, &FSpritePoint::Y);
			Words.Frames[Frame].FirstPart = static_cast<uint32>(Words.Parts.size());
			Words.Frames[Frame].Parts = static_cast<uint16>(Word.size());
			Letters.Write(Words, Model, Word, {(Left.X + Right.X) * 0.5f, (Top.Y + Foot.Y) * 0.5f});
		}
	}

	void FTitleView::Show(FSpriteWidget& Sprite, int32 Animation, int32 Track) const
	{
		Sprite.Restart(Animation);
		Sprite.HideTracks();
		Sprite.ShowTrack(Track);
	}

	void FTitleView::Follow(const FTitleScreen& Screen)
	{
		const int32 Shown = Screen.PanelAnimation();
		if (Picture.Playing() != Shown)
		{
			Picture.Change(Shown);
			if (Shown == FTitleScreen::Stands)
			{
				Picture.ShowTrack(HiddenWhileStanding, false);
			}
		}
		Logo.Change(Screen.LogoPicture());
		if (Screen.Plays() == Played)
		{
			return;
		}
		Played = Screen.Plays();
		// The rows change at once, as the game's do: nothing of the last step's is carried toward them.
		bCut = true;
		const std::vector<ETitleItem>& Items = Screen.Items();
		const int32 Count = static_cast<int32>(Items.size()), Choice = static_cast<int32>(Screen.Choice());
		const int32 Chosen = PlaceOf(Items[Screen.Choice()]);
		for (const FRow& Row : Rows)
		{
			Row.Place->bHidden = true;
		}
		for (int32 Number = 0; Number < Count; ++Number)
		{
			const FRow& Row = Rows[static_cast<std::size_t>(Items[static_cast<std::size_t>(Number)])];
			const int32 Of = PlaceOf(Items[static_cast<std::size_t>(Number)]);
			// Two items share a place: the one not chosen is the game's as another is chosen.
			const int32 In = Number != Choice && Of == Chosen ? Place::Load : Chosen;
			const int32 Animation = AnimationOf(In, Screen.IsTaken());
			Show(*Row.Bar, Animation, TrackOf(Of, In));
			if (Row.Word != nullptr)
			{
				Show(*Row.Word, Animation, TrackOf(Of, In));
			}
			Row.Place->Position[1] = TitleRowMiddle(Count, Number, Choice) - TitleRowMiddle(Place::Count, Of, In);
			Row.Place->bHidden = false;
		}
		// The pages of the options open over the title as the saves do: half the dark.
		Rest.Restart(AnimationOf(Chosen == Place::Install ? Place::Load : Chosen, Screen.IsTaken()));
		for (int32 Track = 0; Track < Place::Count; ++Track)
		{
			Rest.ShowTrack(Track, false);
		}
	}

	void FTitleView::Draw(FDisplayList& List, FPortMark* Mark)
	{
		List.Settings[View].bCut = std::exchange(bCut, false);
		Root.Draw(List);
		if (Mark != nullptr)
		{
			Mark->Draw(List);
		}
		Rest.Draw(List);
	}
}
