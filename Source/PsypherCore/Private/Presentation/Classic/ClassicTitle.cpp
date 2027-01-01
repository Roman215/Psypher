#include "Presentation/Classic/ClassicTitle.h"

#include "Presentation/Interface/PortMark.h"
#include "Simulation/Classic/ClassicPad.h"

#include <algorithm>
#include <array>
#include <string>

namespace Psypher::Presentation
{
	using namespace Simulation;

	namespace
	{
		constexpr std::array<uint8, 4> Black{0, 0, 0, 255}, Clear{0, 0, 0, 0};
		constexpr int32 Clears = 10, DarkensIn = 45, AloneAfter = 720, FirstRepeat = 15, NextRepeat = 4, OpensMenu = 0x147;
		constexpr std::string_view SignPlays = "TITLE", PicturePlays = "TITLE_2", Ground = "BG", MenuComes = "TITLE_START", MenuGoes = "TITLE_END";

		/** Where the middle of the menu's rows is, and how far they are apart. */
		constexpr float MenuMiddle = 130.5f, RowsApart = 21.0f;
		/** The tracks that show the items in a picture of them all. */
		constexpr int32 ItemTracks = 3;

		/** The game's own item an item is played as, and whether it is dressed anew. */
		const FClassicTitleItem& PlayedAs(FClassicTitle::EItem Item)
		{
			using enum FClassicTitle::EItem;
			switch (Item)
			{
			case Load: return ClassicTitleItems::Load;
			case Options: return ClassicTitleItems::Install;
			case Modes:
			case Exit: return ClassicTitleItems::Mode;
			default: return ClassicTitleItems::New;
			}
		}
		bool IsDressed(FClassicTitle::EItem Item)
		{
			using enum FClassicTitle::EItem;
			return Item == Continue || Item == Options || Item == Exit;
		}

		/** An animation played with one of its tracks alone to be seen. */
		void PlayTrack(FSprite& Sprite, std::string_view Animation, int32 Track)
		{
			if (FClassicPen::Change(Sprite, Animation)) { return; }
			for (std::size_t Each = 0; Each < Sprite.Tracks.size(); ++Each) { Sprite.ShowTrack(static_cast<int32>(Each), static_cast<int32>(Each) == Track); }
		}

		bool IsMarked(const FSprite& Sprite) { return (Sprite.Flags & SpriteFlags::Marked) != 0; }

		bool IsTouched(const FClassicPad& Pad)
		{
			using enum EClassicButton;
			return std::ranges::any_of(std::array{Options, TouchPad, Triangle, Cross, Square, Circle}, [&Pad](EClassicButton Button) { return Pad.Pressed(Button); });
		}
	}

	FClassicTitle::FClassicTitle(const FPens& InPens) : Pens(InPens), Picture(InPens.Title.Sprite(SignPlays, View))
	{
		Screen.To(Black, 0);
		Screen.Step(false);
		Screen.To(Clear, Clears);
	}

	void FClassicTitle::Darken()
	{
		Phase = EPhase::Darkens;
		Screen.To(Black, DarkensIn);
	}

	void FClassicTitle::Show(FClassicTitleItem::EStage Stage)
	{
		for (std::size_t Each = 0; Each < Rows.size(); ++Each)
		{
			const FClassicTitleItem& Item = PlayedAs(Items[Each]);
			const std::string Animation = Item.Plays(Stage, Each == Row);
			const int32 Track = Each == Row ? Item.ChosenTrack : Item.RestTrack;
			PlayTrack(Rows[Each].Bar, Animation, Track);
			if (Rows[Each].Word) { PlayTrack(*Rows[Each].Word, Animation, Track); }
		}
		if (FClassicPen::Change(Rest, ClassicTitleItems::New.Plays(Stage, true))) { return; }
		for (int32 Track = 0; Track < ItemTracks; ++Track) { Rest.ShowTrack(Track, false); }
	}

	void FClassicTitle::OpenMenu(bool bGoesOn, EItem StandsOn)
	{
		using enum EItem;
		using enum FClassicTitleItem::EStage;
		Phase = EPhase::Comes;
		bMenu = true;
		Waits = AloneAfter;
		Items = {NewGame, Load, Modes, Options, Exit};
		if (bGoesOn) { Items.insert(Items.begin(), Continue); }
		const auto Found = std::ranges::find(Items, StandsOn);
		Row = Found != Items.end() ? static_cast<std::size_t>(Found - Items.begin()) : 0;
		FClassicPen::Change(Picture, Ground);
		Under = Pens.Title.Sprite(MenuComes, View);
		Rest = Pens.Title.Sprite({}, View);
		Rows.clear();
		const float First = MenuMiddle - RowsApart * 0.5f * static_cast<float>(Items.size() - 1);
		for (std::size_t Each = 0; Each < Items.size(); ++Each)
		{
			const bool bDressed = IsDressed(Items[Each]);
			const float Down = First + RowsApart * static_cast<float>(Each) - PlayedAs(Items[Each]).Down;
			FRow& Made = Rows.emplace_back();
			Made.Bar = (bDressed ? Pens.Dressed : Pens.Items).Sprite({}, View);
			Made.Bar.Matrix.Rows[3][1] = Down;
			if (!bDressed) { continue; }
			Made.Word = Pens.Written.Sprite({}, View);
			Made.Word->Matrix.Rows[3][1] = Down;
		}
		Show(Comes);
	}

	FClassicTitle::FHeard FClassicTitle::Step(const FClassicPad& Pad, bool bMusicPlays, bool bGoesOn)
	{
		Screen.Step(false);
		if (bMenu && Phase != EPhase::Taken && Phase != EPhase::Darkens && Phase != EPhase::Dark)
		{
			Waits = std::max(Waits - 1, 0);
			if (Waits == 0 && !bMusicPlays) { Darken(); }
		}
		switch (Phase)
		{
		case EPhase::Sign:
			if (!IsMarked(Picture) && !IsTouched(Pad)) { return {}; }
			Phase = EPhase::AsksMusic;
			return {.bMusic = true};
		case EPhase::AsksMusic:
			Phase = EPhase::Picture;
			FClassicPen::Change(Picture, PicturePlays);
			[[fallthrough]];
		case EPhase::Picture:
			if (IsMarked(Picture) || !bMusicPlays) { Darken(); }
			else if (IsTouched(Pad))
			{
				OpenMenu(bGoesOn);
				return {.Sound = OpensMenu};
			}
			return {};
		case EPhase::Comes:
			if (!IsMarked(Rest)) { return {}; }
			Phase = EPhase::Chooses;
			[[fallthrough]];
		case EPhase::Chooses:
		{
			const bool bUp = Pad.Repeats(EClassicButton::Up, FirstRepeat, NextRepeat);
			if (bUp || Pad.Repeats(EClassicButton::Down, FirstRepeat, NextRepeat))
			{
				Waits = AloneAfter;
				if (bUp ? 0 < Row : Row + 1 < Items.size()) { Row = bUp ? Row - 1 : Row + 1; }
				Show(FClassicTitleItem::EStage::Stands);
				return {.Sound = ClassicSounds::Move};
			}
			if (!Pad.Pressed(EClassicButton::Take) && !Pad.Pressed(EClassicButton::Options))
			{
				Show(FClassicTitleItem::EStage::Stands);
				return {};
			}
			Waits = AloneAfter;
			Phase = EPhase::Goes;
			Show(FClassicTitleItem::EStage::Taken);
			FClassicPen::Change(Under, MenuGoes);
			return {.Sound = ClassicSounds::Take};
		}
		case EPhase::Goes:
			if (IsMarked(Under)) { Phase = EPhase::Taken; }
			return {};
		case EPhase::Darkens:
			if (Screen.Over()) { Phase = EPhase::Dark; }
			return {};
		default: return {};
		}
	}

	void FClassicTitle::Draw(FDisplayList& List, FPortMark* Mark)
	{
		if (Phase == EPhase::Taken) { return; }
		Pens.Title.Draw(List, Picture);
		if (bMenu)
		{
			Pens.Title.Draw(List, Under);
			const auto DrawRow = [&](std::size_t Each)
			{
				(IsDressed(Items[Each]) ? Pens.Dressed : Pens.Items).Draw(List, Rows[Each].Bar);
				if (Rows[Each].Word) { Pens.Written.Draw(List, *Rows[Each].Word); }
			};
			// The one chosen glows over those beside it.
			for (std::size_t Each = 0; Each < Rows.size(); ++Each)
			{
				if (Each != Row) { DrawRow(Each); }
			}
			DrawRow(Row);
			if (Mark != nullptr) { Mark->Draw(List); }
			Pens.Title.Draw(List, Rest);
		}
		DrawClassicFade(List, ClassicViews::OverAll, Screen.Colour());
	}
}
