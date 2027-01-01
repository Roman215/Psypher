#include "Simulation/Interface/StageScreens.h"

#include "Simulation/Objects/RefinedObjects.h"

#include <algorithm>
#include <array>
#include <type_traits>

namespace Psypher
{
	namespace
	{
		template <class FScreens, class FVisit>
		void EachScreen(FScreens& Screens, FVisit&& Visit)
		{
			using FScreen = std::conditional_t<std::is_const_v<FScreens>, const FInterfaceScreen, FInterfaceScreen>;
			const std::array<FScreen*, 35> All = {&Screens.Menu, &Screens.Mix, &Screens.Seeds, &Screens.Food,
				&Screens.Accessories, &Screens.Equip, &Screens.Cook, Screens.Shop.get(), Screens.Exchange.get(),
				Screens.Keys.get(), &Screens.Map, &Screens.CheckPoints, &Screens.Question, &Screens.Message,
				&Screens.Experience, &Screens.Results, &Screens.Pause, &Screens.PlayerPanel,
				// The saves' before the system menu, which puts them away.
				&Screens.Retry, &Screens.WayBack, &Screens.OptionsMenu, &Screens.AtticMenu, Screens.Settings.get(), Screens.Buttons.get(),
				Screens.Manual.get(), Screens.WindowSettings.get(), Screens.PortOptions.get(), Screens.Trophies.get(), Screens.Saves.get(),
				&Screens.SystemMenu, Screens.Skills.get(), &Screens.SkillMenu,
				Screens.Shelf.get(), Screens.TextPage.get(), Screens.Archive.get()};
			for (FScreen* Screen : All)
			{
				if (Screen != nullptr)
				{
					Visit(*Screen);
				}
			}
		}

		/** Those that are up without a stage. */
		template <class FScreens, class FVisit>
		void EachAway(FScreens& Screens, FVisit&& Visit)
		{
			// The saves' before the title and the fighters, which put them away.
			const std::array<FInterfaceScreen*, 21> All = {Screens.World.get(), Screens.Difficulty.get(), Screens.Saves.get(),
				Screens.Title.get(), Screens.Fighter.get(), &Screens.OptionsMenu, Screens.Settings.get(), Screens.Buttons.get(),
				Screens.Manual.get(), Screens.WindowSettings.get(), Screens.PortOptions.get(), Screens.Trophies.get(), Screens.SavedGames.get(), Screens.ModsPage.get(), Screens.UpdatesPage.get(), Screens.Choice.get(), Screens.Shelf.get(), Screens.TextPage.get(), &Screens.Question, &Screens.Message, Screens.Skills.get()};
			for (FInterfaceScreen* Screen : All)
			{
				if (Screen != nullptr)
				{
					Visit(*Screen);
				}
			}
		}
	}

	void FStageScreens::SetAnimations(const FSpriteAnimationSet* Set)
	{
		Animations = Set;
		EachScreen(*this, [Set](FInterfaceScreen& Screen) { Screen.SetAnimations(Set); });
		Banner.SetAnimations(Set);
		LevelUp.SetAnimations(Set);
		Wipe.SetAnimations(Set);
		Leaves.SetAnimations(Set);
	}

	bool FStageScreens::AnyUp() const
	{
		bool bUp = false;
		EachScreen(*this, [this, &bUp](const FInterfaceScreen& Screen)
		{
			bUp |= &Screen != &Experience && !Screen.Closed() && Screen.Step() != ScreenStep::Made && Screen.Step() != ScreenStep::Closing;
		});
		return bUp;
	}

	void FStageScreens::MakeKeys(std::span<const int32> RoundKeys)
	{
		if (Keys == nullptr)
		{
			Keys = std::make_unique<FItemMenu>(EMenuMode::Keys);
			Keys->SetAnimations(Animations);
			Keys->Ring.RoundKeys = RoundKeys;
		}
	}

	void FStageScreens::MakeShop(FRefinedPlayer& Player)
	{
		Shop = std::make_unique<FShopScreen>();
		Shop->SetAnimations(Animations);
		MakeExchange(Player);
	}

	void FStageScreens::EndShop()
	{
		Shop.reset();
		Exchange.reset();
	}

	FExchangeScreen& FStageScreens::MakeExchange(FRefinedPlayer& Player)
	{
		if (Exchange == nullptr)
		{
			Exchange = std::make_unique<FExchangeScreen>(Player);
			Exchange->SetAnimations(Animations);
		}
		return *Exchange;
	}

	FSkillScreen* FStageScreens::MakeSkills(FScreenFrame& Frame, bool bInPlay)
	{
		if (SkillTree == nullptr || SkillSheets.Common == nullptr)
		{
			return nullptr;
		}
		Skills = std::make_unique<FSkillScreen>(*SkillTree, SkillSheets, Frame, bInPlay);
		bSkillsUp = false;
		return Skills.get();
	}

	void FStageScreens::OpenSettings(FSettingsScreen::EKind Kind)
	{
		Settings = std::make_unique<FSettingsScreen>(Kind);
		Settings->SetAnimations(Animations);
		Settings->Open();
	}

	void FStageScreens::OpenButtons()
	{
		Buttons = std::make_unique<FButtonsScreen>();
		Buttons->SetAnimations(Animations);
		Buttons->Open();
	}

	void FStageScreens::OpenManual()
	{
		if (0 < ManualPages)
		{
			Manual = std::make_unique<FManualScreen>(ManualPages);
			Manual->Open();
		}
	}

	void FStageScreens::OpenWindowSettings()
	{
		WindowSettings = std::make_unique<FWindowScreen>();
		WindowSettings->SetAnimations(Animations);
		WindowSettings->Open();
	}

	void FStageScreens::OpenPortOptions(FPortOptionsScreen::EKind Kind)
	{
		PortOptions = std::make_unique<FPortOptionsScreen>(Kind);
		PortOptions->SetAnimations(Animations);
		PortOptions->Open();
	}

	const FListScreen* FStageScreens::OptionsList() const
	{
		const std::array<const FListScreen*, 8> Lists = {Buttons.get(), Settings.get(), WindowSettings.get(), PortOptions.get(), Trophies.get(),
			SavedGames.get(), ModsPage.get(), UpdatesPage.get()};
		const auto Found = std::ranges::find_if(Lists, [](const FListScreen* List) { return List != nullptr; });
		return Found != Lists.end() ? *Found : nullptr;
	}

	void FStageScreens::OpenTrophies()
	{
		Trophies = std::make_unique<FTrophiesScreen>(TrophyCount);
		Trophies->SetAnimations(Animations);
		Trophies->Open();
	}

	void FStageScreens::OpenSavedGames()
	{
		SavedGames = std::make_unique<FSavedGamesScreen>();
		SavedGames->SetAnimations(Animations);
		SavedGames->Open();
	}

	void FStageScreens::OpenMods()
	{
		ModsPage = std::make_unique<FModsScreen>();
		ModsPage->SetAnimations(Animations);
		ModsPage->Open();
	}

	void FStageScreens::OpenUpdates()
	{
		UpdatesPage = std::make_unique<FUpdatesScreen>();
		UpdatesPage->SetAnimations(Animations);
		UpdatesPage->Open();
	}

	void FStageScreens::OpenShelf(const FBookshelfScreen::FOpening& Opening) { Shelf = std::make_unique<FBookshelfScreen>(Opening); }

	void FStageScreens::OpenTextPage(int32 Entry) { TextPage = std::make_unique<FTextPageScreen>(Entry); }

	void FStageScreens::OpenArchive(FStoryArchive& Story, FArchiveScreen::EFrom From, bool bBack)
	{
		Archive = std::make_unique<FArchiveScreen>(Story, From, bBack);
	}

	FBookReading* FStageScreens::Reading() const
	{
		return Shelf != nullptr && Shelf->Reading() != nullptr ? Shelf->Reading() : TextPage != nullptr ? TextPage->Reading() : nullptr;
	}

	void FStageScreens::HoldForMenu(bool bHold, bool bGaugesGoOn)
	{
		Experience.bPaused = Chain.bHeld = bHold;
		Experience.bWindowHeld = bHold && !bGaugesGoOn;
	}

	void FStageScreens::Logic(FRefinedObjects& Objects, FRefinedPlayer& Player, FLogicalInputs& Inputs)
	{
		FScreenFrame Frame{*this, Objects, Player, Inputs};
		Experience.UpdateWindow(Player, Objects.Parameters(), Objects.Settings.Options.bNoExperience);
		EachScreen(*this, [&Frame](FInterfaceScreen& Screen) { Screen.Logic(Frame); });
		LetGo();
		Chain.Logic();
		Wipe.Step();
		StepFades();
	}

	void FStageScreens::LetGo()
	{
		const auto GoesOnceClosed = [](auto& Screen)
		{
			if (Screen != nullptr && Screen->Closed())
			{
				Screen.reset();
			}
		};
		GoesOnceClosed(Settings);
		GoesOnceClosed(Buttons);
		GoesOnceClosed(Manual);
		GoesOnceClosed(WindowSettings);
		GoesOnceClosed(PortOptions);
		GoesOnceClosed(Trophies);
		GoesOnceClosed(SavedGames);
		GoesOnceClosed(ModsPage);
		GoesOnceClosed(UpdatesPage);
		GoesOnceClosed(Shelf);
		GoesOnceClosed(TextPage);
		GoesOnceClosed(Archive);
		if (Skills != nullptr)
		{
			if (!Skills->Closed())
			{
				bSkillsUp = true;
			}
			else if (bSkillsUp)
			{
				Skills.reset();
			}
		}
	}

	void FStageScreens::LogicAway(FRefinedObjects& Objects, FRefinedPlayer& Player, FLogicalInputs& Inputs)
	{
		FScreenFrame Frame{*this, Objects, Player, Inputs};
		EachAway(*this, [&Frame](FInterfaceScreen& Screen) { Screen.Logic(Frame); });
		LetGo();
		StepFades();
	}

	void FStageScreens::StepFades()
	{
		Fade.Step();
		CrossFade.Step();
		Leaves.Logic();
	}

	void FStageScreens::FinishAway()
	{
		EachAway(*this, [](FInterfaceScreen& Screen) { Screen.Finish(); });
		Leaves.Finish();
	}

	void FStageScreens::PosePictures()
	{
		if (Skills != nullptr)
		{
			Skills->PosePictures();
		}
	}

	void FStageScreens::Finish()
	{
		bCockpitAwayNow = false;
		Experience.FadeWindow();
		EachScreen(*this, [](FInterfaceScreen& Screen) { Screen.Finish(); });
		Chain.Finish();
		Banner.Finish();
		LevelUp.Finish();
		Wipe.Finish();
		Leaves.Finish();
	}
}
