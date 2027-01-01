#pragma once

#include "Simulation/ActorPlacement.h"
#include "Simulation/Objects/RefinedObject.h"
#include "Simulation/Shots/RefinedShot.h"

#include <algorithm>
#include <deque>
#include <initializer_list>
#include <optional>
#include <span>
#include <string>
#include <utility>

namespace Psypher
{
	class FWorldItem;

	/** The common enemy's actions beside its class's, by the game's own numbers. */
	namespace EnemyAction
	{
		/** An item taken up and used. */
		constexpr uint16 UseItem = 127;
		/** The phozons about it drawn in. */
		constexpr uint16 AbsorbPhozons = 128;
		/** A hop forward, a hop back. */
		constexpr uint16 Hop = 129, HopBack = 130;
		/** Standing where its arrangement brought it in until the player comes near. */
		constexpr uint16 WaitForPlayer = 131;
		/** A floater's rise or fall to its height above the floor. */
		constexpr uint16 FloatToHeight = 132;
		/** A shield raised, a shield lowered (a class without one: nothing). */
		constexpr uint16 RaiseShield = 133, LowerShield = 134;
		/** A walk out to its nearest, short, middle or long range from its target. */
		constexpr uint16 ToNearest = 135, ToLong = 138;
		/** Its entrances by mode 1-5: its entry pose, the walk in, the leap in, the drop in, thrown in. */
		constexpr uint16 EntryPose = 2, WalkIn = 3, LeapIn = 4, DropIn = 5, ThrownIn = 6;
		/** The scripted modes' actions, which end at once without a scripted mode to follow. */
		constexpr uint16 FirstScripted = 139, LastScripted = 165;
		/** The scripted modes that take up an item: from the longer list, from the shorter. */
		constexpr uint16 TakeUpItem = 166, TakeUpOtherItem = 167;
	}

	/** A command of a scripted list: an action requested, and whether it is over once its cancel window opens (else
	 * once the action has changed). */
	struct FScriptedCommand
	{
		uint16 Action = 0;
		bool bUntilWindow = false;
	};

	/** How an enemy closes in, as the battle director hands it out: waiting at a distance, attacking, or held back. */
	enum class EAggression : int32 { Waiting = 0, Attacking = 1, HeldBack = 2 };

	/**
	 * How an enemy comes into play, as its arrangement's placement sets it: its mode (0 readied where it stands; 1 its
	 * entry pose played; 2 walked in; 3 leapt in; 4 dropped in from above; 5 thrown in, down, and up again), the place
	 * it comes in to, and the action it takes once in (none: its class's end of the readying).
	 */
	struct FEnemyEntrance
	{
		int32 Mode = 0;
		std::array<float, 2> Destination{};
		int32 NextAction = -1;
	};

	/** What an enemy's arrangement entry gives its class to read: a word and two numbers (none: empty and 0). */
	struct FArrangedParameters
	{
		std::string Word;
		int32 First = 0, Second = 0;
	};

	/** A row of an enemy class's choice table as the game keeps them: an action, its weight, and three columns of four
	 * percentages that scale it. */
	struct FEnemyChoiceRow
	{
		int32 Action;
		int8 Weight;
		std::array<std::array<int8, 4>, 3> Scales;
	};

	/** The common effects a cast shows about its caster (-1: none): as its chant begins, and as it is released, at the
	 * first corner of a box (with none posed, about the caster as well). */
	struct FCastLooks
	{
		int32 Chant = -1, Release = -1;
		uint32 ReleaseBox = 0;
	};

	/**
	 * The common enemy every enemy class derives from: its think when an action ends (by the battle director's target
	 * and aggression the class chooses an action; failing that it idles), the moves it makes toward its target, the
	 * held-back enemy's keeping its distance, its guard, and the class's choice and actions above 100.
	 */
	class FRefinedEnemy : public FRefinedObject
	{
	public:
		/** Made as the factory makes an enemy, drawing what its constructor and the factory's set-up draw. */
		PSYPHERCORE_API FRefinedEnemy(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random);

		/**
		 * Placed and standing, its status that of its level (its row's growth table, the alternate one an enemy outside
		 * a round's first flag takes) and its hit points full; its entrance ends on its first frame.
		 */
		PSYPHERCORE_API void Enter(float X, float Y, float Facing, int32 Level = 0,
			EDifficulty Difficulty = EDifficulty::Normal, const FEnemyEntrance& Entrance = {});
		/** Made as the factory makes it: its level's status and hit points, its class's part, its row's drop table for
		 * the round's tier, its entrance to come; not yet placed. */
		PSYPHERCORE_API void Prepare(int32 Level, EDifficulty Difficulty) override;
		/** Placed for its entrance: where it starts, the way it faces, how it comes in. */
		PSYPHERCORE_API void PlaceForEntrance(std::array<float, 2> Place, float Facing, const FEnemyEntrance& Entrance);
		/** The object's, with the height a body that takes part comes in at above the floor. */
		PSYPHERCORE_API FActorEntranceTraits EntranceTraits() override;
		/** Summoned: placed where it was made (the stage's way round), not standing, facing a way, at its summoner's
		 * level and the stage's difficulty; its entrance ends on its first frame. */
		PSYPHERCORE_API void EnterSummoned(std::array<float, 2> Place, float Facing, int32 Level);
		/**
		 * To come in at the view's edge by an entrance mode, facing a way (toward the side given, or either by a draw for
		 * none; the edge behind it): walking (2) or leaping (3) in, it starts three of its widths out and comes to one
		 * width inside, each up to 150 further at random, on the floors under them (walking, raised to its height when
		 * it floats; leaping, from 400 higher); dropped in (4, 5), from above the view's top a width and up to 150 inside
		 * the edge. Readied or by its entry pose (0, 1, 6) it stays where it is.
		 */
		void EnterFromViewEdge(float Side, int32 Mode);
		/** The entrance mode its maker gives it once it is made, which it comes into play by. */
		void SetEntranceMode(int32 Mode) { Entrance.Mode = Mode; }
		/** The same with where it is to come to and what it does once in. */
		void SetEntrance(const FEnemyEntrance& By) { Entrance = By; }
		/** What its arrangement entry gives it, as the stage's encounter issues it. */
		void SetArranged(FArrangedParameters By) { Arranged = std::move(By); }
		/** Sent by a stage's device into an action, put where the device stands. */
		void SendInto(uint16 Action, std::array<float, 2> Place)
		{
			Request(Action);
			Body.Motion.Position = Place;
		}
		/** Thrown into play where it was made (its entrance mode 5: down and up again), sent off at a speed; through
		 * moving floors when asked (a troll falling from its cage on a frost giant's back). */
		void ThrowIn(std::array<float, 2> Speed, bool bThroughMovingFloors)
		{
			Entrance.Mode = 5;
			SetVelocity(Speed);
			bThrownThroughMovingFloors = bThroughMovingFloors;
		}

		bool TakesPart() const override { return true; }
		FRefinedEnemy* AsEnemy() override { return this; }
		bool IsEnemy() const override { return true; }
		bool RiddenAloft() const override { return !Grounded(); }
		const FRefinedObject* OwnedBy() const override { return Maker; }
		PSYPHERCORE_API void Forget(const FRefinedObject& Gone) override;

		/** The object the battle director has set it on, and how it is to close in. */
		FRefinedObject* Target = nullptr;
		/** The target it took as it last chose, which its actions then follow (none before its first choice). */
		FRefinedObject* Engaged = nullptr;
		/** The body that made it during play (a hive its bees), while that is about. */
		const FRefinedObject* Maker = nullptr;
		/** The type of the body that made or summoned it (none: -1), kept after that body is gone. */
		int32 MakerType = -1;
		EAggression Aggression = EAggression::Waiting;
		/** Where it waits while held back; none until the director places it, and none again once a walk ends. */
		static constexpr float NoWaitingPlace = 100000.0f;
		float WaitX = NoWaitingPlace;
		/** The part its class plays among the enemies (by its variant, or the stage's level), which its choices read. */
		int32 Part = 0;
		/** The frames it must yet spend flinching or down before it may guard by its stance (-1 never, 0 now). */
		int32 StanceGuardWait = -1;
		/** The frames before it may counter (again), set as it enters and as it counters; counted down each step. */
		int32 CounterWait = -1;
		/** Its class's blow this step is one that may loose the expert's cut shot (the knight's every step); weighed at
		 * the step's end. */
		bool bCutting = false;
		/** The cutting steps left before its expert's cut shot may fly again. */
		int32 CutShotWait = 0;
		/** The frames before a break of its boss gauge gives an item and phozons again (counted down each step). */
		int32 PopWait = 0;
		/** A bar of its boss gauge broke: off a shooting stage (none is played yet), its pop wait out, the wait set anew,
		 * its phozons released and one item of the player's pop list given; then it is marked so. */
		void GaugeBroken() override;
		/** Struck: its boss gauge's clock may run again (the auto guard's lock it also sets is read by nothing). */
		void AfterHit(FHitRecord& Hit) override;
		void ShotEnded(FRefinedShot& Shot, bool bLanded) override;
		/** Brought in by the stage's arrangement, it waits once in until the player comes near. */
		bool bWaitsForPlayer = false;
		/** Thrown in, it passes through moving floors until it is up. */
		bool bThrownThroughMovingFloors = false;
		/** Coming in, it stays at the height it was made at rather than on the floor under it. */
		bool bEntersInTheAir = false;

	protected:
		void Request(uint16 Action) override;
		void EndAction(int32 Reason) override;
		void RunActions() override;
		void BeforeSpriteStep() override;
		FStatusRules StatusRules() const override;
		/** The end of a cutting step on the hard difficulties: the expert's cut shot, when its wait is out. */
		void LooseCutShot();

		/** Its class's part, which its first frame takes. */
		virtual int32 ChoosePart(int32 /*StageLevel*/) const { return 0; }
		/** The think: the class's choice by its aggression when its last action allows one, else an idle. */
		virtual void Think();
		/** The class's choice for an enemy set to wait, to attack, or held back; true when it chose. */
		virtual bool ChooseWaiting() { return false; }
		virtual bool ChooseAttacking() = 0;
		virtual bool ChooseHeldBack() { return HoldBack(); }
		/** The body the think sets it on as it chooses: the battle director's target, unless its class seeks another. */
		virtual FRefinedObject* ThinkTarget() { return Target; }
		/**
		 * The held-back enemy's own move: back to within its short and long ranges of its target when out of them,
		 * else turning to face it, else (in its class's parts) sometimes a guard. False when it does none.
		 */
		bool HoldBack();
		/** A floater held back first evens its height above the floor when it has strayed (not for every class). */
		virtual bool EvensHeightHeldBack() const { return true; }
		/** Frames the class idles when nothing is chosen after an action (the one it ended). */
		virtual int32 IdleChoiceFrames(uint16 Ended) const;
		/** The actions after which the class may choose again. */
		virtual bool MayChooseAfter(uint16 Action) const;
		/** The class's own actions (100 and above), and what follows its every step. */
		virtual void ClassAction(uint16 Action) = 0;
		virtual void AfterStep() {}
		/** What the class adds to the common before-step, before its action runs: each time the step runs (again
		 * within a frame when the action's steps change). */
		virtual void ClassBeforeStep() {}
		/** The flags its class raises every frame before its step, whether it has appeared or not. */
		virtual void ClassFrameFlags() {}
		/** Its attack is kept from frame to frame, not cleared before each step: its class's own frame flags stand in
		 * for the object's before-step. */
		virtual bool KeepsAttack() const { return false; }
		/** What its class does every frame after its steps and its bob. */
		virtual void ClassAfterSequence() {}
		/** Its leap in (action 4): its class may come in its own way. */
		virtual void LeapInAction();
		/** Its idle (action 7): the object's, unless its class idles its own way. */
		virtual void Idle() { IdleAction(); }
		/** Its class's part of its readying (action 1), at a level of it, each frame: true once it may end. */
		virtual bool ReadiedStep(uint32 /*Level*/) { return true; }
		/** The class's shield raised and lowered (its actions 133 and 134): by default nothing, at once. */
		/** Its strike seized a body: it holds it (23). */
		void SeizedBody() override;
		/** Its hold at a level (its class's): true once the hold is done. */
		virtual bool HoldStep(uint32 /*Level*/) { return true; }
		/** Holding (23): its class's hold while the body stays held (or frozen), then it lets the body go downed; the
		 * body got away, the hold is broken (24). */
		void HoldingAction();
		/** The hold broken (24): its pose for it played (none: done at once). */
		void HoldBrokenAction();
		virtual void RaiseShieldAction() { EndAction(0); }
		virtual void LowerShieldAction() { EndAction(0); }
		/** What the class adds to each frame of its death. */
		virtual void WhileDying() {}

		/** Where a target stands from it, as the original measures a target before a choice. */
		struct FTargetMeasure
		{
			/** The target's place the nearer way round, and the side it lies on. */
			std::array<float, 2> Place{};
			/** Its body's centre, as it stands. */
			std::array<float, 2> Centre{};
			/** Its place across (the nearer way round) on the floor under it. */
			std::array<float, 2> Ground{};
			float Side = 1.0f;
			/** Whether it stands level with or below this body (1) or above it (-1). */
			float Below = 1.0f;
			/** The gap across between the two bodies (less both half widths), and the height between them; the gap
			 * straight. */
			float Gap = 0.0f, Height = 0.0f, Straight = 0.0f;
			/** Its height above the floor under it (100000 with none). */
			float AboveFloor = 100000.0f;
			bool bBehind = false;
			/** Its range: within the class's nearest (0), short, middle or long ranges, or beyond them (3). */
			int32 Range = 0;
		};
		FTargetMeasure MeasureTarget(const FRefinedObject& Of) const;
		/** A choice by a class's table (its second when its target is behind it): each row's weight scaled by its
		 * columns' percentages at the places given, then one draw over their total; -1 when nothing weighs anything. */
		int32 ChooseByTable(std::span<const FEnemyChoiceRow> Ahead, std::span<const FEnemyChoiceRow> Behind,
			bool bBehind, std::array<int32, 3> Columns);
		/** The class's ranges: nearest, short, middle and long. */
		virtual std::array<float, 4> Ranges() const { return {50.0f, 100.0f, 300.0f, 600.0f}; }
		/** From this far from its point a walk runs. */
		virtual float RunFrom() const { return 400.0f; }
		/** Whether a held-back enemy of the class guards (by its part), and its chance in a hundred to. */
		virtual bool GuardsHeldBack() const { return true; }
		virtual uint32 HeldBackGuardChance() const { return 30; }

		/** The player's floor is its own body's: she stands on it, or is over it yet. */
		bool PlayerAboard(bool bStanding) const;
		/** Walks to a distance from its target (beyond both widths unless exact); false when it already stands there. */
		bool OrderWalk(float Distance, const FRefinedObject& Of, bool bExact);
		/** The same to a fixed point, at its class's paces (running from its run distance), exactly there when asked. */
		bool OrderMoveTo(std::array<float, 2> Goal, bool bExact);
		/** Its guard (17): it raises its guard, holds it while the class says (or until its counter is due), and lowers
		 * it; true once lowered. */
		bool GuardAction();
		bool ReactiveGuardDue() const override;
		float CounterReach() const override { return Ranges()[2]; }
		/** Its counter (22): a flash and its counter's look, its stance guard's wait set anew, then its class's counter
		 * neither flinched nor knocked down. */
		void CounterAction();
		/** Its class's counter at a level of its action, carrying its counter's attack; true once done. By default its
		 * counter's three poses. */
		virtual bool CounterStep(uint32 Level);
		/** The attack its counter carries. */
		virtual int32 CounterAttack() const { return 0x9B; }
		/** Whether the guard, raised this many frames ago, is to be lowered: after its rank's guard time. */
		virtual bool LowersGuard(uint32 Frames);
		/** It has a pose to guard in where it stands. */
		bool HasGuardPose();
		/** Its wait for the player (131): idle, turned to face the nearest body hostile to it, until that comes within
		 * its waiting range or it is struck. */
		void WaitForPlayerAction();
		/**
		 * Orders a move to a distance from its target (exactly) at its own speeds, keeping its guard up and facing
		 * the target, which an action of the class then walks; false when it already stands there.
		 */
		bool OrderGuardedMove(float Distance, float Speed, float Change, const FRefinedObject& Of, uint16 Action);
		/**
		 * Whether it guards a strike by its stance: not floating, its stance guard's wait out (0), and the difficulty's
		 * chance drawn. Its wait is the difficulty's from its first frame and again as its guard is crushed (on Easy and
		 * Normal never), counted down while it flinches or lies down; a spawner may give it none.
		 */
		bool CanGuard() const override;
		void GuardCrushed() override;
		/** A boss whose guard is crushed only flinches (when it has the pose); another as any body. */
		int32 GuardCrushedReaction() override;

		/** Its dash (19), a leap back: it sets off, is sent back and slows, then lands or plays its end; true once
		 * played. A class may dash its own way about it. */
		virtual bool DashAction();
		/** What its class does each frame of its dash before it runs (a turn toward its point). */
		virtual void BeforeDash() {}
		/** Its dash's speeds: sent back (across, against its facing, and down), and slowed (across and down). */
		virtual std::array<float, 2> DashSpeed() const { return {15.0f, 0.0f}; }
		virtual std::array<float, 2> DashSlowing() const { return {0.5f, 0.0f}; }
		/**
		 * The guarded move to a point, its steps at a level of its action, its guard up: its guard raised (on the ground
		 * or in the air); the guarded walk toward the point (stepping back to a point behind it) at speeds, until there,
		 * a wall, or the frames a guarded move may take; its stopping pose (another inside its window), slowed, then its
		 * guard held. True once stopped.
		 */
		bool GuardedMoveTo(const FMoveSpeeds& Speeds, uint32 Level, std::array<float, 2> Goal);
		/**
		 * The roll swing, its steps at a level of its action, its own gravity: a start played (facing the way across it
		 * is sent, unless kept), then sent off at a speed; rising (with an attack) until it comes down; falling (another)
		 * until it lands; its landing (another), stopped unless pushed by a weight. True once played.
		 */
		/**
		 * The leaping attack, its steps at a level of its action, its own gravity: its crouch played, sent off at a speed;
		 * its rising pose until it comes down; falling (an attack) until it lands; landed, stopped and (when given) a
		 * ground shot of a kind loosed ahead, its landing played (another attack); then its recovery (none: done). True
		 * once played.
		 */
		/** The speeds across and down that carry a body from a place to another in whole frames at a pace across, under a
		 * gravity (none when nearer than a frame's pace, or without a pace). */
		std::array<float, 2> LeapSpeedTo(float Pace, float Pull, std::array<float, 2> From, std::array<float, 2> To) const;
		bool LeapAttack(float OwnGravity, uint32 Level, int32 Crouch, int32 Rising, int32 Falling, int32 Landing,
			int32 Recovery, std::array<float, 2> Speed, int32 FallingAttack, int32 LandingAttack, int32 GroundShot);
		bool RollSwing(float OwnGravity, uint32 Level, int32 Start, int32 Rising, int32 Falling, int32 Landing,
			std::array<float, 2> Speed, int32 RisingAttack, int32 FallingAttack, int32 LandingAttack, bool bKeepFacing);
		/**
		 * Its hop forward (129) or back (130), its steps at level 2: its crouch played; sent off its facing's way (or
		 * against it) at its class's speed, in the air until it comes down; then its landing (a floater instead plays
		 * its end, slowing over it). True once done.
		 */
		bool HopAction(bool bBack);
		/** A speed gained by a step up to a most, its sign kept. */
		static float Gain(float Speed, float Step, float Most) { return GainedSpeed(Speed, Step, Most); }
		/** A speed down grown by a step (up, when rising), its sign kept, never past a most. */
		static float Hasten(float Speed, float Step, float Most)
		{
			return Speed < 0.0f ? -std::min(Most, Step - Speed) : std::min(Most, Speed + Step);
		}
		/** Its hops' speeds across and up: forward and back. */
		virtual std::array<float, 2> HopSpeed() const { return {12.0f, -8.0f}; }
		virtual std::array<float, 2> HopBackSpeed() const { return {12.0f, -8.0f}; }
		/**
		 * The quick move, its steps at a level of its action: its start played (turning first, by its turning pose, when
		 * the point lies behind it, or ahead for a move backward); a dash at a speed (its facing's way, or against it),
		 * a burst attached at its centre and after-images left as it goes (every some frames, held, faded), until it
		 * reaches the point or a wall; its end played (none: at once), stopped. True once done.
		 */
		bool QuickMove(float Speed, uint32 Level, int32 Start, int32 Turning, int32 Dash, int32 End,
			std::array<float, 2> Goal, int32 ImageEvery, int32 ImageFrames, int32 ImageFade, bool bBackward);
		/**
		 * A floater's down, its phases at a level of its action: neither staggered nor knocked down meanwhile, on its
		 * own motion, its pose played out (stopped first unless it is thrown, when it falls by its down's gravity);
		 * still alive and thrown, it stops and its action ends there; else a mark on it bursts, it stops, and it lies
		 * as any body does. True once it has lain its time.
		 */
		bool FloatingDown(uint32 Level, int32 Pose, bool bThrown);
		/**
		 * The jumping attack, its steps at a level of its action: its crouch played, sent off at a speed (facing the way
		 * across it goes, unless kept); its rising pose until it comes down; its turning pose a few frames or until it
		 * lands; the attack sequence in the air, lifted at its start and slowed across, a fall asked on landing; then
		 * its landing. True once done.
		 */
		bool JumpAttack(float Rise, uint32 Level, int32 Crouch, int32 Rising, int32 WindUp, int32 Active, int32 Recovery,
			int32 Turning, int32 Landing, std::array<float, 2> Speed, bool bKeepFacing);

		// Floating (a class that floats, by the object's Floats, neither falls nor drags).
		/** Floating in this action, it hovers: bobs up and down about its place (and to and fro as it idles). */
		virtual bool Hovers() const;
		/** Its hover's bob this frame, a step of its phase further. */
		void Hover();
		/** How far its hover's phase steps each frame, in degrees. */
		virtual float HoverStep() const { return 2.0f; }
		/** The hover's phase, in degrees. */
		float HoverPhase = 0.0f;
		/** Rises or falls to a height above the floor under it, at a level of its action, then slows to a stop; true
		 * once stopped (at once for a class that does not float). */
		bool FloatToHeight(float Above, uint32 Level, int32 Animation);

		// Attacks.
		/**
		 * The attack sequence, its steps at a level of its action: the wind-up (at an animation rate) until its
		 * animation ends or a keyframe opens the window or starts the strike, and its extra frames; the active
		 * animation until its strike starts; the strike, the body sent off at a speed and slowed by a deceleration,
		 * cut short by the window when the class allows, and its extra frames; the recovery. True once played out.
		 */
		bool AttackSequence(float Rate, float Speed, float Deceleration, uint32 Level, int32 WindUp, int32 Active,
			int32 Recovery, int32 WindUpFrames, int32 ActiveFrames, bool bCancel);
		/**
		 * The second sequence: the wind-up until its animation ends or a box of kind word 6 is posed, its frames (a
		 * flash at that box as they begin); the active animation (at its own rate) until its strike starts;
		 * the strike slowed; the recovery.
		 */
		bool SecondSequence(float WindUpRate, float ActiveRate, float Speed, float Deceleration, uint32 Level,
			int32 WindUp, int32 Active, int32 Recovery, int32 WindUpFrames, int32 HoldFrames);
		/** What the class does as its strike starts. */
		virtual void OnStrike() {}
		/** What the class does as the drop attack's landing pose is set. */
		virtual void OnDropLanding() {}
		/**
		 * The cast sequence, its steps at level 1 of its action: the chant (its animation until it ends or loops, or a
		 * keyframe opens the window or starts the strike; then its loop held for its frames), the release (an animation
		 * until it ends or loops), the spell (the cast animation while the class's spell runs at level 3), the
		 * recovery. Each a -1 for none. True once played out.
		 */
		bool CastSequence(int32 Spell, int32 Chant, int32 ChantLoop, int32 ChantFrames, int32 Release, int32 Cast,
			int32 Recovery, const FCastLooks& Looks = {});
		/** The class's spell, a frame of it at a level of its action; true once it is over. */
		virtual bool CastSpell(uint32 /*Level*/, int32 /*Spell*/) { return true; }
		/** Its cast's release ends as soon as its pose carries its kind-3 box (raised by a class that casts so). */
		bool bReleaseAtShotPoint = false;
		/**
		 * Its burrowing, its steps at a level of its action: its going down played (600 frames at most); then under the
		 * ground (out of sight and out of play, unpushed, not drawn) for some frames (fewer than none: done at once;
		 * 600 at most). True once they are out.
		 */
		bool Burrow(uint32 Level, int32 Animation, int32 Frames);
		/**
		 * Its coming up, its steps at a level of its action: on entry set on the floor under it (when asked) and its
		 * waiting pose played (none: it waits out of sight and not drawn); out of play and unpushed for some frames
		 * (fewer than none: at once; 600 at most); then turned to face a live target and its rising played. True once
		 * played.
		 */
		bool Emerge(uint32 Level, int32 Rising, int32 Waiting, int32 Frames, bool bOnFloor);
		/**
		 * The charge at a point, its steps at a level of its action: turned toward the point, its wind-up played at a rate
		 * (a looping one held some frames); its strike's pose until its strike starts (one with no strike: at once); sent
		 * off at a speed and pushed on each frame up to a most (none: no most), with an attack, until a wall or within its
		 * reach of the point; then its end (turned about, when asked), slowed, with another attack, until played out or,
		 * when asked, slowed to a stop. Each pose -1 for none. True once done.
		 */
		bool Charge(float Launch, float Push, float Most, float Slowing, float WindUpRate, uint32 Level, int32 WindUp,
			int32 Active, int32 End, std::array<float, 2> Goal, int32 WindUpFrames, int32 ActiveAttack, int32 EndAttack,
			bool bTurnAtEnd, bool bUntilStill);
		/** Raised by its class, it cuts its charge short (lowered as the charge sets off). */
		bool bChargeHalted = false;
		/** On a looping stage no ceiling stops the attacks it leaps with (the four below that rise). */
		void PassCeilingsOnLoops();
		/**
		 * The drop attack, its steps at a level of its action, on its own motion: its crouch played (none: at once); its
		 * rise straight up at a speed, unpushed, without gravity, until a draw pass finds it wholly above the character
		 * lane; out of play above the camera's view, over the point across, for some frames; then straight down at the speed onto the floor (facing
		 * the target it is set on), with an attack; landed, a ground shot of a kind loosed ahead (none: -1) and its
		 * landing played with another attack (none: done at once). True once done.
		 */
		bool DropAttack(float Speed, uint32 Level, int32 Crouch, int32 Rising, int32 Waiting, int32 Landing,
			std::array<float, 2> Goal, int32 FallingAttack, int32 LandingAttack, uint32 WaitFrames, int32 GroundShot);
		/** The speeds across and down that carry a body from a place to another in a number of frames under a gravity
		 * (none in no frames). */
		static std::array<float, 2> LeapSpeedInFrames(float Pull, std::array<float, 2> From, std::array<float, 2> To,
			uint32 Frames);
		/** How far across a place lies from it, the nearer way round. */
		float DistanceAcrossTo(float X) const;

		/** Whether its target is in one of the class's zones (boxes relative to its body, turned with it). */
		bool TargetInZone(const FRefinedObject* Of, int32 Zone) const;
		/** A zone of its class placed as its body's sprite stands (none for a zone it lacks). */
		std::optional<FStrikeBox> PlacedZone(int32 Index) const;
		/** The class's zones. */
		virtual const std::array<float, 4>* Zone(int32) const { return nullptr; }

		// Its scripted mode: a task of its own the factory's set-up makes beside it. An action of the scripted modes'
		// range hands it a mode, which it then follows each frame after the enemy's own logic.
		/** Its scripted lists, as the modes 140 to 148 run them (by their place from 140): by default none. */
		virtual void ScriptedList(int32 /*Index*/) {}
		/** The list that takes up an item: a draw among the items an enemy may take up, then its scripted mode ends. */
		void TakeUpItemList();
		/**
		 * A list of commands run through at a level of its scripted mode: set up, then each requested in turn and waited
		 * for. 0 while one runs, 2 as the next begins, 1 once all are done.
		 */
		int32 RunCommands(uint32 Level, std::initializer_list<FScriptedCommand> Commands);
		/** A single command at a level of its scripted mode: requested as the level is entered, then waited for. 0 while
		 * it runs, 3 once a command held to its window finds that open, 1 once it is over. */
		int32 RunCommand(uint32 Level, FScriptedCommand Command);
		/** Its scripted mode ends: the class chooses its next. */
		void EndScriptedList();
		/** Whether the enemy was struck, down or held since its scripted mode's part last ran (a list's action cut
		 * short). */
		bool ScriptedModeStruck() const { return bScriptedModeStruck; }
		/** The class's choice of its next scripted mode: by default the mode that does nothing (139). */
		virtual void ChooseScriptedMode();
		/** A mode handed to its scripted mode: its list let go, the mode set. */
		void StartScriptedMode(uint16 Mode);
		/** The mode its scripted mode follows. */
		uint16 ScriptedMode() const { return ScriptSequence.Steps()[0]; }
		/** Its scripted mode's list has not begun yet (its commands not yet set): what a list runs may be drawn then. */
		bool ScriptedListBegins() const { return ScriptSequence.Steps()[1] == 0; }
		/** It idles after thinking: what an idle it left early had left, or the class's frames, at least 20. */
		void IdleAfterThinking(uint16 Ended);
		/** Its scripted mode's frame, after its logic pass and before its attached effects; held while the objects are. */
		void RunOwnTasks() override;

		/** A word its constructor draws, and the height the factory gives it within its spread. */
		uint32 Seed = 0;
		float Height = 0.0f;

		/** The enemy's own set-up as it appears, which its class's set-up begins with: where it then stands is kept
		 * as its home. */
		void ClassSetUp() override;
		/** How many times running it was asked the action it does (0 the first). */
		int32 Repeats = 0;
		/** The action it ended as it last chose. */
		uint16 ChosenAfter = 0;
		/** Its point: where its class's moves and attacks go, as its choices set it; while a scripted mode runs, its
		 * think sets it to its target's place instead of choosing. */
		std::array<float, 2> Point{};
		/** Where it stood as it appeared, and its lift then. */
		std::array<float, 2> Home{};
		float HomeLift = 0.0f;

		/** What its arrangement entry gives it. */
		FArrangedParameters Arranged;

		// Its entrance (EnemyEntrance.cpp).
		/** How it comes into play. */
		FEnemyEntrance Entrance;
		/** As it appears: its mode kept or fallen back for want of its poses (fallen back, it stands at its
		 * destination), it and its destination set on the floors under them, and its mode's first action. */
		uint16 ComeIn();
		/** Its entrance's end: the action it was given, else its class's (EntranceEnded). */
		void EndEntrance();
		/** Its entrance's end with no action given: its wait for the player when its arrangement holds it, else its
		 * action's end. */
		virtual void EntranceEnded();
		/** The entrances by mode: its entry pose (its class may add to it), the walk in, the drop in. */
		virtual void EntryPoseAction();
		void WalkInAction();
		void DropInAction();
		/** Thrown in (6): its down's phases, then its getting up, through moving floors when it was thrown so. */
		void ThrownInAction();

		// Its use of an item: a scripted mode draws one, its action 127 takes it up and uses it.
		/** The item it is to take up (0: none), and the frames its drink or its bite waits. */
		int32 ItemToUse = 0;
		/** The frames before it may take up another item (its choices read it): its class's wait from its first frame and
		 * from each item it takes up, run down each frame but while it uses one. */
		int32 ItemWait = 0;
		/** The frames its class waits after taking up an item before another. */
		virtual int32 ItemInterval(int32 /*Item*/) const;
		int32 DrinkFrames = 0;
		/** The items in a list a scripted mode draws among (each weighed; below three tenths of its hit points, the heal
		 * instead), then the item's use asked and followed; true once it is over. */
		bool DrawItem(std::initializer_list<std::array<int32, 2>> Choices);
		/** Its use of an item (127): the item made in its hand and shown; then thrown, dropped near, raised, eaten or drunk
		 * by its use. */
		void UseItemAction();
		/** The throw at a level: its pose; the item let go, then thrown as its hand box goes; true once played. */
		bool ThrowItemSteps(uint32 Level, FWorldItem* Item, int32 Pose);
		/** The raise at a level (the use 2): its pose taking it up, held up for the item's frames and used, then its last
		 * pose; true once played. */
		bool RaiseItemSteps(uint32 Level, FWorldItem* Item);
		/** The meal at a level (the use 0): bitten (used) at its pose's bite, and on to what is left, a bite at a time
		 * until nothing is; then its last pose; true once played. */
		bool EatItemSteps(uint32 Level, FWorldItem* Item);
		/** The drink at a level: the bottle opened, drunk (used) as often as it may be, then emptied; true once played. */
		bool DrinkItemSteps(uint32 Level, FWorldItem* Item);
		/** The speed it throws an item at (the mist and the stones dropped near). */
		std::array<float, 2> ItemThrowSpeed(int32 Item) const;
		/** What it holds, when that is an item. */
		FWorldItem* HeldItem() const;
		/** What its request does first: an item in its hand let go, broken or dropped. */
		void DropHeldItem();
		/** The items it has left behind for the taking. */
		int32 DroppedItems = 0;

		// Its phozons: the count it has taken (100000 as it comes into play) is the stock its skills spend; it draws in
		// those about it as one of the stage's absorbers (128). EnemyPhozons.cpp.
		/** The frames before it may spend phozons again (60 as it comes into play), counted down every frame. */
		int32 SkillWait = 0;
		/** It may spend phozons: some in stock and its wait out, or its wait below none. */
		virtual bool MaySpendPhozons() const { return (0 < PhozonsTaken && SkillWait == 0) || SkillWait < 0; }
		/** How far it reaches for phozons as it draws them in, and whether its drawing in is over at an age of it. */
		virtual int32 AbsorbReach() const { return 1500; }
		virtual bool AbsorbDone(uint32 Age) const { return 180 < Age; }
		/** Phozons spent from its stock (none for a count below none; never below none). */
		void SpendPhozons(int32 Count);
		/** Its drawing in (128): its pose of beginning; then one of the stage's absorbers, at its class's reach, until
		 * its class says it is done; its pose of ending. */
		void AbsorbAction();
		int32 PhozonReach() const override { return AbsorbingReach; }
		/** It takes a phozon as any body does; an enemy's gives back hit points. */
		void TakePhozon(FPhozon& Phozon) override;
		/** Its reach as it last drew phozons in. */
		int32 AbsorbingReach = 0;

		// Its call for friends, for a class that calls: once at or below a share of its hit points, it brings in up to
		// its most at once; then, once as few as its least are left, it waits its frames and calls again. RefinedEnemy.cpp.
		/** The share of its hit points it calls from, the frames between calls (-1: it never calls), the most it keeps
		 * about, and the fewest left before it waits to call again. */
		virtual float FriendsFrom() const { return 1.0f; }
		virtual int32 FriendsEvery() const { return -1; }
		virtual int32 FriendsMost() const { return 0; }
		virtual int32 FriendsLeast() const { return 0; }
		/** Its class brings in a number of friends (every class that calls has its own). */
		virtual void BringInFriends(int32 /*Count*/) {}
		/** Each step: once it has come in and while it lives, its friends counted and its wait run, and its call. */
		void CallForFriends();
		/** Its wait before it calls (0 at once; -1 waiting for its friends to fall to its least). */
		int32 FriendsWait = 0;

		// Its gauges' recovery, for a class that has it: each flinch and each down asked raises what its stagger and its
		// down gauges must reach, a raise worn away again once a while passes without another. RefinedEnemy.cpp.
		bool bGaugesRecover = false;
		/** What its stagger and its down gauges must reach (never below their thresholds, nor 400 and 100), and the
		 * frames before each raise begins to wear away (none held at first: a raise not held never wears away). */
		float StaggerNeeded = 0.0f, DownNeeded = 0.0f;
		int32 StaggerHold = -1, DownHold = -1;
		/** A flinch (400; 2000 on the harder difficulties, held 300 frames) or a down (100; 2000 on the harder ones, held
		 * 300 frames) asked raises its gauge's need. */
		void RaiseGaugeNeeds(uint16 Next);
		/** Each step of an action but a flinch, a down or a getting up, each hold runs down; once out, the stagger's need
		 * wears 5/3 a frame, the down's only on the harder difficulties. Its rates then hold its gauges to their needs. */
		void RecoverGauges(uint16 Number);

	private:
		/** Its scripted mode's step: nothing while the enemy is being made or appears, struck, down or held; else the
		 * mode's part. */
		void ScriptedModeStep(uint16 Mode);
		/** The list's command at a level: requested as the level is entered, then waited for. */
		int32 RunNextCommand(uint32 Level);

		/** Its scripted mode's steps: the mode, the list, the command, the command's entry. */
		FTaskSequence ScriptSequence;
		bool bScriptedModeStruck = false;
		std::deque<FScriptedCommand> ScriptedCommands;
	};
}
