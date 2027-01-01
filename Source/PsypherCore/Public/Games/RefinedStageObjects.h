#pragma once

#include "Formats/RefinedParameters.h"
#include "Games/GameFiles.h"
#include "Games/GameId.h"
#include "Presentation/BodyShadows.h"
#include "Presentation/StageLights.h"
#include "Presentation/DisplayList.h"
#include "Presentation/Interface/StageInterface.h"
#include "Simulation/Enemies/RefinedEnemy.h"
#include "Simulation/Enemies/StageEncounter.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/PadBindings.h"
#include "Simulation/Player/RefinedPlayer.h"

#include <map>
#include <memory>
#include <variant>
#include <vector>

namespace Psypher
{
	/** What a stage's frame is played by: the logical inputs held, as a script gives them, or a pad, read through the
	 * game's bindings. */
	using FStageControls = std::variant<FLogicalInputs::FHeld, FPadState>;

	/**
	 * A Refined stage's objects as its object manager runs them: Gwendolyn read from the pad's logical inputs, the enemies
	 * the battle director sets on her, their frames' passes in the task tree's order against the stage's floors and
	 * walls, and their bodies drawn in the stage's character lane.
	 */
	class FRefinedStageObjects
	{
	public:
		PSYPHERCORE_API ~FRefinedStageObjects();

		/** The objects of a stage, with the Refined parameters they read and the generators they draw from, which outlast
		 * them. */
		PSYPHERCORE_API static std::unique_ptr<FRefinedStageObjects> Make(const FRefinedParameters& Parameters,
			FStageCameraLayout& Stage, Simulation::FMersenneTwister& Random, Simulation::FLibraryRand& LibraryRandom);

		/** The player of a character or a plain form (PlayerCharacter) enters, in the place of the one there was, standing
		 * idle on the floor below the point, made with her save's progress when one is given (the skills she has learned, her
		 * shortcuts); her picture is a set of the scene's. An error for a character whose class the port lacks. */
		PSYPHERCORE_API std::optional<FError> AddPlayer(int32 Form, const FSpriteAnimationSet& Body, uint32 Picture,
			float X, float Y, float Facing, const FInventoryProgress* Save = nullptr);
		/**
		 * An enemy enters, with its arrangement's drop table when it has one: readied, standing on the floor below the
		 * point; by another mode of entrance, from the point itself. An error for a type whose class the port lacks.
		 */
		PSYPHERCORE_API std::optional<FError> AddEnemy(int32 Type, int32 Variant, const FSpriteAnimationSet& Body,
			uint32 Picture, float X, float Y, float Facing, std::optional<int32> DropTable = std::nullopt,
			const FEnemyEntrance& Entrance = {});

		/** The body of a character (a type's variant) its enemies may summon during play, and its picture. */
		PSYPHERCORE_API void AddSummonedBody(int32 Type, int32 Variant, const FSpriteAnimationSet& Body,
			uint32 Picture);
		/** Sprites a type's shots are drawn out of, held under a variant of the type that is none of its own. */
		PSYPHERCORE_API void AddShotSprites(int32 Type, int32 Variant, const FSpriteAnimationSet& Sprites, uint32 Picture);
		/** A body the stage's arrangement may make, and the picture it draws with. */
		PSYPHERCORE_API void AddArrangedBody(const FSpriteAnimationSet& Body, uint32 Picture);
		/** The stage's enemy arrangement, its waves prepared, run beside the objects from now on; its bodies made of the
		 * animations given by type and variant. It comes in once the player is on the stage. */
		PSYPHERCORE_API void Arrange(FArrangementEncounter Encounter, FStageEncounterSetting Setting,
			FCharacterBodies Bodies);
		/** The stage left: its conversations, its arrangement and everything on it gone but the player and what goes with
		 * her. */
		PSYPHERCORE_API void EmptyStage();
		/** An animation set no longer kept: nothing draws with it or is made of it. */
		PSYPHERCORE_API void ForgetAnimations(const FSpriteAnimationSet& Set);
		/** The player on the stage, the arrangement enters: its entry batches issued and placed, its battle begun. */
		PSYPHERCORE_API void EnterArrangement(const std::optional<FStageCameraBounds>& LaneCorners);
		/** The character lane's corners as the frame's drawing leaves them, which the next frame's placements read. */
		void SetLaneCorners(const std::optional<FStageCameraBounds>& Corners)
		{
			if (Encounter)
			{
				Encounter->SetLaneCorners(Corners.value_or(FStageCameraBounds{0.0f, 0.0f, 0.0f, 0.0f}));
			}
		}
		const FStageEncounter* Arrangement() const { return Encounter.get(); }
		/** The conversations of the stage's speakers, polled, played and drawn with its objects from now on. */
		PSYPHERCORE_API void SetTalk(std::unique_ptr<Presentation::FStageConversations> InTalk);
		const Presentation::FStageConversations* Conversations() const { return Manager->Conversations; }
		/** How the stage measures its character lane from the camera's views, between the camera's tick and the objects'
		 * draw passes. */
		void SetLaneMeasure(std::function<std::optional<FStageCameraBounds>(const FStageCameraViews&)> Measure)
		{
			Manager->MeasureLane = std::move(Measure);
		}
		/** How the stage's scenery lanes follow the player round a looping stage, by her shift across. */
		void SetLaneWrap(std::function<void(float)> Wrap) { Manager->WrapLanes = std::move(Wrap); }

		/** What the stage is heard through, and the music it plays: given before its interface, which sounds too. */
		PSYPHERCORE_API void SetSounds(const FStageSounds* Sounds, FStageMusic* Music);
		/** The common effects' animations and picture, which shots are dressed in unless their owner's class says. */
		PSYPHERCORE_API void SetEffects(const FSpriteAnimationSet& Animations, uint32 Picture);
		/** The stage's on-memory sprite and picture: the items and chests its objects drop. */
		PSYPHERCORE_API void SetItems(const FSpriteAnimationSet& Animations, uint32 Picture);
		/** The interface's sprites, over whose animations the stage's menus open and close. */
		PSYPHERCORE_API void SetInterface(Presentation::FInterfaceArtwork Artwork);
		/** The interface's own sprites. */
		const Presentation::FSpriteSheet& InterfaceSheet() const;
		/** What the interface is drawn from, once it has been given. */
		const Presentation::FInterfaceArtwork& Artwork() const { return Interface->Artwork; }
		/** The set whose picture a body's round shadow is, and that picture's size. */
		void SetRoundShadow(uint32 Picture, Presentation::FTextureSize Size) { Shadows.SetRound(Picture, Size); }
		/** The set whose first picture is a phozon's glow. */
		void SetPhozonGlow(uint32 Picture) { PhozonGlow = Picture; }
		/** The set whose first picture is Velvet's chain's links. */
		void SetChainLinks(uint32 Picture) { ChainLinks = Picture; }
		/** The buttons given anew, which the interface's texts name. */
		void NameButtons(const Presentation::FButtonLayout& Layout, const Presentation::FButtonSheets& Sheets);
		/** The sheet the saved games are listed over, after the interface. */
		PSYPHERCORE_API void SetSavesSheet(const Presentation::FSpriteSheet& Sheet);
		/** The pictures of the manual's pages that are read, by their numbers. */
		std::map<int32, uint32>& ManualPictures();
		/** The picture shown of the trophy chosen in their list, and whether it is earned (none: nothing is shown). */
		void ShowTrophy(std::optional<uint32> Picture, bool bEarned);
		/** Her books as they are drawn, and what from. */
		PSYPHERCORE_API Presentation::FBooksView& Books();
		/** The archive of the story as it is drawn, while it is up. */
		PSYPHERCORE_API const Presentation::FArchiveView* StoryArchive() const;
		/** Her tree of skills and what its screen is drawn from, after the interface. */
		PSYPHERCORE_API void SetSkills(const FAbilityTree& Tree, const FSkillScreenSheets& Sheets,
			const Presentation::FSkillScreenArtwork& Art);
		/** The map of the round entered (none: it is left), and the stage of it she has come to. */
		void SetRoundMap(std::unique_ptr<Presentation::FRoundMapSource> Source);
		void EnterMapStage(std::size_t Stage);
		/** The stage come to as the radar shows it, and a sign there of a body made of a set of animations. */
		void SetRadarStage(const Presentation::FRadarStage& Stage);
		void SetRadarSign(const FSpriteAnimationSet& Body, const Presentation::FSpriteSheet& Sign,
			ERadarSign Which = ERadarSign::Shape);
		/** The sprites of the travelling cook's menu and of the dishes he serves, each with their picture. */
		PSYPHERCORE_API void SetKitchen(const Presentation::FSpriteSheet& Menu, const Presentation::FSpriteSheet& Dishes,
			const Presentation::FSpriteSheet& CafeDishes);

		/** The views the frame before was drawn by, which a balloon opened in the next and the interface are placed by. */
		PSYPHERCORE_API void SetDrawnViews(const Presentation::FDisplayList& List);
		/** The frame up to the objects' drawing; the stage's camera moves within it. */
		PSYPHERCORE_API void Advance(const FStageControls& Controls);
		/** The character lane's corners on a picture wider than the view play goes by (none: it is as wide). */
		void SetWideLane(const std::optional<FStageCameraBounds>& Corners) { WideLane = Corners; }
		/** Their bodies queued in the stage's character lane. */
		PSYPHERCORE_API void Draw(Presentation::FDisplayList& List, uint32 View);
		/** One body drawn, with what its class draws beside it and what it holds, and its reflection in the floor it is over
		 * (a piece of the stage's, as the scenery comes to it). */
		void DrawBody(Presentation::FDisplayList& List, uint32 View, FRefinedObject& Object);
		/** The frame's end: the sprites stepped, the enemies whose death has played out gone. */
		PSYPHERCORE_API void Finish();

		/** The world map opened over a story, no stage under it, its sprites its own; and it put away. */
		PSYPHERCORE_API void OpenWorldMap(FStory& Story, const Presentation::FSpriteSheet& Sheet);
		PSYPHERCORE_API void CloseWorldMap();
		/** The difficulty asked, with the hardest among them or not; and the question put away. */
		PSYPHERCORE_API void AskDifficulty(bool bWithHardest, const Presentation::FSpriteSheet& Sheet);
		PSYPHERCORE_API void CloseDifficulty();
		/** Who is sent to the next of the last battles chosen; and the choice put away. */
		PSYPHERCORE_API void AskFighter(const FLastBattles& Battles, const Presentation::FSpriteSheet& Sheet);
		PSYPHERCORE_API void CloseFighter();
		/** The title opened over the saved games, with what it, their list and the port's mark are drawn from; and put away. */
		PSYPHERCORE_API void OpenTitle(ISavePlaces& Places, const Presentation::FSpriteSheet& Sheet, uint32 Letters,
			const Presentation::FSpriteSheet& SavesSheet, uint32 Mark);
		PSYPHERCORE_API void CloseTitle();
		/** Her skills opened as a chapter turns; false when there is no tree to open. */
		PSYPHERCORE_API bool OpenSkillsInTurn();
		/** The frame's inputs read and nothing else done, while the story's scenes play in the stage's stead. */
		PSYPHERCORE_API const FLogicalInputs& PollInputs(const FStageControls& Controls);
		/** What was pressed within the last frames given, while something else than the stage was up, does nothing on it. */
		void DropPresses(int32 Within);
		/** A frame while she is on no stage: what is up then advanced, drawn and stepped. */
		PSYPHERCORE_API void AdvanceAway(const FStageControls& Controls);
		PSYPHERCORE_API void DrawAway(Presentation::FDisplayList& List);
		PSYPHERCORE_API void FinishAway();

		/** The frame's inputs, as last read. */
		const FLogicalInputs& Heard() const { return Inputs; }

		const FRefinedPlayer* Player() const { return StagePlayer.get(); }
		FRefinedPlayer* Player() { return StagePlayer.get(); }
		const FRefinedObjects& Objects() const { return *Manager; }
		FRefinedObjects& Objects() { return *Manager; }
		/** The rules the stage's objects play by: the round's numbers, the difficulty, the fixes chosen. */
		FCombatSettings& Settings() { return Manager->Settings; }
		/** The frames the stage has run. */
		uint32 FrameCount() const { return Manager->FrameCount(); }

	private:
		FRefinedStageObjects();

		void AdvanceInputs(const FStageControls& Controls);
		/** A body's own sprites drawn, with what its class draws beside them. */
		void DrawSprites(Presentation::FDisplayList& List, uint32 View, FRefinedObject& Object);
		/** The height of the floor below a point, or the point's own where there is none. */
		float FloorBelow(float X, float Y) const;

		const FRefinedParameters* Parameters = nullptr;
		std::unique_ptr<FRefinedObjects> Manager;
		FLogicalInputs Inputs;
		/** The pad's bindings, made anew when the buttons' configuration is another than the one they were made by. */
		std::optional<FPadBindings> Bindings;
		std::pair<FButtonCodes, bool> BoundBy{};
		std::unique_ptr<Presentation::FStageConversations> Talk;
		std::unique_ptr<Presentation::FStageInterface> Interface;
		Presentation::FSpriteSheet CommonEffects;
		std::optional<FStageCameraBounds> WideLane;
		/** How wide the picture was that is kept for a change of screens. */
		float KeptWidth = 0.0f;
		void DrawCrossFade(Presentation::FDisplayList& List);
		std::unique_ptr<FRefinedPlayer> StagePlayer;
		std::vector<std::unique_ptr<FRefinedEnemy>> Enemies;
		std::unique_ptr<FStageEncounter> Encounter;
		/** The picture each animation set draws with (the player's, the enemies', the common effects'). */
		Presentation::FBodyShadows::FPictures Pictures;
		Presentation::FBodyShadows Shadows;
		std::optional<uint32> PhozonGlow, ChainLinks;
		/** The darkness, on a dark stage alone. */
		std::optional<Presentation::FStageLights> Darkness;
		/** The darkness drawn, and stepped by the lights about while the stage is in play. */
		void DrawDarkness(Presentation::FDisplayList& List, uint32 View);
	};
}
