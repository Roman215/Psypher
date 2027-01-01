#include "Presentation/Interface/MixingView.h"

#include "Simulation/Data/EquipmentData.h"
#include "Simulation/Interface/MagicMix.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/RefinedPlayer.h"

#include <algorithm>
#include <cstdio>

namespace Psypher::Presentation
{
	using namespace Simulation;

	namespace
	{
		constexpr int32 PanelView = 57, LaidView = 61;
		constexpr float LaidScale = 0.6f;
		/** The grade's gauge, the track of it that shows the grade, and the flash as it is made. */
		constexpr int32 GaugePicture = 480, GaugeGradeTrack = 1, FlashPicture = 593;
		constexpr int32 BestGrade = 8;
		/** The base's place while the list is looked at, of the items' sprites. */
		constexpr int32 NoBasePicture = 599;
		/** The recipes stand so far to the side the mixing is on. */
		constexpr float RecipesAside = -120.0f;

		/** The mixture that is no potion yet. */
		constexpr int32 Mixture = 0xF4;
		constexpr std::size_t UnknownLine = 1055, MixtureLine = 1058, GradeLine = 1059;
		constexpr const char* Arrow = " \xE2\x86\x92 ";
		constexpr std::array<uint8, 4> White{0xFF, 0xFF, 0xFF, 0xFF}, Better{0x00, 0xFF, 0xFF, 0xFF};

		namespace Parameter
		{
			constexpr std::size_t PosX = 5908, PosY = 5909, Scale = 5910, GaugeX = 5912, SlowPace = 5913, FastPace = 5914, BaseX = 5916,
				BaseY = 5917, BaseScale = 5918, ResultX = 5922, ResultY = 5923, ResultScale = 5924, NameScale = 5925, NameX = 5926, NameY = 5927,
				NameWidth = 5928, ToldScale = 5929, ToldX = 5930, ToldY = 5931, ToldWidth = 5932, FigureWidth = 5933, FiguresX = 5934,
				BeforeX = 5935, ArrowsX = 5936, AfterX = 5937, LaidX = 5939, LaidY = 5940, LaidAcross = 5941, LaidDown = 5942, SecondRowX = 5943,
				FlashPace = 5956, ListY = 5957, ChoiceY = 5958;
		}
		constexpr int32 FirstRow = 6;

		FTextWidget& Words(FWidget& Group, const FInterfaceArtwork& Artwork, ETextAlignment Across)
		{
			FTextWidget& Made = Group.Carry<FTextWidget>(Artwork, EGameFont::A);
			Made.Across = Across;
			Made.bShadow = true;
			return Made;
		}

		std::string Figure(float Value)
		{
			char Text[32];
			const int Length = std::snprintf(Text, sizeof(Text), "%.0f\n", static_cast<double>(Value));
			return std::string(Text, static_cast<std::size_t>(std::max(Length, 0)));
		}
	}

	FMixingView::FMixingView(const FInterfaceArtwork& InArtwork)
		: Artwork(InArtwork), Gauge(Root.Carry<FSpriteWidget>(Artwork, GaugePicture)), Panel(Root.Carry<FSpriteWidget>(Artwork, -1)),
		Inside(Root.Carry<FWidget>()), Name(Words(Inside, Artwork, ETextAlignment::Centre)),
		Told(Words(Inside, Artwork, ETextAlignment::Centre)), Details(Inside.Carry<FWidget>()),
		Figures(Words(Details, Artwork, ETextAlignment::Start)), Before(Words(Details, Artwork, ETextAlignment::End)),
		Arrows(Words(Details, Artwork, ETextAlignment::Start)), After(Words(Details, Artwork, ETextAlignment::End)),
		Result(Inside.Carry<FItemIcon>(Artwork)), Base(Inside.Carry<FItemIcon>(Artwork)), Flash(Root.Carry<FSpriteWidget>(Artwork, -1)),
		Places(Artwork, Laid, MostLaid, LaidScale), Recipes(Artwork), Choice(Artwork)
	{
		Root.View = PanelView;
		Laid.View = LaidView;
		Root.bHidden = Laid.bHidden = true;
		Arrows.SetText(Arrow);
	}

	void FMixingView::Place(const FRefinedParameters& Parameters)
	{
		const auto Value = [&Parameters](std::size_t Number) { return Parameters.Float(Number); };
		Root.SetScale(Value(Parameter::Scale));
		Gauge.Position = {Value(Parameter::GaugeX), 0.0f};
		Name.SetScale(Value(Parameter::NameScale));
		Name.Position = {Value(Parameter::NameX), Value(Parameter::NameY)};
		Name.MostWidth = Value(Parameter::NameWidth);
		const float ToldX = Value(Parameter::ToldX), ToldY = Value(Parameter::ToldY);
		Told.Position = {ToldX, ToldY};
		Told.MostWidth = Value(Parameter::ToldWidth);
		Figures.Position = {ToldX + Value(Parameter::FiguresX), ToldY};
		Before.Position = {ToldX + Value(Parameter::BeforeX), ToldY};
		Arrows.Position = {ToldX + Value(Parameter::ArrowsX), ToldY};
		After.Position = {ToldX + Value(Parameter::AfterX), ToldY};
		for (FTextWidget* Text : {&Told, &Figures, &Before, &Arrows, &After})
		{
			Text->SetScale(Value(Parameter::ToldScale));
		}
		for (FTextWidget* Text : {&Figures, &Before, &Arrows, &After})
		{
			Text->MostWidth = Value(Parameter::FigureWidth);
		}
		Result.Position = {Value(Parameter::ResultX), Value(Parameter::ResultY)};
		Result.SetScale(Value(Parameter::ResultScale));
		Base.Position = Flash.Position = {Value(Parameter::BaseX), Value(Parameter::BaseY)};
		Base.SetScale(Value(Parameter::BaseScale));
		const float Across = Value(Parameter::LaidAcross);
		for (std::size_t Index = 0; Index < MostLaid; ++Index)
		{
			const bool bSecond = FirstRow <= static_cast<int32>(Index);
			const float Back = bSecond ? Value(Parameter::SecondRowX) + Across * static_cast<float>(FirstRow) : 0.0f;
			Places.Put(Index, {Value(Parameter::LaidX) + Across * static_cast<float>(Index) - Back,
				Value(Parameter::LaidY) + (bSecond ? Value(Parameter::LaidDown) : 0.0f)});
		}
	}

	void FMixingView::FollowLaid(const FMagicMix& Mix, const FIconPlace& Front, const FInterfaceFrame& Frame)
	{
		std::array<FShownItem, MostLaid> Shown{};
		for (std::size_t Index = 0; Index < Mix.Items().size() && Index < MostLaid; ++Index)
		{
			if (Mix.ItemSent(static_cast<int32>(Index)))
			{
				continue;
			}
			const FPalletItem& Item = Mix.Items()[Index];
			const FInventoryItem* Record = Frame.Player.Inventory.RecordAt(Item.Place);
			Shown[Index] = Record != nullptr ? FShownItem{Record->Item, Record->Grade} : FShownItem{Item.Item, 0};
		}
		Places.Follow(Mix, Shown, Front, Frame.Objects.FrameCount());
	}

	int32 FMixingView::FollowIcons(const FMagicMix& Mix, const FInterfaceFrame& Frame)
	{
		const uint32 Clock = Frame.Objects.FrameCount();
		FShownItem Made{Mix.Result().Item, Mix.Result().Grade};
		FShownItem From{Mix.BaseTaken().Item, Mix.BaseTaken().Grade};
		if (Mix.Page == FMagicMix::EPage::List)
		{
			const int32 Potion = Mix.List.Potion();
			Made = {Mixing::RecipeFound(Frame.Player, Potion) ? Potion : 0, 0};
			Base.Change(NoBasePicture);
		}
		else
		{
			const FRecipeChoice& Chosen = Mix.Recipe;
			if (Mix.Page == FMagicMix::EPage::Recipe && (Mix.BasePlace() == -1 || Mix.Count() == 0) && Chosen.RowCount() != 0)
			{
				const FRecipeChoice::FCell Cell = Chosen.Cells(Frame.Player.Inventory, Chosen.Row)[0];
				From = {Cell.Item, Cell.Grade};
				Made = {Chosen.RecipeAt(Chosen.Row).Result, Chosen.ResultGrade(Chosen.Row)};
			}
			Base.Show(From.Item, From.Grade, Clock);
		}
		Result.Show(Made.Item, Made.Grade, Clock);
		return Made.Item;
	}

	void FMixingView::FollowGauge(const FMagicMix& Mix, const FRefinedParameters& Parameters)
	{
		const int32 Grade = Mix.Result().Grade;
		Points.Target = static_cast<float>(Mixing::PointsThrough(Grade) + Mix.Result().SortDetail);
		Points.Least = static_cast<float>(Mixing::PointsThrough(ShownGrade));
		Points.Most = static_cast<float>(Mixing::PointsThrough(ShownGrade + 1));
		Points.Pace = Parameters.Float(Grade == ShownGrade ? Parameter::SlowPace : Parameter::FastPace);
		const bool bList = Mix.Page == FMagicMix::EPage::List;
		Gauge.StandAt(bList || ShownGrade == BestGrade ? 0.0f : (Points.Shown - Points.Least) / (Points.Most - Points.Least));
		Gauge.SetTrackKey(GaugeGradeTrack, bList ? 1 : ShownGrade + 1);
		Gauge.PauseTrack(GaugeGradeTrack);
		// The bar has gone to the grade's end: it goes on through the next one.
		if (ShownGrade < Grade && Points.Most <= Points.Shown)
		{
			++ShownGrade;
		}
		else if (Grade < ShownGrade && Points.Shown <= Points.Least)
		{
			--ShownGrade;
		}
	}

	void FMixingView::FollowTexts(const FMagicMix& Mix, int32 Item)
	{
		const std::size_t Number = static_cast<std::size_t>(Item);
		const auto ItemLine = [this](int32 Line)
		{
			const std::size_t At = static_cast<std::size_t>(Line);
			return At < Artwork.ItemNames.size() ? Artwork.ItemNames[At] : std::string();
		};
		const bool bShown = Mix.Count() == 0 || (!Mix.ItemSent(0) && Mix.Items()[0].Item != 0);
		Name.bHidden = !bShown;
		Told.bHidden = !bShown || Mix.bDetails;
		Details.bHidden = !bShown || !Mix.bDetails;
		if (!bShown)
		{
			return;
		}
		Name.SetText(Item == 0 ? std::string(Artwork.Line(UnknownLine)) : Number < Artwork.ItemNames.size() ? Artwork.ItemNames[Number] : "");

		const int32 From = std::clamp<int32>(Mix.BaseTaken().Grade, 0, BestGrade), To = std::clamp<int32>(Mix.Result().Grade, 0, BestGrade);
		After.Colour.FadeTo(From < To ? Better : White, 0);
		const auto Potion = std::ranges::find(EquipmentData::Potions, Item, &EquipmentData::FPotion::Item);
		std::string Names, Had, Between, Has;
		if (Item == Mixture)
		{
			Names = std::string(Artwork.Line(GradeLine)) + "\n";
			Had = std::to_string(From + 1) + "\n";
			Between = std::string(Arrow) + "\n";
			Has = std::to_string(To + 1) + "\n";
			Told.SetText(Artwork.Line(MixtureLine));
		}
		else if (Potion != std::end(EquipmentData::Potions))
		{
			for (std::size_t Value = 0; Value < std::size(Potion->Names) && Potion->Names[Value] != EquipmentData::NoValue; ++Value)
			{
				Names += ItemLine(Potion->Names[Value]) + "\n";
				Had += Figure(Potion->Grades[From][Value]);
				Between += std::string(Arrow) + "\n";
				Has += Figure(Potion->Grades[To][Value]);
			}
			Told.SetText(ItemLine(Potion->Told));
		}
		else
		{
			Told.SetText("");
		}
		Figures.SetText(Names);
		Before.SetText(Had);
		Arrows.SetText(Between);
		After.SetText(Has);
	}

	void FMixingView::Follow(const FMagicMix& Mix, const FIconPlace& Front, const FInterfaceFrame& Frame, FFootHelp& Foot)
	{
		const FRefinedParameters& Parameters = Frame.Objects.Parameters();
		const bool bUp = ScreenStep::Opening <= Mix.Step();
		if (bUp && !bOpened)
		{
			ShownGrade = 0;
		}
		bOpened = bUp;
		Root.bHidden = Laid.bHidden = !bUp;
		const std::array<float, 2> At{Parameters.Float(Parameter::PosX) * Mix.Side, Parameters.Float(Parameter::PosY)};
		Recipes.Follow(Mix.List, {Mix.Side * RecipesAside, At[1] + Parameters.Float(Parameter::ListY)}, Frame, Foot);
		Choice.Follow(Mix.Recipe, {Mix.Side * RecipesAside, At[1] + Parameters.Float(Parameter::ChoiceY)}, Frame, Foot);
		if (!bUp)
		{
			return;
		}
		Root.Position = Laid.Position = At;
		Panel.Change(Mix.PanelAnimation());
		Place(Parameters);
		const bool bStands = Mix.Step() != ScreenStep::Opening && Mix.Step() != ScreenStep::Closing;
		Inside.bHidden = Gauge.bHidden = !bStands;
		FollowLaid(Mix, Front, Frame);
		FollowGauge(Mix, Parameters);
		FollowTexts(Mix, FollowIcons(Mix, Frame));
		if (Mix.Flashes() && !bFlashed)
		{
			Flash.Restart(FlashPicture, Parameters.Float(Parameter::FlashPace));
		}
		bFlashed = Mix.Flashes();
	}

	void FMixingView::Draw(FDisplayList& List)
	{
		Root.Draw(List);
		Laid.Draw(List);
		if (!Laid.bHidden)
		{
			Places.Draw(List);
		}
		Recipes.Draw(List);
		Choice.Draw(List);
	}

	void FMixingView::Step()
	{
		Root.Step();
		Laid.Step();
		if (!Root.bHidden)
		{
			Points.Step();
		}
		Recipes.Step();
		Choice.Step();
	}
}
