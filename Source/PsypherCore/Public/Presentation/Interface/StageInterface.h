#pragma once

#include "Presentation/Interface/ArchiveView.h"
#include "Presentation/Interface/ChainView.h"
#include "Presentation/Interface/ChoiceView.h"
#include "Presentation/Interface/CookView.h"
#include "Presentation/Interface/DamageNumberViews.h"
#include "Presentation/Interface/DifficultyView.h"
#include "Presentation/Interface/FighterView.h"
#include "Presentation/Interface/EquipView.h"
#include "Presentation/Interface/AtticView.h"
#include "Presentation/Interface/ExitSigns.h"
#include "Presentation/Interface/ItemBagView.h"
#include "Presentation/Interface/ListView.h"
#include "Presentation/Interface/ManualView.h"
#include "Presentation/Interface/MenuView.h"
#include "Presentation/Interface/MixingView.h"
#include "Presentation/Interface/PauseMenuView.h"
#include "Presentation/Interface/PlayerPanelView.h"
#include "Presentation/Interface/PortMark.h"
#include "Presentation/Interface/RefinedInClassic.h"
#include "Presentation/Interface/ResultsView.h"
#include "Presentation/Interface/RoundMapView.h"
#include "Presentation/Interface/SavesView.h"
#include "Presentation/Interface/ShapeWidget.h"
#include "Presentation/Interface/ShelfView.h"
#include "Presentation/Interface/ShopView.h"
#include "Presentation/Interface/SkillMenuView.h"
#include "Presentation/Interface/SkillScreenView.h"
#include "Presentation/Interface/StageCockpit.h"
#include "Presentation/Interface/StageRadar.h"
#include "Presentation/Interface/TextPanels.h"
#include "Presentation/Interface/TitleView.h"
#include "Presentation/Interface/WorldMapView.h"

#include <map>

namespace Psypher::Presentation
{
	/** All the stage's interface as it is drawn: the gauges, and over them the screens that are up. */
	class FStageInterface
	{
	public:
		/** The artwork is kept: every part draws from it. */
		PSYPHERCORE_API explicit FStageInterface(FInterfaceArtwork InArtwork);
		FStageInterface(const FStageInterface&) = delete;
		FStageInterface& operator=(const FStageInterface&) = delete;

		FInterfaceArtwork Artwork;
		/** The views as the picture before was drawn, taken before the stage's logic. */
		FInterfaceViews Views;

		/** The travelling cook's own sprites, on a stage he comes to. */
		PSYPHERCORE_API void SetKitchen(const FSpriteSheet& Kitchen);
		/** The common effects' sprites. */
		void SetEffects(const FSpriteSheet& Effects) { Signs.SetLights(Effects); }
		/** What her skills screen is drawn from, once the stage has her. */
		void SetSkills(const FSkillScreenArtwork& Art) { SkillArt = Art; }
		/** Where a message's reveal ends as an aside lays it out. */
		PSYPHERCORE_API float AsideRevealEnd(int32 Number) const;
		/** Where the reveal of a help at the foot ends, for a line of the game's. */
		PSYPHERCORE_API float HelpRevealEnd(int32 Number) const;
		/** Another stage of the round, by its place among them. */
		PSYPHERCORE_API void EnterStage(std::size_t Stage);
		/** The cockpit's radar, which is told of the stage she has come to. */
		FStageRadar& Radar() { return Cockpit.StageRadar(); }
		/** A round's map, made anew as a round is entered (none: it is left). */
		void SetRoundMap(std::unique_ptr<FRoundMapView> Map);
		/** One frame, after the stage's logic; StageView is the view its bodies are drawn in. */
		PSYPHERCORE_API void Update(const FRefinedPlayer& Player, const FRefinedObjects& Objects, uint32 StageView);
		PSYPHERCORE_API void Draw(FDisplayList& List);
		/** The frame's last pass. */
		PSYPHERCORE_API void Step(const FStageScreens& Screens);
		/** The same while no stage is under it: the world map or her skills, and what is told over them. */
		PSYPHERCORE_API void UpdateAway(const FRefinedPlayer& Player, const FRefinedObjects& Objects);
		PSYPHERCORE_API void DrawAway(FDisplayList& List);
		PSYPHERCORE_API void StepAway();
		/** The world map, while it is up. */
		std::unique_ptr<FWorldMapView> World;
		/** The difficulty as it is asked. */
		std::unique_ptr<FDifficultyView> Difficulty;
		/** The title; and the picture the saved games are listed over, wherever they are. */
		std::unique_ptr<FTitleView> Title;
		std::optional<FSpriteSheet> SavesSheet;
		/** The port's mark on the title, there once its menu is; and its pictures. */
		std::unique_ptr<FPortMark> Mark;
		uint32 MarkPictures = 0;
		/** Who is sent to one of the last battles, as it is chosen. */
		std::unique_ptr<FFighterView> Fighter;
		/** The manual's pages that are read, by their numbers. */
		std::map<int32, uint32> ManualPictures;
		/** The picture of the trophy chosen in their list, and whether it is earned: dim until then (none: nothing is shown). */
		struct FTrophyPicture
		{
			uint32 Set = 0;
			bool bEarned = false;
		};
		std::optional<FTrophyPicture> TrophyShown;
		/** Her books. */
		FBooksView Books;
		/** The archive of the story, while it is up. */
		const FArchiveView* StoryArchive() const { return Archive.get(); }

	private:
		/** Her bag as her menu or an exchange shows it, and the item boxes. */
		void FollowBags(const FInterfaceFrame& Frame);
		/** What a menu has told of its buttons and of the item chosen. */
		void FollowTold(const FItemMenu& Menu, const FInterfaceFrame& Frame, bool bNamesButtons);
		/** The equipment screen and its buttons. */
		void FollowEquipment(const FInterfaceFrame& Frame);
		/** The help of the lesson that runs. */
		void FollowLesson(const FRefinedObjects& Objects);
		/** The skills screen, its view made anew with each, and its keys. */
		void FollowSkills(const FRefinedPlayer& Player, const FRefinedObjects& Objects);
		/** The saved games, their list made anew with each screen and gone a moment after it. */
		void FollowSaves(const FRefinedObjects& Objects);
		void FollowMark(const FStageScreens& Screens);
		/** The options' menu, which the title has too, and what it has opened. */
		void FollowOptions(const FRefinedObjects& Objects);
		void DrawOptions(FDisplayList& List);
		void StepOptions();
		void FollowArchive(const FRefinedObjects& Objects);
		/** The lines to choose from, while there are any: the scene's, or the archive's. */
		void FollowChoice(const FRefinedObjects& Objects);
		/** What she may do where she stands, while no menu is up. */
		void FollowHints(const FInterfaceFrame& Frame);

		/** What a menu or a message over the stage holds and hides. */
		void FollowHold(const FStageScreens& Screens);
		/** Classic's gauges in the place of its own, if the player has them so. */
		void ChooseStyle(const FRefinedObjects& Objects);
		void FollowStyle(const FInterfaceFrame& Frame, float Beside, bool bGauges);

		std::unique_ptr<FRoundMapView> RoundMap;
		FStageCockpit Cockpit;
		std::unique_ptr<FRefinedInClassic> InClassic;
		/** Her menu's ring, and the one of the keys a door or a chest asks for. */
		FItemRingView Ring;
		std::unique_ptr<FItemRingView> Keys;
		/** Her menu's bag, and the box she sells from; her bag and a box side by side. */
		FItemBagView Bag, Box;
		FExchangeView Exchange;
		bool bExchangeUp = false;
		/** It has followed a frame of the stage: none of it is placed before. */
		bool bFollowed = false;
		/** A menu or a message holds what stands over the stage, and her gauges with it. */
		bool bHeld = false, bGaugesHeld = false;
		FPalletView Seeds, Food, Accessories;
		FMixingView Mixing;
		FEquipView Equipment;
		FPauseMenuView Pause;
		FPlayerPanelView PlayerPanel;
		FMenuView Retry, WayBack, OptionsMenu, SystemMenu, AtticMenu;
		/** The settings or the buttons, made anew with each list that is opened; and the manual. */
		std::unique_ptr<FListView> Listed;
		const FListScreen* ListFollowed = nullptr;
		std::unique_ptr<FManualView> Manual;
		FPictureWidget TrophyPicture;
		FSkillMenuView SkillMenu;
		std::optional<FSkillScreenArtwork> SkillArt;
		std::unique_ptr<FSkillScreenView> Skills;
		const FSkillScreen* SkillsFollowed = nullptr;
		std::unique_ptr<FSavesView> Saves;
		std::unique_ptr<FArchiveView> Archive;
		std::unique_ptr<FChoiceView> Choice;
		FShopView Shop;
		bool bShopUp = false;
		/** The travelling cook's menu, on a stage he comes to. */
		std::unique_ptr<FCookView> Cook;
		FFootHelp Foot;
		FKeyLine ButtonLine;
		FDialogView Message, Question;
		/** Her chain, the numbers of what bodies lose and regain, and a battle's results once it is won. */
		FChainView Chain;
		FDamageNumberViews Numbers;
		FResultsView Results;
		FExitSigns Signs;
		/** What is told of Alice's attic, while she is in it: the gauges are gone meanwhile. */
		std::unique_ptr<FAtticView> Attic;
		void FollowAttic(const FInterfaceFrame& Frame);
		/** The words that come up as a stage opens, those of a level gained, and what closes over it all as it is left. */
		FSpriteWidget Banner, LevelUp, Wipe;
		uint32 LevelsShown = 0;
	};
}
