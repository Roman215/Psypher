#pragma once

#include "Simulation/Interface/BookFade.h"
#include "Simulation/Interface/ArchiveScreen.h"
#include "Simulation/Interface/BookshelfScreen.h"
#include "Simulation/Interface/ButtonsScreen.h"
#include "Simulation/Interface/ChainCounter.h"
#include "Simulation/Interface/CheckPointScreen.h"
#include "Simulation/Interface/ChoiceDialog.h"
#include "Simulation/Interface/CookMenu.h"
#include "Simulation/Interface/DamageNumbers.h"
#include "Simulation/Interface/DifficultyScreen.h"
#include "Simulation/Interface/EquipScreen.h"
#include "Simulation/Interface/ExchangeScreen.h"
#include "Simulation/Interface/ExperienceGauge.h"
#include "Simulation/Interface/FighterScreen.h"
#include "Simulation/Interface/ItemMenu.h"
#include "Simulation/Interface/ItemPallet.h"
#include "Simulation/Interface/MagicMix.h"
#include "Simulation/Interface/ManualScreen.h"
#include "Simulation/Interface/MessageDialog.h"
#include "Simulation/Interface/PauseMenu.h"
#include "Simulation/Interface/PlayerPanel.h"
#include "Simulation/Interface/PortOptionsScreen.h"
#include "Simulation/Interface/ResultsScreen.h"
#include "Simulation/Interface/RoundMapScreen.h"
#include "Simulation/Interface/ModsScreen.h"
#include "Simulation/Interface/SavedGamesScreen.h"
#include "Simulation/Interface/SavesScreen.h"
#include "Simulation/Interface/ScreenFade.h"
#include "Simulation/Interface/ScreenWipe.h"
#include "Simulation/Interface/SettingsScreen.h"
#include "Simulation/Interface/ShopScreens.h"
#include "Simulation/Interface/SimpleMenu.h"
#include "Simulation/Interface/SkillMenu.h"
#include "Simulation/Interface/SkillScreen.h"
#include "Simulation/Interface/StageBanner.h"
#include "Simulation/Interface/TitleScreen.h"
#include "Simulation/Interface/TrophiesScreen.h"
#include "Simulation/Interface/UpdatesScreen.h"
#include "Simulation/Interface/WindowScreen.h"
#include "Simulation/Interface/WorldMapScreen.h"

#include <memory>

namespace Psypher
{
	/**
	 * The in-stage interface's screens, in the order they run: the item menu with its views and what it brings up (the
	 * mixing, the pallets, the equipment), the travelling cook's menu, a merchant's shop, her item box, the round's map and
	 * its check points, then the question and the message over them; her experience, her chain and the numbers of the
	 * battle, and its results; the pause menu with its retry, its way back, its options and its system menu, what those open
	 * and the skills screen it makes, and the skill menu; her shelf of books and the story's archive; the words that come up
	 * once; and the wipe and the fades over the whole of it.
	 */
	class PSYPHERCORE_API FStageScreens
	{
	public:
		FItemMenu Menu;
		FMagicMix Mix;
		FSeedPallet Seeds;
		FFoodPallet Food;
		FAccessoryPallet Accessories;
		FEquipScreen Equip;
		FCookMenu Cook;
		/** The item menu of her keys: there from the first time a door or a locked chest asks for one until it has been held
		 * up. */
		std::unique_ptr<FItemMenu> Keys;
		void MakeKeys(std::span<const int32> RoundKeys);
		/** There while a merchant keeps it. */
		std::unique_ptr<FShopScreen> Shop;
		/** Her bag beside her item box: there with a shop, or while an item box is open. */
		std::unique_ptr<FExchangeScreen> Exchange;
		/** A shop made with its exchange, and both gone. */
		void MakeShop(FRefinedPlayer& Player);
		void EndShop();
		/** The exchange there is, or one made over her bag and her box as they are. */
		FExchangeScreen& MakeExchange(FRefinedPlayer& Player);
		FRoundMapScreen Map;
		FCheckPointScreen CheckPoints;
		FQuestionDialog Question;
		FMessageDialog Message;
		FExperienceGauge Experience;
		FChainCounter Chain;
		FDamageNumbers Numbers;
		FResultsScreen Results;
		FPauseMenu Pause;
		/** The pause menu's retry and its way back. */
		FSimpleMenu Retry{FSimpleMenu::EKind::Retry}, WayBack{FSimpleMenu::EKind::Home};
		/** Its options, which the title has too, and its system menu. */
		FSimpleMenu OptionsMenu{FSimpleMenu::EKind::Options}, SystemMenu{FSimpleMenu::EKind::System};
		/** The attic's, which has no pause menu. */
		FSimpleMenu AtticMenu{FSimpleMenu::EKind::Attic};
		/** What the options open: a list of settings, the buttons, the manual, the window's, the port's own lists, the trophies, the saved games, the mods, the updates. Each is
		 * there from its opening until it has closed. */
		std::unique_ptr<FSettingsScreen> Settings;
		std::unique_ptr<FButtonsScreen> Buttons;
		std::unique_ptr<FManualScreen> Manual;
		std::unique_ptr<FWindowScreen> WindowSettings;
		std::unique_ptr<FPortOptionsScreen> PortOptions;
		std::unique_ptr<FTrophiesScreen> Trophies;
		std::unique_ptr<FSavedGamesScreen> SavedGames;
		std::unique_ptr<FModsScreen> ModsPage;
		std::unique_ptr<FUpdatesScreen> UpdatesPage;
		/** The pages the manual has (none: it is not opened). */
		int32 ManualPages = 0;
		/** The trophies the player's copy lists (none: the options have no page of them). */
		int32 TrophyCount = 0;
		/** The PS3's notice is there to tell of one. */
		bool bTrophyDress = false;
		/** Gwendolyn's dress is the player's to choose. */
		bool bHasDress = false;
		/** The window the game is played in (none: one that is not the game's to change). */
		IGameWindow* Window = nullptr;
		/** The player's mods (none: the options have no page of them). */
		IGameMods* Mods = nullptr;
		/** The port's versions (none: the title tells of none, and the options have no page of them). */
		IGameUpdates* Updates = nullptr;
		void OpenSettings(FSettingsScreen::EKind Kind);
		void OpenButtons();
		void OpenManual();
		void OpenWindowSettings();
		void OpenPortOptions(FPortOptionsScreen::EKind Kind);
		void OpenTrophies();
		void OpenSavedGames();
		void OpenMods();
		void OpenUpdates();
		/** The one of them that is a list (none: none is up). */
		const FListScreen* OptionsList() const;
		bool OptionsUp() const { return OptionsList() != nullptr || Manual != nullptr; }
		FPlayerPanel PlayerPanel;
		/** The skills screen: there from its making until it has closed again, made from her tree and its sheets, which
		 * the stage gives (none: it is not made). */
		std::unique_ptr<FSkillScreen> Skills;
		const FAbilityTree* SkillTree = nullptr;
		FSkillScreenSheets SkillSheets;
		/** Made by the pause menu, over the stage but not in play; in play only as a round's change opens it, which tells
		 * of a skill found pending and may begin lesson 7. */
		FSkillScreen* MakeSkills(FScreenFrame& Frame, bool bInPlay = false);
		FSkillMenu SkillMenu;
		FStageBanner Banner;
		FLevelUpWords LevelUp;
		FScreenWipe Wipe;
		FScreenFade Fade;
		FScreenCrossFade CrossFade;
		/** Her shelf of books, and the page of a text found: each there from its opening until it has closed; and the leaves
		 * the shelf is gone to behind. */
		std::unique_ptr<FBookshelfScreen> Shelf;
		std::unique_ptr<FTextPageScreen> TextPage;
		FBookFade Leaves;
		void OpenShelf(const FBookshelfScreen::FOpening& Opening);
		void OpenTextPage(int32 Entry);
		/** The archive of the story: there from its opening until it has closed. */
		std::unique_ptr<FArchiveScreen> Archive;
		void OpenArchive(FStoryArchive& Story, FArchiveScreen::EFrom From, bool bBack);
		/** The book being read in either (none: none is). */
		FBookReading* Reading() const;
		/** The world map: there while no stage is, from the round left until the next. */
		std::unique_ptr<FWorldMapScreen> World;
		/** The difficulty asked, before the first chapter of a game. */
		std::unique_ptr<FDifficultyScreen> Difficulty;
		std::unique_ptr<FTitleScreen> Title;
		/** Who is sent to one of the last battles. */
		std::unique_ptr<FFighterScreen> Fighter;
		/** The list of the saved games, over the title or over a stage; and the places they lie in, with the game in play
		 * (none: nothing is saved). */
		std::unique_ptr<FSavesScreen> Saves;
		ISavePlaces* Places = nullptr;
		/** Lines to choose one from. */
		std::unique_ptr<FChoiceDialog> Choice;

		/** Any of them is up (her experience aside), or coming up: the hints over the stage are not drawn under them. */
		bool AnyUp() const;
		/** The options are being set: they are not to be saved yet. */
		bool SetsOptions() const
		{
			return Settings != nullptr || Buttons != nullptr || WindowSettings != nullptr || PortOptions != nullptr || UpdatesPage != nullptr;
		}
		/** The cockpit put away, with the guards' gauges and the name of what is in reach, until it is brought back; and for
		 * this frame alone. */
		bool bCockpitAway = false, bCockpitAwayNow = false;
		bool CockpitAway() const { return bCockpitAway || Shelf != nullptr; }
		/** The frame's inputs stand as they were (while a mixing is under way): whoever advances them waits. */
		bool bInputsHeld = false;

		/** The sprites the screens open and close by. */
		void SetAnimations(const FSpriteAnimationSet* Set);
		const FSpriteAnimationSet* InterfaceAnimations() const { return Animations; }
		/** A menu or a message holds what stands over the stage: it goes on no more and is not seen. Under some her gauges go on. */
		void HoldForMenu(bool bHold, bool bGaugesGoOn = false);
		bool Held() const { return Chain.bHeld; }
		bool CockpitHeld() const { return Experience.bWindowHeld; }
		/** A menu is up, whatever it holds: the radar, the small map, the names over things and the banner are not seen. */
		bool bUnderMenu = false;
		/** One frame of every screen, after the objects' logic. */
		void Logic(FRefinedObjects& Objects, FRefinedPlayer& Player, FLogicalInputs& Inputs);
		/** Before the frame is drawn: what is drawn just as it is posed here, not by a view of its own. */
		void PosePictures();
		/** The frame's last pass. */
		void Finish();
		/** The same while no stage is under them: the title, the world map or her skills, a choice,
		 * a question and a message over them. */
		void LogicAway(FRefinedObjects& Objects, FRefinedPlayer& Player, FLogicalInputs& Inputs);
		void FinishAway();

	private:
		/** The skills screen and what the options opened go once they have shut again; whoever made them finds them gone the
		 * next frame. */
		void LetGo();
		void StepFades();

		const FSpriteAnimationSet* Animations = nullptr;
		/** The skills screen has opened since it was made. */
		bool bSkillsUp = false;
	};
}
