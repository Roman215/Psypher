#include "Presentation/Interface/ListView.h"

#include "Presentation/Interface/TextPanels.h"

namespace Psypher::Presentation
{
	namespace
	{
		constexpr uint32 ListsView = 61;
		/** The values stand so far from their items, and the list's own bar from the middle. */
		constexpr float ValueAcross = 350.0f, SliderAcross = 350.0f;
		/** The list's bar, as high as its rows; a value's bar; the arrows beside a value. */
		constexpr int32 SliderPicture = 0x3A3, ArrowPicture = 0x1D8;
		constexpr float SliderForRow = 0.09f, BarScale = 0.7f, ChoiceScale = 0.6f, ArrowScale = 1.25f, WordsDown = 6.0f;
		/** How far to either side the arrows stand, of words and of a button's, which are held within a width. */
		constexpr float ArrowAcross = 150.0f, ButtonArrowAcross = 180.0f, ButtonWidth = 180.0f;
		/** An arrow that leads nowhere. */
		constexpr uint8 Faint = 0x32;
		constexpr std::array<uint8, 4> Plain{0xFF, 0xFF, 0xFF, 0xFF}, Clashing{0xFF, 0x30, 0x30, 0xFF};

		/** What the balloon says; its body a paper, which lies flat under an opacity of its own (all of it, here); and how old it is
		 * drawn: come up whole. */
		constexpr int32 BalloonLine = 0x279;
		constexpr uint32 FlatPaper = 0x180;
		constexpr int32 GrownAge = 60;
		/** Its words stand so far down from its place, where a conversation's have a parameter. */
		constexpr float BalloonWordsDown = -2.0f;

		namespace Parameter
		{
			/** How far across the list stands (PAUSEMENU.GAMESETTING_LIST_POS_X; KEYCONFIG_LIST_POS_X is the same), and the
			 * balloon's place down from its item and its scale (OPTION_FUKIDASHI_POS_Y, _SCALE). */
			constexpr std::size_t ListX = 0x1886, BalloonDown = 0x188A, BalloonScale = 0x188B;
		}
	}

	FListView::FListView(const FInterfaceArtwork& InArtwork, const FListScreen& Screen, const FRefinedParameters& Parameters,
		int32 ListComesIn)
		: FMenuView(InArtwork, Screen.Rows()), Values(Items.size()), Bar(Root.Carry<FSpriteWidget>(Artwork, SliderPicture)),
		BalloonStyle(FSceneBalloonStyle::Read(Parameters))
	{
		Rows.Position[0] = Parameters.Float(Parameter::ListX);
		if (ListComesIn != 0)
		{
			Rows.Colour.FadeAlphaTo(0, 0);
			Rows.Colour.FadeAlphaTo(0xFF, ListComesIn);
		}
		for (std::size_t Row = 0; Row < Values.size(); ++Row)
		{
			FValue& Value = Values[Row];
			Value.Group = &Items[Row].Group->Carry<FWidget>();
			Value.Group->Position[0] = ValueAcross;
			Value.Bar = &Value.Group->Carry<FSpriteWidget>(Artwork, -1);
			Value.Bar->SetScale(BarScale);
			Value.Choice = &Value.Group->Carry<FWidget>();
			Value.Choice->SetScale(ChoiceScale);
			Value.Words = &Value.Choice->Carry<FTextWidget>(Artwork, EGameFont::A);
			Value.Words->Across = Value.Words->Down = ETextAlignment::Centre;
			Value.Words->Position[1] = WordsDown;
			for (FSpriteWidget*& Arrow : Value.Arrows)
			{
				Arrow = &Value.Choice->Carry<FSpriteWidget>(Artwork, ArrowPicture);
				Arrow->SetScale(ArrowScale);
			}
			Value.Arrows[0]->Mirror(true);
		}
		Bar.Position[0] = SliderAcross;
		Bar.SetScale(static_cast<float>(Screen.Rows()) * SliderForRow);
		Bar.bHidden = true;

		BalloonStyle.Scale = Parameters.Float(Parameter::BalloonScale);
		BalloonStyle.TextOffsetY = BalloonWordsDown;
		BalloonStyle.TextView = BalloonStyle.Shapes.BorderView = BalloonStyle.Shapes.FillView = BalloonStyle.Shapes.SplitView = ListsView;
		FSceneBalloonRequest Request{};
		Request.Flags = FlatPaper;
		// Its outline's own unevenness: nothing of the game's is drawn for it.
		Simulation::FMersenneTwister Random;
		Balloon = OpenSceneBalloon(Request, std::string(Artwork.Line(BalloonLine)), Artwork.Letters, BalloonStyle, 1.0f, Random,
			Simulation::EMultiplyAdd::Rounded);
		Balloon->Text.RevealClock = Balloon->Text.RevealEnd;
	}

	void FListView::Follow(FValue& Told, const FListValue& Value)
	{
		const bool bBar = Value.Shown == FListValue::EShown::Bar, bButton = Value.Shown == FListValue::EShown::Button;
		Told.Bar->bHidden = !bBar;
		Told.Choice->bHidden = bBar;
		Told.Group->Colour.FadeTo(Value.bClashes ? Clashing : Plain, 0);
		if (bBar)
		{
			Told.Bar->Change(Value.Line);
			Told.Bar->StandAt(static_cast<float>(Value.Value) / static_cast<float>(Value.Count - 1));
			Told.Bar->PauseTracks();
			return;
		}
		Told.Words->SetText(Artwork.Line(static_cast<std::size_t>(Value.Line)));
		Told.Words->MostWidth = bButton ? ButtonWidth : 0.0f;
		const float Across = bButton ? ButtonArrowAcross : ArrowAcross;
		Told.Arrows[0]->Position[0] = -Across;
		Told.Arrows[1]->Position[0] = Across;
		Told.Arrows[0]->bHidden = Told.Arrows[1]->bHidden = Value.Shown == FListValue::EShown::Told;
		// A button's go round; any other's stop at their ends.
		const bool bBack = bButton || (!Value.bHeld && 0 < Value.Value), bOn = bButton || (!Value.bHeld && Value.Value + 1 < Value.Count);
		Told.Arrows[0]->Colour.FadeAlphaTo(bBack ? 0xFF : Faint, 0);
		Told.Arrows[1]->Colour.FadeAlphaTo(bOn ? 0xFF : Faint, 0);
	}

	void FListView::Follow(const FListScreen& Screen, const FRefinedParameters& Parameters, FFootHelp& Foot)
	{
		FMenuView::Follow(Screen, Parameters, Foot);
		Rows.bHidden = !Screen.ListShown();
		BalloonRow.reset();
		Bar.bHidden = !Screen.Running() || Screen.ItemCount() <= Screen.Rows();
		if (!bShown)
		{
			return;
		}
		if (!Bar.bHidden)
		{
			Bar.StandAt(static_cast<float>(Screen.Choice()) / static_cast<float>(Screen.ItemCount() - 1));
			Bar.PauseTracks();
		}
		for (int32 Row = 0; Row < Screen.ItemsShown(); ++Row)
		{
			const FListValue Value = Screen.Value(Screen.Top() + Row);
			FValue& Told = Values[static_cast<std::size_t>(Row)];
			// They come up as the list begins to run.
			Told.Group->bHidden = !Screen.Running() || Value.Shown == FListValue::EShown::Nothing;
			Items[static_cast<std::size_t>(Row)].Words->Colour.FadeTo(Value.bClashes ? Clashing : Plain, 0);
			if (!Told.Group->bHidden)
			{
				Follow(Told, Value);
				if (Value.Shown == FListValue::EShown::Balloon && Value.Value + 1 < Value.Count)
				{
					// None is drawn for the voices alone, the last choice.
					BalloonRow = Row;
					BalloonTheme = static_cast<uint8>(Value.Value + FirstBalloonTheme);
					Balloon->Position = {Rows.Position[0] + ValueAcross - 0.5f * Balloon->Text.Width * Balloon->Scale,
						ItemPlace(Row)[1] + Parameters.Float(Parameter::BalloonDown)};
				}
			}
		}
	}

	void FListView::Draw(FDisplayList& List)
	{
		FMenuView::Draw(List);
		if (bShown && BalloonRow)
		{
			Balloon->Queue(List, nullptr, GrownAge, BalloonTheme, BalloonStyle, Artwork.Font(EGameFont::B).Picture,
				Simulation::EMultiplyAdd::Rounded);
		}
	}
}
