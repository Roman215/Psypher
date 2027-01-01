#pragma once

#include "Simulation/Classic/ClassicActor.h"
#include "Simulation/Classic/ClassicFloors.h"
#include "Simulation/Classic/ClassicStrikes.h"
#include "Simulation/Random/LibraryRandom.h"
#include "Simulation/Random/MersenneTwister.h"
#include "Simulation/RewardRates.h"

#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

namespace Psypher
{
	struct FCameraShakeWave;
}

namespace Psypher::Simulation
{
	enum class EClassicAilment : uint8;
	struct FClassicSkill;
	class FClassicFade;
	class FClassicFoe;
	class FClassicLessons;
	class FClassicPlayer;
	class FClassicTrophyAsks;
	class IClassicKitchens;
	class IClassicShops;

	/** A place brought within half a width of another, around and around (101 times at most). */
	PSYPHERCORE_API float GoRound(float X, float About, float Width);

	/** Where a place on the screen, from its middle, is on the ground, by what is seen and how near. */
	inline std::array<float, 2> FromView(const std::array<float, 2>& View, float Zoom, const std::array<float, 2>& At)
	{
		const float Share = 1.0f / Zoom;
		return {At[0] * Share + Share * (Zoom * View[0]), At[1] * Share + Share * (Zoom * View[1])};
	}

	/** An effect let go: a sprite that plays its animation where it is until a key of it marks the end. */
	struct FClassicEffect
	{
		/** The actor that let it go: it goes with them, and is drawn right over them. */
		const FClassicActor* Of = nullptr;
		/** The scene it is of: it ends with it. */
		const IClassicStory* Story = nullptr;
		/** The actor it stays with, so far from them and turned so much more. */
		const FClassicActor* With = nullptr;
		std::array<float, 2> Off{};
		float TurnedMore = 0.0f;
		FClassicPicture Picture;
		std::array<float, 2> Place{};
		float Turn = 0.0f;
		/** The drawings it has, when they are counted; and whether its animation's mark ends it. */
		int32 Drawings = 0;
		bool bEndsAtMark = true;
		bool bMirrored = false;
		bool bHidden = false;
		float Larger = 1.0f;
		/** Its height by so much besides. */
		float Taller = 1.0f;
		/** The ailment of whom it is of that it shows. */
		std::optional<EClassicAilment> Ail;
		/** Its first step is taken twice. */
		bool bNew = true;
		/** It is drawn over the middle of the view, whatever is nearer; and it goes on while all but the player are held. */
		bool bOnView = false;
		bool bRunsHeld = false;
		/** A light of frost: a new one puts out the one before. */
		bool bFrost = false;
		/** A light that is there for so many drawings more, in the last of which it goes out (0: they are not counted). */
		static constexpr int32 GoesOutIn = 30;
		int32 Shines = 0;
		/** An image of somebody as they stood, that closes in on them, large and faint at first: the drawings it has had (it waits
		 * for as many as are below none), how high they stood and how far over that their middle was, and its first look. */
		struct FClosing
		{
			static constexpr int32 Lasts = 20;

			int32 Drawn = 0;
			float Stood = 0.0f, Over = 0.0f;
			bool bFirstLook = true;
		};
		std::optional<FClosing> Closing;

		/** From unseen to white, or back, in so many drawings. */
		void FadeLight(bool bIn, int32 In);
		/** Such an image of one, that waits for so many drawings; where the middle of them is, down. */
		PSYPHERCORE_API static FClassicEffect ImageOf(const FClassicActor& Whom, int32 Waits, float Middle, bool bFirstLook);
	};

	/** Light that bursts where a weapon with a stone strikes, and glows on for a while. */
	struct FClassicSpark
	{
		static constexpr uint32 Glows = 120, Bursts = 8, Shines = 4;

		std::array<float, 2> Place{};
		/** Blue, or red. */
		bool bRed = false;
		/** The steps it has been there. */
		uint32 Age = 0;
		bool bNew = true;
		/** Which way its rays go. */
		std::array<float, 32> Rays{};
	};

	/** Where a phozon was taken, what is seen there bends for a while. */
	struct FClassicGlint
	{
		static constexpr uint32 Lasts = 30;

		std::array<float, 2> Place{};
		uint32 Age = 0;
	};

	/** A ring of light about a place: one that spreads from it and fades, or one that closes in on it. */
	struct FClassicRing
	{
		std::array<float, 2> Place{};
		bool bCloses = false;
		uint32 Age = 0;

		uint32 Lasts() const { return bCloses ? 15 : 60; }
	};

	/** The effects a scene's key or a blow makes, by their numbers. */
	enum class EClassicMark : uint8 { Hit = 0, Death = 1, Guard = 3 };

	/** What a key of a drawing does with the sound it raises: by the third of its event's values, the sound's number the fourth. */
	namespace ClassicKeySound
	{
		constexpr uint32 Plays = 0, Ends = 1;
	}

	/** Who plays what is heard in an area. Whose a sound is goes by the voice its drawing is given with its first. */
	class IClassicSounds
	{
	public:
		/** A sound of the game's own, nowhere. */
		virtual void Play(int32 Number) = 0;
		/** An actor's; and one of a drawing that is no actor's body, from where it is. */
		virtual void PlayOf(FClassicActor& Of, int32 Number) = 0;
		virtual void PlayOf(FClassicPicture& Of, const std::array<float, 2>& At, int32 Number) = 0;
		/** All that one sounds with is over, or one sound of it. */
		virtual void Stop(uint64 Voice) = 0;
		virtual void Stop(uint64 Voice, int32 Number) = 0;
		/** Its loops that last no longer than its animation die away. */
		virtual void EndLoops(uint64 Voice) = 0;

	protected:
		~IClassicSounds() = default;
	};

	/** A place the view is to go to in its next step, not to her: by so much of the way there, and after it, to her again, in each step more of
	 * the way. */
	struct FClassicLook
	{
		std::array<float, 2> At{};
		float Share = 1.0f;
		/** It goes toward its own size, however far off the foes are; and anywhere, neither held near her nor over the ground. */
		bool bOwnSize = false;
		bool bAnywhere = false;
	};

	/** Who is told what comes of a fight, and what it looks like. */
	class IClassicFight
	{
	public:
		/** A character lost so much of its life. */
		virtual void Harmed(const FClassicCharacter& Of, int32 Amount) = 0;
		/** And so much was given back to one. */
		virtual void Mended(const FClassicCharacter& Of, int32 Amount) = 0;
		/** One of its ailments came to a degree from another (0: none). */
		virtual void Ailed(const FClassicCharacter& Of, EClassicAilment Which, int32 Now, int32 Before) = 0;
		/** What it wears, or its nature, kept an ailment off. */
		virtual void Resisted(const FClassicCharacter& Of, EClassicAilment Which) = 0;
		virtual void ShakeView() = 0;
		/** The same up and down, as a foe's weight has it. */
		virtual void ShakeView(const FCameraShakeWave& Wave) = 0;
		/** Nothing shakes it up and down any more. */
		virtual void SteadyView() = 0;
		/** It would tremble by chance for so many steps. */
		virtual void TrembleView(int32 Steps) = 0;
		virtual void LookTo(const FClassicLook& Look) = 0;
		/** In this step it stays as high as it is; it comes back to her, from where it is, more of the way in each step. */
		virtual void HoldViewsHeight() = 0;
		virtual void LetViewBack() = 0;
		/** While all are held the view goes over to a place, by so much of its way in each step; and goes back to where it was (true once it
		 * is there). */
		virtual void LookAside(const std::array<float, 2>&, float) {}
		virtual bool LooksBack() { return true; }
		/** Something is said to her, by its message. */
		virtual void Said(int32 Message) = 0;
		/** A line stands in the middle until it is taken back (0). */
		virtual void Warns(int32) {}
		/** She has read what she found, by its item (a recipe, or the map of the chapter): what it tells is kept, and told her. */
		virtual void Read(uint16 Item) = 0;
		/** What she read is still being told. */
		virtual bool Tells() const = 0;
		/** The battle's clock goes back to nothing. */
		virtual void ClockBack() = 0;
		/** Her strength, or her life, has come to its next level. */
		virtual void Grew(const FClassicPlayer& Who, bool bOfLife) = 0;
		/** A blow of the one who is played has met a foe; and one has met her, which ends the row of hers. */
		virtual void Met(const FClassicCharacter& Foe) = 0;
		virtual void WasStruck() = 0;
		/** How many of her blows have met one after another. */
		virtual int32 Chain() const = 0;
		/** Whether the ground's heat or cold wears on her now: not while a battle's results are told, nor once it is won. */
		virtual bool GroundWears() const = 0;
		/** A battle's results are being told. */
		virtual bool TellsResults() const { return false; }
		/** She asks for the board that tells how she stands. */
		virtual void AsksHowSheStands() {}
		/** She is at home or on a visit; and the stage's doors stand open though nothing was won. */
		virtual bool IsAtHome() const { return false; }
		virtual bool AreDoorsOpen() const { return false; }
		/** A boss has come, or a part of one: what is left of its life is told, in a place of its own among them or in the first free. */
		virtual void ShowLifeOf(const FClassicFoe&, std::optional<std::size_t>) {}
		/** Her heart beats, as her power comes back from nothing. */
		virtual void HeartBeats() {}

	protected:
		~IClassicFight() = default;
	};

	/** Who plays the talks of the townsfolk: each a scene of its own, played as she speaks to one of them. */
	class IClassicTalks
	{
	public:
		/** A talk's scene read and made ready, told with its words, for the one whose it is (false: it cannot be); one that
		 * holds her keeps her in it at its end, for what comes after. */
		virtual bool Ready(FClassicActor& Owner, std::string_view Scene, std::string_view Words, bool bHoldsHer) = 0;
		/** The mood its page gives an actor by its name ("player": hers; none: 0). */
		virtual uint8 MoodOf(std::string_view Actor) const = 0;
		/** The talk made ready is played from here on. */
		virtual void PlayTalk() = 0;
		/** It is left before its end. */
		virtual void LeaveTalk() = 0;
		/** The panes that tell of her are put away for a talk, or back after it. */
		virtual void ShowPanes(bool bShown) = 0;
		/** A voice of one who speaks outside a scene, made ready but not heard yet, the balloons there are gone; whether it is
		 * ready; heard, with words of the game's own in a balloon so far from who says them, for as long as it lasts; whether it
		 * is heard still; and it stops, its balloons gone. */
		virtual void Voice(int32 Number) = 0;
		virtual bool IsVoiceReady() const = 0;
		virtual void Says(FClassicActor& Speaker, const std::array<float, 2>& Off, int32 Message) = 0;
		virtual bool IsVoiced() const = 0;
		virtual void Hush() = 0;
		/** A sign in a balloon over somebody, that something is where they stand: there until it is taken back, and only one at once. */
		virtual void Marks(FClassicActor& Whom) = 0;
		virtual void MarksNoMore() = 0;

	protected:
		~IClassicTalks() = default;
	};

	/** One who has the camera go where they would, not after whom it goes with. */
	class IClassicGuide
	{
	public:
		/** Where it is to be in this step, and how near it shows the area. */
		virtual void LeadsCamera(std::array<float, 2>& At, float& Zoom) = 0;
		/** Once all have had their turn in a step, or stood still in it: she, or the game, held them. */
		virtual void AfterTurns(bool bHeld) = 0;

	protected:
		~IClassicGuide() = default;
	};

	/** What an area casts on an actor where it is: its light, and the fog that a cover over the actor lets be seen. */
	struct FClassicLight
	{
		std::array<float, 4> Light{1.0f, 1.0f, 1.0f, 1.0f};
		uint8 Fog = 0;
		std::array<uint8, 4> FogColour{0, 0, 0, 255};
	};

	/** Play areas by their numbers: the snow, whose cold wears on her; the volcano, whose heat does; and the one whose ground holds
	 * nothing (she comes into it as she is, nothing is planted in it, and a mist that comes down onto it is gone); and one that quakes. */
	namespace ClassicArea
	{
		constexpr int32 Snow = 2, Volcano = 8, Quaking = 0x12, Groundless = 0x14;
	}

	/** The original's slips that are mended where it is played, and what else of its play is chosen. */
	struct FClassicMends
	{
		/** A shadow follows its actor's drawings little by little: as wide as each, it flickers with whatever waves about them. */
		bool bSteadiesShadows = false;
		/** What is meant to lie over all that is seen does: a flash, not at the area's beginning; a sign, not as far across as what is seen is high. */
		bool bFlashesFillView = false;
		/** What the Cauldron's eye draws goes into it whichever way it looks. */
		bool bPhozonsMeetEye = false;
		/** The coins a cook takes are spent, and no seller gives them back. */
		bool bSpendsCooksCoins = false;
		/** That she may speak is said only where she is heard. */
		bool bHintsWhereHeard = false;
		/** Oswald's aura, as he is fought, grows and fades. */
		bool bAuraGrows = false;
		/** A fist of Onyx's struck back strikes him and his. */
		bool bFistsStrikeBack = false;
		/** Leavanthan's attacks wait while he does. */
		bool bAttacksWait = false;
		/** On the bags' board a bag is not laid into a full one, and what was picked up is let go of as it is closed. */
		bool bBoardKeepsAll = false;
		/** So many of the same share a place in her bags. */
		int32 ItemsTogether = 1;
		/** How much more there is of what she is given. */
		FRewardRates Rewards;
	};

	/** An area of the Classic game as its actors know it, and the actors. */
	class FClassicWorld
	{
	public:
		FClassicFloors Floors;
		/** Its number (none: 0). */
		int32 Area = 0;
		/** A scene of the story is played in it. */
		bool bTellsStory = false;
		/** Its picture is not clear: light comes to it or goes, or water lies over it. Until it is nothing of hers is opened, nobody is spoken
		 * to, no door is taken, and nothing in it is heard. */
		bool bCovered = false;
		/** A cook serves here: the pause menu does not open. */
		bool bServes = false;
		/** As its players take their bow the merchant has given a coin. */
		bool bGivesCoin = false;
		/** The ground's width, and whether places go round it: then nobody is stopped at its sides, nor the view. */
		float Width = 0.0f;
		bool bGoesRound = false;
		/** They do, as long as there is any ground. */
		void LetGoRound(bool bLet) { bGoesRound = bLet && bHasGround; }
		bool bHasGround = true;
		/** The ends of where the actors may be: left, top, right, bottom (none: they may be anywhere). */
		std::optional<std::array<float, 4>> Bounds;
		/** The view the ground is drawn in: the actors' layers are reckoned from it. */
		uint8 GroundLayer = 0;
		FClassicMends Mends;
		/** Where the middle of what is seen is. */
		std::array<float, 2> View{};
		/** How far beside it the middle of the picture is, which on one wider than the original's is held farther in at an area's ends. */
		float PictureAside = 0.0f;
		/** Where the camera is, before what is added to it. */
		std::array<float, 2> Camera{};
		/** How far that was moved in its last step to stay within an area that goes round: by its width, either way, or not at all. */
		float CameraWentRound = 0.0f;
		/** Who leads it (nobody: null). */
		IClassicGuide* Guide = nullptr;
		/** How far the view was moved along with her as she was pushed, until the camera takes it up. */
		float CameraPushed = 0.0f;
		/** How much nearer than usual it is seen. */
		float Zoom = 1.0f;
		/** What falls on an actor come from one place to another (none: nothing new). */
		std::function<std::optional<FClassicLight>(float X, float LastX)> Light;
		std::function<FClassicArt(const FClassicArtFiles&)> FindArt;
		std::vector<FClassicEffect> Effects;
		std::optional<FClassicSpark> Spark;
		std::vector<FClassicGlint> Glints;
		std::vector<FClassicRing> Rings;
		FLibraryRand Random{ELibraryRand::Wide};
		/** What a fight leaves is drawn from numbers of its own. */
		FMersenneTwister Luck = NewLuck();
		/** The numbers that the whole game shares, of which few here take any. */
		FMersenneTwister Shared;
		/** The steps there have been, held ones too. */
		uint32 Frame = 0;
		FClassicStrikes Strikes;
		/** The walls and floors that bodies are of themselves, laid out in the same way. */
		FClassicStrikes Solids;
		/** The level of those that come to be in the area, and how much more a phozon is worth there. */
		int32 Level = 0;
		int32 Richness = 1;
		/** How many items have been let fall. */
		uint32 ItemsFallen = 0;
		/** The lights of frost made, and the steps the newest has shone: every shot of frost goes out with it. */
		uint32 FrostLights = 0;
		uint32 FrostShone = 0;
		/** Whether a box on the ground lies wholly beside what the game shows, however wide the screen (none: nothing does). */
		std::function<bool(const std::array<float, 4>& Box)> IsOutOfSight;
		/** Where a place on the ground is seen, from the middle of the screen (none: at the middle, as with no screen). */
		std::function<std::array<float, 2>(const std::array<float, 2>& At)> OnScreen;
		/** Where a place seen on the screen, from its middle, is on the ground (none: the same place). */
		std::function<std::array<float, 2>(const std::array<float, 2>& At)> FromScreen;
		/** Who is played (none: null), and who is told of her fights (nobody: null). */
		FClassicCharacter* Played = nullptr;
		IClassicFight* Fight = nullptr;
		/** Who plays the townsfolk's talks (nobody: null). */
		IClassicTalks* Talks = nullptr;
		/** Who keeps the sellers' shops (nobody: null). */
		IClassicShops* Shops = nullptr;
		/** Who keeps the cooks' menus (nobody: null). */
		IClassicKitchens* Kitchens = nullptr;
		/** The lessons a script gives, and what they bar (none: null). */
		FClassicLessons* Lessons = nullptr;
		/** What the trophies are asked for from (none are: null). */
		FClassicTrophyAsks* Trophies = nullptr;
		/** The colour over all that is seen (none: null). */
		FClassicFade* Screen = nullptr;
		/** Who plays what is heard (nobody: null). */
		IClassicSounds* Sounds = nullptr;

		/** A place brought near the view when places go round. */
		PSYPHERCORE_API float Around(float X) const;
		/** A place brought within the area, from 0 to its width. */
		PSYPHERCORE_API float Within(float X) const;

		/** Where the way of one from a place to another first meets a floor, or one of the kinds of a body's boxes that hold it. */
		std::optional<std::array<float, 2>> InTheWay(FClassicActor& Of, const std::array<float, 2>& From, const std::array<float, 2>& To, uint32 Kinds) const;
		/** The one played was pushed so far along: what is seen goes with her. */
		void PushView(float X)
		{
			Camera[0] += X;
			View[0] += X;
			CameraPushed += X;
		}

		/** One more; made after all have had their step, it comes among them with the next. */
		PSYPHERCORE_API FClassicActor& Add(std::unique_ptr<FClassicActor> Actor);
		/** An actor that belongs to another: it plays in the other's scene, comes right after it and goes with it. */
		PSYPHERCORE_API FClassicActor& AddTo(FClassicActor& Of, std::unique_ptr<FClassicActor> Actor);
		/** The first of the actors with a name, whatever its case. */
		PSYPHERCORE_API FClassicActor* Find(std::string_view Name) const;
		/** All there are, in the order of their turns. */
		const std::vector<std::unique_ptr<FClassicActor>>& Actors() const { return Cast; }
		/** The same in the order they were made: so whoever looks for one or some of them goes through them, and so they are settled. */
		const std::vector<FClassicActor*>& Listed() const { return InOrderMade; }
		/** The phozons there are; one that is gone is counted until its turn has come by. */
		int32 CountMotes() const;
		/** Where whose voice it is now is (none: gone). */
		PSYPHERCORE_API std::optional<std::array<float, 2>> PlaceOf(uint64 Voice) const;
		PSYPHERCORE_API void Clear();

		/** How fast the game goes: under 1 the actors stand in some of its steps, while all that is about them goes on. */
		float Pace = 1.0f;
		/** One of the players has no life left: for a while the game goes slower. */
		void SlowDown()
		{
			if (!Slowed) { Slowed = 0; }
		}

		/** What ends a battle is looked at: nothing of hers is opened in this step. */
		void ShutWindows() { bWindowsShut = true; }
		bool AreWindowsShut() const { return bWindowsShut || bCovered || Slowed.has_value(); }

		/** The next step holds every body still for a blow. */
		void Halt() { bHaltAsked = true; }
		/** One comes into other columns of the area: how many have before it. */
		uint32 EntersColumns() { return ++ColumnTurn; }
		/** The bodies stand still in this step for a blow. */
		bool IsHalted() const { return bHalted; }
		/** The actors stand in this step, by the pace. */
		bool IsLeftOut() const { return bLeftOut; }
		/** Once all have had this step nobody goes on but the one who is played, and what her hold leaves be; they do again once
		 * all have been drawn. Settled and drawn, nobody goes on from now on, and what her hold leaves be again as she lets go. */
		void HoldOthers()
		{
			bOthersHeld = bAllHeld = true;
			bLetsGo = false;
		}
		void LetOthersGo()
		{
			bLetsGo = true;
			bAllHeld = false;
		}
		bool HoldsOthers() const { return bOthersHeld; }
		/** The same, she with them, for so many steps. */
		void HoldAll(int32 Steps)
		{
			HoldOthers();
			bHerToo = true;
			HeldFor = Steps;
		}
		/** For how many steps yet she is held with them. */
		int32 HoldsAllFor() const { return HeldFor; }
		/** The others are held while she goes on: she has something open. */
		bool HoldsForHer() const { return bOthersHeld && !bHerToo; }
		/** The effect of a number made ready (none: no such); and one of a blow let go over all that fight, unless there are many. */
		PSYPHERCORE_API std::optional<FClassicEffect> MakeEffect(int32 Number) const;
		FClassicEffect EffectOf(int32 Animation) const;
		/** The drawing of somebody's ailment (none: null). */
		FClassicEffect* FindAilment(const FClassicActor& Of, EClassicAilment Which);
		FClassicEffect* MarkBlow(EClassicMark Which);
		/** The item a blow is of: some are drawn from a few as they first sound, and stay what they were drawn. */
		uint16 NumberOf(const FClassicSkill& Skill) const;
		uint16 DrawNumber(const FClassicSkill& Skill);

		/** A phozon was taken there. */
		void Glint(const std::array<float, 2>& At);

		/** A step of every actor, those made meanwhile with them (held: none moves); the gone are let go. */
		PSYPHERCORE_API void Step(bool bHeld);
		/** Every actor's place brought round, and put on its ground. */
		PSYPHERCORE_API void Settle(bool bHeld);
		/** Every actor and effect made ready to be drawn. */
		PSYPHERCORE_API void Show(bool bHeld);

	private:
		PSYPHERCORE_API static FMersenneTwister NewLuck();
		void MeetBlows();
		/** An image that closes in made ready to be drawn. */
		static void CloseIn(FClassicEffect& Effect, bool bHeld);
		/** Those whose turn it would be before another's are forgotten. */
		void ForgetLeft(std::size_t Before);
		/** Whatever another was made with ends as that one's turn would come. */
		void EndThoseUnder(const FClassicActor& Ended);

		/** The step's end as the pace has it: whether the actors stand in the next one. */
		void GoOnByPace();
		/** How the game goes slower at a player's end, and comes back to its pace. */
		void StepSlowing();

		uint32 ColumnTurn = 0;
		std::vector<std::unique_ptr<FClassicActor>> Cast;
		std::vector<FClassicActor*> InOrderMade;
		/** Whose turn it is as they have their step. */
		std::size_t TurnOf = 0;
		/** Those made after all had their step, and whether that is now. */
		std::vector<std::unique_ptr<FClassicActor>> Born;
		bool bAfterAll = false;
		/** Those gone in the last step that may have struck somebody: known to the struck until it would be their turn again. */
		struct FLeft
		{
			std::unique_ptr<FClassicActor> Actor;
			std::size_t Turn = 0;
		};
		std::vector<FLeft> Left;
		std::vector<std::pair<const FClassicSkill*, uint16>> Drawn;
		/** The pace as it was when this step began, and what it left over of steps not yet whole. */
		float PaceNow = 1.0f;
		float PaceLeft = 0.0f;
		/** The actors stand in this step, by the pace. */
		bool bLeftOut = false;
		/** The steps since a player had no life left, as long as the game goes slower for it. */
		std::optional<int32> Slowed;
		bool bWindowsShut = false;
		bool bHaltAsked = false;
		bool bHalted = false;
		bool bOthersHeld = false;
		bool bLetsGo = false;
		/** The others held from the moment she asks to the moment she lets go: those without a body too, which her hold alone
		 * leaves be. */
		bool bAllHeld = false;
		/** She is held too, and for how many steps yet (below none: until she lets go). */
		bool bHerToo = false;
		int32 HeldFor = -1;

		/** Whether one stands while she holds the others, her hold and the world's being on or not. */
		bool StandsForHer(FClassicActor& Actor, bool bHolds, bool bAll) const
		{
			if (bHerToo && Actor.bGoesOnHeld) { return false; }
			const FClassicCharacter* Fights = Actor.AsCharacter();
			const bool bHers = Played != nullptr && !bHerToo && (Fights == Played || (Actor.Holder != nullptr && Actor.Holder->AsCharacter() == Played));
			return !bHers && ((bHolds && !Actor.bLeftBe) || bAll);
		}
	};
}
