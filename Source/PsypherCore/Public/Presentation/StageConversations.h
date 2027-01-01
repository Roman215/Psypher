#pragma once

#include "Games/RefinedSceneResource.h"
#include "Presentation/NpcConversationEntry.h"
#include "Presentation/SceneDialoguePage.h"
#include "Presentation/StageInteraction.h"
#include "Presentation/StageSceneActor.h"
#include "Simulation/PortOptions.h"

#include <map>
#include <memory>

namespace Psypher
{
	class FLogicalInputs;
	class FRefinedNpc;
	class FRefinedObjects;
	class FRefinedPlayer;
	class FSceneSwitch;
}

namespace Psypher::Presentation
{
	class FDisplayList;

	/** A scene a speaker's talk plays, with its lines' places by its sheet: the stage's, or the one of the lines said all
	 * over the world. */
	struct FStageTalkScript
	{
		FRefinedSceneResource Scene;
		std::vector<FBalloonMessagePlacement> Lines;
		bool bWorldLines = false;
	};

	/** What the stage's conversations are made of: the scenes its speakers' rows name by their paths, the stage's sheet of
	 * lines (none: a stage without one), and how its balloons look. */
	struct FStageTalkFiles
	{
		std::map<std::string, FStageTalkScript, std::less<>> Scripts;
		std::optional<std::vector<std::string>> Lines;
		/** The sheet of the lines said all over the world, read for the scenes that take it. */
		std::vector<std::string> WorldLines;
		/** The game's own sheet, whose lines the travelling cook says. */
		std::vector<std::string> GameLines;
		FSceneBalloonStyle Style{};
		FLettering Letters;
	};

	/** What the speakers' marks and balloons are drawn with: the interface's animations and their picture, and the
	 * picture of the balloons' lettering. */
	struct FSpeechPictures
	{
		const FSpriteAnimationSet* Interface = nullptr;
		uint32 InterfacePicture = 0, FontPicture = 0;
	};

	/**
	 * The stage's conversations: the talk press read in the stage's play, the speaker in reach marked or asked into its
	 * talk with the player, the scene each opens played over the stage's own objects, its balloons and its voice.
	 */
	class FStageConversations final : private ISceneDialogueStage, private IStageInteractionHost
	{
	public:
		/** The stage's objects, whose view of the stage is StageView. The sound must outlive it. */
		PSYPHERCORE_API FStageConversations(FRefinedObjects& InObjects, FStageTalkFiles InFiles, FRefinedSound& InSound,
			uint32 InStageView);
		PSYPHERCORE_API ~FStageConversations();

		/** Whether the stage's speakers answer her press: on a stage joined to its round's home point, and on one whose
		 * battle kind is its own (3). */
		bool bSpeakersAnswer = false;

		/** The stage manager's read of her talk press, while it plays. */
		bool Poll(FRefinedPlayer& Player, const FLogicalInputs& Inputs);
		/** The inputs the scenes' pages read (their skip and their cancel), and her leaving one holds back. */
		void SetInputs(FLogicalInputs* Inputs) { PageInputs = Inputs; }

		// A speaker's.
		/** A frame of its talk's opening: its scene made ready as it begins, its page started at its end. */
		void StepOpening(FRefinedNpc& Speaker, FTaskSequence& Sequence);
		/** A frame of the scene it holds, as its own task. */
		void StepScene(FRefinedNpc& Speaker);
		/** The scene it is in ended by the player's cancel, when she presses it; true when ended. */
		bool CancelScene(FRefinedNpc& Speaker);
		/** A merchant's scene, which its own welcome opens: made ready (none without one), and its page started. The talk
		 * lets the player go as it ends, for the merchant to call her back. */
		void ReadScene(FRefinedNpc& Speaker);
		void StartScene(const FRefinedNpc& Speaker, float Direction);
		bool HoldsScene(const FRefinedNpc& Speaker) const { return Held.contains(&Speaker); }
		void ReleaseScene(FRefinedNpc& Speaker) { Held.erase(&Speaker); }
		/** The residents' chatter's own scene, held from the stage's start: made ready (none without one); whether it has
		 * one she has no part in; and its page asked for. */
		void HoldSwitch(const FSceneSwitch& Switch);
		bool BeginsByItself(const FSceneSwitch& Switch) const;
		void RequestPage(const FSceneSwitch& Switch);
		/** The first number of the last command its scene gave it. */
		int32 CommandValue(const FRefinedNpc& Speaker) const;

		// A speaker's lines outside scenes (StageConversationLines.cpp).
		/** A line of it begun: those before it ended, its voice (-1 none) made ready where it stands. */
		void BeginLine(const FRefinedNpc& Speaker, int32 Voice);
		/** Its balloon opened beside it with its voice, once that is ready: the steps it stands for (none until then), a
		 * length of its own without a voice. */
		std::optional<int32> OpenLine(FRefinedNpc& Speaker, std::array<float, 2> Offset, int32 Line, int32 Voice,
			int32 SilentLength);
		bool LineSounds() const;
		void EndLines(bool bStopVoice);

		// The player's.
		/** A frame of her opening (91), of her leaving (92), and her talking begun or ended by a scene's command. */
		void StepPlayerOpening(FRefinedPlayer& Player, FTaskSequence& Sequence);
		void StepPlayerLeaving(FRefinedPlayer& Player, FTaskSequence& Sequence);
		void StepPlayerTalk(FRefinedPlayer& Player);

		/** An object is gone from the stage, and the scene it held with it. */
		void Forget(const FRefinedObject& Gone);

		/** The balloons' passes: after the objects' logic; drawn, by the views as they stand; their lettering on. */
		void UpdateBalloons();
		PSYPHERCORE_API void DrawBalloons(FDisplayList& List);
		/** The mark over each speaker in reach, its animation stepped as it is drawn. */
		PSYPHERCORE_API void DrawMarks(FDisplayList& List);
		/** Without them the marks and the lettering go undrawn. */
		void SetPictures(const FSpeechPictures& InPictures) { Pictures = InPictures; }
		void AdvanceBalloons() { Balloons.AdvanceText(); }
		/** The views the last frame was drawn by, which a new balloon is placed by. */
		PSYPHERCORE_API void SetViews(const FDisplayList& List);

		std::span<const FSceneBalloonTask> OpenBalloons() const { return Balloons.Tasks(); }
		/** The clock of the scene a speaker holds (0 before its page starts), and whether the page plays. */
		PSYPHERCORE_API uint32 SceneClock(const FRefinedNpc& Speaker) const;
		PSYPHERCORE_API bool ScenePlays(const FRefinedNpc& Speaker) const;
		/** It has a part in a scene that plays, its own or another's. */
		bool PlaysInScene(const FRefinedNpc& Speaker) const;
		const FSceneInteraction& Shared() const { return Interaction; }

		/** The stage about the view, as its sounds and balloons are placed. */
		FRefinedView StageView() const override;

	private:
		/** A scene's effects actor: named in scenes, seen nowhere on the stage, doing nothing of what it is told. */
		class FUnseenActor final : public FSceneDialogueActor
		{
		public:
			FUnseenActor() { Name = "dramaman"; Commands = ESceneCommandTable::Npc; }
			Simulation::FSprite* PrimarySprite() override { return nullptr; }
			void PlayAnimation(int32, float, ESceneAnimationMethod) override {}
			void Turn(float NewFacing) override { Facing = NewFacing; }
			void RequestAction(uint8 Action) override { CurrentAction = Action; }
		};

		/** The scene a speaker's talk made: its opening and, once started, its page. */
		struct FHeldScene
		{
			uint32 Id;
			const FStageTalkScript* Script;
			/** The opening of a speaker's talk; the residents' chatter has none. */
			std::optional<FNpcConversationEntry> Entry;
			std::optional<FSceneDialoguePage> Page;
		};

		FStageSceneActor& ActorOf(FRefinedObject& Object);
		/** The stage's speakers and its player as the page's cast, their state read; and given back. */
		void LoadCast();
		void StoreCast();
		FRefinedPlayer* StagePlayer() const;
		std::vector<FConversationTarget> Targets() const;
		/** The scene a speaker's row names, held for it; none when the stage has no such script. */
		FHeldScene* HoldScene(const FRefinedNpc& Speaker);
		FSceneDialogueText TextOf(const FStageTalkScript& Script) const;
		FHeldScene* SwitchScene(uint32 Id);
		/** Who holds the playing scene that one of its cast is bound to; none for one who is in no scene. */
		const FRefinedNpc* HolderOf(const FStageSceneActor& Actor) const;
		void StartPage(FHeldScene& Scene, float Direction, bool bLetsPlayerGo = false);

		// The page's stage.
		std::optional<uint32> FindActor(std::string_view Name) override;
		std::optional<uint32> Player() const override;
		FSceneDialogueActor& Actor(uint32 Id) override;
		float CameraZoom() const override;
		const Simulation::FMatrix44& SpeechPixels() const override { return SpeechMatrix; }
		const Simulation::FMatrix44& InversePixels(uint32 ActorLayer) const override;

		// The talk press's host.
		void ShowHint(uint16, uint8) override {}
		void HighlightNpc(uint32 Id) override;
		void HighlightSwitchCast(uint32 Id) override;
		void RequestNpcAction(uint32 Id, uint16 Action) override;
		void RequestSwitchPage(uint32 Id) override;
		void BindSwitchPlayerSlot(uint32 Id) override;
		void SetPlayerSkipOpening() override { bSkipOpening = true; }
		void EnterPlayerConversation() override;

		/** A slip of the original's speech is mended by the player's choice. */
		bool Mends(EPortFix Fix) const;

		FRefinedObjects& Objects;
		const FStageTalkFiles Files;
		FRefinedSound& Sound;
		const uint32 DrawnView;
		FLogicalInputs* PageInputs = nullptr;
		std::optional<FSpeechPictures> Pictures;
		FStageInteraction Interactions;
		FSceneBalloonTasks Balloons;
		std::map<const FRefinedObject*, std::unique_ptr<FStageSceneActor>> Actors;
		FUnseenActor Effects;
		/** The pass's cast, in the objects' order, by their numbers in it. */
		std::vector<FStageSceneActor*> Cast;
		std::map<const FRefinedNpc*, std::unique_ptr<FHeldScene>> Held;
		uint32 Scenes = 0;
		FPlayerConversationEntry PlayerEntry;
		/** The player's own track's slot in the scene she last opened. */
		int8 PlayerSlot = 0;
		bool bSkipOpening = false;
		Simulation::FMatrix44 SpeechMatrix = Simulation::FMatrix44::Identity();
		std::vector<Simulation::FMatrix44> InverseViews;
	};
}
