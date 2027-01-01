#include "Presentation/Interface/StageInterface.h"

#include "Presentation/Interface/TimedWidget.h"
#include "Simulation/Interface/ShopScreens.h"
#include "Simulation/Interface/StageScreens.h"
#include "Simulation/Objects/Attic.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/RefinedPlayer.h"

#include <cmath>
#include <utility>

namespace Psypher::Presentation
{
	namespace
	{
		constexpr int32 BagView = 57;
		/** Where the words of a level gained stand, across then down. */
		constexpr std::size_t LevelUpPlace = 5994;
		/** The exchange's buttons. */
		constexpr int32 ExchangeLine = 804;
		/** The equipment screen's, at each of its steps. */
		constexpr int32 PlacesLine = 790, AccessoriesLine = 791, ChangeLine = 792;
		/** The frames the buttons' list comes up over. */
		constexpr int32 ButtonsComeIn = 10;
		/** The trophy chosen in their list: its picture beside the help at the foot, over its panel. */
		constexpr int32 TrophyView = 62, TrophyLayer = 1;
		constexpr float TrophySize = 56.0f, TrophyTexels = 240.0f;
		constexpr std::array<float, 2> TrophyPlace{-312.0f, 192.0f};
		constexpr uint8 TrophyDim = 0x50;
		/** The title's view, and how wide and high the usual screen is in the view's units. */
		constexpr int32 TitleView = 61;
		constexpr std::array<float, 2> TitleScreenSize{800.0f, 448.0f};

		namespace Parameter
		{
			constexpr std::size_t BagX = 5799, BagY = 5800, BagAsideX = 5802, SaleBagX = 6134, SaleBagY = 6135, SaleScale = 6136,
				SaleBoxX = 6137, SaleBoxY = 6138;
		}
	}

	FStageInterface::FStageInterface(FInterfaceArtwork InArtwork)
		: Artwork(std::move(InArtwork)), Books(Artwork), Cockpit(Artwork), Ring(Artwork), Bag(Artwork), Box(Artwork), Exchange(Artwork),
		Seeds(Artwork, FPalletView::EKind::Seeds), Food(Artwork, FPalletView::EKind::Food),
		Accessories(Artwork, FPalletView::EKind::Accessories), Mixing(Artwork), Equipment(Artwork), Pause(Artwork), PlayerPanel(Artwork),
		Retry(Artwork, 2), WayBack(Artwork, 2), OptionsMenu(Artwork, static_cast<int32>(FSimpleMenu::MostItems)), SystemMenu(Artwork, 4), AtticMenu(Artwork, static_cast<int32>(FSimpleMenu::MostItems)),
		TrophyPicture({TrophySize, TrophySize}),
		SkillMenu(Artwork), Shop(Artwork),
		Foot(Artwork), ButtonLine(Artwork), Message(Artwork), Question(Artwork), Chain(Artwork),
		Numbers(Artwork), Results(Artwork), Signs(Artwork), Banner(Artwork, -1), LevelUp(Artwork, -1), Wipe(Artwork, -1)
	{
		Banner.View = FStageBanner::View;
		LevelUp.View = FLevelUpWords::View;
		Wipe.View = FScreenWipe::View;
		TrophyPicture.View = TrophyView;
		TrophyPicture.Layer = TrophyLayer;
		TrophyPicture.Texels = {TrophyTexels, TrophyTexels};
		TrophyPicture.Position = TrophyPlace;
	}

	void FStageInterface::SetKitchen(const FSpriteSheet& Kitchen) { Cook = std::make_unique<FCookView>(Artwork, Kitchen); }

	float FStageInterface::AsideRevealEnd(int32 Number) const
	{
		FTextWidget Laid(Artwork, EGameFont::A);
		Laid.SetText(Artwork.Line(static_cast<std::size_t>(Number)));
		return Laid.RevealEnd();
	}

	float FStageInterface::HelpRevealEnd(int32 Number) const
	{
		FTextWidget Laid(Artwork, EGameFont::B);
		Laid.SetText(Artwork.Line(static_cast<std::size_t>(Number)));
		return Laid.RevealEnd();
	}

	void FStageInterface::SetRoundMap(std::unique_ptr<FRoundMapView> Map)
	{
		RoundMap = std::move(Map);
		Cockpit.SetRoundMap(RoundMap.get());
	}

	void FStageInterface::EnterStage(std::size_t Stage)
	{
		Cockpit.EnterStage();
		Signs.Enter();
		if (RoundMap != nullptr)
		{
			RoundMap->Enter(Stage);
		}
	}

	void FStageInterface::FollowBags(const FInterfaceFrame& Frame)
	{
		const FRefinedParameters& Parameters = Frame.Objects.Parameters();
		const FItemMenu& Menu = Frame.Screens.Menu;
		const FExchangeScreen* Boxes = Frame.Screens.Exchange.get();
		const bool bSelling = Menu.Mode == EMenuMode::Selling;
		const float SaleScale = Parameters.Float(Parameter::SaleScale);
		const float AsideX = Parameters.Float(Parameter::BagAsideX), OwnX = Parameters.Float(Parameter::BagX);
		Bag.Follow(Menu.Bag, bSelling
			? FBagPlace{{Parameters.Float(Parameter::SaleBagX), Parameters.Float(Parameter::SaleBagY)}, SaleScale, BagView}
			: FBagPlace{{OwnX * (1.0f - std::fabs(Menu.Bag.Aside)) + AsideX * Menu.Bag.Aside,
				Parameters.Float(Parameter::BagY)}, 1.0f, BagView}, Frame);
		const bool bExchanging = Boxes != nullptr && ScreenStep::Opening <= Boxes->Step();
		if (Boxes != nullptr && !bExchanging)
		{
			Box.Follow(Boxes->Box, {{Parameters.Float(Parameter::SaleBoxX), Parameters.Float(Parameter::SaleBoxY)}, SaleScale, BagView}, Frame);
		}
		else
		{
			Box.Hide();
		}
		bExchangeUp = bExchanging;
		if (!bExchanging)
		{
			return;
		}
		Exchange.Follow(*Boxes, Frame);
		if (Boxes->Running())
		{
			const FItemBag& From = Boxes->ChosenFrom();
			const FInventoryItem* Record = From.Shown(Frame.Player).RecordAt(From.FrontPlace());
			if (Record != nullptr && !FPlayerInventory::Exhausted(*Record))
			{
				Foot.TellItem(*Record, Parameters);
			}
			ButtonLine.Tell(ExchangeLine, Parameters);
		}
	}

	void FStageInterface::FollowTold(const FItemMenu& Menu, const FInterfaceFrame& Frame, bool bNamesButtons)
	{
		const std::optional<FItemMenu::FTold> Told = Menu.Tells(Frame.Screens, Frame.Player);
		if (!Told)
		{
			return;
		}
		const FRefinedParameters& Parameters = Frame.Objects.Parameters();
		if (bNamesButtons && 0 <= Told->Line)
		{
			ButtonLine.Tell(Told->Line, Parameters);
		}
		else if (bNamesButtons)
		{
			ButtonLine.Dismiss();
		}
		if (Told->Record != nullptr)
		{
			Foot.TellItem(*Told->Record, Parameters);
		}
	}

	void FStageInterface::FollowEquipment(const FInterfaceFrame& Frame)
	{
		const FEquipScreen& Screen = Frame.Screens.Equip;
		Equipment.Follow(Screen, Frame);
		switch (Screen.Step())
		{
		case FEquipScreen::AtPlaces: ButtonLine.Tell(PlacesLine, Frame.Objects.Parameters()); break;
		case FEquipScreen::AtList: ButtonLine.Tell(AccessoriesLine, Frame.Objects.Parameters()); break;
		case FEquipScreen::Changing: ButtonLine.Tell(ChangeLine, Frame.Objects.Parameters()); break;
		case ScreenStep::Closing: ButtonLine.Dismiss(); break;
		default: break;
		}
	}

	void FStageInterface::FollowSkills(const FRefinedPlayer& Player, const FRefinedObjects& Objects)
	{
		const FSkillScreen* Screen = Objects.Screens.Skills.get();
		if (Screen != SkillsFollowed)
		{
			SkillsFollowed = Screen;
			Skills.reset();
			if (Screen != nullptr && SkillArt)
			{
				Skills = std::make_unique<FSkillScreenView>(Artwork, *SkillArt, *Screen, Objects.Parameters(), Player);
			}
		}
		if (Skills == nullptr)
		{
			return;
		}
		Skills->Step(Player);
		if (const int32 Line = Screen->KeyLine(); 0 <= Line)
		{
			ButtonLine.Tell(Line, Objects.Parameters());
		}
	}

	void FStageInterface::FollowLesson(const FRefinedObjects& Objects)
	{
		// Asked in its logic before the stage's hints, its words appearing as its clock comes to them.
		const FLessonHelp Help = Objects.Lessons.Help();
		if (0 <= Help.Message)
		{
			Foot.Tell(Artwork.Line(static_cast<std::size_t>(Help.Message)), Help.Weight, Objects.Parameters(), Help.Clock);
		}
	}

	void FStageInterface::Update(const FRefinedPlayer& Player, const FRefinedObjects& Objects, uint32 StageView)
	{
		const FStageScreens& Screens = Objects.Screens;
		const FInterfaceFrame Frame{Player, Objects, Screens, Views, StageView, Player.SceneView.value_or(StageView)};
		const float Beside = Views.Beside(Objects.Settings.Options.Port.HudArea);
		bFollowed = true;
		FollowHold(Screens);
		ChooseStyle(Objects);
		FollowAttic(Frame);
		const bool bGauges = !bGaugesHeld && Attic == nullptr;
		if (bGauges)
		{
			Cockpit.Update(Player, Objects, Screens, Beside);
		}
		FollowStyle(Frame, Beside, bGauges);
		Ring.Follow(Screens.Menu, Frame);
		FollowBags(Frame);
		const FIconPlace& Front = Screens.Menu.ShowsBag() ? Bag.Front() : Ring.Front();
		Seeds.Follow(Screens.Seeds, Front, Frame);
		Food.Follow(Screens.Food, Front, Frame);
		Accessories.Follow(Screens.Accessories, Front, Frame);
		Mixing.Follow(Screens.Mix, Front, Frame, Foot);
		if (Screens.Keys == nullptr)
		{
			Keys.reset();
		}
		else if (Keys == nullptr)
		{
			Keys = std::make_unique<FItemRingView>(Artwork);
		}
		FollowLesson(Objects);
		FollowHints(Frame);
		FollowTold(Screens.Menu, Frame, true);
		FollowEquipment(Frame);
		Pause.Follow(Screens.Pause, Objects.Parameters(), Foot, Views);
		Retry.Follow(Screens.Retry, Objects.Parameters(), Foot);
		WayBack.Follow(Screens.WayBack, Objects.Parameters(), Foot);
		FollowOptions(Objects);
		SystemMenu.Follow(Screens.SystemMenu, Objects.Parameters(), Foot);
		FollowSaves(Objects);
		PlayerPanel.Follow(Screens.PlayerPanel, Frame);
		SkillMenu.Follow(Screens.SkillMenu, Frame, Foot);
		FollowSkills(Player, Objects);
		Books.Follow(Screens, Player.Progress, Objects.Parameters(), ButtonLine);
		FollowArchive(Objects);
		FollowChoice(Objects);
		if (Screens.Shop != nullptr)
		{
			const bool bOfBox = Screens.Exchange != nullptr && &Screens.Menu.View() == &Screens.Exchange->Box;
			Shop.Follow(*Screens.Shop, bOfBox ? Box.Front() : Front, Frame, Foot, ButtonLine);
		}
		bShopUp = Screens.Shop != nullptr;
		if (Cook != nullptr)
		{
			Cook->Follow(Screens.Cook, Frame);
		}
		if (Keys != nullptr)
		{
			Keys->Follow(*Screens.Keys, Frame);
			FollowTold(*Screens.Keys, Frame, false);
		}
		Signs.Follow(Frame, Cockpit.Away());
		if (RoundMap != nullptr)
		{
			RoundMap->Follow(Frame, ButtonLine);
		}
		Chain.Follow(Screens.Chain, Objects.Parameters(), Beside);
		Numbers.Follow(Screens.Numbers, Frame);
		Results.Follow(Screens.Results, Frame, ButtonLine);
		Foot.Follow();
		ButtonLine.Follow();
		Question.Follow(Screens.Question, Objects.Parameters());
		Message.Follow(Screens.Message, Objects.Parameters());
		Banner.Change(Screens.Banner.Playing());
		// The words of a level gained play from their start each time they come up.
		if (LevelsShown != Screens.LevelUp.Times())
		{
			LevelsShown = Screens.LevelUp.Times();
			LevelUp.Restart(Screens.LevelUp.Playing());
		}
		LevelUp.Change(Screens.LevelUp.Playing());
		LevelUp.Position = {Objects.Parameters().Float(LevelUpPlace), Objects.Parameters().Float(LevelUpPlace + 1)};
		Wipe.Change(Screens.Wipe.Playing());
		Wipe.Mirror(Screens.Wipe.Mirrored());
	}

	void FStageInterface::FollowHold(const FStageScreens& Screens)
	{
		bGaugesHeld = Screens.CockpitHeld();
		Cockpit.Hide(Screens.Held(), Screens.bUnderMenu);
		Banner.bUnseen = Screens.bUnderMenu;
		if (bHeld == Screens.Held())
		{
			return;
		}
		bHeld = Screens.Held();
		LevelUp.bHidden = bHeld;
		Numbers.Hold(bHeld);
		if (InClassic != nullptr)
		{
			InClassic->Hold(bHeld);
		}
	}

	void FStageInterface::ChooseStyle(const FRefinedObjects& Objects)
	{
		const bool bClassic = Artwork.Classic && IsOfClassic(Objects.Settings.Options.Port.InterfaceStyle(), false);
		if (bClassic != (InClassic != nullptr))
		{
			InClassic = bClassic ? std::make_unique<FRefinedInClassic>(Artwork) : nullptr;
			Cockpit.GiveWay(bClassic);
		}
	}

	void FStageInterface::FollowStyle(const FInterfaceFrame& Frame, float Beside, bool bGauges)
	{
		if (InClassic == nullptr)
		{
			return;
		}
		if (bGauges)
		{
			InClassic->Follow(FCockpitFrame(Frame.Player, Frame.Objects, Frame.Screens), {Cockpit.HerOpacity(), Cockpit.Away(), Beside});
		}
		InClassic->FollowChain(Frame.Screens.Chain, Beside);
		InClassic->FollowNumbers(Frame.Screens.Numbers, Views, [&Frame](float X) { return Frame.Objects.NearerTheView(X); });
	}

	void FStageInterface::FollowAttic(const FInterfaceFrame& Frame)
	{
		FAttic* Told = Frame.Objects.Attic;
		if (Told == nullptr)
		{
			Attic.reset();
			return;
		}
		if (Attic == nullptr)
		{
			Attic = std::make_unique<FAtticView>(Artwork);
		}
		Attic->Follow(*Told, Frame);
		constexpr int32 HelpWeight = 14;
		// Under her menu its items are told of instead.
		if (0 <= Told->Help && Frame.Screens.AtticMenu.Closed())
		{
			Foot.Tell(Artwork.Line(static_cast<std::size_t>(Told->Help)), HelpWeight, Frame.Objects.Parameters());
		}
		if (std::exchange(Told->bHelpGone, false))
		{
			Foot.Release();
		}
	}

	void FStageInterface::FollowSaves(const FRefinedObjects& Objects)
	{
		const FRefinedParameters& Parameters = Objects.Parameters();
		if (const FSavesScreen* Screen = Objects.Screens.Saves.get())
		{
			if (Screen->Closed() || !SavesSheet)
			{
				return;
			}
			if (Saves == nullptr || Saves->Leaves())
			{
				Saves = std::make_unique<FSavesView>(Artwork, *SavesSheet, Parameters);
			}
			Saves->Follow(*Screen, Parameters, Foot, ButtonLine);
		}
		else if (Saves != nullptr)
		{
			Saves->Leave();
			if (Saves->IsGone())
			{
				Saves.reset();
			}
		}
	}

	void FStageInterface::FollowMark(const FStageScreens& Screens)
	{
		if (Screens.Updates == nullptr || Screens.Title->PanelAnimation() != FTitleScreen::Behind)
		{
			return;
		}
		if (Mark == nullptr)
		{
			Mark = std::make_unique<FPortMark>(Artwork, MarkPictures, TitleView, TitleScreenSize);
		}
		Mark->Follow(*Screens.Updates);
	}

	void FStageInterface::FollowOptions(const FRefinedObjects& Objects)
	{
		const FStageScreens& Screens = Objects.Screens;
		const FRefinedParameters& Parameters = Objects.Parameters();
		OptionsMenu.Follow(Screens.OptionsMenu, Parameters, Foot);
		AtticMenu.Follow(Screens.AtticMenu, Parameters, Foot);
		const FListScreen* const List = Screens.OptionsList();
		TrophyPicture.bHidden = !TrophyShown || Screens.Trophies == nullptr || !Screens.Trophies->Running();
		if (!TrophyPicture.bHidden)
		{
			TrophyPicture.Picture = TrophyShown->Set;
			TrophyPicture.Colour.FadeAlphaTo(TrophyShown->bEarned ? 0xFF : TrophyDim, 0);
		}
		if (List != ListFollowed)
		{
			ListFollowed = List;
			Listed = List == nullptr ? nullptr
				: std::make_unique<FListView>(Artwork, *List, Parameters, Screens.Buttons != nullptr ? ButtonsComeIn : 0);
		}
		if (Listed != nullptr)
		{
			Listed->Follow(*List, Parameters, Foot);
		}
		if (Screens.Manual == nullptr)
		{
			Manual.reset();
			return;
		}
		if (Manual == nullptr)
		{
			Manual = std::make_unique<FManualView>();
		}
		Manual->Follow(*Screens.Manual, ManualPictures);
	}

	void FStageInterface::DrawOptions(FDisplayList& List)
	{
		OptionsMenu.Draw(List);
		AtticMenu.Draw(List);
		if (Listed != nullptr)
		{
			Listed->Draw(List);
		}
		TrophyPicture.Draw(List);
		if (Manual != nullptr)
		{
			Manual->Draw(List);
		}
	}

	void FStageInterface::StepOptions()
	{
		OptionsMenu.Step();
		AtticMenu.Step();
		if (Listed != nullptr)
		{
			Listed->Step();
		}
		if (Manual != nullptr)
		{
			Manual->Step();
		}
	}

	void FStageInterface::FollowArchive(const FRefinedObjects& Objects)
	{
		const FArchiveScreen* Screen = Objects.Screens.Archive.get();
		if (Screen == nullptr)
		{
			Archive.reset();
			return;
		}
		if (Archive == nullptr)
		{
			Archive = std::make_unique<FArchiveView>(Artwork, Objects.Parameters());
		}
		const FStageCameraPose& Eye = Objects.Camera().Pose();
		Archive->Follow(*Screen, {Eye.X, Eye.Y}, Objects.Parameters(), ButtonLine);
	}

	void FStageInterface::FollowChoice(const FRefinedObjects& Objects)
	{
		const FStageScreens& Screens = Objects.Screens;
		const FChoiceDialog* Dialog = Screens.Archive != nullptr ? Screens.Archive->How() : Screens.Choice.get();
		if (Dialog == nullptr || Dialog->Closed())
		{
			Choice.reset();
			return;
		}
		if (Choice == nullptr)
		{
			Choice = std::make_unique<FChoiceView>(Artwork, *Dialog, Objects.Parameters());
		}
		Choice->Follow(*Dialog, Objects.Parameters(), Foot);
	}

	void FStageInterface::UpdateAway(const FRefinedPlayer& Player, const FRefinedObjects& Objects)
	{
		const FRefinedParameters& Parameters = Objects.Parameters();
		if (World != nullptr)
		{
			World->Follow(*Objects.Screens.World, Parameters, Player.Character);
		}
		if (Difficulty != nullptr)
		{
			Difficulty->Follow(*Objects.Screens.Difficulty, Artwork, Parameters, Foot);
		}
		if (Title != nullptr)
		{
			Title->Follow(*Objects.Screens.Title);
			FollowMark(Objects.Screens);
		}
		if (Fighter != nullptr)
		{
			Fighter->Follow(*Objects.Screens.Fighter, Parameters, ButtonLine);
		}
		FollowOptions(Objects);
		FollowSaves(Objects);
		FollowChoice(Objects);
		FollowLesson(Objects);
		FollowSkills(Player, Objects);
		Books.Follow(Objects.Screens, Player.Progress, Parameters, ButtonLine);
		Foot.Follow();
		ButtonLine.Follow();
		Question.Follow(Objects.Screens.Question, Parameters);
		Message.Follow(Objects.Screens.Message, Parameters);
	}

	void FStageInterface::DrawAway(FDisplayList& List)
	{
		if (World != nullptr)
		{
			World->Draw(List);
		}
		if (Difficulty != nullptr)
		{
			Difficulty->Draw(List);
		}
		if (Title != nullptr)
		{
			Title->Draw(List, Mark.get());
		}
		if (Fighter != nullptr)
		{
			Fighter->Draw(List);
		}
		DrawOptions(List);
		if (Saves != nullptr)
		{
			Saves->Draw(List);
		}
		if (Choice != nullptr)
		{
			Choice->Draw(List);
		}
		if (Skills != nullptr)
		{
			Skills->Draw(List);
		}
		Books.Draw(List);
		Foot.Draw(List);
		ButtonLine.Draw(List);
		Question.Draw(List);
		Message.Draw(List);
	}

	void FStageInterface::StepAway()
	{
		if (World != nullptr)
		{
			World->Step();
		}
		if (Difficulty != nullptr)
		{
			Difficulty->Step();
		}
		if (Title != nullptr)
		{
			Title->Step();
		}
		if (Mark != nullptr)
		{
			Mark->Step();
		}
		if (Fighter != nullptr)
		{
			Fighter->Step();
		}
		StepOptions();
		if (Saves != nullptr)
		{
			Saves->Step();
		}
		if (Choice != nullptr)
		{
			Choice->Step();
		}
		Books.Step();
		Foot.Step();
		ButtonLine.Step();
		Question.Step();
		Message.Step();
	}

	void FStageInterface::Draw(FDisplayList& List)
	{
		if (!bFollowed)
		{
			return;
		}
		if (!bHeld)
		{
			Signs.Draw(List);
		}
		if (InClassic != nullptr)
		{
			InClassic->DrawNumbers(List);
		}
		else
		{
			Numbers.Draw(List);
		}
		if (Attic != nullptr)
		{
			if (!bHeld)
			{
				Attic->Draw(List);
			}
		}
		else if (!bGaugesHeld)
		{
			Cockpit.Draw(List);
			if (InClassic != nullptr)
			{
				InClassic->DrawGauges(List);
			}
		}
		if (!bHeld && InClassic != nullptr)
		{
			InClassic->DrawChain(List);
		}
		else if (!bHeld)
		{
			Chain.Draw(List);
		}
		if (RoundMap != nullptr)
		{
			RoundMap->Draw(List);
		}
		Ring.Draw(List);
		Bag.Draw(List);
		Box.Draw(List);
		if (bExchangeUp)
		{
			Exchange.Draw(List);
		}
		for (FPalletView* Pallet : {&Seeds, &Food, &Accessories})
		{
			Pallet->Draw(List);
		}
		Mixing.Draw(List);
		Pause.Draw(List);
		PlayerPanel.Draw(List);
		Retry.Draw(List);
		WayBack.Draw(List);
		DrawOptions(List);
		SystemMenu.Draw(List);
		if (Saves != nullptr)
		{
			Saves->Draw(List);
		}
		SkillMenu.Draw(List);
		if (Skills != nullptr)
		{
			Skills->Draw(List);
		}
		Equipment.Draw(List);
		Books.Draw(List);
		if (Archive != nullptr)
		{
			Archive->Draw(List);
		}
		if (Choice != nullptr)
		{
			Choice->Draw(List);
		}
		if (bShopUp)
		{
			Shop.Draw(List);
		}
		if (Cook != nullptr)
		{
			Cook->Draw(List);
		}
		if (Keys != nullptr)
		{
			Keys->Draw(List);
		}
		Foot.Draw(List, Attic != nullptr ? &Attic->Window() : nullptr);
		ButtonLine.Draw(List);
		Question.Draw(List);
		Message.Draw(List);
		Results.Draw(List);
		Banner.Draw(List);
		LevelUp.Draw(List);
		// Larger on a wider screen, so that it covers that one too.
		Wipe.SetScale(List.Screen.Across(1.0f));
		Wipe.Draw(List);
	}

	void FStageInterface::Step(const FStageScreens& Screens)
	{
		if (Attic != nullptr)
		{
			if (!Screens.Held())
			{
				Attic->Step();
			}
		}
		else if (!Screens.CockpitHeld())
		{
			Cockpit.Step();
		}
		if (!Screens.Held())
		{
			Chain.Step();
		}
		Numbers.Step();
		Ring.Step();
		Bag.Step();
		Box.Step();
		Exchange.Step();
		for (FPalletView* Pallet : {&Seeds, &Food, &Accessories})
		{
			Pallet->Step();
		}
		Mixing.Step();
		Pause.Step();
		PlayerPanel.Step();
		Retry.Step();
		WayBack.Step();
		StepOptions();
		SystemMenu.Step();
		if (Saves != nullptr)
		{
			Saves->Step();
		}
		SkillMenu.Step();
		Equipment.Step();
		Books.Step();
		if (Archive != nullptr)
		{
			Archive->Step();
		}
		if (Choice != nullptr)
		{
			Choice->Step();
		}
		Shop.Step();
		if (Cook != nullptr)
		{
			Cook->Step();
		}
		if (Keys != nullptr)
		{
			Keys->Step();
		}
		Foot.Step();
		ButtonLine.Step();
		Question.Step();
		Message.Step();
		Results.Step();
		Signs.Step();
		if (RoundMap != nullptr)
		{
			RoundMap->Step();
		}
		Banner.Step();
		LevelUp.Step();
		Wipe.Step();
	}
}
