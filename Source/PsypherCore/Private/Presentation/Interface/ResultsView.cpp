#include "Presentation/Interface/ResultsView.h"

#include "Presentation/Interface/TextPanels.h"
#include "Simulation/Objects/RefinedObjects.h"

#include <algorithm>
#include <string>

namespace Psypher::Presentation
{
	namespace
	{
		constexpr int32 ScorePlate = 454, FirstGradePicture = 456, PanelOfGrade = 452;
		/** The tracks of the score page's plate that tell of more lines than are in sight; the panel's first that shows a
		 * grade's shine. */
		constexpr std::array<int32, 2> MoreLines{2, 3};
		constexpr int32 FirstGradeTrack = 6, Grades = 5;
		/** What stands over the plates, and the plates over the lines that roll by. */
		constexpr int32 MatLayer = 1, PanelLayer = 2;

		/** The buttons, while the results come up and once there are pages to turn. */
		constexpr int32 HurryLine = 800, PagesLine = 801;
		constexpr std::size_t NameHeading = 137, PointsHeading = 138;
		/** The button that turns the page, as a text tells it. */
		constexpr const char* TurnButton = "@#(2)";

		constexpr float NameX = -240.0f;
		/** A text takes so much of its row before the next. */
		constexpr float TextAcross = 64.0f;
		constexpr float RollingPointsX = 180.0f + TextAcross, ListedPointsX = 200.0f + TextAcross;
		constexpr float LinesScale = 0.5f;

		/** The time's parts stand so far apart, a colon between two. */
		constexpr float TimeAcross = 30.0f;
		constexpr std::array<float, 2> ColonPlace{-13.0f, -25.0f};
		constexpr float AskedScale = 1.2f, LastAskedX = -22.0f;
		constexpr float IconAcross = 50.0f;
		constexpr std::size_t CoinsAcross = 3;
		/** The coins, the dearest first, in the order the score counts them. */
		constexpr std::array<int32, 5> CoinItems{418, 417, 415, 416, 414};

		constexpr std::array<uint8, 4> White{0xFF, 0xFF, 0xFF, 0xFF}, ChosenColour{0xFF, 0xFF, 0x00, 0xFF}, Black{0x00, 0x00, 0x00, 0xFF},
			ToldColour{0xFF, 0xA5, 0x00, 0xFF}, NameHeadingColour{0xB8, 0x86, 0x0B, 0xFF}, PointsHeadingColour{0xFF, 0x7F, 0x50, 0xFF};

		/** Each place across is followed by the one down, unless it is named alone. */
		namespace Parameter
		{
			constexpr std::size_t PagesX = 6289, ToldScale = 6293, Told = 6294, ToldDown = 6296, Time = 6297, MainScore = 6299,
				PageScore = 6301, Asked = 6303, AskedAcross = 6305, GradeY = 6307, Treasures = 6309, TreasureScale = 6311, Coins = 6312,
				CoinScale = 6314, MainButton = 6315, PageButton = 6317, ButtonScale = 6319, LinesDown = 6320, NameWidth = 6321,
				NameHeading = 6322, PointsHeading = 6324, List = 6326, ListScale = 6328, ScoreDigits = 6329, AskedDigits = 6330,
				TopMat = 6331, BottomMat = 6335;
			constexpr std::size_t CountPlace = 6428, CountScale = 6430;
		}

		std::array<float, 2> PlaceAt(const FRefinedParameters& Parameters, std::size_t Place)
		{
			return {Parameters.Float(Place), Parameters.Float(Place + 1)};
		}

		/** A line's words with their number in them. */
		std::string WithNumber(std::string_view Words, int32 Number)
		{
			constexpr std::string_view Mark = "%d";
			std::string Text(Words);
			if (const std::size_t At = Text.find(Mark); At != std::string::npos)
			{
				Text.replace(At, Mark.size(), std::to_string(Number));
			}
			return Text;
		}
	}

	FScoreLine::FScoreLine(const FInterfaceArtwork& InArtwork, float PointsX)
		: Artwork(InArtwork), Name(Carry<FTextWidget>(InArtwork, EGameFont::A)), Points(Carry<FTextWidget>(InArtwork, EGameFont::C))
	{
		Name.Position[0] = NameX;
		Points.Position[0] = PointsX;
		Points.Across = ETextAlignment::End;
	}

	void FScoreLine::Show(const FResultsScreen::FLine& Line, float MostNameWidth)
	{
		const std::size_t Tally = static_cast<std::size_t>(Line.Tally);
		Name.MostWidth = MostNameWidth;
		Name.SetText(Tally < Artwork.ScoreNames.size() ? WithNumber(Artwork.ScoreNames[Tally], Line.Amount) : std::string());
		Points.SetText(std::to_string(Line.Points));
	}

	FResultsView::FResultsView(const FInterfaceArtwork& InArtwork)
		: Artwork(InArtwork), Back(Root.Carry<FSpriteWidget>(Artwork, -1)), ScorePage(Root.Carry<FWidget>()),
		MainPage(Root.Carry<FWidget>())
	{
		Root.View = FResultsScreen::View;
		Root.bHidden = true;
		Back.RunOn();
		MakeScorePage();
		MakeMainPage();
	}

	void FResultsView::MakeScorePage()
	{
		Plate = &ScorePage.Carry<FSpriteWidget>(Artwork, ScorePlate);
		Plate->Layer = PanelLayer;
		Plate->bAtOrigin = true;
		PageScore = &ScorePage.Carry<FNumberWidget>(Artwork, FNumberWidget::Large);
		PageButton = &ScorePage.Carry<FTextWidget>(Artwork, EGameFont::A);
		PageButton->SetText(TurnButton);
		Heads = &ScorePage.Carry<FWidget>();
		for (FTextWidget*& Heading : Headings)
		{
			Heading = &Heads->Carry<FTextWidget>(Artwork, EGameFont::A);
		}
		Headings[0]->SetText(Artwork.Line(NameHeading));
		Headings[0]->Colour.FadeTo(NameHeadingColour, 0);
		Headings[1]->SetText(Artwork.Line(PointsHeading));
		Headings[1]->Across = ETextAlignment::End;
		Headings[1]->Colour.FadeTo(PointsHeadingColour, 0);
		Lines = &ScorePage.Carry<FWidget>();
	}

	void FResultsView::MakeMainPage()
	{
		Panel = &MainPage.Carry<FSpriteWidget>(Artwork, -1);
		Panel->Layer = PanelLayer;
		Panel->bAtOrigin = true;
		MainButton = &MainPage.Carry<FTextWidget>(Artwork, EGameFont::A);
		MainButton->SetText(TurnButton);
		MainButton->Layer = PanelLayer;

		Told = &MainPage.Carry<FWidget>();
		Told->Layer = PanelLayer;
		Told->Colour.FadeTo(ToldColour, 0);
		Time = &Told->Carry<FWidget>();
		for (std::size_t Part = 0; Part < TimeParts.size(); ++Part)
		{
			const float X = TimeAcross * 2.0f * static_cast<float>(Part);
			if (0 < Part)
			{
				FTextWidget& Colon = Time->Carry<FTextWidget>(Artwork, EGameFont::C);
				Colon.SetText(":");
				Colon.Position = {X - TimeAcross + ColonPlace[0], ColonPlace[1]};
			}
			constexpr int32 TwoDigits = 2;
			TimeParts[Part] = &Time->Carry<FNumberWidget>(Artwork, FNumberWidget::Large, TwoDigits);
			TimeParts[Part]->Position[0] = X;
		}
		Chain = &Told->Carry<FNumberWidget>(Artwork, FNumberWidget::Large);

		AskedList = &MainPage.Carry<FWidget>();
		AskedList->Layer = PanelLayer;
		AskedList->SetScale(AskedScale);
		for (FNumberWidget*& Number : AskedScores)
		{
			Number = &AskedList->Carry<FNumberWidget>(Artwork, FNumberWidget::Small);
		}
		TreasureList = &MainPage.Carry<FWidget>();
		TreasureList->Layer = PanelLayer;
		for (FItemIcon*& Icon : Treasures)
		{
			Icon = &TreasureList->Carry<FItemIcon>(Artwork);
		}
		CoinList = &MainPage.Carry<FWidget>();
		CoinList->Layer = PanelLayer;
		for (FCoin& Coin : CoinIcons)
		{
			Coin.Icon = &CoinList->Carry<FItemIcon>(Artwork);
			Coin.Count = &Coin.Icon->Carry<FTextWidget>(Artwork, EGameFont::C);
			Coin.Count->Across = Coin.Count->Down = ETextAlignment::Centre;
			Coin.Count->bShadow = true;
		}

		for (FBoxWidget*& Mat : Mats)
		{
			Mat = &MainPage.Carry<FBoxWidget>(std::array{0.0f, 0.0f});
			Mat->Layer = MatLayer;
			Mat->Colour.FadeTo(Black, 0);
		}
		Score = &MainPage.Carry<FNumberWidget>(Artwork, FNumberWidget::Large);
		Score->Layer = PanelLayer;
		Rolling = &MainPage.Carry<FWidget>();
		Rolling->SetScale(LinesScale);
		Grade = &MainPage.Carry<FSpriteWidget>(Artwork, -1);
	}

	void FResultsView::PlaceButton(FTextWidget& Button, std::size_t Place, const FRefinedParameters& Parameters) const
	{
		Button.Position = PlaceAt(Parameters, Place);
		Button.Position[0] += Artwork.Language == ELanguage::Spanish || Artwork.Language == ELanguage::Italian ? 50.0f
			: Artwork.Language == ELanguage::German ? 20.0f : 0.0f;
		Button.SetScale(Parameters.Float(Parameter::ButtonScale));
	}

	void FResultsView::Follow(const FResultsScreen& Screen, const FInterfaceFrame& Frame, FKeyLine& ButtonLine)
	{
		Root.bHidden = Screen.Step() < ScreenStep::Opening;
		if (Root.bHidden)
		{
			return;
		}
		const FRefinedParameters& Parameters = Frame.Objects.Parameters();
		Back.Change(Screen.BackAnimation());
		const bool bCloses = Screen.Step() == ScreenStep::Closing;
		ScorePage.bHidden = !Screen.ShowsScorePage();
		MainPage.bHidden = bCloses || Screen.ShowsScorePage();
		ScorePage.Position[0] = MainPage.Position[0] = Parameters.Float(Parameter::PagesX);
		if (bCloses)
		{
			ButtonLine.Dismiss();
			return;
		}
		if (Screen.Running())
		{
			ButtonLine.Tell(Screen.Part() < FResultsScreen::ScorePage ? HurryLine : PagesLine, Parameters);
		}
		if (ScorePage.bHidden)
		{
			FollowMainPage(Screen, Frame);
		}
		else
		{
			FollowScorePage(Screen, Parameters);
		}
	}

	void FResultsView::FollowScorePage(const FResultsScreen& Screen, const FRefinedParameters& Parameters)
	{
		const std::vector<FResultsScreen::FLine>& Shown = Screen.Listed();
		for (const int32 Track : MoreLines)
		{
			Plate->ShowTrack(Track, static_cast<std::size_t>(FResultsScreen::RowsInSight) < Shown.size());
		}
		PageScore->Position = PlaceAt(Parameters, Parameter::PageScore);
		PageScore->Across = -Parameters.Float(Parameter::ScoreDigits);
		PageScore->Show(Screen.PageScore().Shown);
		PlaceButton(*PageButton, Parameter::PageButton, Parameters);
		Heads->SetScale(Parameters.Float(Parameter::ListScale));
		Headings[0]->Position = PlaceAt(Parameters, Parameter::NameHeading);
		Headings[1]->Position = PlaceAt(Parameters, Parameter::PointsHeading);

		Lines->Position = PlaceAt(Parameters, Parameter::List);
		Lines->SetScale(Parameters.Float(Parameter::ListScale));
		const std::size_t First = static_cast<std::size_t>(Screen.FirstInSight());
		while (Listed.size() < std::min<std::size_t>(Shown.size(), FResultsScreen::RowsInSight))
		{
			Listed.push_back(&Lines->Carry<FScoreLine>(Artwork, ListedPointsX));
		}
		for (std::size_t Row = 0; Row < Listed.size(); ++Row)
		{
			Listed[Row]->bHidden = Shown.size() <= First + Row;
			if (Listed[Row]->bHidden)
			{
				continue;
			}
			Listed[Row]->Show(Shown[First + Row], Parameters.Float(Parameter::NameWidth));
			Listed[Row]->Position[1] = Parameters.Float(Parameter::LinesDown) * static_cast<float>(Row);
			Listed[Row]->Colour.FadeTo(First + Row == static_cast<std::size_t>(Screen.Chosen()) ? ChosenColour : White, 0);
		}
	}

	void FResultsView::FollowMainPage(const FResultsScreen& Screen, const FInterfaceFrame& Frame)
	{
		const FRefinedParameters& Parameters = Frame.Objects.Parameters();
		Panel->Change(Screen.PanelAnimation());
		if (Screen.PanelAnimation() == PanelOfGrade)
		{
			for (int32 Of = 0; Of < Grades; ++Of)
			{
				Panel->ShowTrack(FirstGradeTrack + Of, Of == static_cast<int32>(Screen.Score().Grade));
			}
		}
		MainButton->bHidden = Screen.Part() != FResultsScreen::MainPage;
		PlaceButton(*MainButton, Parameter::MainButton, Parameters);

		Told->bHidden = !Screen.Running();
		Told->Position = PlaceAt(Parameters, Parameter::Told);
		Told->SetScale(Parameters.Float(Parameter::ToldScale));
		Time->Position = PlaceAt(Parameters, Parameter::Time);
		for (std::size_t Part = 0; Part < TimeParts.size(); ++Part)
		{
			TimeParts[Part]->Show(Screen.Time()[Part].Shown);
		}
		Chain->Position[1] = Parameters.Float(Parameter::ToldDown);
		Chain->Show(Screen.Chain().Shown);

		const bool bScored = Screen.HasCome(FResultsScreen::Scores);
		for (std::size_t Index = 0; Index < Mats.size(); ++Index)
		{
			const std::size_t Place = Index == 0 ? Parameter::TopMat : Parameter::BottomMat;
			Mats[Index]->bHidden = !bScored;
			Mats[Index]->Position = PlaceAt(Parameters, Place);
			Mats[Index]->Size = PlaceAt(Parameters, Place + 2);
		}
		Score->bHidden = !bScored;
		Score->Position = PlaceAt(Parameters, Parameter::MainScore);
		Score->Across = -Parameters.Float(Parameter::ScoreDigits);
		Score->Show(Screen.MainScore().Shown);
		Rolling->bHidden = !bScored;
		Rolling->Position[1] = Screen.RollingY();
		const std::vector<FResultsScreen::FLine>& Rolls = Screen.Rolling();
		while (Rolled.size() < Rolls.size())
		{
			Rolled.push_back(&Rolling->Carry<FScoreLine>(Artwork, RollingPointsX));
		}
		for (std::size_t Row = 0; Row < Rolled.size(); ++Row)
		{
			Rolled[Row]->bHidden = Rolls.size() <= Row;
			if (Row < Rolls.size())
			{
				Rolled[Row]->Show(Rolls[Row], Parameters.Float(Parameter::NameWidth));
				Rolled[Row]->Position[1] = Parameters.Float(Parameter::LinesDown) * static_cast<float>(Row);
			}
		}

		AskedList->bHidden = !Screen.HasCome(FResultsScreen::Thresholds);
		AskedList->Position = PlaceAt(Parameters, Parameter::Asked);
		for (std::size_t Index = 0; Index < AskedScores.size(); ++Index)
		{
			FNumberWidget& Number = *AskedScores[Index];
			const bool bLast = Index == Asked;
			Number.Position[0] = Parameters.Float(Parameter::AskedAcross) * static_cast<float>(Index) + (bLast ? LastAskedX : 0.0f);
			Number.Across = -Parameters.Float(Parameter::AskedDigits);
			Number.Show(bLast ? 0 : Screen.Asked()[Index].Shown);
		}
		Grade->bHidden = AskedList->bHidden;
		Grade->Position[1] = Parameters.Float(Parameter::GradeY);
		Grade->Change(Grade->bHidden ? -1 : FirstGradePicture + static_cast<int32>(Screen.Score().Grade));
		FollowRewards(Screen, Frame);
	}

	void FResultsView::FollowRewards(const FResultsScreen& Screen, const FInterfaceFrame& Frame)
	{
		const FRefinedParameters& Parameters = Frame.Objects.Parameters();
		const uint32 Clock = Frame.Objects.FrameCount();
		TreasureList->bHidden = !Screen.HasCome(FResultsScreen::Treasures);
		TreasureList->Position = PlaceAt(Parameters, Parameter::Treasures);
		TreasureList->SetScale(Parameters.Float(Parameter::TreasureScale));
		const std::vector<FActorDropItem>& Given = Screen.Score().Treasures;
		for (std::size_t Index = 0; Index < Treasures.size(); ++Index)
		{
			Treasures[Index]->bHidden = Given.size() <= Index;
			Treasures[Index]->Position[0] = IconAcross * static_cast<float>(Index);
			if (Index < Given.size())
			{
				Treasures[Index]->Show(Given[Index].Item, Given[Index].Grade, Clock);
			}
		}

		CoinList->bHidden = !Screen.HasCome(FResultsScreen::Coins);
		CoinList->Position = PlaceAt(Parameters, Parameter::Coins);
		CoinList->SetScale(Parameters.Float(Parameter::CoinScale));
		std::size_t Place = 0;
		for (std::size_t Index = 0; Index < CoinIcons.size(); ++Index)
		{
			const uint32 Count = Screen.Score().RewardCounts[Index];
			FCoin& Coin = CoinIcons[Index];
			Coin.Icon->bHidden = Count == 0;
			if (Count == 0)
			{
				continue;
			}
			Coin.Icon->Position = {IconAcross * static_cast<float>(Place % CoinsAcross), IconAcross * static_cast<float>(Place / CoinsAcross)};
			++Place;
			Coin.Icon->Show(CoinItems[Index], 0, Clock);
			Coin.Count->Position = PlaceAt(Parameters, Parameter::CountPlace);
			Coin.Count->SetScale(Parameters.Float(Parameter::CountScale));
			Coin.Count->SetText(std::to_string(Count));
		}
	}
}
