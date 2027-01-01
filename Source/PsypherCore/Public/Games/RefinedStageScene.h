#pragma once

#include "Formats/AbilityTree.h"
#include "Formats/ItemTree.h"
#include "Formats/RefinedTables.h"
#include "Games/ButtonPages.h"
#include "Games/ClassicScenes.h"
#include "Games/GameFiles.h"
#include "Games/PlayedGame.h"
#include "Games/RefinedSpriteResource.h"
#include "Games/RefinedStageObjects.h"
#include "Games/RefinedStageSound.h"
#include "Games/SceneResources.h"
#include "Games/GameSaves.h"
#include "Games/TrophyNotices.h"
#include "Input/HeartBeat.h"
#include "Presentation/FarLanes.h"
#include "Presentation/GwendolynsDress.h"
#include "Presentation/DisplayList.h"
#include "Presentation/Interface/PassingPicture.h"
#include "Presentation/Interface/SceneCardView.h"
#include "Presentation/Interface/StaffRollView.h"
#include "Presentation/SceneryLane.h"
#include "Presentation/StageScenery.h"
#include "Simulation/Interface/TitleScreen.h"
#include "Simulation/MapTreasure.h"
#include "Simulation/Objects/Attic.h"
#include "Simulation/Objects/StageExits.h"
#include "Simulation/Objects/StageFixtures.h"
#include "Simulation/Player/PlayerRecord.h"
#include "Simulation/Random/LibraryRandom.h"
#include "Simulation/RoundMemory.h"
#include "Simulation/RoundStages.h"
#include "Simulation/StageCamera.h"
#include "Simulation/StageLayers.h"
#include "Simulation/Story/GameSave.h"
#include "Simulation/Story/Story.h"
#include "Simulation/Story/StoryArchive.h"

#include <array>
#include <deque>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace Psypher
{
	/** The round a map stage is played in: the player's character, the round's number (by its area of the world: 1
	 * Valentine, 2 Elrit, 3 Winterhorn, 4 Nebulapolis, 5 Volkenon, 6 Ringford, 7 Endelphia, 8 Titania), the chapter the
	 * character's story has come to as play begins (0 the prologue), and the round's second flag (its first is the map
	 * stage's own). */
	struct FStageRound
	{
		int32 Character = 0;
		int32 Number = 1;
		uint32 Entry = 0;
		bool bFlag1 = false;
		/** The player's options; the scenes follow the voices of their language, whose timing is their own. */
		FGameOptions Options;
		/** The difficulty the play is set to. */
		EDifficulty Difficulty = EDifficulty::Normal;
	};

	/** The file of a character's round, by its number (9 the travellers' town, 12 the lessons'; empty: their story has
	 * none there). */
	PSYPHERCORE_API std::string RoundFile(int32 Character, int32 Number);

	/** The number a stage's file is named with: the digits after "Area" in its name (without it, those it starts with), none
	 * counting as 0. */
	int32 StageFileNumber(std::string_view StagePath);

	/** Where the scene's camera is asked to look this tick, before the stage confines it, while no player is on the
	 * stage (with her, the stage's own camera follows her). */
	struct FStageSceneCamera
	{
		FStageCameraPose Target{0.0f, 0.0f, 1.0f};
		std::array<float, 2> DrawOffset{};
	};

	/**
	 * A Refined stage as it is drawn: its tree, layers and camera layout, its scenery bound to its animations and pictures,
	 * and each tick its camera confined and published to the lane views, its scenery's lane copies drawn and stepped, as
	 * the stage's own passes do. The display list keeps the views' settings from tick to tick. A round's scene goes from map
	 * stage to map stage with her, the round remembering how each was left.
	 */
	class FRefinedStageScene final : public IPlayedGame
	{
	public:
		/** The stage file of the bound Refined archives, with the map's display groups (all of them without a map). */
		PSYPHERCORE_API static TResult<std::unique_ptr<FRefinedStageScene>> Load(const FGameFiles& Files, EPlatform Platform,
			std::string_view StagePath, uint16 DisplayGroups = 0xffff);
		/**
		 * A round's map stage, by its label in the round's tree (none: the one the round begins on): its stage with the map's display groups, its enemy
		 * arrangement (its waves prepared for the round, the bodies they can make loaded) and the round's level, drop
		 * tier and chapter. The arrangement comes in with the player.
		 */
		PSYPHERCORE_API static TResult<std::unique_ptr<FRefinedStageScene>> LoadMapStage(const FGameFiles& Files,
			EPlatform Platform, std::string_view RoundPath, std::string_view MapLabel, const FStageRound& Round);
		/**
		 * A book opened at the chapter its story has come to: at that chapter's round, on its home stage. A new one is
		 * begun by its first lesson, on the lessons' round, unless her save (none: a new one) has it done; the lesson begins
		 * on her as she enters, marked done in her save at once, and once its round is left at its end the first chapter is
		 * begun.
		 */
		PSYPHERCORE_API static TResult<std::unique_ptr<FRefinedStageScene>> LoadBook(const FGameFiles& Files,
			EPlatform Platform, const FStageRound& Round, const FInventoryProgress* Save = nullptr);

		/** The game from its title, over the saved games in their places, which outlast it; to be heard or not. */
		PSYPHERCORE_API static TResult<std::unique_ptr<FRefinedStageScene>> LoadTitle(const FGameFiles& Files, EPlatform Platform,
			const FStageRound& Round, FGameSaves& Saves, bool bHeard = false);

		/** The player of a character (PlayerCharacter) enters, standing on the floor below the point, made with her save's
		 * progress when one is given, and the stage's camera enters at her place; from then on it follows her. */
		PSYPHERCORE_API std::optional<FError> AddPlayer(const FGameFiles& Files, EPlatform Platform, int32 Character,
			float X, float Y, float Facing, const FInventoryProgress* Save = nullptr);
		/** The player enters a round's map stage by one of its portals, by its label (none: the one the stage is begun
		 * from). */
		PSYPHERCORE_API std::optional<FError> AddPlayerAt(const FGameFiles& Files, EPlatform Platform, int32 Character,
			std::string_view Portal = {}, const FInventoryProgress* Save = nullptr);
		/** An enemy of a character type and variant enters by its entrance (readied: standing on the floor below the
		 * point), with its arrangement's drop table when it has one. */
		PSYPHERCORE_API std::optional<FError> AddEnemy(const FGameFiles& Files, EPlatform Platform, int32 Type,
			int32 Variant, float X, float Y, float Facing, std::optional<int32> DropTable = std::nullopt,
			const FEnemyEntrance& Entrance = {});

		/**
		 * The stage is to be heard: asked before anyone enters it. Each tick then leaves its length of sound in Mixed, left
		 * and right by turns at MixRate. While another stage is read between two ticks, what plays may be mixed on
		 * (`MixOn`) from another thread: WhileReading is told as that time begins and ends, and the thread is to mix within
		 * it alone.
		 */
		void Hear() { bHeard = true; }
		static constexpr uint32 MixRate = FRefinedStageSound::MixRate;
		std::span<const float> Mixed() const override { return Sound ? Sound->Mixed() : std::span<const float>(); }
		std::span<const float> MixOn() override
		{
			Sound->Mix();
			return Sound->Mixed();
		}
		const FRefinedStageSound* StageSound() const { return Sound.get(); }

		/** How strongly the pad's large motor turns now, of 255. */
		uint8 Shakes() const override { return Shaking; }

		/** The window's shape may be set among the options (none: it may not). */
		PSYPHERCORE_API void SetGameWindow(IGameWindow* Given) override;
		/** The mods on the page of them (none: there is no such page). */
		PSYPHERCORE_API void SetGameMods(IGameMods* Given) override;
		/** The port's versions on the title and the page of them (none: they are not told of). */
		PSYPHERCORE_API void SetGameUpdates(IGameUpdates* Given) override;
		/** The options as they stand are kept, though their list may be up still. */
		PSYPHERCORE_API void KeepOptions() override;

		/** She is saved where the pause menu would open, in a battle as she came onto the stage; in the attic the game is, as it stands. */
		PSYPHERCORE_API void QuickSave() override;
		PSYPHERCORE_API bool MayQuickLoad() override;
		void GoToQuickSave() override { bToQuickSave = true; }
		/** The port's line that is told over the game now (none: nothing is). */
		std::optional<int32> TellsLine() const { return Notices.LineTold(); }

		/** How wide the window is for its height: where it is wider than the original's screen, and the player's choice is to fill it,
		 * the stage is drawn farther to both sides, up to twice as far. Play goes by the original's view all the same. */
		PSYPHERCORE_API void SetWindow(float WidthOverHeight) override;

		/** One tick: the objects' frame, the camera, then each lane's scenery in entry order and the objects; the frame
		 * it draws. */
		PSYPHERCORE_API Presentation::FDisplayFrame Tick(const FStageSceneCamera& Camera,
			const FStageControls& Controls = {});
		Presentation::FDisplayFrame Step(const FPadState& Held) override { return Tick({}, Held); }

		/** The trophies earned that have not been told of yet, in their order; and the one a notice tells of now. */
		const std::deque<int32>& NewTrophies() const { return Notices.Waits(); }
		const std::optional<int32>& TrophyTold() const { return Notices.Told(); }
		/** One told of as if it had just been earned. */
		void TellTrophy(int32 Number) { Notices.Tell({&Number, 1}); }
		/** The PS3's dress, which the notices are shown in from the next on; without it they are plain. */
		void DressNotices(std::shared_ptr<const Presentation::FNoticeDress> Dress) override { Notices.Dress(std::move(Dress)); }

		/** Between two ticks: once she has left the stage and the screen has gone dark, the stage she goes to is loaded and she
		 * comes out on it; a round left for the world brings up its map, and a place taken there the round gone to. Nothing
		 * while the stage, or what is up in its stead, is played. */
		PSYPHERCORE_API std::optional<FError> GoOn(const FGameFiles& Files, EPlatform Platform);
		std::optional<FError> GoOn(const FGameFiles& Files) override { return GoOn(Files, Files.Platform()); }
		/** The game played from now on, its books opened as they were left; its saves are looked to for what has been done
		 * before (none: nothing has). */
		void Play(std::unique_ptr<FGameSave> InGame, FGameSaves* InSaves = nullptr)
		{
			Game = std::move(InGame);
			Saves = InSaves;
			MakePlaces();
		}
		const FGameSave* PlayedGame() const { return Game.get(); }
		/** The title, over the saved games: whatever is up is left for it, and the game in play dropped. A game begun there or
		 * loaded is gone on with; left alone, the title shows the game's scenes by turns. */
		PSYPHERCORE_API std::optional<FError> OpenTitle(const FGameFiles& Files, EPlatform Platform);
		/** What was taken on the title that is not the scene's to do (the options: another language, or other mods, for which all is read anew); the title
		 * stays as it is until it is opened anew. */
		std::optional<ETitleItem> TitleLeftFor() const { return Away == EAway::Title ? TitleTook : std::nullopt; }
		std::optional<ELeftFor> LeftFor() const override
		{
			const std::optional<ETitleItem> Took = TitleLeftFor();
			return !Took ? std::nullopt : std::optional(*Took == ETitleItem::Classic ? ELeftFor::Classic
				: *Took == ETitleItem::Options ? ELeftFor::Refined : ELeftFor::Nowhere);
		}
		/** A book of the game opened, whatever is up left for it: gone on with where it was left, or begun with its plate and its
		 * first scenes. */
		PSYPHERCORE_API std::optional<FError> OpenBook(const FGameFiles& Files, EPlatform Platform, int32 Book);
		/** Alice's attic, where the game's books lie: she comes in by its door, or out of the book played last. Once she has opened
		 * a book there it is gone on with, or begun. Until its first book has been picked up, the voices' language is asked on
		 * the way there; and the first time, the game's own sign is shown before it. */
		PSYPHERCORE_API std::optional<FError> OpenAttic(const FGameFiles& Files, EPlatform Platform, bool bOutOfBook);
		/** The book played put down in the game as it stands, she where she is (or at the place given). */
		PSYPHERCORE_API void KeepBook(std::optional<FGameSave::FPlace> Place = std::nullopt);

		/** She is on no stage: the story's scenes play, the world map is up, her skills as a chapter turns, what a book begins
		 * with, or the card before a stage. */
		bool IsAway() const { return Away != EAway::No; }
		const FWorldMapScreen* WorldMap() const { return StageObjects ? StageObjects->Objects().Screens.World.get() : nullptr; }
		/** An event of the story comes at once: its scenes play, and she comes onto the stage she is on anew. */
		PSYPHERCORE_API std::optional<FError> PlayStory(const FGameFiles& Files, EPlatform Platform, int32 Number);
		/** The scenes of the story that play (none: null); and they are passed over, as a player may choose to. */
		const FClassicScenes* StoryScenes() const { return StoryPlay.get(); }
		void PassOverScenes()
		{
			if (StoryPlay != nullptr) { StoryPlay->Skip(true); }
			if (Passing != nullptr) { Passing->End(); }
			if (PlaceCard != nullptr) { PlaceCard->End(); }
		}
		/** The card before a stage, a book's plate or the game's own sign is up in the stage's stead. */
		bool ShowsCard() const { return Away == EAway::Card || Away == EAway::Plate || Away == EAway::Sign; }
		const Presentation::FSceneCardView* Card() const { return PlaceCard.get(); }
		/** What she is on, or is away at: counted up each time that changes, and as another of the story's scenes is read. */
		uint32 Entries() const override { return EntryCount; }
		/** The story of her book, as far as she has brought it. */
		const FStory& StoryNow() const { return Story; }
		/** The map stage played, by its place among the round's, and the round's stages (none: a stage without a map). */
		std::size_t MapStage() const { return StageIndex; }
		const FRoundStages* Stages() const { return RoundStages.get(); }
		const FRoundMemory& Memory() const { return RoundMemory; }
		const FStageRound& PlayedRound() const { return Round; }
		/** The player's options, as the screens have them set. */
		const FGameOptions& Options() const override { return Round.Options; }
		bool TellsStory() const override { return Away == EAway::Sign || (Away == EAway::Story && StoryPlay != nullptr && StoryPlay->Question() == nullptr); }
		/** Its map stages with what their battles give this time. */
		const std::vector<FRoundRewardMap>& Rewards() const { return RoundRewards; }

		const FRefinedPlayer* Player() const { return StageObjects ? StageObjects->Player() : nullptr; }
		FRefinedPlayer* Player() { return StageObjects ? StageObjects->Player() : nullptr; }
		const FRefinedStageObjects* Objects() const { return StageObjects.get(); }
		FRefinedStageObjects* Objects() { return StageObjects.get(); }

		const FStageCameraLayout& Layout() const { return CameraLayout; }
		const FScenePictures& Pictures() const override { return ScenePictures; }
		/** The animations the scenery draws from, each with the path of its file. */
		const std::vector<std::unique_ptr<FSpriteAnimationSet>>& AnimationSets() const { return Animations.Sets(); }
		const std::vector<std::string>& AnimationFiles() const { return Animations.Paths(); }
		const FStageCameraPose& Camera() const { return Pose; }
		std::size_t SceneryCount() const { return Fixtures->Scenery.size(); }
		/** The stage's own items as they stand: their layers, what their rules have changed. */
		const FStageLayers& StageLayers() const { return *Layers; }

	private:
		FRefinedStageScene() = default;
		/** The places of the saved games over the game in play, as the screens are given them (no saves: none). */
		PSYPHERCORE_API void MakePlaces();
		/** The pages of the manual read as it nears them, and those it has left dropped. */
		std::optional<FError> ReadManual(const FGameFiles& Files);
		/** Her books' art read as it is asked for, and dropped once nothing shows it; what she has read kept for the game. */
		std::optional<FError> ReadShelf(const FGameFiles& Files);
		void LetGoOfBooks(Presentation::FShelfArtwork& Art, const FStageScreens& Screens);
		std::optional<FError> ReadBook(const FGameFiles& Files, FBookReading& Reading, Presentation::FShelfArtwork& Art);
		/** The trophies asked for since the last tick taken up: those not held yet are earned, and to be told of. */
		void TakeTrophies();
		/** The next of those to be told of, once the one before has been. */
		void TellTrophies(const FGameFiles& Files);
		/** The trophies by the pack of the player's copy, read on their first use; and their list followed while it is up: its
		 * lines as they are earned or let go, and the picture of the one chosen. */
		void ReadTrophies(const FGameFiles& Files);
		void FollowTrophies();
		/** What Gwendolyn wears where the player may choose it and has: her dress over all she does in her armour, made on its first
		 * use (null: the player's copy has it otherwise). */
		struct FOutfit
		{
			std::unique_ptr<Presentation::FDressedSprites> Dressed;
			Presentation::FCostume Costume;
		};
		FOutfit ReadHerDress(const FGameFiles& Files);
		void FollowOutfit(const FGameFiles& Files);
		/** A tick as she plays, and while she is on no stage. */
		Presentation::FDisplayFrame TickOnStage(const FStageSceneCamera& Camera, const FStageControls& Controls);
		Presentation::FDisplayFrame TickAway(const FStageControls& Controls);
		/** How the pad shakes by her POW gauge, where that is wanted and a pad is played with. */
		void Shake();
		/** The options as her screens have set them this frame taken up: for what is heard, and for the objects made from now
		 * on. */
		void FollowOptions();
		/** The texts' pictures of the buttons, as the options and the device played with have them. */
		void FollowButtons();
		/** The stage standing still behind the game's sign. */
		Presentation::FDisplayFrame TickHeld(const FStageControls& Controls);
		/** The screen the tick draws for: the window's on a stage, the original's for what is up in its stead. */
		void FitScreen();
		/** The stage's views published from its camera: the original's, which play measures by, and the picture's. */
		void PublishViews(const FStageCameraViews& Views, bool bStageActive, bool bHorizontalWall);
		void PublishViews();
		/** The stage's own items placed by the camera's views and drawn, their pictures playing on or held as they are. */
		void DrawScenery(bool bRuns);
		/** The frame of a stage: on a wider picture its far lanes go on past where they are painted to. */
		Presentation::FDisplayFrame FinishOnStage();

		/** A character's body: its animations and its picture. */
		TResult<Presentation::FSpriteSheet> LoadBody(const FGameFiles& Files, const FRefinedActorAssets& Assets,
			EKept Kept = EKept::ForStage);
		/** The sign on the radar of a body, when there is one. */
		std::optional<FError> LoadSign(const FGameFiles& Files, const FRefinedActorAssets& Assets,
			const FSpriteAnimationSet& Body, EKept Kept);
		/** The stage's small picture for the radar, and how it is cut. */
		std::optional<FError> ReadRadar(const FGameFiles& Files);
		/** The stage's pieces that break, their animations and pictures. */
		std::optional<FError> ReadPieces(const FGameFiles& Files);
		/** The bodies a character's may summon, loaded and given to the stage. */
		std::optional<FError> LoadSummoned(const FGameFiles& Files, int32 Type);
		/** What the stage is heard through (none: unheard), and its sound made: for the conversations' voices alone unless
		 * the stage is heard. */
		const FStageSounds* Heard() const { return Sound ? Sound->Stage() : nullptr; }
		std::optional<FError> PrepareSound(const FGameFiles& Files);
		/** The map stage come to as its music is chosen by, and that music taken up. */
		void EnterMusic();
		/** The player made in a form of hers, on no stage yet. */
		std::optional<FError> MakePlayer(const FGameFiles& Files, int32 Form, float X, float Y, float Facing,
			const FInventoryProgress* Save);
		/** The form the map stage has a character in. */
		int32 FormOf(int32 Character) const;
		/** She is made anew as she stood where the stage she comes to has her in another form. */
		std::optional<FError> TakeForm(const FGameFiles& Files);
		/** The stage's objects, made with the first of them. */
		std::optional<FError> PrepareObjects(const FGameFiles& Files, EPlatform Platform);
		/** The in-stage interface: its sprites, whose animations time the stage's menus too, its fonts and its lines. */
		std::optional<FError> PrepareInterface(const FGameFiles& Files);
		/** Her skills screen's tree and sprites, for the pause menu's way in; none for a character without one. */
		std::optional<FError> PrepareSkills(const FGameFiles& Files, EPlatform Platform, int32 Character);
		/** The stage file bound with its display groups (a map's, when given), its geometry and scenery. */
		std::optional<FError> BindStage(const FGameFiles& Files, EPlatform Platform, std::string_view StagePath,
			uint16 DisplayGroups);
		/** The round's tree read, and its map; one of its map stages bound, with its arrangement's tree. */
		std::optional<FError> ReadRound(const FGameFiles& Files, EPlatform Platform, std::string_view Path);
		std::optional<FError> BindMapStage(const FGameFiles& Files, EPlatform Platform, std::size_t Stage);
		/** The map stage come to read, with all it needs; what the last one alone needed is dropped. */
		std::optional<FError> ReadStage(const FGameFiles& Files, EPlatform Platform);
		/** The round entered: its battles' rewards made ready, and its map. */
		std::optional<FError> PrepareRound(const FGameFiles& Files, EPlatform Platform);
		/** The round's entry for her character at the chapter she plays. */
		std::optional<FError> ReadLevel();
		/** The round's numbers given to the map stage's objects, its exits, what grows on it. */
		std::optional<FError> PrepareMapStage(const FGameFiles& Files, EPlatform Platform);
		/** The player on the map stage, what was left on it lies there again, what grows on it has grown, and its own items
		 * and its arrangement come in; how all stood is recorded, unless she is back for a retry. */
		void EnterStage(bool bRecord);
		/** Where she comes out of an exit, and how. */
		struct FComing
		{
			std::array<float, 2> Place{};
			float Way = 1.0f;
			bool bFalls = false;
		};
		FComing ComesOutOf(const FStageExit* Exit) const;
		/** A place taken down to the floor below it. */
		std::array<float, 2> OnFloor(std::array<float, 2> Place) const;
		/** A book's story at a chapter, with the rounds of the game. */
		static TResult<FStory> ReadStory(const FGameFiles& Files, EPlatform Platform, const FStageRound& Round);
		/** A round's scene at the stage picked among its. */
		static TResult<std::unique_ptr<FRefinedStageScene>> LoadRound(const FGameFiles& Files, EPlatform Platform,
			std::string_view Path, const FStageRound& Round, FStory Story,
			const std::function<std::optional<std::size_t>(const FRoundStages&)>& Pick);
		/** The stage gone to, by its round's door she comes in by and the one that leads back (none: there is none); and how
		 * the round stands to it. */
		struct FGoing
		{
			std::optional<std::size_t> Stage, Door, Before;
			/** Another round, or the same from its beginning; one given back as it was; the chapter's aim told already. */
			bool bNewRound = false, bGivenBack = false, bLessonKept = false;
			/** The same stage again or the one before, as they were; after her death. */
			bool bRetry = false, bFelled = false;
			/** The place's card comes first. */
			bool bCard = false;
			/** Where she stands instead of at the door: the place she was saved at, and the way she faced. */
			struct FAt
			{
				std::array<float, 2> Place{};
				float Way = 1.0f;
			};
			std::optional<FAt> At;
		};
		/** On to a stage of the round, or aside from it to a lesson it asks for first. */
		std::optional<FError> ComeThrough(const FGameFiles& Files, EPlatform Platform, FGoing Going);
		/** The stage gone to read, and she comes out on it. */
		std::optional<FError> ComeTo(const FGameFiles& Files, EPlatform Platform, FGoing Going);
		/** The stage read, she comes out on it. */
		void Arrive(const FGoing& Going);
		/** She and her round are as they were kept: what a second game makes of that. */
		void BeTakenBack();
		/** The stage is a cafe, come to for the first time since the round was entered. */
		bool ComesToCafe();
		/** The card before the stage read, if it has one: she comes out on the stage once it lets the stage begin. */
		std::optional<FError> ShowCard(const FGameFiles& Files, const FGoing& Going);
		void GoOnFromCard();
		void DrawCard();
		/** A round gone to anew: from its beginning, from where the story first comes to it, on its home stage, or there by
		 * the way in from the world. */
		enum class EBeginning : uint8 { Usual, Story, Home, HomeFromWorld };
		std::optional<FError> GoToRound(const FGameFiles& Files, EPlatform Platform, int32 Number, EBeginning From,
			bool bCard = false);
		/** Another character's play taken up, on no stage yet, with what she has found. */
		std::optional<FError> ChangeCharacter(const FGameFiles& Files, EPlatform Platform, int32 Character, const FPlayerRecord& Had);
		/** What comes next, once something is over. */
		using FThen = std::function<std::optional<FError>(const FGameFiles&, EPlatform)>;
		/** Alice's play taken up, with the flags and grades of the game. */
		std::optional<FError> BecomeAlice(const FGameFiles& Files, EPlatform Platform);
		/** A book's beginning: its plate the first time, its first event, its lesson, and after that its first chapter, before
		 * which Gwendolyn's asks the difficulty. */
		std::optional<FError> BeginBook(const FGameFiles& Files, EPlatform Platform);
		/** The plate of a book that has not been opened yet, and on from it. */
		std::optional<FError> ShowPlate(const FGameFiles& Files, EPlatform Platform, int32 Book, FThen Then);
		std::optional<FError> GoOnFromPlate(const FGameFiles& Files, EPlatform Platform);
		/** What her attic holds as the game stands; and it left, with what she has seen there. */
		std::unique_ptr<FAttic> MakeAttic(bool bOutOfBook) const;
		std::optional<FError> EnterAttic(const FGameFiles& Files, EPlatform Platform);
		/** The voices' language asked before it: told of, chosen, and told as it is set. */
		void AskVoices();
		std::optional<FError> GoOnFromVoices(const FGameFiles& Files, EPlatform Platform);
		/** The game's sign over the stage she has come to, which waits behind it. */
		std::optional<FError> ShowSign(const FGameFiles& Files);
		void GoOnFromSign();
		void LeaveAttic();
		/** A frame of the game played, and the panel beside the pause menu told how the book stands. */
		void CountTime();
		std::optional<FError> BeginBooksLesson(const FGameFiles& Files, EPlatform Platform);
		std::optional<FError> GoOnFromBooksLesson(const FGameFiles& Files, EPlatform Platform);
		std::optional<FError> AskDifficulty(const FGameFiles& Files);
		std::optional<FError> GoOnFromDifficulty(const FGameFiles& Files, EPlatform Platform);
		std::optional<FError> BeginFirstChapter(const FGameFiles& Files, EPlatform Platform);
		/** The stage emptied behind her. */
		void LeaveStage();
		/** Once no stage is left behind her: the world map brought up; its answer taken; what a round's boss won over brings
		 * first; and the next thing after that. */
		std::optional<FError> GoToWorld(const FGameFiles& Files);
		std::optional<FError> GoAsAnswered(const FGameFiles& Files, EPlatform Platform, int32 Answer);
		std::optional<FError> WinRound(const FGameFiles& Files, EPlatform Platform);
		std::optional<FError> GoOnFromTurn(const FGameFiles& Files, EPlatform Platform);
		/** Between two chapters, and before the first, it is asked whether to save (nothing is without places for it), and she
		 * goes on from that. */
		std::optional<FError> OfferToSave(const FGameFiles& Files, EPlatform Platform, FThen Then);
		std::optional<FError> GoOnFromSaves(const FGameFiles& Files, EPlatform Platform);
		/** The story has turned to a chapter, or past its last. */
		void TurnChapter();
		/** What follows an event of the story, once it is over. */
		void EndEvent(int32 Number);
		/** An event of the story: its scenes play in the stage's stead, what follows it is done, and she goes on from it. */
		std::optional<FError> PlayEvent(const FGameFiles& Files, EPlatform Platform, int32 Number, FThen Then);
		/** How a script is played: whose book its cards are of; to show the game with, when any button ends it; and what those of
		 * the last books ask: who was sent to the battle (none: -1), the staff roll they come to, whether that has been seen
		 * before, and whether they may be ended; or the scene of the archive's that is played. */
		struct FScriptPlay
		{
			int32 Book = 0;
			bool bShowsGame = false;
			int32 Sent = -1;
			bool bWholeRoll = false, bRollSeen = false, bMaySkip = true;
			std::optional<FArchivedScene> Archived;
		};
		/** A script of the Classic game's plays in the stage's stead, and she goes on from it. */
		std::optional<FError> PlayScript(const FGameFiles& Files, std::string_view Script, const FScriptPlay& Play, FThen Then);

		/** What of the story may be seen again as she comes onto a stage; a scene of it played, and on from it: to the next, or
		 * back to the archive over the stage it was opened on. */
		void TellArchive();
		std::optional<FError> PlayArchived(const FGameFiles& Files);
		std::optional<FError> GoOnFromArchived(const FGameFiles& Files, EPlatform Platform);
		/** The staff roll the archive asks for, over the archive. */
		std::optional<FError> ReadArchivesRoll(const FGameFiles& Files);
		void DrawArchivesRoll();

		/** The book of the last battles or of the endings opened; an event of one of them; and what its scenes leave in the
		 * game. */
		std::optional<FError> OpenLateBook(const FGameFiles& Files, EPlatform Platform, int32 Book, int32 EndingAsked);
		std::optional<FError> PlayLateEvent(const FGameFiles& Files, int32 Book, int32 Number, FThen Then);
		void KeepScenes(const FClassicScenes& Scenes);
		/** Who goes to the next of the last battles is asked; the one chosen is sent; and the battle won. */
		std::optional<FError> AskFighter(const FGameFiles& Files);
		std::optional<FError> GoOnFromFighter(const FGameFiles& Files, EPlatform Platform);
		std::optional<FError> Send(const FGameFiles& Files, int32 Character);
		std::optional<FError> WinLastBattle(const FGameFiles& Files);
		/** An ending, the one asked for (0: the one the game has come to); the game played to its end; and the late book put
		 * down. */
		std::optional<FError> PlayEnding(const FGameFiles& Files, int32 Asked, FThen Then);
		std::optional<FError> EndGame(const FGameFiles& Files, EPlatform Platform);
		std::optional<FError> EndLateBook(const FGameFiles& Files, EPlatform Platform);
		/** A message, and on from it once it has been read. */
		std::optional<FError> Tell(int32 Message, FThen Then, int32 Item = 0);
		/** Texts the story gives her, each told of and read, and then where she goes. */
		std::optional<FError> GiveTexts(const FGameFiles& Files, EPlatform Platform, std::span<const int32> Texts, FThen Then);
		std::optional<FError> GoOnFromTold(const FGameFiles& Files, EPlatform Platform);
		std::optional<FError> GoOnFromTitle(const FGameFiles& Files, EPlatform Platform);
		/** The game loaded gone on with in the book played last, where it was left; or in the attic, when nothing is left open there. */
		std::optional<FError> GoOnWithGame(const FGameFiles& Files, EPlatform Platform);
		std::optional<FError> GoOnWithQuick(const FGameFiles& Files, EPlatform Platform, FGameSaves::FQuick Quick);
		/** The game saved on its own: as she leaves a stage of her book for another place, inside the door she goes out by; or as it stands,
		 * whether a battle was won since the last time. */
		void SaveOnLeaving(const FStageLeaving& Left);
		void SaveOnItsOwn(bool bInBook, bool bWon);
		void LeaveTitlesMusic();
		std::optional<FError> GoOnInStory(const FGameFiles& Files, EPlatform Platform);
		/** A stage entered: the story's chapter under way, a key that could be lost given again, and a skill she missed. */
		void EnterStory();
		/** The map stage's arrangement run beside the objects: the round's numbers set, its waves prepared, the bodies
		 * they can make loaded with their pictures. */
		std::optional<FError> PrepareArrangement(const FGameFiles& Files);
		/** On a stage of the lessons' round, the bodies of the foes its lesson makes. */
		std::optional<FError> PrepareLessonFoes(const FGameFiles& Files);
		/** She is on the stage: the lesson of the visit begun on her, if it is not yet, and told of a stage of its round
		 * come to. */
		void TellLesson();
		/** The arrangement's speakers: their bodies and the scenes they open, the stage's lines, what their marks and
		 * balloons draw with. */
		std::optional<FError> PrepareSpeakers(const FGameFiles& Files, FStageEncounterSetting& Setting);
		/** The character lane's visible corners by the views as last published (none without the lane). */
		std::optional<FStageCameraBounds> CharacterLaneCorners() const;
		/** The camera's middle, brought from the stage's view into another. */
		std::array<float, 2> CameraMiddle(std::size_t View) const;

		std::unique_ptr<FItemTree> Tree;
		/** A map stage's round tree (its map record and portals), its arrangement, and the round it is played in. */
		std::unique_ptr<FItemTree> RoundTree;
		std::string RoundPath;
		std::unique_ptr<FRoundStages> RoundStages;
		std::size_t StageIndex = 0;
		const FMapStageFields* Map = nullptr;
		std::vector<FMapPortalFields> Portals;
		std::unique_ptr<FItemTree> ArrangementTree;
		FStageRound Round;
		/** The round's entry, which its foes' levels are reckoned from. */
		FRoundInfoEntry Level;
		/** The round of the story's next boss. */
		int32 NextBoss = FStory::NoArea;
		/** Its map stages with the rewards their battles hold this time, made ready as the round is entered. */
		std::vector<FRoundRewardMap> RoundRewards;
		/** What its battles are scored by. */
		FScoreTable Scores;
		/** What a second game's items are replaced by. */
		std::vector<std::pair<uint32, uint32>> SecondGameItems;
		/** What the round remembers of its stages. */
		FRoundMemory RoundMemory;
		std::unique_ptr<FStageExits> Exits;
		/** How she and the round stood as she last came onto a stage, which a retry goes back to and a game saved in a
		 * battle is kept as. */
		struct FEntered
		{
			FRoundMemory Memory;
			FPlayerRecord Player;
			FGameSave::FPlace Place;
		};
		std::optional<FEntered> Entered;
		/** Where she is kept as she leaves a stage, inside the door she goes out by (none: where she stands). */
		std::optional<FGoing::FAt> StandsInside;
		/** A lesson played on the lessons' round: its number, whether it has begun, and the story's round it turned her
		 * aside from, as that was then (none: the book's own, before its first chapter). */
		struct FLessonVisit
		{
			struct FBack
			{
				int32 Round = 1;
				std::size_t Stage = 0;
				std::optional<std::size_t> Door, Before;
				FRoundMemory Memory;
			};
			int32 Lesson = 0;
			bool bBegun = false;
			std::optional<FBack> Back;
		};
		std::optional<FLessonVisit> Visit;
		/** The lesson a story's stage turns her aside to before she comes onto it, if any. */
		std::optional<int32> LessonBefore(std::size_t Stage) const;
		/** The round's door she came onto the stage by, and the one she left the stage before by (none: she was on none,
		 * or is back from it). */
		std::optional<std::size_t> CameBy, WentBy;
		/** What is up while she is on no stage: the story's scenes; as a chapter turns, her skills, then what the last book's end is told by,
		 * then the saved games; the world map; a book's plate; the difficulty asked; the card before the stage she comes to; the title; the voices'
		 * language asked; the game's sign; who is sent to a last battle; or a message. */
		enum class EAway : uint8
		{
			No, Story, Skills, BoxesTold, Saves, World, Plate, Difficulty, Card, Title, Voices, Sign, Fighter, Told
		};
		EAway Away = EAway::No;
		/** The frames she has been away. */
		int32 AwayFor = 0;
		/** The round after the turn (none: the world map), and whether all her item boxes have just been opened. */
		std::optional<int32> AfterTurn;
		bool bBoxesOpened = false;
		uint32 EntryCount = 0;
		FStory Story;
		/** The archive of the stories, which keeps its place while the game runs; and the staff roll that goes by over it. */
		FStoryArchive Archive;
		std::optional<Presentation::FStaffRollView> ArchivesRoll;
		/** Where she goes after the scenes that play. */
		FThen AfterScenes;
		/** The game in play and the saved ones (none: a round is played by itself). */
		std::unique_ptr<FGameSave> Game;
		FGameSaves* Saves = nullptr;
		IGameWindow* Window = nullptr;
		IGameMods* Mods = nullptr;
		IGameUpdates* Updates = nullptr;
		/** The trophies the story asks for, and what tells of those earned. */
		FTrophyAsks StoryAsks;
		FTrophyNotices Notices;
		/** The trophies once they are read (none listed: the player's copy has none, and nothing tells of them). */
		std::optional<std::vector<FTrophy>> Trophies;
		/** What their list says, how many were earned as it was written, and the one whose picture is ready. */
		std::vector<std::string> TrophyLines;
		int32 TrophiesListed = 0;
		std::optional<int32> TrophyPictured;
		std::optional<FOutfit> HerDress;
		/** The saved games as the screens know them, and what the title was left for. */
		std::unique_ptr<FSavePlaces> Places;
		std::optional<ETitleItem> TitleTook;
		/** The title is left at once for the quick save. */
		bool bToQuickSave = false;
		/** Where she goes once it has been offered to save, and once a message has been read. */
		FThen AfterSaves, AfterTold;
		/** The book past the stories that is open (AtticBooks::LastBattles, Endings; none: a story's, or none). */
		std::optional<int32> LateBook;
		/** The next of the scenes that show the game. */
		std::size_t NextShown = 0;
		/** Alice's attic while it is the stage, which her round's number stands for among the rounds. */
		std::unique_ptr<FAttic> Attic;
		static constexpr int32 AtticRound = 0;
		/** She comes into it out of a book; the voices' language has been chosen on this way there; and the game's sign has been
		 * shown. */
		bool bFromBook = false, bVoicesChosen = false, bSignShown = false;
		/** A book's plate, and where she goes after it; or the game's sign. */
		std::unique_ptr<Presentation::FPassingPicture> Passing;
		FThen AfterPassing;
		/** The card before the stage gone to, which may stand over its beginning still. */
		std::unique_ptr<Presentation::FSceneCardView> PlaceCard;
		FGoing Arriving;
		/** The round's cafes whose card has been shown, by their kind. */
		std::array<bool, 2> CafesShown{};
		/** The draws of the mandragoras that grow on a map stage, by record (none on one where nothing grows). */
		std::vector<std::array<FMandraDraw, 5>> Growth;
		/** The number its stage's file is named with (Area<n>). */
		int32 StageNumber = 0;
		std::unique_ptr<FStageLayers> Layers;
		FStageCameraLayout CameraLayout;
		FSceneAnimations Animations;
		FScenePictures ScenePictures;
		/** The buttons the texts name as they were last given; the device last played with; and the port's own pictures. */
		struct FNamedButtons
		{
			FButtonCodes Codes;
			bool bCrossTakes = false;
			FButtonsShown Shown;
			bool operator==(const FNamedButtons&) const = default;
		};
		std::optional<FNamedButtons> Named;
		EButtonStyle PlayedWith = EButtonStyle::PlayStation;
		FPowHeart Heart;
		uint8 Shaking = 0;
		FButtonPages ButtonPages;
		/** The stage as its radar shows it. */
		Presentation::FRadarStage Radar;
		/** What the game's tuning says, read once. */
		std::unique_ptr<FRefinedParameters> Tuning;
		/** The sound outlives all that sounds. */
		std::unique_ptr<FRefinedStageSound> Sound;
		void MixStep()
		{
			if (Sound && bMixes) { Sound->Mix(); }
		}
		bool bHeard = false;
		std::unique_ptr<FClassicScenes> StoryPlay;
		std::unique_ptr<FStageFixtures> Fixtures;
		std::vector<Presentation::FSceneryLane> Lanes;
		Presentation::FFarLanes FarLanes;
		Presentation::FDisplayList List;
		/** The views as the original's screen has them, whatever the picture shows: what play asks of them is asked of these. */
		Presentation::FDisplayList Measured;
		float WindowWidth = Presentation::FScreenSpan::Usual;
		FStageCameraPose Pose{0.0f, 0.0f, 1.0f};
		/** The framework's generator, which the stage's actors draw from, and the C library's of the release's build,
		 * which its phozons draw from. */
		Simulation::FMersenneTwister Random;
		Simulation::FLibraryRand LibraryRandom{Simulation::ELibraryRand::Wide};
		/** The lines the interface names its buttons and answers by, the items' names, and the skills'. */
		std::vector<std::string> InterfaceLines, ItemNames, ScoreNames, AbilityLines, EnemyNames, HintLines;
		/** The shelf's list of the books' scripts, once it has been read. */
		std::vector<std::string> ShelfScripts;
		FAbilityTree SkillTree;
		std::unique_ptr<FRefinedStageObjects> StageObjects;
	};
}
