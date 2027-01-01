#pragma once

#include "Simulation/Combat/CombatTables.h"
#include "Simulation/Effects/StageEffects.h"
#include "Simulation/Objects/RefinedObject.h"

#include <memory>
#include <optional>

namespace Psypher
{
	/** A shot's actions, by the game's own numbers. */
	namespace ShotAction
	{
		/** Waiting out its delay; appearing (an effect of its own); setting off; in flight. */
		constexpr uint16 Wait = 0x7F, Appear = 0x80, Launch = 0x81, Flight = 0x82;
		/** Its strike landed; it was struck until spent; it met the stage; it lay down where it came to rest. */
		constexpr uint16 Struck = 0x83, Spent = 0x84, Grounded = 0x85, Landed = 0x86;
		/** It goes (its vanishing pose, or a fade); it blinks before it goes. */
		constexpr uint16 Vanish = 0x87, Blink = 0x88;
	}

	/** The kind's flags, as the shot table gives them. */
	namespace ShotFlag
	{
		/** No gravity; it turns with its flight; it goes on through whatever it strikes. */
		constexpr uint32 Weightless = 1u << 0, TurnsWithFlight = 1u << 1, Pierces = 1u << 2;
		/** Another of the object's flags; out of play while it is about; it may strike its owner; it bounces back off a
		 * wall. */
		constexpr uint32 Sixteen = 0x10u, OutOfPlay = 0x20u, StrikesOwner = 0x40u, BouncesOffWalls = 0x80u;
		/** It goes on through a body its strike left without hit points. */
		constexpr uint32 PassesTheDead = 0x100u;
		/** It lies at the angle it flew at rather than level. */
		constexpr uint32 LandsAsFlown = 0x200u;
		/** Bodies push it; it runs along the floor; it never lands. */
		constexpr uint32 Pushed = 0x400u, FollowsFloor = 0x800u, NeverLands = 0x8u;
		/** Its dressing has been made. */
		constexpr uint32 Dressed = 0x2000u;
		/** Mirror floors do not show it. */
		constexpr uint32 Unmirrored = 0x800000u;
		/** Moving floors are neither landed on nor crossed. */
		constexpr uint32 PassesMovingFloors = 0x1000u;
		/** It may be loosed again when reflected. */
		constexpr uint32 Reflects = 0x4000u;
		/** Its flight ends with its frames alone, not with its animation. */
		constexpr uint32 OutlastsAnimation = 0x8000u;
		/** A world item turns its strike away. */
		constexpr uint32 ItemsTurnAway = 0x1000000u;
		/** Its speeds take the difficulty's rate (with its weightlessness, and not the next flag). */
		constexpr uint32 DifficultyRate = 0x4000001u;
		/** It goes out of play away from its owner's height. */
		constexpr uint32 NearOwner = 0x40000u;
		/** It casts no shadow. */
		constexpr uint32 Shadowless = 0x10000u;
		/** It passes through the stage's floors. */
		constexpr uint32 PassesFloors = 0x20000u;
	}

	/**
	 * How a shot looks, as the class that looses it dresses it: its animation set and the animation it plays at each
	 * stage of its flight (10000 appearing, 10001 setting off, 10002 the effect it leaves as it sets off, 10003 in
	 * flight, 10004 striking, 10005 spent, 10006 meeting the stage, 10007 landed, 10008 vanishing; -1 none), how many
	 * times its appearing effect plays, its gravity and the kind it is loosed again as when reflected; and what a
	 * homing or a bouncing kind's class reads of it.
	 */
	struct FShotLook
	{
		const FSpriteAnimationSet* Animations = nullptr;
		std::array<int32, 9> Poses{-1, -1, -1, -1, -1, -1, -1, -1, -1};
		int32 AppearLoops = -1;
		float Gravity = 0.7f;
		int32 ReflectKind = -1;
		/** Its own scale, when its class gives it one rather than its owner's. */
		std::optional<std::array<float, 2>> Scale;
		/** The frames it flies, when its class gives it more or fewer than its kind's. */
		std::optional<int32> Frames;
		/** The frames it blinks once it has landed before it goes, when its class gives it any. */
		std::optional<int32> BlinkFrames;
		/** Its turn as it is made (radians), when its class gives it one. */
		std::optional<float> Turn;
		/** The pace its animations play at, when its class gives it one rather than 1. */
		std::optional<float> Pace;
		/** Its layer and its rank among the others in it: before most bodies, unless its class places it elsewhere. */
		int32 DrawLayer = FRefinedObject::LaneLayer, DrawRank = 7;
		/** It is drawn turned about from the way it faces. */
		bool bReversed = false;
		/** What it is on the radar, of its animation set's signs. */
		ERadarSign Sign = ERadarSign::Shape;
		/** Its animations play without their sounds; or these do not fade with distance. */
		bool bSilent = false, bUndamped = false;
		/** It is shaded as its owner is while the owner is unseen. */
		bool bSharesOwnersShade = false;
		/** Whatever ends its flight but its vanishing, its animations from then on are the stage's common effects'. */
		bool bEndsInCommonEffects = false;
		/** Its attack as its strike, its landing, or its vanishing plays out (-1 none); it strikes nothing as it flies. */
		int32 StruckAttack = -1, LandedAttack = -1, VanishAttack = -1;
		bool bHarmlessInFlight = false;
		/** Its speed setting off, when its class gives it one rather than its kind's. */
		std::optional<float> StartSpeed;
		/** A bomb's blasts: on the ground, in the air (-1 none). */
		std::array<int32, 2> Blasts{-1, -1};
		/** The pieces a kind that breaks up breaks into. */
		int32 Pieces = 0;
		/** The animation its class ends it with when its holder cuts it short (-1 none). */
		int32 EndingPose = -1;

		/**
		 * A homing shot's: the object it homes on (its damage centre), else a point (none at the origin); the degrees
		 * it turns a frame at most; the frames it waits before it steers and the frames it steers (each -1 or 0: at
		 * once, for ever); and its generation (a spark's split ones count up from 0).
		 */
		struct FHoming
		{
			FRefinedObject* Target = nullptr;
			std::array<float, 2> Point{};
			float Turn = 3.0f;
			int32 Wait = -1, Steer = -1;
			int32 Generation = 0;
		};
		FHoming Homing;
		/**
		 * A bouncing shot's: whether its last bounce lands it (else it vanishes), how many times it bounces, and the
		 * speeds it bounces off across (times its heading) and up (-1: its starting speed); the sound each bounce makes
		 * (-1 none) and its volume.
		 */
		struct FBounce
		{
			bool bLands = false;
			int32 Bounces = 3;
			float Across = -1.0f, Up = -1.0f;
			int32 Sound = -1;
			uint8 SoundLevel = 127;
		};
		FBounce Bounce;
		/**
		 * A flame stream's (Mercedes's, fought as an enemy): the body it turns toward (from its given number of flames
		 * on), its number in the stream and the stream's count, the frames before it looses the next, how far ahead the
		 * next stands (by its scale), the scale each gains, and the degrees it turns toward the body at most.
		 */
		struct FFlameStream
		{
			FRefinedObject* Target = nullptr;
			int32 Index = 0, Count = 0;
			int32 Every = 4;
			float Apart = 100.0f, Growth = 0.0f, Turn = 10.0f;
			int32 TurnsFrom = 0;
		};
		FFlameStream Stream;
		/** A fire wave's row (Oswald's, fought as an enemy): its number in the row, the row's count, and the frames before
		 * it looses the next. */
		struct FWaveRow
		{
			int32 Index = 0, Count = 3;
			int32 Every = 20;
		};
		FWaveRow Row;
	};

	/**
	 * A shot (an arrow, a wave, a spell) as the original's shot class runs it: an object an enemy or the player looses,
	 * which waits out its delay, appears, sets off along its direction at its kind's speed, gains speed to its top, falls
	 * by its gravity and strikes with its kind's attack for its owner until its frames run out, it meets the stage or
	 * something strikes it down; then it plays out and goes. Its kind's record (the shot table) gives its attack,
	 * speeds, frames and flags; the stage keeps only the newest of each kind.
	 */
	class FRefinedShot : public FRefinedObject
	{
	public:
		/**
		 * Made by its owner: its kind's serial taken, at a place, setting off along a direction once its delay is out,
		 * its owner's side, scale and status taken; the owner's class dresses it.
		 */
		PSYPHERCORE_API FRefinedShot(int32 Kind, FRefinedObject& Owner, const FShotLook& Look,
			std::array<float, 2> Place, std::array<float, 2> Direction, int32 Delay);

		int32 Kind() const { return ShotKind; }
		/** Its kind's serial when it was made. */
		uint16 KindSerial() const { return Serial; }
		/** The way it heads, and whether its kind turns it along its flight. */
		const std::array<float, 2>& Way() const { return Heading; }
		bool TurnsAlongFlight() const { return (Flags & 0x2u) != 0; }
		/** Its speed setting off and its top speed; another speed to set off at (before it does). */
		std::array<float, 2> Speeds() const { return {StartSpeed, TopSpeed}; }
		void SetStartSpeed(float Speed) { StartSpeed = Speed; }
		void SetTopSpeed(float Speed) { TopSpeed = Speed; }
		/** What strikes against it still take before it is spent, as its class sets it. */
		void SetDurability(float Value) { Durability = Value; }
		/** The kind it is loosed back as once struck back (-1 none). */
		void SetReflectKind(int32 Kind) { ShotLook.ReflectKind = Kind; }
		/** Its kind's flags. */
		uint32 KindFlags() const { return Flags; }
		/**
		 * Struck down (with a reflect kind and an owner), it is loosed back by its owner as its reflect kind, toward the
		 * owner and on the other side; false without an owner or past the limit (none loosed). True ends it. A class may
		 * turn back its own way.
		 */
		virtual bool Reflect();
		/** Guarded by a body that turns shots back, it flies back the way it came and upward, the guard's own now and
		 * hurting more. A class may turn back its own way. */
		virtual void TurnBackOffGuard(FRefinedObject& Guard);
		/** The gravity its look gives it, which its flight falls by; its owner may set another as it looses it. */
		void SetLookGravity(float Value) { ShotLook.Gravity = Value; }
		/** Its speeds as its owner sends it off: setting off, gained a frame, and its top. */
		void SetSpeeds(float Start, float Gain, float Top)
		{
			StartSpeed = Start;
			Acceleration = Gain;
			TopSpeed = Top;
		}
		/** The object that loosed it, and whether its kind may strike it. */
		FRefinedObject* Owner() const { return ShotOwner; }
		bool CastsNoShadow() const override { return (Flags & ShotFlag::Shadowless) != 0; }
		const FRefinedObject* OwnedBy() const override { return ShotOwner; }
		bool StrikesItsOwner() const { return (Flags & 0x40u) != 0; }
		PSYPHERCORE_API void Forget(const FRefinedObject& Gone) override;
		/** Its logic pass; on the frame it is made, as it appears, it runs through the stage's pause, and stays free of
		 * it for that frame's third pass and the next frame's logic. */
		PSYPHERCORE_API void LogicPass() override;
		PSYPHERCORE_API void FinalPass() override;
		/**
		 * Tied to an object: it stays at the object's damage centre (or at its place) while the object keeps the action
		 * and the steps given (each -1: any), and vanishes once one changes or the object is gone.
		 */
		PSYPHERCORE_API void TieTo(FRefinedObject& Object, int32 Action, int32 Step, int32 SecondStep = -1,
			int32 ThirdStep = -1, bool bAtCentre = true);
		/** Its flight ends within these frames. */
		void ExpireIn(int32 Frames) { FramesLeft = Frames; }
		/** The frames it has left to fly. */
		int32 FramesToGo() const { return FramesLeft; }
		/** The frames it was given to fly; given anew. */
		int32 FramesGiven() const { return FramesMost; }
		void SetFrames(int32 Frames) { FramesLeft = FramesMost = Frames; }
		/** It grows a frame by a growth each way (where positive) up to a most, as it flies. */
		void SetGrowth(std::array<float, 2> Growth, std::array<float, 2> Most)
		{
			ScaleGrowth = Growth;
			MostScale = Most;
		}
		/** The frames it waits before it appears, as its holder sets them once it is loosed. */
		void SetDelay(int32 Frames) { Delay = Frames; }
		/** Its heading across, and its facing, as its holder turns it. */
		void HeadAcross(float Across) { Heading[0] = Across; }
		void Face(float Facing) { FacingX = Facing; }
		/** Its holder has it strike out: it plays its strike's end as though its strike had landed. */
		void PlayStruck() { Request(ShotAction::Struck); }
		/** Told to go, once it has appeared and unless it goes already. */
		void GoUnlessGoing()
		{
			if (bAppeared && Action() != ShotAction::Vanish && Action() != ShotAction::Blink)
			{
				Request(ShotAction::Vanish);
			}
		}
		/** Told to go (its vanishing pose, or a fade). */
		void Vanish() { Request(ShotAction::Vanish); }
		/** Its holder has it land where it is (a store's spark spent). */
		void PlayLanded() { Request(ShotAction::Landed); }
		/** Its holder sets the animation it plays. */
		void Show(int32 Animation) { SetAnimation(Animation); }
		/** Its owner sets its scale as it is loosed. */
		void Rescale(std::array<float, 2> Scale) { DrawScale = Scale; }
		/** The animation its look plays at a request (10000-10008), set anew (its owner's, before it appears). */
		void SetLookPose(int32 Request, int32 Animation)
		{
			ShotLook.Poses[static_cast<std::size_t>(Request - 10000)] = Animation;
		}
		/** It is turned by so much (radians); turned to. */
		float TurnedBy() const { return DrawTurn; }
		void SetTurn(float Turned) { DrawTurn = Turned; }
		/** It heads along a way. */
		void HeadAlong(std::array<float, 2> Way) { Heading = Way; }
		/** Guarded, it is loosed back as though struck down. */
		void ReflectOffGuards() { bReflectsOffGuards = true; }
		/** Its fading takes its alpha by a step each frame. */
		void SetFade(int32 Step) { FadeStep = Step; }
		/** Its flight ends with its frames alone (its kind's flag raised). */
		void OutlastAnimation() { Flags |= 0x8000u; }
		/** It never lands, whatever its kind (its kind's flag 8 raised). */
		void KeepAloft() { Flags |= 0x8u; }
		/** It turns with its flight, whatever its kind. */
		void TurnWithFlight() { Flags |= ShotFlag::TurnsWithFlight; }
		/** The stage's moving floors do not stop it, whatever its kind. */
		void PassMovingFloors() { Flags |= ShotFlag::PassesMovingFloors; }
		/** Its holder sets it flying anew. */
		void TakeFlight() { Request(ShotAction::Flight); }
		/** It passes through the stage's floors, whatever its kind. */
		void PassFloors() { Flags |= ShotFlag::PassesFloors; }
		/** Heads, faces and turns along a way (as its owner aims it), no longer turning along its flight. */
		PSYPHERCORE_API void AimAlong(std::array<float, 2> Way);
		const FRefinedShot* AsShot() const override { return this; }
		/** Its owner's type and variant, as its making keeps them. */
		std::array<int32, 2> Posture() const override
		{
			return ShotOwner != nullptr ? std::array<int32, 2>{ShotOwner->ObjectType, ShotOwner->Variant}
				: std::array<int32, 2>{-1, -1};
		}
		/** A world item turns its strike away: its class's rule, or its kind's flag. */
		PSYPHERCORE_API bool ItemsTurnAway() const;
		/** It takes no status. */
		bool HoldsOffStatuses() const override { return true; }
		const FRefinedObject& StrikesFor() const override
		{
			return ShotOwner != nullptr ? *ShotOwner : static_cast<const FRefinedObject&>(*this);
		}

	protected:
		int32 MapAnimation(int32 Request) override;
		bool MeetsMirrorFloors() const override { return (Flags & ShotFlag::Unmirrored) == 0; }
		void Request(uint16 Action) override;
		void EndAction(int32) override {}
		void RunActions() override;
		void AfterRegister() override;
		bool RaisesMotionDust() const override { return false; }
		bool TakesStageTint() const override { return false; }
		void ClassThirdPass() override;
		void AfterStrike(FHitRecord& Hit) override;
		void AfterHit(FHitRecord& Hit) override;

		// The class's own parts of the flight, which a kind's class adds to.
		/** Its flight's step: its pose, its attack, its frames and its class's part (a class may fly its own way). */
		virtual void Fly() { FlightStep(); }
		/** Its class's part of its flight, at a level of the flight's action; true when its flight ends by it. */
		virtual bool FlightEnds(uint32 /*Level*/) { return false; }
		/** Whether it is set against the stage as it appears (every shot, but for a class's fix). */
		virtual bool SettlesAppearing() const { return true; }
		/** It lands: what its class adds (another shot, an effect). */
		virtual void OnLanding() {}
		/** It falls on the ground and plays out there: what its class adds as it begins. */
		virtual void OnGrounded() {}
		/** It sets off: what its class does first (its way may yet be changed). */
		virtual void OnLaunch() {}
		/** It appears, its delay out: what its class does first. */
		virtual void OnAppear() {}
		/** A pass of its step: its action's frame and what goes with it every frame. */
		void ShotStep();
		/** After each pass of its step, what its class adds (the step runs again while its action changes). */
		virtual void ClassStep() {}
		/** What its class does every frame once its steps have run. */
		virtual void AfterSteps() {}
		/** What its class does every frame before its steps run, its attack let go. */
		virtual void BeforeSteps() {}
		/** What strikes against it still take before it is spent. */
		float DurabilityLeft() const { return Durability; }
		/** The action the pass of its step began with. */
		uint16 StepAction = 0;
		/** Its strike plays out: what its class adds as it begins. */
		virtual void OnStruck() {}
		/** Its light renewed after the third pass: from its strike's box, its flicker turned by a draw. */
		virtual void UpdateLight();
		/** Its class turns its strike away from world items. */
		virtual bool TurnsFromItems() const { return false; }
		/** It goes on through a body it struck: its kind's flags (through everything, or through the dead); a class
		 * may count its strikes. */
		virtual bool PassesThrough(const FHitRecord& Hit);
		/** The way it faces and turns along, for a vector it heads along: a class may face another way. */
		virtual std::array<float, 2> FacedWay(std::array<float, 2> Vector) const { return Vector; }
		/** A shot's light falls twice: about it, and along the floor under it. */
		void CastLights(std::vector<FStageLight>& Lights) const override;
		/** Its strike's end (0x83): its strike's pose played out in place, then it ends; a class may burst its own way. */
		PSYPHERCORE_API virtual void StruckStep();
		/** Landed (0x86): its owner told and its class's landing on entry, its landed pose played, then it blinks or
		 * goes; a class may lie its own way. */
		PSYPHERCORE_API virtual void LandedStep();
		/** It goes (0x87): its owner told, its vanishing pose (or a fade) played; a class may go its own way. */
		PSYPHERCORE_API virtual void VanishStep();
		/** Spent by strikes (0x84): its strike's beginning on entry, its spent pose played out in place (or a fade),
		 * then it ends; a class may crumble its own way. */
		PSYPHERCORE_API virtual void SpentStep();
		/** It meets a wall in flight with its kind's bounce: it turns back across; a class may meet it its own way. */
		virtual void BounceOffWall();
		/** The share of its frames it still has to fly (none without a limit). */
		float FramesLeftShare() const;
		/** Plays an animation at a level of its action, held in place (none: it vanishes at once); true once played.
		 * Upright, it lies level and heads right. */
		virtual bool PlayOut(uint32 Level, int32 Animation, bool bUpright);
		/** A shot of a kind loosed as its owner looses her own (her dressing, her scale), from a place along a way;
		 * none without an owner. */
		FRefinedShot* LaunchAsOwner(int32 Kind, std::array<float, 2> Place, std::array<float, 2> Direction,
			int32 Delay = 0);

		/** The animation its look plays at a request (10000-10008), or -1: of a common effects' pair one of its looks (a
		 * draw), and the common effects' splash where the floor under it is water. */
		int32 Pose(int32 Request);
		/** The way it heads (the way it set off along, unless its class turns it). */
		const std::array<float, 2>& LaunchHeading() const { return Heading; }
		std::array<float, 2> Heading{};
		/** It gains speed along its flight up to its top speed (or loses it, for a negative gain, to a stop); a class may
		 * gain its own way. */
		virtual void Accelerate();
		/** It strikes with an attack: for a shot of the player's side, the variant of the save's level of its skill. */
		void StrikeWith(int32 Attack);
		/** Its scale grown a frame by its growth (each way it is positive) up to its most; true once grown (or not
		 * growing). */
		bool Grow();
		/** Its frames counted down a frame; true once they are out (false without a limit). */
		bool FramesOut();
		/** It faces and turns along a way, as its class faces it. */
		void TurnAlong(std::array<float, 2> Along) { FaceAlong(Along); }
		/** Its look as its owner dressed it, and its kind's record. */
		const FShotLook& Look() const { return ShotLook; }
		ERadarSign RadarSign() const override { return ShotLook.Sign; }
		const FShotRecord& Record() const { return *ShotRecord; }
		/** Its owner's own animation set (a shot it looses may wear its owner's body). */
		const FSpriteAnimationSet& OwnerAnimations() const
		{
			return ShotOwner != nullptr ? ShotOwner->Animations : Animations;
		}
		/** Its speed setting off, its gain a frame and its top speed. */
		float StartSpeed = 0.0f, Acceleration = 0.0f, TopSpeed = 0.0f;
		/** Its kind's flags as they stand: a class may change them as it flies. */
		uint32& ShotFlags() { return Flags; }
		/** Frames it still flies (-1: without a limit). */
		void SetFramesLeft(int32 Frames) { FramesLeft = Frames; }
		/** The way a strike sends it, by the strike's attack's own flags (as the hit would carry them). */
		float StrikeFacing(const FHitRecord& Hit) const;

	private:
		void AppearStep();
		/** Its appearing effect ends, if it is still about. */
		void EndAppearing();
		/** What it leaves where it sets off (its 10002 animation), if it has one. */
		void RaiseSettingOff();
		void FlightStep();
		void LaunchStep();
		/** Plays an animation at a level to its end; true once played (at once without one). */
		bool PlayToEnd(uint32 Level, int32 Animation);
		/** It fades out a step; true once gone. */
		bool Fade();
		/** It faces and turns along a vector. */
		void FaceAlong(std::array<float, 2> Vector);
		/** As it moves setting off or in flight, it faces along its speeds (a class may face otherwise). */
		virtual void FaceAlongFlight(std::array<float, 2> Velocity) { FaceAlong(Velocity); }
		/** It follows the object it is tied to; false once it is let go (it vanishes). */
		bool FollowTie();
		/** A kind that follows the floor keeps to it: running, to the floor ahead, going where it drops or rises too far;
		 * still, set on the floor below it. */
		void FollowFloor();
		/** It is tied: the object it is tied to (none once gone), whether it keeps to its damage centre rather than its
		 * place, and the action and the three levels' steps it watches. */
		bool bTied = false;
		bool bTiedAtCentre = true;
		FRefinedObject* TiedTo = nullptr;
		std::array<int32, 4> TieWatch{-1, -1, -1, -1};
		/** It has come to rest at its landing's end: it blinks, or it goes. */
		void AfterLanding();
		bool bReflectsOffGuards = false;
		/** The times it has been loosed back before. */
		int32 Reflections = 0;

		int32 ShotKind = -1;
		/** It has yet to run its first logic pass, in which it appears: until then it stands at its entrance, and its
		 * third pass neither lights it nor places it in the grid. */
		bool bAppearing = true;
		FRefinedObject* ShotOwner = nullptr;
		const FShotRecord* ShotRecord = nullptr;
		FShotLook ShotLook;
		/** Its kind's serial when it was made, which the newest of the kind count against. */
		uint16 Serial = 0;
		/** Its delay before it appears. */
		int32 Delay = 0;
		/** Frames it still flies (-1 without a limit) of the most it was given; frames before it may land; frames it
		 * blinks before it goes. */
		int32 FramesLeft = -1, FramesMost = -1;
		int32 LandingGrace = 0;
		int32 BlinkFrames = 0;
		/** What strikes against it still take before it is spent. */
		float Durability = 0.0f;
		/** Its growth a frame each way as it flies, and the most it grows to. */
		std::array<float, 2> ScaleGrowth{}, MostScale{};
		/** The floor's height it last ran along (a kind that follows the floor), 100000 for none. */
		float LastFloor = 100000.0f;
		/** Its kind's flags, with the bit its dressing sets. */
		uint32 Flags = 0;
		/** The alpha its fading takes away a step (a negative step), and the height its owner last stood at. */
		int32 FadeStep = -16;
		float OwnerY = 100000.0f;
		/**
		 * Its appearing effect, as the stage's effects play it: its body (its look's appearing animation, set as the
		 * shot appears and stepped once a frame after the objects' passes) and what its keyframes raise; whether one is
		 * playing.
		 */
		/** The effect it appears in, a task of the stage's effect manager it keeps a weak link to. */
		std::weak_ptr<FStageEffect> Appearing;
	};
}
