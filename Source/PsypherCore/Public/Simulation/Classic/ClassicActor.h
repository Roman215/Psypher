#pragma once

#include "Formats/SceneScript.h"
#include "Presentation/SpriteSubmission.h"
#include "Simulation/Classic/ClassicCast.h"
#include "Simulation/Classic/ClassicFloors.h"
#include "Simulation/Sprites/Sprite.h"

#include <array>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace Psypher::Simulation
{
	/** An art's animations and the number of its picture. */
	struct FClassicArt
	{
		const FSpriteAnimationSet* Animations = nullptr;
		uint32 Picture = 0;
	};

	/** A sprite as the Classic game draws it: its picture, what lies over it, and whether it is seen. */
	struct FClassicPicture
	{
		FSprite Sprite;
		uint32 Picture = 0;
		Presentation::FSpriteLook Look;
		bool bShown = false;
		bool bDue = false;
		/** Whose its sounds are (0: it has had none yet). */
		uint64 Voice = 0;

		PSYPHERCORE_API void Use(const FClassicArt& Art);
		/** An animation from a time in it. */
		PSYPHERCORE_API void Set(int32 Animation, float Time = 0.0f);
		/** Another animation, from its start; the one it has goes on. */
		PSYPHERCORE_API void Change(int32 Animation);
		/** The step it is due since it was last shown. */
		PSYPHERCORE_API void Advance(ISpriteEvents* Events = nullptr);
		/** Advanced and posed to be seen; a step is due after it unless all is held. */
		PSYPHERCORE_API void Pose(bool bHeld);
		bool Over() const { return (Sprite.Flags & SpriteFlags::Marked) != 0 || Sprite.MainTrackTurnedBack(); }
	};

	/** A key of a moving animation: how far it takes its actor, in how many steps, every how many of them. */
	struct FClassicStride
	{
		int16 Distance;
		uint8 Steps;
		uint8 Every;
	};

	/** The scene being played, as its actors ask after it. */
	class IClassicStory
	{
	public:
		virtual bool IsPlaying() const = 0;
		/** The actor of a track of its page. */
		virtual FClassicActor* TrackActor(int32 Track) const = 0;

	protected:
		~IClassicStory() = default;
	};

	/** A thing an actor can be asked to do by a scene: its name, the state it begins, and its ways. */
	struct FClassicCommand
	{
		std::string_view Name;
		uint8 State = 0;
		/** A move the actor is on goes on. */
		bool bKeepsMove = false;
		/** It turns the actor, and takes the key's say whether it is in the air. */
		bool bTurns = false;
	};

	/** Where something passed, one place after another, as a band of light. */
	struct FClassicTrail
	{
		static constexpr std::size_t Places = 8;

		std::array<std::array<float, 2>, Places> Points{};
		/** Half the band across each place. */
		std::array<std::array<float, 2>, Places> Sides{};
		std::array<uint8, 3> Colour{};
		/** How much is seen of its first place; of each after it an eighth of that less. */
		uint8 Opacity = 64;
		/** Half as wide. */
		float HalfWidth = 3.0f;
		/** The steps a place stands, and those it still does. */
		int32 Interval = 0;
		int32 Left = 0;
		bool bShown = false;
		uint8 Layer = 0;

		/** Before each drawing: its places move on when their steps are over, and the first is where the thing is now. */
		PSYPHERCORE_API void Follow(bool bOn, const std::optional<std::array<float, 2>>& At, uint8 InLayer);

	private:
		bool bNew = true;
	};

	/** A mote of light with its trail, as the phozons are drawn. */
	struct FClassicMote
	{
		static constexpr std::size_t Places = 16;

		std::array<std::array<float, 2>, Places> Points{};
		/** Half the trail across each place. */
		std::array<std::array<float, 2>, Places> Sides{};
		/** The drawings it has had: its glow swells and shrinks by them. */
		uint32 Drawn = 0;
		float Opacity = 1.0f;
		bool bShown = false;
	};

	class FClassicCharacter;
	class FClassicChatPlace;
	class FClassicItem;

	/** Pieces of one picture, each laid where it is: a chain. */
	struct FClassicStrip
	{
		struct FQuad
		{
			std::array<std::array<float, 2>, 4> Corners{};
			/** In the picture, `Across` of them to its whole width and height. */
			std::array<std::array<float, 2>, 4> Texels{};
			/** It adds its light to what is there. */
			bool bAdds = false;
		};
		static constexpr float Across = 64.0f;

		uint32 Picture = 0;
		std::vector<FQuad> Quads;
	};

	/**
	 * An actor of the Classic game: where it is, how it moves, the state it is in and what it shows. The world steps every
	 * actor (its sprite, its state, its movement), puts them on the ground, then shows them.
	 */
	class PSYPHERCORE_API FClassicActor : private ISpriteEvents
	{
	public:
		/** Standing about, and acting in a scene by its keys. */
		static constexpr uint8 Idle = 0;
		static constexpr uint8 InScene = 0xF0;

		using FPoint = std::array<float, 2>;
		using FColour = std::array<float, 4>;

		explicit FClassicActor(FClassicWorld& InWorld) : World(InWorld) {}
		virtual ~FClassicActor() = default;
		FClassicActor(const FClassicActor&) = delete;
		FClassicActor& operator=(const FClassicActor&) = delete;

		/** The name the scenes know it by. */
		std::string Name;
		/** The sheet whose words it shows on a black ground, for the one that shows words. */
		std::string Sheet;
		FPoint Place{};
		FPoint LastPlace{};
		/** How far it goes each step, across and down. */
		FPoint Speed{};
		/** 1 to the right, -1 to the left. */
		float Side = 1.0f;
		/** How far it is turned (radians): by its flight, and by itself. */
		float Tilt = 0.0f;
		float Turn = 0.0f;
		FPoint Scale{1.0f, 1.0f};
		/** The view it is drawn in. */
		uint8 Layer = 0;
		bool bBody = true;
		/** Her hold of the others leaves it be: once she lets go it goes on at once. */
		bool bLeftBe = false;
		/** While all are held, she with them, it goes on. */
		bool bGoesOnHeld = false;
		/** What it is a part of (none: null): it is drawn on, and strikes, in the steps in which that one goes on. */
		FClassicActor* DrawnWith = nullptr;
		bool bOtherWay = false;
		bool bHidden = false;
		bool bNoShadow = false;
		/** The area's light does not fall on it. */
		bool bUnlit = false;
		/** The ground counts as beneath it but does not draw it to itself. */
		bool bFloats = false;
		/** It stands only where it all but touches the ground. */
		bool bNear = false;
		/** On the ground; and come down on it in the last step. */
		bool bStands = false;
		bool JustStood() const { return bStands && !bStood; }
		/** Its place never goes round the area. */
		bool bKeepsPlace = false;
		/** The ends of what its area lets be walked do not hold it. */
		bool bLeavesArea = false;
		/** It was stopped at the left one in the last step. */
		bool bAtEnd = false;
		/** Phozons in flight are drawn to it. */
		bool bDrawsPhozons = false;
		/** Where they come to it; and one that a fight let go has come. */
		virtual FPoint PhozonsGoTo() const { return Place; }
		virtual void TakePhozon(const FPoint&) {}
		bool bGone = false;
		/** Gone, it has no step of its own any more, but is there to be seen for so many. */
		uint8 Lingers = 0;
		/** Gone, and no longer to be seen either. */
		bool IsOver() const { return bGone && Lingers == 0; }
		/** How much of it is seen, as it fades of itself. */
		float Fade = 1.0f;
		/** The height of the ground beneath it, and the kind of its floor. */
		float Ground = 0.0f;
		uint32 StandsOn = 0;
		/** Whose body that is, which it is borne along with (none: the area's). */
		FClassicCharacter* Bearer = nullptr;
		/** The ends of that side of theirs, from the left one on. */
		std::array<FPoint, 2> BearersSide{};
		/** Where that side lies is told anew while it is halted itself. */
		void FollowsBearer();

		/** The scene it plays in (none: null), the command it carries out, and the state it is in. */
		const IClassicStory* Story = nullptr;
		FSceneKey Key;
		FClassicActor* Parent = nullptr;
		/** Whose hand holds it up (nobody: null): it goes on with them while they hold the others. */
		FClassicActor* Holder = nullptr;

		FClassicPicture Picture;
		std::optional<FClassicTrail> Trail;
		std::optional<FClassicMote> Mote;
		std::optional<FClassicStrip> Strip;

		/** A colour that lies over it: how much of its own is left (255: all), going to another in so many drawings. */
		struct FCover
		{
			bool bOn = false;
			std::array<uint8, 4> Colour{0, 0, 0, 255};
			float Left = 255.0f;
			float Goal = 255.0f;
			int32 Steps = 0;

			void FadeTo(float InGoal, int32 InSteps)
			{
				Goal = InGoal;
				Steps = InSteps;
				if (Steps < 1) { Left = Goal; }
			}
			void Step(bool bHeld);
			void LayOver(Presentation::FSpriteLook& Look) const;
		};
		FCover Cover;

		/** What its shadow is of: its darkness, or, where it is a light, its colour and how strong it is. */
		struct FShadowOf
		{
			std::array<uint8, 3> Colour{};
			uint8 Strength = 0x9F;
			bool bAdds = false;
		};
		FShadowOf ShadowOf;

		struct FShadow
		{
			std::vector<FClassicFloors::FStretch> Stretches;
			/** How far it reaches over the floor and under it. */
			float Up = 0.0f;
			float Down = 0.0f;
			uint8 Opacity = 0;
			std::array<uint8, 3> Colour{};
			bool bAdds = false;
		};
		std::optional<FShadow> Shadow;

		/** How fast it goes across. */
		float Across() const { return Speed[0]; }

		uint8 State() const { return Doing; }
		/** For how long it has been in its state's part. */
		uint16 Steps() const { return StepsGone; }
		/** The last one that was another. */
		uint8 StateBefore() const { return DidBefore; }
		void SetState(uint8 Command);
		void Face(float Towards) { Side = Towards < 0.0f ? -1.0f : 1.0f; }
		/** Its layer, over the ground's by so much. */
		void SetLayer(uint8 Above);
		void SetTint(const FColour& Goal, int32 Steps);
		const FColour& Tint() const { return TintNow; }
		void SetOpacity(float Goal, int32 Steps);
		/** Let go from another's hand at a speed, ahead and down. */
		void Throw(float Ahead, float Down)
		{
			Push(Ahead);
			Lift(Down);
		}
		/** A flash that dies out in so many drawings, white unless it is told. */
		void Flash(uint8 Drawings) { FlashLeft = Drawings; }
		void Flash(uint8 Drawings, const std::array<uint8, 4>& Colour)
		{
			FlashLeft = FlashLength = Drawings;
			FlashColour = Colour;
		}
		/** As another does. */
		void FlashAs(const FClassicActor& Other)
		{
			FlashLeft = Other.FlashLeft;
			FlashLength = Other.FlashLength;
			FlashColour = Other.FlashColour;
		}
		bool IsFlashing() const { return FlashLeft != 0; }

		void UseArt(const FClassicArt& Art) { Picture.Use(Art); }
		int16 Animation() const { return Picture.Sprite.Animation; }
		int32 FindAnimation(std::string_view Called) const { return Picture.Sprite.FindAnimation(Called); }
		/** An animation from its start (or a time in it); `ChangeAnimation` only when it is another than its own. */
		void SetAnimation(int32 Index, float Time = 0.0f);
		void ChangeAnimation(int32 Index, float Time = 0.0f);
		/** The animation a scene's key names. One it has not hides it; false then, and when the key names none. */
		virtual bool TakeAnimation(const FSceneKey& From);
		/** Its animation came to its end in the last step. */
		bool AnimationOver() const { return Picture.Over(); }
		/** What it can be asked to do. */
		virtual std::span<const FClassicCommand> Commands() const { return {}; }
		/** A scene it plays in is over: the state it goes on in. */
		virtual void SceneEnds() { SetState(Idle); }

		/** It is heard with a sound, from where it is; and no longer with it. */
		void Sounds(int32 Number);
		void EndsSound(int32 Number);

		static constexpr uint32 MarkedPointBox = 0x10;
		/** A corner (the first unless told) of the box its art marks a hand or such with, in the area; or of one of another kind. */
		std::optional<FPoint> MarkedPoint(std::size_t Corner = 0) const;
		std::optional<FPoint> BoxPoint(uint32 Kind, std::size_t Corner = 0) const;

		/** The same of the box of a kind that so many others are before, seen or not. */
		std::optional<FPoint> PointOfBox(uint32 Kind, std::size_t Which, std::size_t Corner = 0) const;

		/** The middle of what its boxes of a kind span, in the area (it has none, or is not seen: nothing). */
		std::optional<FPoint> MiddleOfBoxes(uint32 Kinds) const;

		/** Where the middle of its drawing is. */
		FPoint Middle();

		/** The same one, when it fights. */
		virtual FClassicCharacter* AsCharacter() { return nullptr; }
		/** And when it is an item that lies about. */
		virtual FClassicItem* AsItem() { return nullptr; }
		/** And when it is the place a chat is had at. */
		virtual FClassicChatPlace* AsChatPlace() { return nullptr; }

		/** The sprites drawn under it and over it. */
		virtual std::span<FClassicPicture* const> Under() { return {}; }
		virtual std::span<FClassicPicture* const> Over() { return {}; }

		/** It is among the others from now on, and brings those it is made of. */
		virtual void ComesToBe() {}
		/** Its sprite goes on by a step: all do, before any of them has its turn. */
		void GoOnShowing();
		/** Its turn: its state, its movement. */
		void Step(bool bHeld);
		/** Put on the ground beneath it, which is looked for so far across. */
		void Settle(float Where);
		/** Made ready to be drawn. */
		void Show(bool bHeld);
		/** Nothing of its animation was to be seen where it was drawn last. */
		bool IsOutOfSight() const { return bOutOfSight; }
		/** The layer it is drawn on. */
		virtual uint8 LayerShown() const { return Layer; }

	protected:
		/** How many steps its drawing goes on in this one, unheld. */
		virtual int32 PictureSteps() { return 1; }
		/** It stands as it is shown: so what is drawn with it does not go on either. */
		virtual bool IsStill() const;
		/** What is asked of it in this step, before its state's. */
		virtual void Ask() {}
		/** What its state does in a step. */
		virtual void Act() {}
		virtual void Move();
		/** What it does each time before it is shown, and (when it is seen) right before and after its own sprite is. */
		virtual void Prepare(bool) {}
		virtual void ShowUnder(bool) {}
		virtual void ShowOver(bool) {}
		/** What it does once it has been shown. */
		virtual void AfterShown() {}
		/** An animation was set, and its first drawing is posed. */
		virtual void AnimationSet() {}
		/** A key of its animation is heard. */
		virtual bool IsKeyHeard(int32) const { return true; }
		/** The sound it has for the one a key names. */
		virtual int32 SoundOfKey(int32 Number) const { return Number; }

		/** In this step it keeps to the ground, whatever its speed; and it is caught by it even as it rises. */
		bool bGrips = false;
		bool bCaughtRising = false;
		/** And in this one no ground is beneath it. */
		bool bGroundless = false;
		/** It falls or leaps: where its way goes down through a floor it meets that. In the last step it met one. */
		bool bMeetsFloors = false;
		bool bMetFloor = false;
		/** It hangs in the air: it meets what is about it whichever way it goes, with its head first. */
		bool bMeetsAll = false;
		/** It comes down there, and goes no farther across. */
		virtual void MeetsFloor(const FPoint& At) { Place = At; }
		/** It is brought out of the walls of others that it has come into; and it was, in the last step. */
		virtual void ComeOutOfWalls() {}
		bool bPutOut = false;
		/** Something in its way stopped it in the last step. */
		bool WasStopped() const { return bMetFloor || bAtEnd || bPutOut; }
		/** It is drawn only every other time. */
		bool bBlinks = false;
		/** From how far over the ground it is caught the next time. */
		static constexpr float UsualReach = 10.0f;
		float Reaches = UsualReach;

		/** A state's own part: which, and for how long. Each part's first asking of `Begins` is true. */
		uint8 Part() const { return Stage; }
		bool Begins() { return std::exchange(bBegins, false); }
		/** The next part; an earlier one, or the same, begins the step anew, and a later one does not even after a state was set. */
		void Enter(uint8 Number);
		void Next() { Enter(static_cast<uint8>(Stage + 1)); }
		/** The part's steps counted anew, or on from a number, without beginning it again. */
		void CountAnew(uint16 From = 0) { StepsGone = From; }
		/** The same within a part, which begins with the first of them. */
		uint8 Beat() const { return BeatNow; }
		bool BeatBegins() { return std::exchange(bBeatBegins, false); }
		uint16 BeatSteps() const { return BeatStepsGone; }
		void CountBeatAnew(uint16 From = 0) { BeatStepsGone = From; }
		void EnterBeat(uint8 Number);
		/** Its state is taken once more in this step, and it does not move before. */
		void Again() { bAgain = true; }
		/** The state just given begins with the next step, and nothing moves in this one. */
		void Wait() { bWaits = true; }
		/** A state was given since its last round began, and no part of it entered after that. */
		bool StateGiven() const { return bStateGiven; }
		/** Its state is taken for the first time in this step. */
		bool IsFirstRound() const { return RoundNow == 0; }
		/** The command is done: its key's animation, else the one given (below 0: none), and back to the scene. */
		void Finish(int32 Index);
		bool InStory() const { return Story != nullptr && Story->IsPlaying(); }

		/** Its speed pushed ahead, or down, by so much, not past the most. */
		void Push(float Amount, float Most = Boundless);
		void Lift(float Amount, float Most = Boundless);
		/** Falls faster by so much a step, at most so fast; true once it is down. */
		bool Fall(float Amount, float Most);
		/** Its speed across brought nearer to another; true once it is there. */
		bool Slow(float Amount, float To = 0.0f);
		/** The same of its speed up or down. */
		bool Hover(float Amount, float To = 0.0f);
		/** So fast across, the way it already goes (from rest: to the right). */
		void SetAcross(float Amount) { Speed[0] = Speed[0] < 0.0f ? -Amount : Amount; }
		void SetDown(float Amount) { Speed[1] = Speed[1] < 0.0f ? -Amount : Amount; }
		/** Faster the way it faces, by so much. */
		void AddForward(float Amount) { Speed[0] += Side < 0.0f ? -Amount : Amount; }
		void Stop() { Speed = {}; }
		/** To rest, with the way it went kept. */
		void Rest();
		/** Turned to where it flies. */
		void TurnToFlight();
		bool Landed() const { return bStands && 0.0f <= Speed[1]; }

		/** The key its main track is at (or another), and whether this step began it. */
		int32 TrackKey(std::size_t Track = 0) const { return TrackKeyOf(Picture.Sprite, Track); }
		static int32 TrackKeyOf(const FSprite& Sprite, std::size_t Track);
		bool KeyBegins(int32 Number, std::size_t Track = 0) const;
		/** What is left of that key; and whether nothing of it has gone yet. */
		int32 LeftOfKey(std::size_t Track = 0) const;
		bool IsAtStartOfKey(std::size_t Track = 0) const;
		/** Along by what the key of a track gives. */
		void Stride(std::span<const FClassicStride> Table, std::size_t Track = 0);
		/** Past the goal its key gives, the way it faces. */
		bool PastGoal() const;
		/** Less to be seen of it by so much; true once there is nothing. */
		bool FadeAway(float By);

		/** Posed to be seen with it, a step on only when it goes on itself. */
		void PoseWith(FClassicPicture& Held, bool bHeld);
		/** A sprite of its own shown with it: at its place (or another), turned and tinted as it is, and in its light or its own. */
		void ShowWith(FClassicPicture& Held, const std::optional<FPoint>& At, bool bHeld, bool bOwnLight = false);
		/** A sprite of its own shown at a place in its own colours, and in its own light or this one's; turned so far. */
		void ShowAlone(FClassicPicture& Held, const FPoint& At, bool bMirrored, bool bHeld, bool bOwnLight = true, float Turned = 0.0f);
		FMatrix44 PictureMatrix(FPoint At, bool bMirrored, float Turned) const;

		static constexpr float Boundless = 1e6f;

		FClassicWorld& World;

	private:
		/** A shadow that is steadied: its two sides from its actor's place, how far it reaches, and the side they are for. */
		struct FSteadied
		{
			std::array<float, 4> Reach{};
			float Side = 1.0f;
		};
		std::optional<FSteadied> Steadied;

		void OnSpriteEvent(const FSpriteEventValues& Values) override;
		void MeasureShadow(bool bHeld);
		bool LiesBesideView() const;
		/** A sprite of its own in the light that falls on it. */
		void Light(FClassicPicture& Held) const;

		uint8 Doing = Idle;
		uint8 DidBefore = Idle;
		uint8 Stage = 0;
		bool bBegins = true;
		uint8 BeatNow = 0;
		bool bBeatBegins = true;
		uint16 BeatStepsGone = 0;
		bool bAgain = false;
		bool bWaits = false;
		bool bStateGiven = false;
		int32 RoundNow = 0;
		uint16 StepsGone = 0;
		/** It has had a turn, held or not: what it was made with has begun. */
		bool bHadTurn = false;
		bool bOutOfSight = false;
		bool bStood = false;
		/** The side of the body beneath it, how far along that it came to be, and where that point was then. */
		uint32 BearersLine = 0;
		float AlongLine = 0.0f;
		FPoint BorneAt{};
		FColour TintNow{1.0f, 1.0f, 1.0f, 1.0f};
		FColour TintGoal{1.0f, 1.0f, 1.0f, 1.0f};
		int32 TintSteps = 0;
		float OpacityNow = 1.0f;
		float OpacityGoal = 1.0f;
		int32 OpacitySteps = 0;
		uint8 FlashLeft = 0;
		uint8 FlashLength = 6;
		std::array<uint8, 4> FlashColour{255, 255, 255, 255};
	};
}
