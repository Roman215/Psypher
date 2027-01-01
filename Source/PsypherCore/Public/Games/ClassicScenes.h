#pragma once

#include "Formats/BalloonLayouts.h"
#include "Formats/ClassicArea.h"
#include "Formats/ClassicStageScript.h"
#include "Formats/SceneScript.h"
#include "Games/GameFiles.h"
#include "Games/SceneResources.h"
#include "Presentation/Classic/ClassicBalloons.h"
#include "Presentation/Classic/ClassicCard.h"
#include "Presentation/Classic/ClassicDrama.h"
#include "Presentation/Classic/ClassicNarration.h"
#include "Presentation/Classic/ClassicPanels.h"
#include "Presentation/Classic/ClassicQuestion.h"
#include "Presentation/Classic/ClassicStage.h"
#include "Presentation/Classic/ClassicWater.h"
#include "Presentation/DisplayList.h"
#include "Presentation/Interface/SceneCardView.h"
#include "Presentation/Interface/StaffRollView.h"
#include "Simulation/Classic/ClassicCamera.h"
#include "Simulation/Classic/ClassicFlags.h"
#include "Simulation/Story/Story.h"

#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace Psypher
{
	class FClassicSound;
	class FRefinedStageSound;
	class FLogicalInputs;
	struct FRefinedParameters;
	namespace Simulation { struct FClassicPlayed; }

	/** The script of an event of a book's story, among the Classic mode's files (empty: the story has no such event); past the stories'
	 * books, the last battles' (0 as their book begins, then one before and one after each) and the two endings. */
	PSYPHERCORE_API std::string StoryScript(int32 Book, int32 Event);

	/** A scene played out of the archive: its book, its chapter, act and part as one number, and whether those after it are to
	 * follow. */
	struct FArchivedScene
	{
		/** The script they are all told by. */
		static constexpr std::string_view Script = "THEATER.SSB";

		int32 Book = 0, Part = 0;
		bool bToEnd = false;
	};

	/** A script as it is run, and the area it is run in, for the game that is played with them. */
	class IClassicScript
	{
	public:
		/** The area as those in it know it, and its camera (none has been read: null); and its number. */
		virtual Simulation::FClassicWorld* Area() = 0;
		virtual Simulation::FClassicCamera* Camera() = 0;
		virtual int32 AreaNumber() const = 0;
		/** What lies over all that is seen; and all goes dark, whether it is held or not. */
		virtual Simulation::FClassicFade& Light() = 0;
		virtual void Darken(int32 Frames) = 0;
		/** Water lies over the area's picture for a while, as light comes to it or as it goes. */
		virtual void LayWater(Presentation::FClassicWater::EWay Way) = 0;
		/** Whatever was shown while the area was read is asked to go, and has gone. */
		virtual bool Uncover() = 0;
		/** A number that its next comparison asks for. */
		virtual void Push(float Number) = 0;
		/** She talks to somebody, or some of those about her chat with each other. */
		virtual bool IsTalking() const = 0;
		virtual bool IsChatting() const = 0;
		/** Another script is run from here on, in what is there. */
		virtual void GoOnWith(const std::string& Other) = 0;

	protected:
		~IClassicScript() = default;
	};

	/** A music of Classic's by its number, and the one that is heard as its own (0: that). */
	struct FClassicPiece
	{
		int32 Number = 0, Cue = 0;
	};

	/** The game of the Classic mode a script is run for, when it is played and not only told. */
	class IClassicPlay
	{
	public:
		/** The words and bits its scripts ask and tell. */
		virtual Simulation::FClassicFlags& Flags() = 0;
		/** An area has been read, with nobody in it yet; and it is let go. */
		virtual void Enter(IClassicScript& Script) = 0;
		virtual void Leave(IClassicScript& Script) = 0;
		/** The file of the area that a script means by a name; one that tells a scene means its own. */
		virtual std::string AreaFor(const std::string& Named, bool bTellsStory) = 0;
		/** And the music it means by a number. */
		virtual FClassicPiece MusicFor(int32 Number) const = 0;
		/** What a command is told by is drawn from, asked once before its first pass (nothing: it needs none). */
		virtual std::vector<Simulation::FClassicArtFiles> ArtsFor(const FStageCommand& Command) = 0;
		/** What the game's own way of a command is drawn from is read before its first pass; `Classic`: the mode's files. */
		virtual std::optional<FError> ReadFor(const FStageCommand& Command, const FGameFiles& Classic) = 0;
		/** A pass of a command that the game has a way of its own for: whether it is over (none: it has not). */
		virtual std::optional<bool> Run(const FStageCommand& Command, int32 Passes, IClassicScript& Script) = 0;
		/** All in the area stands still, and the script with it; and the game shows a sign of its own in the reading's place. */
		virtual bool Holds() const = 0;
		virtual bool HasOwnSign() const = 0;
		/** Who goes by as one stage is left for another (nobody: null). */
		virtual const Simulation::FClassicPlayed* GoesBy() const = 0;
		/** What comes after a place's card; and what it says is told in the player's language too. */
		virtual Presentation::FClassicCard::EBefore Before() const = 0;
		virtual bool NamesPlaces() const = 0;
		/** The arts one of those who are played is drawn from, by the name a script makes them under (none: nobody played has it); and
		 * the one made. */
		virtual std::span<const Simulation::FClassicArtFiles> PlayedArts(std::string_view Name) const = 0;
		virtual std::unique_ptr<Simulation::FClassicActor> MakePlayed(std::string_view Name, Simulation::FClassicWorld& World) = 0;
		/** After the actors' step and the script's: its windows' own; then they are drawn, over all the area. */
		virtual void StepWindows(IClassicScript& Script, bool bTellsStory) = 0;
		virtual void DrawWindows(Presentation::FDisplayList& List) = 0;
		/** Nobody fights where she is, at home or where the doors stand open; and there the button is pressed that puts what is
		 * said on. */
		virtual bool IsPeaceful() const = 0;
		virtual bool PutsLineOn() const = 0;
		/** The scenes may be passed over; and one of them has what is left of the staff roll go in so many steps. */
		virtual bool MaySkip() const = 0;
		virtual void EndStaffRoll(int32 Steps) = 0;

	protected:
		~IClassicPlay() = default;
	};

	/** What the player's choices mend of the original's slips as Classic is played, its story in Refined with it. */
	PSYPHERCORE_API Simulation::FClassicMends ClassicMendsOf(const FPortOptions& Port);

	/** What the story's scenes are played with, all of it the running game's. */
	struct FStorySceneParts
	{
		FScenePictures& Pictures;
		FSceneAnimations& Animations;
		const FRefinedParameters& Parameters;
		/** The Refined mode's interface, which the title cards borrow a sign of. */
		Presentation::FSpriteSheet Interface;
		/** The pictures of the first two fonts. */
		uint32 FirstFont = 0;
		uint32 SecondFont = 0;
		/** What they are heard through (null: nothing). */
		FRefinedStageSound* Sound = nullptr;
		bool bEnglishVoices = true;
		uint8 BalloonTheme = Presentation::FirstBalloonTheme;
		Simulation::FClassicMends Mends;
		/** One press goes on from a line that is all there. */
		bool bOnePressALine = false;
		/** Told of each animation set that goes as a stage is emptied. */
		std::function<void(const FSpriteAnimationSet&)> Gone;
		/** They show the game to one who has left its title alone: any button ends them. */
		bool bShowsGame = false;
		/** The pause button does so too, which else asks as in any scene. */
		bool bPauseEnds = false;
		/** They may be ended before their end. */
		bool bMaySkip = true;
		/** Who was sent to the battle they are of (none: -1). */
		int32 Sent = -1;
		/** The staff roll they come to: the second ending's, and whether it has been seen before. */
		bool bWholeRoll = false, bRollSeen = false;
		/** The scene of the archive's script that is played alone (none: they are of another script). */
		std::optional<FArchivedScene> Archived;
		/** The game the script is played in (none: it is told alone). */
		IClassicPlay* Play = nullptr;
	};

	/**
	 * The scenes of an event of the story, as the Classic game plays them while the Refined one rests: a script that sets out
	 * an area, its cast and the scene played there, one scene after another. Reading is done between two frames (`GoOn`).
	 */
	class FClassicScenes final : private Presentation::IClassicSceneHost, private IClassicScript, private Simulation::IClassicTalks
	{
	public:
		/** The script of a name is read, and what stays for all of it; the stage before it is no longer wanted. */
		PSYPHERCORE_API static TResult<std::unique_ptr<FClassicScenes>> Load(const FGameFiles& Files, std::string_view Script,
			int32 Book, const FStorySceneParts& Parts);
		PSYPHERCORE_API ~FClassicScenes();

		/** The script has come to ask for something to be read. */
		PSYPHERCORE_API bool IsToRead() const;
		/** Reads what the script has come to ask for; `Files` are those of the Refined mode. */
		PSYPHERCORE_API std::optional<FError> GoOn(const FGameFiles& Files);
		PSYPHERCORE_API Presentation::FDisplayFrame Tick(const FLogicalInputs& Inputs);
		/** The player's choices as they stand now. */
		PSYPHERCORE_API void Follow(const Simulation::FClassicMends& Mends, bool bOnePressALine, uint8 BalloonTheme);
		/** The screen is so far across, in pixels of one 1080 high: an area that is played in is seen as far as it goes. */
		void SetScreen(float Width) { ScreenWidth = Width; }
		/** Where the view of an area that is played in jumps, the picture glides. */
		void SmoothCamera(bool bSmooth) { bGlides = bSmooth; }
		/** The script has come to its end: all dark, or in play with the area as it has left it. */
		bool IsOver() const { return bOver; }
		/** The act of the last title shown (none: no title was). */
		std::optional<int32> ActShown() const { return Act; }
		/** How far they have told the story, as the script says it (none: it has not). */
		const std::optional<FStoryTold>& Tells() const { return ToldUpTo; }
		/** They were ended before their end, and all that would follow with them. */
		bool AllEnded() const { return bLeavesAll; }
		/** A numbered flag of the Classic game's as the script has left it; each event begins with none set. */
		bool Flag(int32 Number) const { return Flags().Bit(Number); }
		/** The staff roll, while it goes by; and whether the one that has begun to is the second ending's (none: none has). */
		const Presentation::FStaffRollView* StaffRoll() const { return Roll ? &*Roll : nullptr; }
		std::optional<bool> Rolled() const { return bRollBegan ? std::optional(Parts.bWholeRoll) : std::nullopt; }

		/** The scene being played ends in a fade to black, and the script goes on from there; or all that follow go with it, up to
		 * a staff roll's end. */
		PSYPHERCORE_API void Skip(bool bAll);
		/** All in the area stands. */
		void Stand() { bPaused = true; }
		/** The same, and the view goes over to whoever is played; it goes back; and all goes on. */
		PSYPHERCORE_API void Pause();
		PSYPHERCORE_API void LookBack();
		PSYPHERCORE_API void Resume();
		/** In play: between the two commands that begin and end its scenes. */
		bool TellsStory() const { return bTellsStory; }
		/** All is dark, or has gone dark as it was asked to. */
		bool IsDark() const { return Screen.Over() && Screen.Colour()[3] == 255; }
		/** What is asked of the player while the scene waits (none: null). */
		const Presentation::FClassicQuestion* Question() const { return Asked.get(); }

		/** The command the script is at, and the scene it waits for (none: null). */
		std::size_t At() const { return Place; }
		const Presentation::FClassicDrama* Playing() const { return Drama; }
		const Presentation::FSceneCardView* Card() const { return Title.get(); }
		/** She talks to somebody: the pause menu is kept away. */
		bool IsTalking() const override { return bPanesAway; }
		/** Some of those about her chat with each other, or with her. */
		PSYPHERCORE_API bool IsChatting() const override;
		/** Where the area is heard from. */
		PSYPHERCORE_API FRefinedView HeardFrom() const;
		/** What stands over the area while it is read (none: null). */
		const Presentation::FClassicCard* Cover() const { return Covers.get(); }
		/** The area and those in it (none yet: null). */
		PSYPHERCORE_API const Simulation::FClassicWorld* World() const;

	private:
		struct FLocation;

		explicit FClassicScenes(const FStorySceneParts& InParts);

		void PlayVoice(int32 Sound) override;
		bool VoicePreparing() const override;
		void ResumeVoice() override;
		void StopVoice() override;
		void OpenBalloon(Simulation::FClassicActor& Speaker, const FSceneKey& Key) override;
		void CloseBalloons() override { Balloons->CloseAll(); }
		void PlayMusic(int32 Number, bool bHeldBack) override { PlayPiece({Number}, bHeldBack); }
		void ResumeMusic() override;
		void EndStaffRoll(int32 Steps) override
		{
			if (Parts.Play != nullptr) { Parts.Play->EndStaffRoll(Steps); }
		}
		bool IsPeaceful() const override { return Parts.Play != nullptr && Parts.Play->IsPeaceful(); }
		bool PutsLineOn() const override { return Parts.Play != nullptr && Parts.Play->PutsLineOn(); }
		bool ShowLineWhole() override { return Balloons->ShowWhole(Parts.bOnePressALine); }
		void PlayVoiceFrom(int32 Sound, uint32 Milliseconds) override;
		void PlaceVoice(float X) override;

		Simulation::FClassicWorld* Area() override;
		Simulation::FClassicCamera* Camera() override;
		int32 AreaNumber() const override;
		Simulation::FClassicFade& Light() override { return Screen; }
		void Darken(int32 Frames) override;
		void LayWater(Presentation::FClassicWater::EWay Way) override;
		bool Uncover() override { return Covers == nullptr || Covers->Leave(); }
		void Push(float Number) override { Pushed = {Pushed[1], Number}; }
		void GoOnWith(const std::string& Other) override { Next = Other; }

		bool Ready(Simulation::FClassicActor& Owner, std::string_view Scene, std::string_view Words, bool bHoldsHer) override;
		uint8 MoodOf(std::string_view Actor) const override;
		void PlayTalk() override;
		void LeaveTalk() override;
		void ShowPanes(bool bShown) override { bPanesAway = !bShown; }
		void Voice(int32 Number) override;
		bool IsVoiceReady() const override { return !VoicePreparing(); }
		void Says(Simulation::FClassicActor& Speaker, const std::array<float, 2>& Off, int32 Message) override;
		bool IsVoiced() const override;
		void Hush() override;
		void Marks(Simulation::FClassicActor& Whom) override;
		void MarksNoMore() override { Balloons->Unmark(); }

		Simulation::FClassicFlags& Flags() { return Parts.Play != nullptr ? Parts.Play->Flags() : Own; }
		const Simulation::FClassicFlags& Flags() const { return Parts.Play != nullptr ? Parts.Play->Flags() : Own; }

		std::optional<FError> Keep();
		std::optional<FError> ReadScript(std::string_view Name);
		std::optional<FError> ReadArea(const std::string& File);
		/** An area there is from now on, or one without any ground; and none. */
		void Come(FClassicArea&& Area, std::string_view File, const Presentation::FClassicAreaArt& Art);
		void Go();
		std::optional<FError> ReadActor(std::string_view Name);
		/** A scene of the area, made ready: its words are used from its start on. */
		struct FScene
		{
			FSceneScript Script;
			Presentation::FClassicWords Said;
			std::unique_ptr<Presentation::FClassicDrama> Drama;
		};
		struct FChat;
		/** One of them read into its place. */
		std::optional<FError> ReadScene(const std::string& Name, const std::string& Words, FScene& Into);
		/** The next of the script's, or a chat of those who stand about there. */
		std::optional<FError> ReadScene(const FStageCommand& Command);
		/** It begins; the chats end that go on beside it, and leave what they said. */
		void Begin(FScene& Scene);
		std::optional<FError> ReadTitle(const FGameFiles& Files, const Presentation::FSceneCard& Card);
		std::optional<FError> ReadSheet(std::string_view Name, std::vector<std::string>& Into) const;
		std::optional<FError> Empty();
		Simulation::FClassicArt ArtOf(const Simulation::FClassicArtFiles& Art);

		/** The card of the first title the script comes to, unless that is the sign of reading. */
		std::optional<Presentation::FSceneCard> FirstCard();
		Presentation::FSceneCard CardOf(const FStageCommand& Command) const;

		/** A command asks for something to be read before it runs. */
		bool Reads(const FStageCommand& Command) const;
		/** The commands until one is to be waited for. */
		void RunScript();
		/** A command that only reckons, and does nothing that shows. */
		static bool Reckons(uint16 Code);
		/** A command's pass; true once it is over and the next may run. */
		bool Run(const FStageCommand& Command);
		bool Compare(EStageComparison How) const;
		bool IsPlayed(std::string_view Name) const;
		void MakeActor(const FStageCommand& Command);
		/** Turned as a script says it: to the left, to the right, or to whoever is played. */
		void Turn(Simulation::FClassicActor& Actor, int32 Way) const;
		void PlaceTalker(const FStageCommand& Command);
		void RemoveActor(std::string_view Name);
		bool PlayScene();
		void StopMusic();
		void PlayPiece(const FClassicPiece& Piece, bool bHeldBack);
		bool ShowTitle(const FStageCommand& Command);
		bool WaitTitle();
		/** What a window of the interface is drawn with. */
		Presentation::FClassicPen Pen() const;
		bool RollStaff();
		/** The scene stands still: the game is paused, it is asked whether it goes on, or it is being ended. */
		bool IsHeld() const { return bPaused || bLeaves || (Asked != nullptr && !Asked->IsOver()) || (Parts.Play != nullptr && Parts.Play->Holds()); }
		/** In play: the scenes up to whoever is played are passed over. */
		bool PassesOver() const { return Parts.Play != nullptr && bLeavesAll; }
		/** A scene's area and cast are not even read then; what is played after it has its own, as ever. */
		bool LeavesOut() const { return PassesOver() && bTellsStory; }
		void Hold(bool bHeld);
		/** What is heard goes with the area, and stands still with it. */
		void StepSounds();
		void Ask(const FLogicalInputs& Inputs);
		void Leave();
		/** The script runs on to its end without its scenes, for what it marks on its way: but a staff roll that is passed over lets
		 * the scenes after it play. */
		void PassOverRest();
		/** The views as wide as the screen; and how much of that is seen: the original's picture while a story is told or none is there,
		 * its sides opening as she may play. */
		void FitScreen();
		void Draw();
		/** The frame, what is seen beside the original's picture filled in. */
		Presentation::FDisplayFrame Finish();

		FStorySceneParts Parts;
		std::optional<FGameFiles> ClassicFiles;
		int32 Book = 0;
		FClassicStageScript Script;
		std::size_t Place = 0;
		/** The script that is to be read in its place (none: empty). */
		std::string Next;
		/** The passes the command has had, and whether what it asks for has been read. */
		int32 Passes = 0;
		bool bRead = false;
		bool bOver = false;
		std::array<float, 2> Pushed{};
		bool bHeldTrue = false;
		/** The flags of a script that is told alone. */
		Simulation::FClassicFlags Own;
		std::optional<FError> Failed;

		Presentation::FDisplayList List;
		float ScreenWidth = Presentation::FScreenSpan::Usual;
		/** How far its sides are open: 0 while the original's picture is seen, 1 as far as they go. */
		float Sides = 0.0f;
		Simulation::FClassicFade Screen;
		std::optional<Presentation::FClassicWater> Water;
		std::unique_ptr<Presentation::FClassicBalloons> Balloons;
		FBalloonLayouts Layouts;
		std::map<std::string, std::vector<std::string>> Sheets;
		std::optional<Presentation::FClassicNarration> Narration;
		std::string Told;
		uint32 Others = 0;

		std::unique_ptr<FLocation> Location;
		/** The scene the script waits for, one of the place's. */
		Presentation::FClassicDrama* Drama = nullptr;
		std::string Followed;
		/** How many scenes have been made ready. */
		int32 Shown = 0;

		/** The messages of the game's own sheet. */
		std::vector<std::string> System;
		std::unique_ptr<Presentation::FClassicQuestion> Asked;
		bool bPaused = false;
		/** A scene has been ended, and the roll that follows it goes with it. */
		bool bPassedOver = false;
		/** The scene is being ended, and all that follow with it. */
		bool bLeaves = false;
		bool bLeavesAll = false;
		bool bTellsStory = false;
		/** Places go round the areas of this script; the view may lie anywhere in them. */
		bool bGoesRound = true;
		bool bFreesView = false;
		bool bGlides = false;
		/** A talk has put away the windows that tell of her. */
		bool bPanesAway = false;
		/** It goes dark whatever is held. */
		bool bDarkens = false;
		/** What is heard besides the music and the voices (nothing: null), its loops held with the scene. */
		std::unique_ptr<FClassicSound> Heard;
		bool bLoopsHeld = false;
		/** The scene that plays has a voice: the music stays low to its end. */
		bool bVoiced = false;

		std::unique_ptr<Presentation::FSceneCardView> Title;
		/** The act the last title told. */
		std::optional<int32> Act;
		std::optional<FStoryTold> ToldUpTo;
		/** The staff roll, whether it has begun, and how it went. */
		std::optional<Presentation::FStaffRollView> Roll;
		bool bRollBegan = false;
		Presentation::FStaffRollView::EEnd RollEnd = Presentation::FStaffRollView::EEnd::None;
		/** The script's first title is up before it asks for it. */
		bool bTitleGiven = false;
		/** The last title asked for is a card. */
		bool bCard = false;
		Presentation::FSpriteSheet SignArt;
		std::unique_ptr<Presentation::FClassicCard> Covers;
		/** It has gone: the wait for it is over in the next pass. */
		bool bUncovered = false;
	};
}
