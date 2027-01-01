#pragma once

#include "Formats/ItemTree.h"
#include "Formats/RefinedParameters.h"
#include "Formats/SpriteAnimation.h"
#include "Presentation/RefinedSpritePlacement.h"
#include "Presentation/StageActorPass.h"
#include "Simulation/Combat/AttachedEffects.h"
#include "Simulation/Combat/HitRecord.h"
#include "Simulation/Combat/Status.h"
#include "Simulation/Combat/StrikeBoxes.h"
#include "Simulation/Effects/StageEffects.h"
#include "Simulation/Objects/BodyFlash.h"
#include "Simulation/Objects/CastShadow.h"
#include "Simulation/Objects/ObjectLight.h"
#include "Simulation/Objects/ObjectMove.h"
#include "Simulation/Objects/RadarSign.h"
#include "Simulation/RefinedSpriteEvents.h"
#include "Simulation/Shots/ThrownChain.h"
#include "Simulation/Random/MersenneTwister.h"
#include "Simulation/Sprites/Sprite.h"
#include "Simulation/TaskSequence.h"
#include "Sound/StageSounds.h"

#include <array>
#include <map>
#include <memory>
#include <optional>
#include <vector>

namespace Psypher
{
	class FRefinedEnemy;
	class FRefinedObjects;
	class FRefinedPlayer;
	class FRefinedNpc;
	class FRefinedShot;
	class FStageEffect;
	namespace Presentation
	{
		class FDisplayList;
		class FStageSceneActor;
	}
	struct FActorEntranceTraits;
	struct FLeftThing;
	struct FReflectedBody;
	struct FStageMirrorLine;
	struct FPhozon;
	struct FShotLook;
	struct FCombatSettings;
	struct FForceZone;
	struct FStageCameraLayout;
	struct FUsedItem;

	/** The actions every object has, by the game's own numbers. */
	namespace ObjectAction
	{
		constexpr uint16 Entrance = 0, Readied = 1, Idle = 7, Walk = 8, Jump = 9, Fall = 10, Flinch = 11, Down = 12, Death = 15;
		constexpr uint16 Guard = 17;
		/** Its counter: a striker found close ahead once it has guarded enough strikes in a row. */
		constexpr uint16 Counter = 22;
		constexpr uint16 GroundSlide = 13, GetUp = 14, GuardKnockback = 18, Dash = 19, Turn = 20, Held = 25;
		/** Struck as it is held, it flinches in its holder's grip. */
		constexpr uint16 HeldFlinch = 26;
		/** Holding a body it seized; the hold broken (the held body got away). */
		constexpr uint16 Holding = 23, HoldBroken = 24;
		/** A stunned body reels; a frozen or bound one stands encased; a cursed enemy is changed. */
		constexpr uint16 Stunned = 27, Frozen = 28, Cursed = 29;
		/** Gone without dying: it fades from the stage. */
		constexpr uint16 Vanishing = 30;
	}

	/** The part an enemy plays in the encounter that brought it in: the round's boss, a middle boss (as its arrangement
	 * marks it, or as a few classes mark themselves), or neither. */
	enum class EBossRank : uint8 { None, Middle, Round };

	/** The stage's arrangement as a body it brought in knows it: told of the body's defeat, and of its treasure found
	 * (the save's flag its row names raised, so that the treasure is not given again). */
	class IArrangementLink
	{
	public:
		virtual void Defeated(FRefinedObject& Body) = 0;
		virtual void MarkTreasure() = 0;

	protected:
		~IArrangementLink() = default;
	};

	/**
	 * A Refined stage object as the original's object class runs it (the player and every enemy derive from it): its
	 * action as a sequence of steps, its body against the stage, its body sprite and the boxes its sprites carry, its
	 * status, and what a strike does to it. The object manager runs its passes in the task tree's order.
	 */
	class FRefinedObject
	{
	public:
		PSYPHERCORE_API FRefinedObject(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random);
		virtual ~FRefinedObject() = default;
		FRefinedObject(const FRefinedObject&) = delete;
		FRefinedObject& operator=(const FRefinedObject&) = delete;

		uint16 Action() const { return Sequence.Steps()[0]; }
		const FTaskSequence& Steps() const { return Sequence; }
		float Facing() const { return FacingX; }
		/** Whether a place across lies ahead of it, the way it faces. */
		bool LiesAhead(float X) const;
		/** Within its width at its scale of a point, measured across or straight (unless it pushes no one, pushing toward
		 * a body counts). */
		bool WithinReach(std::array<float, 2> Point, bool bStraight = false) const;
		/** The straight distance from its place to another's, the nearer way round a looping stage. */
		float DistanceTo(const FRefinedObject& Other) const;
		/** The distance across, and the height, from its place to another's (the nearer way round), less both bodies'
		 * half widths at their scales when asked (then never below none). */
		float DistanceAcross(const FRefinedObject& Other, bool bLessWidths) const;
		float DistanceDown(const FRefinedObject& Other, bool bLessWidths) const;
		/** The unit way from its place to a point (its copy nearer, round a looping stage); none when they meet. */
		std::array<float, 2> UnitWayTo(std::array<float, 2> Point) const;
		/** Whether its body box, where it stands, meets a box (or the box a lap over, round a looping stage); an empty
		 * box meets nothing. */
		bool BodyMeetsBox(const FStrikeBox& Box) const;
		std::array<float, 2> Velocity() const { return {VelocityX, Body.Ground.VerticalVelocity}; }
		/** Sets its speeds across and down (as another object sends it off). */
		void SetVelocity(std::array<float, 2> Speed)
		{
			VelocityX = Speed[0];
			Body.Ground.VerticalVelocity = Speed[1];
		}
		bool Grounded() const { return (Body.Motion.ContactFlags & 1u) != 0; }
		const Simulation::FSprite& Sprite() const { return BodySprite; }
		/** The shadow it casts this frame (none: it has none, or the floor rises over its feet). */
		PSYPHERCORE_API std::optional<FCastShadow> CastShadow();
		/** The body as drawing places and poses it, between the simulation's steps. */
		Simulation::FSprite& SpriteForDrawing() { return BodySprite; }
		/** Its sprites as they are drawn, in order: its extra sprites, its body's among them after the first
		 * `SpritesDrawnBeforeBody` (just its body's for most objects). */
		std::vector<Simulation::FSprite*> SpritesForDrawing();
		/** Those of a body its last draw pass left unposed, being beyond the view play goes by, as a wider picture shows it: posed
		 * where it stands, its own left as they are. */
		std::vector<Simulation::FSprite> SpritesBeyondView();
		bool PosedToDraw() const { return bPosedToDraw; }
		/** The body it holds, drawn with it, over it but for the parts of its own that come before what it holds (none: it
		 * holds nothing, or nothing that is seen). */
		PSYPHERCORE_API FRefinedObject* DrawnHeld() const;
		/** Its body's sprite once more with just those parts (none: it has none). */
		PSYPHERCORE_API std::optional<Simulation::FSprite> FrontOfHold() const;
		/** It and what it holds as the mirror floor it is over shows them (none: it is over none). */
		PSYPHERCORE_API std::optional<FReflectedBody> Reflection();
		/** A sprite it carries that is no part of its body, in a layer of its own and drawn though the body is not (none: it
		 * has none to draw this frame). */
		virtual const Simulation::FSprite* CarriedSprite() const { return nullptr; }
		/** The stage draws it among the scenery of its layer, in the order its file lists them. */
		virtual bool DrawnByStage() const { return false; }
		/** What its class draws beside its sprites in the stage's view, of its own picture (most nothing). */
		virtual void DrawBeside(Presentation::FDisplayList& /*List*/, uint32 /*View*/, uint32 /*Picture*/) {}
		/** The chain it draws after it, though it is out of sight itself (none but Velvet's long chains have one). */
		virtual std::optional<FThrownChain> ChainAfter() const { return std::nullopt; }
		/** None of them is drawn this frame, though their animations run on (it blinks, or is out of sight). */
		PSYPHERCORE_API bool HiddenFromView() const;
		/** Its sign is on the stage's radar, and how much of it. */
		PSYPHERCORE_API bool OnRadar() const;
		uint8 RadarOpacity() const { return MapAlpha; }
		virtual ERadarSign RadarSign() const { return ERadarSign::Shape; }
		/** The enemies do not see it this frame, nor is it marked on the round's map. */
		PSYPHERCORE_API bool OutOfSight() const;
		/** The turn it is drawn at. */
		float DrawnTurn() const { return DrawTurn; }
		/** A small gauge of its hit points goes with it: its row is told of, and it is none of the great ones. */
		PSYPHERCORE_API virtual bool HasSmallGauge() const;
		/** That gauge is drawn this frame; and the body it stands by, what stands for this one if anything does. */
		PSYPHERCORE_API bool ShowsSmallGauge() const;
		const FRefinedObject& GaugeStandsBy() const { return CurseFrog != nullptr ? *CurseFrog : *this; }
		/** The frog standing for it while it is cursed (none otherwise). */
		FRefinedObject* StandingFrog() const { return CurseFrog; }
		/** It guards, or is knocked back on its guard; and the share of its guard gauge it has left. */
		PSYPHERCORE_API bool OnGuard() const;
		float GuardShare() const { return GuardGauge / GuardGaugeMost; }
		/** What its flashes, its fall and its ills lay over one of its sprites, as its last draw pass left it: over its
		 * body's, or its extra ones'. */
		const FItemColour& FogOfStage() const { return StageFog; }
		const FBodyFlashes::FShade& ShadeOver(const Simulation::FSprite& Sprite) const
		{
			return &Sprite == &BodySprite ? BodyShade : ExtraShade;
		}
		/** What its sprite takes up on the stage, at its copy nearer the view round a looping one (its shift there). */
		static FStrikeBox PlacedExtent(const Simulation::FSprite& Sprite, const FRefinedObjects* Objects, float& Shift);
		/** A sprite by its number: 0 its body's, then its extra sprites; none past them. */
		Simulation::FSprite* SpriteAt(int32 Index);
		const Simulation::FSprite* SpriteAt(int32 Index) const;
		/** The attack the body's strikes carry, or -1. */
		int32 Attack() const { return AttackId; }
		/** Its boxes by kind, relative to its position, as its last final pass measured them. */
		const FStrikeBoxes& Boxes() const { return LocalBoxes; }
		const FActorStatus& Status() const { return CurrentStatus; }
		/** The level its status is of. */
		int32 Level() const { return StatusLevel; }
		/** Its task has ended (a death played out): the manager drops it. */
		bool Ended() const { return bTaskEnded; }
		/** It was about when the stage was held for a menu: it stands until play goes on (a body made meanwhile runs). */
		bool bHeldForMenu = false;
		/** The same of what it carried then, the player's too: its attached effects and its own tasks. */
		PSYPHERCORE_API void HoldEffectsForMenu(bool bHold);
		/** Its task ends at once, as another object may end it: its class's going first (once), then its passes stop and
		 * the manager drops it. */
		PSYPHERCORE_API void EndTask();
		/** It runs on while the stage's objects are paused (its frame's flag, as its last action raised it). */
		bool RunsThroughPause() const { return (ObjectFlags[1] & (1u << 6)) != 0; }

		/** Its status at a level from its row's growth table, and its hit points full, as its first frame leaves it. */
		PSYPHERCORE_API void EnterLevel(int32 NewLevel, EDifficulty Difficulty);
		/** Made as the factory makes a character for the stage's arrangement: its level kept for the status it takes as it
		 * appears (until then the object's own: 1 hit point of 100), its row's drop table for the round's tier, its
		 * entrance to come; not yet placed. */
		PSYPHERCORE_API virtual void Prepare(int32 Level, EDifficulty Difficulty);
		/** Its level kept for its first frame's status, which it takes as it appears. */
		void AwaitLevel(int32 Level, EDifficulty Difficulty)
		{
			StatusLevel = Level;
			AwaitedDifficulty = Difficulty;
			bLevelAwaited = true;
		}
		/** Placed where it comes in, standing (not falling from a height it never had), facing a way. */
		PSYPHERCORE_API void PlaceAt(std::array<float, 2> Place, float Facing);
		/** What its arrangement's placement asks of its class: whether it has a walk and an entry pose, whether it floats
		 * (and at what height above the floor, for a body that takes part). */
		PSYPHERCORE_API virtual FActorEntranceTraits EntranceTraits();
		/** Its class keeps it off the ground, at a height above the floor. */
		virtual bool Floats() const { return false; }
		/** Standing still, it is set on the floor nearest it as it appears: neither what floats nor what is made where it
		 * is (a sheep). */
		virtual bool SetOnFloorAsItAppears() const { return !Floats(); }
		/** Its status follows its row's alternate growth table: the factory's mark for every character but the player
		 * outside the round's first flag, which a looping row's placement takes away before its first frame. */
		bool bAlternateGrowth = true;
		/**
		 * Its level changed (none below 0; the same level kept as it is, unless it is the first): its status that
		 * level's, its hit points kept in proportion to the new most (an enemy's by the difficulty's share).
		 */
		PSYPHERCORE_API void SetLevel(int32 NewLevel);

		/**
		 * The draw pass's part the simulation reads: the body placed at its position, mirrored by its facing, and
		 * posed, which places the collision boxes the next frame's strikes and bodies are tested with; once it has
		 * appeared and while nothing holds it, its view measured against the stage's character lane (contact bits 12
		 * to 15) and its surface effects raised (not for a stage's own entry beyond the lane).
		 */
		PSYPHERCORE_API virtual void DrawPass();
		/**
		 * After the draw passes, a body drawn there that stands across a looping stage's seam from the camera posed
		 * again at its copy nearer the camera: each of its sprites moved across by the shift its view's measure kept. So
		 * it is drawn there, and its boxes, which the next frame's strikes meet, lie there. The player, whom the camera
		 * follows, and a body in views 47 to 67 stay where they are.
		 */
		void PoseAcross();
		/**
		 * Which sides of the stage's character lane a posed sprite's animation extent lies wholly beyond, the extent
		 * taken at its copy nearer the camera on a looping stage (the shift across to that copy given back, 0
		 * elsewhere): 1 left, 2 right, 4 above, 8 below; 0x10 with no animation playing, 0 on a stage without a lane.
		 * Its body's, or any sprite's.
		 */
		uint32 ViewSides(float& Shift) const { return ViewSidesOf(BodySprite, Objects, Shift); }
		PSYPHERCORE_API static uint32 ViewSidesOf(const Simulation::FSprite& Sprite, const FRefinedObjects* Objects,
			float& Shift);
		/** The same of the lane as a picture shows it. */
		PSYPHERCORE_API static uint32 ViewSidesOf(const Simulation::FSprite& Sprite, const FRefinedObjects& Objects,
			const FStageCameraBounds& View, float& Shift);

		/** The task's passes as the manager runs them: first (drag and gravity), logic, third and final. Logic, third
		 * and final hold while the objects are paused or the object's stop timer runs. */
		PSYPHERCORE_API virtual void FirstPass();
		PSYPHERCORE_API virtual void LogicPass();
		PSYPHERCORE_API virtual void ThirdPass();
		PSYPHERCORE_API virtual void FinalPass();

		/** The manager the object is registered with, or none (a test that runs the object alone). */
		FRefinedObjects* Objects = nullptr;

		/** Whether a box of a kind on one of its sprites meets one of another kind on one of another's. */
		bool SpritesMeet(const FRefinedObject& Other, uint32 Kind, uint32 OtherKind) const;

		/** The box bodies are pushed apart by, placed. */
		virtual FStrikeBox PushBox() const;

		/** The player's class: the player's own rules in the strike and the damage. */
		virtual bool IsPlayer() const { return false; }
		/** The player changed into a frog by a curse: she rolls no criticals. */
		virtual bool InFrogForm() const { return false; }
		/** The body the battle's enemies are set on in its place (itself, but for Velvet while her decoy stands). */
		virtual FRefinedObject& BattleTarget() { return *this; }
		/** A class that takes part in the battle as an enemy (every enemy, not the player): its death scores the stage's
		 * player, its walk in is paced at random, its arrangement may hold it until the player comes near. */
		virtual bool TakesPart() const { return false; }
		/** The object as an enemy, which the battle director sets on its targets; none for other classes. */
		virtual FRefinedEnemy* AsEnemy() { return nullptr; }
		/** The enemies' class (every enemy, whatever its side). */
		virtual bool IsEnemy() const { return false; }
		/** The object as the player, whose eating and drinking an item's use reads; none for other classes. */
		virtual FRefinedPlayer* AsPlayer() { return nullptr; }
		/** Off the ground, as a striker riding its struck body's rise asks (an enemy's answer; the port's other bodies
		 * are never ridden). */
		virtual bool RiddenAloft() const { return false; }
		/** Whose strike its strike is: its own, or a shot's owner's (whose status and row a hit reads; the critical stays
		 * the striker's own). */
		virtual const FRefinedObject& StrikesFor() const { return *this; }
		/** The object as one of the stage's speakers; none for other classes. */
		virtual FRefinedNpc* AsNpc() { return nullptr; }
		/** The body it belongs to, while that is about: a shot's owner, the maker of a body made during play; else
		 * none. */
		virtual const FRefinedObject* OwnedBy() const { return nullptr; }
		/** The object as a shot; none for other classes. */
		virtual const FRefinedShot* AsShot() const { return nullptr; }
		/** The world item's class (an item dropped on the stage), which the camera's framing passes over. */
		virtual bool IsWorldItem() const { return false; }
		/** A sheep or a chicken (a planted seed's or egg's), which Belial eats as it eats an enemy. */
		virtual bool IsFarmAnimal() const { return false; }
		/** Its place as its last third pass left it, once it has appeared. */
		std::array<float, 2> RegisteredPlace{};
		/** Its end is no kill to be shown: a lethal hit raises no big spark and does not jolt the camera (the drops'
		 * chest striking itself open). */
		bool bQuietEnd = false;
		/** Its defeat releases no phozons (a body another made during play, as a hive its bees). */
		bool bReleasesNoPhozons = false;
		/** Its defeat scores the stage's player nothing. */
		bool bScoresNothing = false;
		/** Fallen, it keeps its colours (a chest, a shot, the Last Dragon); every other body is darkened. */
		bool bKeepsColoursFallen = false;
		/** It is shaded as its owner is while the owner is unseen (Velvet's chains). */
		bool bSharesOwnersShade = false;
		/** No numbers rise from it. */
		bool bShowsNoNumbers = false;
		/** Spared every frame, so that no blow takes its last hit point (a capture filming a fight on past where the
		 * player would have fallen). */
		bool bAlwaysSpared = false;
		/** The stage deals it its final blow at the end of its logic (a body thrown out of another to fall dead). */
		bool bFelledAtOnce = false;
		/** The same, for a body with hit points left. */
		void MarkToBeFelled() { bFelledAtOnce = bFelledAtOnce || HitPoints != 0; }
		/** Its boss gauge stands in its plain form: a bar of its hit points, which strikes take from itself. */
		bool bPlainGauge = false;
		/** It asks for no gauge as it appears, whatever its rank (a body whose parts have them). */
		bool bAsksNoGauge = false;
		/** Its arrangement marked it a middle boss as well as the round's: its gauge's entry is a middle boss's. */
		bool bMiddleBossGauge = false;
		/** It flashes with a colour, fading out over a number of frames; by its kind's way where asked (some kinds are
		 * tinted, not covered, and stay so). */
		PSYPHERCORE_API void Flash(int32 Frames, const FFlashColour& Colour, bool bKindsWay = false);
		const FBodyFlashes& FlashesShown() const { return BodyFlashes; }
		/** An attack of another's strikes it outright (the battleship's landing with her aboard). */
		void TakeBlowOf(FRefinedObject& Striker, int32 Attack);
		/** The frames a body its attack struck stops for, as its class changes them; whether its attack may hurt the
		 * body it met (a shot that spares other shots). */
		virtual int32 StopFrames(const FHitRecord& /*Hit*/, int32 Frames) const { return Frames; }
		virtual bool MayHurt(const FHitRecord& /*Hit*/) const { return true; }
		/** Floors that are jumped up through are fallen through too, this frame. */
		bool PassesRideThrough() const { return (ObjectFlags[0] & (1u << 7)) != 0; }
		/** The camera keeps the stage's own zoom for it however near it is (its frame's flag). */
		bool KeepsCameraZoom() const { return (ObjectFlags[1] & (1u << 25)) != 0; }
		/** The first word of its frame's flags, and the second. */
		uint32 FrameFlags() const { return ObjectFlags[0]; }
		uint32 SecondFrameFlags() const { return ObjectFlags[1]; }
		/** The part groups of its body its class leaves undrawn now (none for most). */
		virtual uint16 HiddenParts() const { return 0; }
		/** The boxes of its pose's platforms that are no floors of the stage now, a bit each in their order. */
		virtual uint32 PlatformsLeftOut() const { return 0; }
		/** It has appeared on the stage. */
		bool Appeared() const { return bAppeared; }
		/** Enemies may set upon it: it is alive, nothing keeps it out of their sight and no decoy covers it. */
		bool CanBeTargeted() const
		{
			return (ObjectFlags[0] & (1u << 21)) == 0 && HitPoints != 0 && !HasEffect(EffectKind::Decoy);
		}
		/** A phozon may choose it as its absorber: alive, and not held out of their sight (a skill holds the player
		 * so). */
		bool MayTakePhozons() const { return (ObjectFlags[1] & (1u << 21)) == 0 && HitPoints != 0; }
		/** The stage is left and it goes along: its body as it was made, standing nowhere yet, what it had struck and how it
		 * moved forgotten. Its status, and what ails or helps it, stay. */
		PSYPHERCORE_API virtual void LeaveStage();
		/** What of it the round keeps when its stage is left: nothing, for most bodies. */
		virtual std::vector<FLeftThing> LeftBehind() const;
		/** Another object is gone from the stage: whatever this one kept of it is let go. */
		PSYPHERCORE_API virtual void Forget(const FRefinedObject& Gone);
		/** The body it holds (a seizing strike took it), and the body that holds it; none for either. */
		FRefinedObject* HeldBody() const { return HeldObject; }
		/** The layer its body was last drawn in. */
		int32 DrawnLayer() const { return BodySprite.Priority; }
		/** Drawn just before another body, in its view: its keyframes move it among its layer's, not in depth. */
		void DrawBefore(const FRefinedObject& Other);
		/** The rate its animation plays at this frame, set by another's action (a cook hurrying a meal). */
		void PaceAnimation(float Rate) { AnimationRate = Rate; }
		const FRefinedObject* HeldBy() const { return HolderObject; }

		// A body changed under a curse and the frog standing for it.
		/** A status it carries given to another at a full gauge for the time it has left, and an effect of a kind with its
		 * values and time, as a changed body and its frog hand them over. */
		void GiveStatus(FRefinedObject& To, int32 Status) const;
		void GiveEffect(FRefinedObject& To, int32 Kind) const;
		/** The smoke of a body's change under a curse (and back), at its place. */
		FStageEffect* RaiseChangeSmoke();
		/** A hit passed on to it from the frog standing for it: taken though it is out of play. */
		void TakeHitPassedOn(FHitRecord& Hit);
		/** Held, its holder lets it go and seizes another body in its place. */
		void GiveHolderTo(FRefinedObject& Other);
		/** An item given it at a place (the player's pockets take it); false when it cannot take it. */
		virtual bool ReceiveItem(int32 /*Item*/, int8 /*Grade*/, std::array<float, 2> /*Place*/) { return false; }
		/**
		 * An item used (Items/ItemUse.cpp): a potion drunk or thrown, a meal or a fruit eaten, a seed planted. Its
		 * blessings and hit points are this object's; the shots it looses strike for this object, on its side (a
		 * player's at their item's power).
		 */
		PSYPHERCORE_API void UseItem(const FUsedItem& Item);
		/** Its cursing cloud gone (not landed) leaves its curse where it was, with the camera's jolt. */
		void LeaveCurse(const FRefinedShot& Cloud, bool bLanded);
		/** Every item lying about but the one used, as a potion turns it: into what its table of the grade gives, or
		 * into its worth of phozons, a flash at each it may turn. */
		void TurnLyingItems(const FRefinedObject* Used, int32 Grade, bool bIntoPhozons);
		/** Phozon points given it (the player's points; no other object's are read). */
		virtual void AddPhozonPoints(float /*Points*/) {}
		/** The power its strikes take in place of their attack's, when not negative (an item's shot, a circle's spark
		 * given one). */
		float GivenPower = -1.0f;
		/** A drain sent back to it has come (of its kind, with what it brings): what its class takes from it. */
		virtual void DrainReturned(int32 /*Kind*/, int32 /*Value*/) {}
		/**
		 * Two drains of a kind rise off it for another, bringing a value: one flies to that one, one stays on its own
		 * centre, each in one of their two pairs of looks in turn.
		 */
		void SendDrain(FRefinedObject& Receiver, int32 Kind, int32 Value);
		/** A shot it loosed has landed, or gone: what its class does then (Mercedes's charged bolt bursts). */
		virtual void ShotEnded(FRefinedShot& /*Shot*/, bool /*bLanded*/) {}
		/** Its two posture words, which its strikes carry: its owner's type and variant (a shot's), else none (-1). */
		virtual std::array<int32, 2> Posture() const { return {-1, -1}; }
		/** The side its strikes are on and the side that may strike it: 0 the enemies', 1 the player's. */
		int32 Group = 0;
		/** The side another's strike meets it as, and the side its own strikes are on, when its class gives them apart
		 * from its own (-1: its own; 3 any side may strike it). */
		int32 StruckSide = -1, StrikingSide = -1;
		int32 SideStruck() const { return StruckSide != -1 ? StruckSide : Group; }
		int32 SideStriking() const { return StrikingSide != -1 ? StrikingSide : Group; }

		/** Where it lies to whoever looks for it or asks how near it is: its place (a piece of the stage, its middle). */
		virtual std::array<float, 2> SoughtAt() const { return Body.Motion.Position; }
		/** Its body's centre (its body box's, or its place; a class may give another). */
		PSYPHERCORE_API virtual std::array<float, 2> DamageCentre() const;
		/** The middle of the top of its body box (its place when the box is empty). */
		PSYPHERCORE_API std::array<float, 2> BodyTopCentre() const;
		/** How far toward the view it stands (its third coordinate; away from it below 0), as its arrangement's row or who
		 * looses it has it. */
		void SetDepth(float Depth) { Lift = Depth; }
		/** Where its body is drawn: its place with its hover's and its shake's offsets, and its lift. */
		std::array<float, 2> DrawnPlace() const
		{
			return {Body.Motion.Position[0] + DrawOffset[0] + ShakeOffset,
				Body.Motion.Position[1] + DrawOffset[1] + Lift};
		}
		/** Its body's centre where it is drawn, with the same offsets. */
		std::array<float, 2> DrawnCentre() const
		{
			const std::array<float, 2> Centre = DamageCentre();
			return {Centre[0] + DrawOffset[0] + ShakeOffset, Centre[1] + DrawOffset[1] + Lift};
		}
		/** A corner of the first posed box of a kind word on its body (or a later one of the kind, or on another of its
		 * sprites by `SpriteAt` number) where the stage places it (the nearer way round), or none. */
		std::optional<std::array<float, 2>> BoxCorner(uint32 Kind, uint32 Corner, uint32 Occurrence = 0,
			int32 Sprite = 0) const;
		/** The layer its body and what rises from it (dust, glows) are drawn in, in its view. */
		static constexpr int32 LaneLayer = 3;
		int32 DrawLayer = LaneLayer;
		/** Its rank in its layer, from 0 (behind the others) to 8, when it has one of its own rather than its class's;
		 * and how far within its rank it is drawn before the others. */
		std::optional<int32> DrawRank;
		int32 SortOffset = 0;
		static constexpr int32 UnrankedDrawing = 9;
		/** How many of the stage's views behind its own it is drawn in. */
		int32 ViewsBehind = 0;
		/** How far across a looping stage its sprites are drawn, to its copy nearer the camera: its view's measure's
		 * shift, kept each draw pass once it has appeared (0 where the stage does not loop). */
		float ViewShift = 0.0f;
		/** How its body's sprite was last placed. */
		Presentation::FRefinedSpritePlacement SpritePlacement;
		/** The mark of the first of its body's tracks that come before what it holds (none: -1). */
		virtual int32 FrontMark() const { return -1; }
		/** Mirror floors show it, and water ripples about its feet. */
		virtual bool MeetsMirrorFloors() const { return true; }
		/** The mirror floor it was last over, and how high its surface is for the body. */
		const FStageMirrorLine* MirrorUnder() const;
		float SurfaceUnder(const FStageMirrorLine& Line) const;
		/** The ripple raised at its feet as it comes to a stage with water, unseen until it stands in it; and left to fade. */
		void RaiseRipple();
		void LeaveRipple();
		/** Set against the stage, its ripple shows more, or less, as it stands in the water; at once as it appears. */
		void ShowRipple(uint8 Opacity);
		void SettleRipple();
		/** Its reflection wavers on, and its ripple goes with it, as its draw pass places it. */
		void FollowSurface();
		FStageEffectLink Ripple;
		uint32 ReflectionPhase = 0;
		FStrikeBox SeenExtent;
		/** It is placed and posed as its reflection; out of the enemies' sight it has none. */
		bool bReflecting = false, bDarkShape = false;
		/** Its last draw pass posed it to be drawn. */
		bool bPosedToDraw = false;
		/** The rank it is drawn at, and a rank's sort key (the unranked's is the middle rank's). */
		int32 CurrentDrawRank() const;
		static int32 RankSortKey(int32 Rank);
		/** The view a scene has it drawn in, the stage's character lane while none has (a scene's end gives it back). */
		std::optional<uint32> SceneView;
		/** The view it is drawn in. */
		int32 ShownView() const;
		/** Its body's sort key within its layer. */
		int32 SortKey() const { return BodySprite.Depth; }
		/** Its body's scale as drawn, which the glow of a phozon it releases takes. */
		std::array<float, 2> BodyScale() const { return DrawScale; }
		/** Its scale set, as its owner sets a shot's. */
		void SetScale(std::array<float, 2> Scale) { DrawScale = Scale; }
		/** Its body's first colour's alpha, and set (a shot faded in by its owner). */
		uint8 Alpha() const { return BodySprite.Colours[0].A; }
		void SetAlpha(uint8 Alpha) { BodySprite.Colours[0].A = Alpha; }
		/** Its body's first colour set at once (a shot's by its owner). */
		void ColourBody(const FSpriteColour& Colour)
		{
			BodySprite.Colours[0] = BodySprite.ColourTargets[0] = Colour;
			BodySprite.ColourFades[0] = 0;
		}
		/** Its light, its phase turned by a random step every frame it runs while it is on (on any stage, dark or not). */
		FObjectLight BodyLight;
		/** What it lights a dark stage with now: nothing before it has appeared, or while another holds it. */
		std::vector<FStageLight> StageLights() const;

		// The phozons it absorbs, while it is one of the stage's absorbers.

		/** Where on it a phozon flies to: the first corner of its body's first posed box of kind 0x10 (the nearer way
		 * round), or its damage centre. */
		PSYPHERCORE_API virtual std::array<float, 2> AbsorbPoint(const FPhozon& Phozon) const;
		/** It takes a phozon that has reached it: its count of those taken, and a sparkle with the phozon's glow when
		 * one may be made. */
		PSYPHERCORE_API virtual void TakePhozon(FPhozon& Phozon);
		/** The hit points an enemy's phozon gives back to it, by the difficulty and the game's mode. */
		int32 PhozonHeal() const;
		/** How far it reaches for phozons: of two absorbers, a phozon goes to the farther-reaching. */
		virtual int32 PhozonReach() const { return 0; }
		/** It pulls phozons at full strength at once (it reaches beyond 1000). */
		bool PullsAtOnce() const { return 1000 < PhozonReach(); }
		/** It turns phozons away for now. */
		virtual bool RefusesPhozons() const { return false; }
		/** It is one of the stage's absorbers. */
		bool bAbsorbsPhozons = false;
		/** The phozons it has taken. */
		int32 PhozonsTaken = 0;
		/**
		 * Phozons released (an enemy's, each from the stage's pool): their count drawn between two bounds, each at a
		 * place (the body's centre unless given), sent up and across by a draw of the C library's, at the scale given;
		 * absorbed only after 20 frames; each with its glow when asked, and given to the planted seeds first when
		 * asked.
		 */
		PSYPHERCORE_API void ReleasePhozons(float Scale, int32 Least, int32 Most, const std::array<float, 2>* Place,
			bool bGlow, bool bSeedsFirst = false);
		/** A seed planted in the ground (a lying item in its planted action), which phozons released for the seeds
		 * go to first. */
		virtual bool IsPlantedSeed() const { return false; }

		/** Its character's row (type, variant), which its status and the damage formula read. */
		int32 ObjectType = 0, Variant = 0;
		/** The width of its body across, by its row (100 without one); that width at its scale across, which gaps,
		 * reaches and moves go by. */
		float BodyWidth() const;
		float ScaledWidth() const { return BodyWidth() * DrawScale[0]; }
		/** The same as its moves reckon it, near enough to a point (a class may reckon another). */
		virtual float MoveWidth() const { return ScaledWidth(); }

		/** The stage's view of the actor: its position, contacts and ground, which the object manager's passes resolve. */
		Presentation::FStageActorBody Body;
		/** Draws of the framework's generator the object made on its last logic pass. */
		uint32 Draws = 0;
		/** Hit points, and the status's luck which the critical strike's odds read. */
		int32 HitPoints = 1;
		float Luck = 1.0f;

		// Combat.

		/** Frames the object stands still after a hit: neither its logic nor its sprite runs while it is positive. */
		int32 StopTimer = 0;
		/** The stagger gauge and the down gauge: what hits have added, and the threshold (times its rate; a negative
		 * threshold never fills) at which a hit makes the object flinch or fall down. */
		float Stagger = 0.0f, StaggerThreshold = -1.0f, StaggerRate = 1.0f;
		float DownGauge = 0.0f, DownThreshold = -1.0f, DownRate = 1.0f;
		/** The knockback a reaction gives the body, which fades a twentieth each frame. */
		float KnockbackX = 0.0f, KnockbackY = 0.0f;
		/** The push a force zone gives the body, which its next position step adds once (before the knockback). */
		std::array<float, 2> ZonePush{};
		/** The owner of the last force zone that moved it (none once that owner has gone), and whether that zone drew
		 * toward its point, and the point. */
		const FRefinedObject* ZoneMover = nullptr;
		bool bZoneDrewToPoint = false;
		std::array<float, 2> ZonePoint{};
		/** The offence its strikes carry into the damage: its status's (a player's raised by her learned skills). */
		virtual float StrikeOffence() const { return CurrentStatus.Offence; }
		/** The damage formula's attack and defence: its status's (a player's raised by her accessories). */
		virtual float AttackPower() const { return CurrentStatus.Attack; }
		virtual float DefencePower() const { return CurrentStatus.Defence; }
		/** Its luck, which the critical strike's odds read (a player's raised by her accessories and blessings). */
		virtual float CurrentLuck() const { return Luck; }
		/** The most hit points it holds: its status's (a player's raised by her accessories and what she has eaten). */
		virtual int32 MostHitPoints() const { return CurrentStatus.MaxHitPoints; }
		/** The share of its most hit points it has left (1 for a body without any); a boss's gauge in its main form,
		 * the share of its reserve left. */
		PSYPHERCORE_API float HitPointShare() const;
		/** Its hit points set to a share of its most (to four places), at least one, unless it has none. */
		PSYPHERCORE_API void KeepHitPointShare(float Share);
		/** Its boss gauge's bars broken, and whether one has broken (which some classes' choices read). */
		int32 GaugeBreaks = 0;
		bool bGaugeBroken = false;
		/** Its boss gauge broke: its class's part (by default it is marked so). */
		virtual void GaugeBroken() { bGaugeBroken = true; }
		/** Its boss gauge in its main form scales its hit points and their most. */
		void TakeGaugeScale(int32 Most, int32 Points)
		{
			CurrentStatus.MaxHitPoints = Most;
			HitPoints = Points;
		}
		/** Its worn accessories: whether they give a bonus of a kind (EquipmentBonus), what they give, the resistance
		 * they add (none but the player's wears any). */
		virtual bool HasWornBonus(int32 /*Kind*/) const { return false; }
		virtual float WornBonus(int32 /*Kind*/) const { return 0.0f; }
		virtual float WornResistance() const { return 0.0f; }
		/** The share of a guarded strike's guard damage its endurance spares it (none but the player's). */
		virtual float GuardDamageCut() const { return 0.0f; }
		/** The class's own damage from a strike, given the formula's (a negative one heals): by default the same. */
		virtual float ClassDamage(float Value, const FHitRecord& /*Hit*/) { return Value; }
		/** The damage of a strike of its own (or of a shot striking for it) raised by its abilities, accessories and
		 * blessings, against a target (none but the player's raise it). */
		virtual float StrikerBonuses(float Value, const FRefinedObject& /*Target*/, const FHitRecord& /*Hit*/,
			bool /*bByShot*/) const
		{
			return Value;
		}
		/** The damage of a strike on it cut by its abilities (none but the player's cut it). */
		virtual float TakenBonuses(float Value) const { return Value; }
		/** The status its abilities give a strike of its own body whose attack gives none (none but Gwendolyn's freeze
		 * and Velvet's burn while badly hurt), with what it fills, lasts and extends by; -1 for none. */
		virtual int32 SkillStatus(float& /*Amount*/, float& /*Time*/, float& /*Extend*/) const { return -1; }
		/** Its abilities and blessings that strengthen a status its strike gives (none but the player's). */
		virtual void StrengthenStatus(int32 /*Status*/, const FHitRecord& /*Hit*/, float& /*Amount*/, float& /*Time*/,
			float& /*Extend*/) const
		{
		}
		/** Its abilities that weaken a status it takes (none but the player's). */
		virtual void WeakenStatus(float& /*Amount*/, float& /*Extend*/) const {}
		/** Its abilities hold every status off now (none but Oswald's, powered up). */
		virtual bool HoldsOffStatuses() const { return false; }
		/** What a strike of a shot of its own adds to its target's stagger gauge, raised by its abilities (none but
		 * Mercedes's raise it). */
		virtual int32 ShotStagger(int32 Amount, const FAttackRecord& /*Record*/) const { return Amount; }
		/** What a strike of its own body adds to it, raised by its abilities (none but Mercedes's raise it). */
		virtual int32 BodyStagger(int32 Amount) const { return Amount; }
		/** A player eating or drinking an item this frame (no other object eats). */
		virtual bool Eating() const { return false; }
		/** The rate the drops of the bodies it defeats are rolled at (a player's raised by her blessing and her
		 * accessories; 1 for any other). */
		virtual float DropRate() const { return 1.0f; }
		/** A body that counts as a kill is defeated: what it scores this object (the player's experience; nothing for
		 * any other). */
		virtual void ScoreDefeat(const FRefinedObject& /*Defeated*/) {}
		/** An attack's variant by the learned level of the skill it follows (the player's save; others keep it). */
		virtual int32 LevelAttack(int32 Attack) const { return Attack; }

		/**
		 * A strike of an attacker's attack meets this body: the target's side of the hit (guard, damage, reaction,
		 * death), then the attacker's.
		 */
		PSYPHERCORE_API void TakeHit(FHitRecord& Hit);
		/** Whether an attacker's strike may land on this body at all. */
		PSYPHERCORE_API bool CanBeStruck(const FRefinedObject* Attacker, const FAttackRecord* Record) const;
		/** The class's last word on whether an attacker may strike it at all, every other test passed. */
		virtual bool TakesStrikeFrom(const FRefinedObject& /*Attacker*/) const { return true; }
		/** The class's last word on a strike that has met it: false turns it away (a chest takes none). */
		virtual bool AdmitsStrike(FHitRecord&) { return true; }
		/** A body its force zone (one drawing toward a point) has drawn within the zone's reach of the point. */
		virtual void ZoneReached(const FForceZone& /*Zone*/, FRefinedObject& /*Body*/) {}
		/** Its every strike that lands jolts the camera across (none but a player's power-up). */
		virtual bool StrikeJoltsCamera() const { return false; }
		/**
		 * Its class carries a shield, and whether it is raised: a raised shield turns away every strike but one made to
		 * pass or break it, and its bearer strikes no shot meanwhile; a strike made for shields meets only a class that
		 * carries one.
		 */
		virtual bool CarriesShield() const { return false; }
		virtual bool ShieldRaised() const { return false; }
		/** A strike made to break shields has met its raised shield. */
		virtual void ShieldBroken() {}
		/** Its body has met a light that breaks shields (asked of a class that carries one). */
		virtual void LightMet() {}
		/** The striker's own word on a body its strike has met, after the body's: false lets it be. */
		virtual bool StrikesTarget(const FRefinedObject& /*Target*/) const { return true; }
		/** Whether its strikes may meet a body at all: the strike test's first word, asked of the striker before the
		 * shot's owner and the attack's rules (every class: yes). */
		virtual bool MayStrike(const FRefinedObject& /*Body*/) const { return true; }
		/** It is a mandragora. */
		virtual bool IsMandragora() const { return false; }
		/** The phozons it still has to give and all it had, as they are counted over it (none: they are not). */
		virtual std::optional<std::array<int32, 2>> PhozonsToGive() const { return std::nullopt; }
		/** A body its mark holds lands from a down it struck, at a place and facing: what its class raises under the
		 * body (Velvet's chain); true when its mark has burst for this down. */
		virtual bool BurstMark(std::array<float, 2> /*Place*/, float /*Facing*/) { return false; }
		/** A mark of Velvet's on it bursts for a striker (a shot's owner in its place), when that striker set it. */
		void BurstMarkFor(const FRefinedObject* Striker);
		/**
		 * Hit points given back (none to a body at none, unless a rise from a fall), no more than its most; when shown,
		 * the number rises from a point of its body, and its body flashes.
		 */
		PSYPHERCORE_API void Heal(int32 Amount, bool bShown = true, bool bEvenAtNone = false);
		/** At no hit points after a hit, what may raise it before it dies (none but the player's). */
		virtual void RiseFromFall() {}
		/** A strike its store of sparks took for it: what its class does then (the player is out of play a while). */
		virtual void Shielded() {}

		// Its attached effects: its bad states.

		/** It carries an effect of a kind now. */
		bool HasEffect(int32 Kind) const
		{
			return static_cast<uint32>(Kind) < 96u && (AttachedKinds[Kind >> 5] & (1u << (Kind & 31))) != 0;
		}
		/** It is out of the enemies' sight. */
		bool IsUnseen() const { return HasEffect(EffectKind::Unseen) || HasEffect(EffectKind::Decoy); }
		/** Its first effect of a kind still running, or none. */
		PSYPHERCORE_API FAttachedEffect* FindEffect(int32 Kind) const;
		/** Its freeze's level: 0 without one, 1 while it slows the body, more once it is frozen solid. */
		PSYPHERCORE_API int32 FreezeLevel() const;
		/**
		 * Attaches an effect of a kind with its time set (its first of the kind still running instead, when it carries
		 * one, its time set anew).
		 */
		PSYPHERCORE_API FAttachedEffect& MakeEffect(int32 Kind, int32 Time, const std::array<float, 3>& Values = {});
		/** Every circle it carries superseded and let go (its sparks strike out as it ends). */
		void SupersedeCircles();
		/**
		 * An attack's status on the body: the amount it fills the status's gauge with, the time the status runs and the
		 * time it adds to one already running. A full gauge attaches the status (and the body takes it up); burn and
		 * freeze melt each other away first. The effect attached, or none.
		 */
		PSYPHERCORE_API FAttachedEffect* AddStatus(int32 Status, float Amount, float Time, float Extend, FHitRecord& Hit);
		/** The status gauges, by status: what each holds and the threshold at which its status takes hold. */
		const std::array<FStatusGauge, StatusNumber::Count>& StatusGauges() const { return Gauges; }

		/** Its attached effects' frames in the logic pass, after its own (those made meanwhile among them). */
		PSYPHERCORE_API void RunEffects();
		/** The frame's end: those of them that have ended are freed. */
		void FreeEndedEffects();
		/** What shows a stun on it, raised where it stands (the stage's common one, unless its class has its own). */
		virtual FStageEffect* RaiseStunEffect();
		/** Its own tasks beside its sequence, which run before its attached effects (an enemy's scripted mode). */
		virtual void RunOwnTasks() {}
		/** What hangs on it stands this frame: a pause holds it, as its first pass found it. */
		bool bTasksHeld = false;
		/** An effect it carries has ended: it is let go of. */
		void LetGoOf(const FAttachedEffect& Effect);
		/** A burn's or a poison's hurt, or another blow of an attack's own: it strikes even a body out of play or
		 * evading. */
		PSYPHERCORE_API void TakeStatusHurt(int32 Damage, int32 Attack = 0xA8);
		/** Its height above the floor under it (none: 100000). */
		float HeightAboveFloor() const;
		/** An object its attack struck (or would have) is held as struck for the attack's interval. */
		PSYPHERCORE_API void HoldStruck(const FRefinedObject& Target);
		/** A surface effect of a kind on the floor below it (as RaiseSurfaceEffect), unless the offset lies beyond the
		 * floor's reach that way. */
		FStageEffect* RaiseFloorEffect(int32 Kind, float Offset, float Size = NoPlace);
		/** It shakes for a number of frames. */
		void ShakeFor(int32 Frames)
		{
			ShakeFrames = Frames;
			ShakeLength = Frames;
		}
		/** The buttons a struggling player has pressed this frame (none for others). */
		virtual int32 StrugglePresses() const { return 0; }
		/** A player in one of her event actions (a conversation, a scene). */
		bool InEventAction() const;
		/** A player whose attached effects stand still and are not shown: in an event, in a finishing art, held by another
		 * body, or away between two places (Oswald's warp). */
		bool HoldsEffects() const;
		/** The player's finishing art holds the stage. */
		virtual bool InFinishingArt() const { return false; }
		EBossRank BossRank() const { return EncounterRank; }
		void SetBossRank(EBossRank Value) { EncounterRank = Value; }
		const FCombatSettings& CombatSettings() const { return Settings(); }
		/** The stage's arrangement that brought it in (none for a body made otherwise), told of its defeat. */
		IArrangementLink* Arrangement = nullptr;
		/** An ordinary enemy of the stage's arrangement (not one of its stage's own characters), which a summon of it
		 * takes after it. */
		bool bArranged = false;
		/** Its number among all that have come onto the stages: no other's, even where one stood that is gone. */
		uint32 Arrival = 0;
		/** The cockpit has no need to tell of it: it is one told of before in another shape. */
		bool bToldBefore = false;
		/** An effect of the common effects' animation where the body is drawn, with its facing and scale, at layer 4:
		 * in the stage's first manager, or unheld, in its second (which a hit stop never holds); none without a manager. */
		FStageEffect* RaiseCommonEffect(int32 Animation, bool bUnheld = false);
		/** A sound of its own by number, where its body stands, at a level (0-127). */
		void PlaySound(int32 Number, uint8 Level = 127);
		/** Its body's animations play without their sounds from now on. */
		void SilenceBody() { bBodySilent = true; }
		/** It is heard through a finishing art, which mutes what is against her; no moving floor carries it along. */
		bool bHeardThroughArt = false, bUncarried = false;

	protected:
		/** Its effects draw from its generator. */
		friend class FAttachedEffect;
		friend class FRefinedObjects;
		/** A shot takes its owner's place, side, scale and status, and its owner reckons its strikes. */
		friend class FRefinedShot;
		/** A scene's page and a conversation place, turn and pose it, and put it into their actions. */
		friend class Presentation::FStageSceneActor;

		/** One of the game's hints hung over it, so far from its place down. */
		void HangHint(int32 Number, float Above) const;
		/** The animation a request (10000 and above) maps to for this class, or -1. */
		virtual int32 MapAnimation(int32 Request) = 0;
		/** The animation it plays for one it is asked to (a class may play another in its place). */
		virtual int32 RemapPose(int32 Index) const { return Index; }
		/** A body its strike seized: it holds it until it lets it go. */
		void Seize(FRefinedObject& Body);
		/**
		 * The body it holds let go: downed by a launch when it has a down, else knocked back the striker's way (at a
		 * speed, or its facing) and flinched; nothing when it holds none.
		 */
		void ReleaseHeld(float Speed, std::array<float, 2> Launch);
		/** It lets go of what it holds, left where it is to fall from its holder's height. */
		void LetHeldGo();
		/** Held, it is gripped at its own place (an item) rather than by its gripping box or its centre. */
		virtual bool GripsAtPlace() const { return false; }
		/** The body it holds placed at its hand (as its draw pass ends), facing as it asks. */
		void PlaceHeldBody();
		/** Its body sprite placed where it stands (with its draw offset and its shake, unless asked not), mirrored by its
		 * facing, and posed (its boxes with it). */
		void PoseAtPlace(bool bOffset = true);
		/** Its sprite placed so, without a new pose. */
		void PlaceSprite(bool bOffset = true);
		/** Its sprite left where it was last placed, but mirrored as it faces now. */
		void MirrorSprite();
		/** Puts the object into an action (the class's own request rules first). */
		virtual void Request(uint16 Action) = 0;
		/** The action has run its course: the class chooses what follows (for an enemy, its think). */
		virtual void EndAction(int32 Reason) = 0;
		/** What its class contributes to its status. */
		virtual FStatusRules StatusRules() const { return {}; }
		/** What its class changes of the status its level gives it, before its hit points are filled. */
		virtual void AdjustStatus(FActorStatus& /*Status*/) {}
		/** Its body's size class (0-7) from its row, which weighs a push and scales a knockback; 0 is never knocked
		 * back. */
		int32 SizeClass() const;
		/** The size class its weight counts by: none while its frame holds it weightless, else its size class (the push,
		 * a launch, a landing's drag). */
		int32 WeightClass() const;

		/** The striker's own part once a strike of its attack has landed. */
		virtual void AfterStrike(FHitRecord&) {}
		/** A strike turned away whole by its dash's moment of evasion. */
		virtual void AfterDodge(FHitRecord&) {}
		/** The colour a strike flashes it with, as its class changes it (cyan under an armour of its own). */
		virtual void HitFlashColour(FFlashColour& /*Colour*/) const {}
		/** A flash of its began (the one that fades, or the one on and off): a body made of several passes it on. */
		virtual void FlashBegun(bool /*bBlinking*/) {}
		/** Its flash of either sort as it stands begun on another body too, unless that one has it already. */
		void PassFlash(FRefinedObject& To, bool bBlinking, bool bKindsWay) const;
		/** The struck object's own part after a hit. */
		virtual void AfterHit(FHitRecord&) {}
		/** Whether the class can guard this hit (the guard's pose is mapped and it is facing). */
		virtual bool CanGuard() const { return true; }
		/** Its reaction to a strike that crushed its guard: a down when it has the pose, else a flinch when it has that
		 * pose, else none. */
		PSYPHERCORE_API virtual int32 GuardCrushedReaction();
		/** Its guard crushed: what its class does then (after the guard is down and a player stunned). */
		virtual void GuardCrushed() {}
		/** Whether it has guarded enough strikes in a row to counter the next striker it finds (never for a player). */
		virtual bool ReactiveGuardDue() const { return false; }
		/** How far ahead across it looks for a striker to counter: its middle range (an object's 300). */
		virtual float CounterReach() const { return 300.0f; }
		/** The class's death: what its entry adds before the death plays (the boss's trophy, the player's end). */
		virtual void OnDeath() {}
		/** Struck down to no hit points: what its class does at once (the dwarf's scattered bombs). */
		virtual void Felled() {}
		/** Its strike seized a body (the body already held and asked its held action). */
		virtual void SeizedBody() {}
		/** Its death's animation sequence at a level of its action, one frame of it; true once it has played out. */
		virtual bool DeathSequence(uint32 Level);
		/** Its task ends: what its class does as it goes (a frog standing for a cursed body hands its holder the body). */
		virtual void TaskEnding() {}
		/** A curse it takes up: a body is changed under it (its action 29); a player takes her frog form. */
		PSYPHERCORE_API virtual void CurseTakenUp();
		/** Its class has no shadow at all; none on a floor that would have it round. */
		virtual bool CastsNoShadow() const { return false; }
		virtual bool CastsNoRoundShadow() const { return false; }
		/** The half width and half depth of its round shadow, which is not measured by what strikes it meet for a person. */
		virtual float ShadowWidth() const { return ScaledWidth(); }
		virtual float ShadowDepth() const { return 0.0f; }
		virtual bool IsPerson() const { return false; }
		/** The phozons a defeated object releases. */
		virtual int32 PhozonCount() const { return static_cast<int32>(CurrentStatus.Phozons); }
		/** The class's part of its idle at a level of it, each frame: whether the idle may end once its frames are out (most
		 * classes: always; one may play a pose of its own meanwhile). */
		virtual bool IdleStep(uint32 /*Level*/) { return true; }
		/** An animation played at a level of its action to its end; true once played (at once without one). */
		bool PlayToEnd(uint32 Level, int32 Animation);
		/** Its action about to change to another (its request's): what its class does then. */
		virtual void ActionChanging(uint16 /*Next*/) {}
		/** An attached effect made or renewed on it: what its class does then. */
		virtual void EffectMade(FAttachedEffect& /*Effect*/) {}
		/** A defeated body of this class vanishes as soon as its death has played, without lying still. */
		virtual bool VanishesAtOnce() const { return false; }
		/** Stunned while floating off the ground, it is knocked down instead (every class but one that keeps aloft). */
		virtual bool FallsStunnedAloft() const { return true; }
		/** Once its death has played it stays where it fell, as it last looked, for as long as the stage lasts. */
		bool bStaysFelled = false;
		/** Once it has appeared, its pose's boxes of the stage's kinds are walls and floors of the stage. */
		bool bSuppliesStageCollision = false;
		/** The surface effects the body's pose raises: one for each box of the surface kinds newly posed, at the box. */
		void RaiseSurfaceEffects();
		/**
		 * A surface effect of a kind (a puff, a landing's, a dash's, a brake's dust; a splash on water) at the body, an
		 * offset across the way it moves (or faces), at a height (its own unless given) and a size (by its width unless
		 * given); none in an air attack, where no surface lies under it, or (unless asked regardless) while its pose
		 * raises its own. The effect, or none.
		 */
		FStageEffect* RaiseSurfaceEffect(int32 Kind, float Offset, bool bWhateverItsPose = false,
			float Height = NoPlace, float Size = NoPlace);
		/** A walk's stop raises a brake's dust from a run, some frames into the action. */
		void RaiseStopDust(uint32 Age);
		/** A surface effect may rise under the body now. */
		bool SurfaceRises(bool bWhateverItsPose) const;
		/** A place or size not given. */
		static constexpr float NoPlace = 100000.0f;
		/** The dust its motion raises in its third pass: leaving the ground, landing, braking from a run, a dash. */
		void RaiseMotionDust();
		void TakeStageTint();
		/** Its speed across as its last final pass found it (the last frame's, to its third pass). */
		float MovedSpeed = 0.0f;
		/** The surface kinds the body's last pose placed boxes of. */
		uint32 SurfaceBoxes = 0;
		/** A phozon's glow at a place, as the body's own effect (its facing and scale), of four looks by a draw. */
		void RaisePhozonGlow(std::array<float, 2> Place);
		/** The same of one of its own body's animations. */
		FStageEffect* RaiseOwnEffect(int32 Animation, bool bUnheld = false);
		/**
		 * An after-image: its pose as it stands, held still where it is drawn just behind it for some frames, then faded
		 * over others, in a colour; one on every given frame of a count only (none: every frame), none while it is not
		 * drawn.
		 */
		FStageEffect* RaiseAfterImage(uint32 Frame, int32 Every, int32 Frames, int32 FadeFrames, uint32 Colour,
			bool bUnheld = false);

		// Its drops.
		/**
		 * Its drops prepared and released, while the stage plays: its table rolled unless it holds what it was given (a
		 * draw a group), then released.
		 */
		void PrepareDropRelease();
		/** What it holds released: scattered by a character of the stage's own entries or a round's boss; for any
		 * other, a small chest thrown up from its place holding the same. */
		virtual void ReleasePreparedDrops();
		/** What it holds scattered, unit by unit: a reward taken at once to the player, the rest flying out of its
		 * centre (sent off at their rows' angles when asked). */
		void IssueDrops(bool bLaunch) { IssueDrops(Body.Drops.Items, bLaunch); }
		/** The same of the rows given. */
		void IssueDrops(const std::vector<FActorDropItem>& Rows, bool bLaunch);
		/** The playing animation has a keyframe event of a kind. */
		bool HasEvent(uint32 Kind) const;
		/** The time of the playing animation's first keyframe event of a kind, or -1. */
		int32 EventTime(uint32 Kind) const;
		/** The playing animation's time lies between its first keyframe events of two kinds (either way round); false
		 * without both. */
		bool InEventWindow(uint32 Opening, uint32 Closing) const;
		/** The same of a sprite's playing animation. */
		static int32 SpriteEventTime(const Simulation::FSprite& Sprite, uint32 Kind);
		/** The same of another animation of its set (the playing one for -1). */
		int32 EventTimeOf(int32 Animation, uint32 Kind) const;
		/** The playing animation may be cut short now: it has a cancel event, and its window is open or the object
		 * does not wait for it. */
		bool MayCutAnimation() const;

		void SetAnimation(int32 Request);
		void ChangeAnimation(int32 Request);
		/** The same at a time into the animation; set anew though it plays already, unless only when it differs. */
		void PlayAnimation(int32 Request, float Time, bool bIfDifferent);
		/** The same, the animation posed at its end (its main track's length). */
		void ChangeAnimationAtEnd(int32 Request);
		void AfterAnimation();
		/** Its playing animation skipped to its marker event, when it has one. */
		void SkipToMarker();
		/** An animation has been set on its body: what its class does then. */
		virtual void AnimationSet() {}
		bool AnimationEnded() const { return (BodySprite.Flags & Simulation::SpriteFlags::Marked) != 0; }
		/** Takes the body's launch event (its keyframes' first-kind marker), once. */
		bool TakeLaunchEvent();
		/** The position update: gravity, the speeds, and the ground's drag. */
		void Integrate();
		/** Its position update: the integration (a player's adds her accessories' weight first). */
		virtual void UpdatePosition() { Integrate(); }
		/** The final pass's common part: the body's sprite and then its extra sprites stepped, its keyframe windows
		 * copied, its boxes measured over all its sprites, and the camera shaken by a keyframe's shake as it comes into
		 * play; then, seen on the stage, the tip of what it is asked. */
		void StepBodySprite();
		/** Seen on the stage (in view), what it is asks its tip: a ghost in its unseen form, a butterfly, a wild rosemile,
		 * an enemy guarding a strike (out of a scene), an item box; the player herself in the Pooka village. */
		void AskSightTips();
		/** Its body's sprite worn on another set of animations (a curse's frog, or its own again): reset, playing nothing
		 * until its action sets an animation. */
		void WearBody(const FSpriteAnimationSet& Set);
		/** Gives it sprites past its body's, to a count of all of them (one: none); each plays from its body's
		 * animations, set by its class. */
		void SetSpriteCount(int32 Count);
		/** What its draw pass does with its extra sprites once its body is placed: each given its body's whole drawing
		 * state (a class may keep some of a sprite's own). */
		virtual void SyncSprites();
		/** Unseen, it is drawn as it is all the same (the player in a scene, at a table, or held). */
		virtual bool KeepsColoursUnseen() const { return false; }
		/** How many of its extra sprites are drawn before its body. */
		virtual int32 SpritesDrawnBeforeBody() const { return 0; }
		/** The parts of a sprite's drawing state another takes from it (`CopySpriteState`). */
		struct SpritePart
		{
			static constexpr uint32 Place = 1u << 0, Scale = 1u << 1, View = 1u << 2, MirrorX = 1u << 3,
				MirrorY = 1u << 4, Colours = (1u << 5) | (1u << 6) | (1u << 7), Layer = 1u << 10, Sort = 1u << 11;
			static constexpr uint32 All = 0xFFFFFFFFu;
		};
		/** Who its sprites sound as: their type and variant on the floor under them, unless its class says more. */
		virtual FSpriteSoundOwner SoundsAs() const;
		FSpriteSoundFrame SoundFrame() const;
		/** The same of its body's animations, which may play silent. */
		FSpriteSoundFrame BodySoundFrame() const;
		/** What its sprites still sound muted, as it stands held. */
		void MuteSounds();
		/** One of its sprites placed on the stage at its own scale, turned (radians) and mirrored or not. */
		void PlaceExtraSprite(Simulation::FSprite& Sprite, std::array<float, 2> Place, float Turn, bool bMirrored) const;
		/** Copies the parts of one sprite's drawing state a mask names to another. */
		static void CopySpriteState(Simulation::FSprite& To, const Simulation::FSprite& From, uint32 Parts);
		/** What its class does in its final pass just before its sprite steps. */
		virtual void BeforeSpriteStep() {}
		/** What its class does once its sprite has stepped. */
		virtual void AfterSpriteStep() {}
		/** Its sprite's alpha moved by a step; true once it would pass either end (held there). */
		bool FadeSprite(int32 Step);
		/** The keyframes' camera shakes in play at the last step: across (1) and down (2). */
		uint32 CameraShakes = 0;
		/** Clears the contact bits a new action starts without, and sets the action. */
		void ObjectRequest(uint16 Action);

		/** The level a boss's gauge is taken up by: the stage's, or in the last battles which of them it is. */
		int32 BossGaugeLevel() const;
		/** The save's and options' settings combat reads (the manager's, or the defaults alone). */
		const FCombatSettings& Settings() const;
		/** The objects are paused this frame and the object does not run through a pause. */
		bool LogicHeld() const;
		/**
		 * The object logic: the frame's flags kept as the last frame's, the action's sequence, the position update, a
		 * fall when the ground is gone, and the contact bits the push raised kept as the last frame's.
		 */
		void ObjectLogic();
		/**
		 * Struck by an attack so marked, while it flinches or is down, it moves with its striker: across (the record's
		 * flag 0x80) by as far as the striker has moved since its own logic began this frame, its speed across stopped;
		 * up and down (0x100) the same while the striker rises or is in the air, with the striker's gravity, never below
		 * its floor. The marks lapse once the striker's attack no longer carries them.
		 */
		void FollowStriker();
		/** Its place as its logic began this frame, which the bodies it strikes so follow it by. */
		std::array<float, 2> PositionKept{};
		/** The action's sequence, one frame: the class's before-step, its action's body, its after-step. */
		virtual void RunActions() = 0;
		/** The class's own third pass, which runs only while the object runs. */
		virtual void ClassThirdPass() {}
		/** The class's own part of the first pass, after its box contacts (while the object runs). */
		virtual void ClassFirstPass() {}
		/** Its class raises the dust its motion stirs (a shot does not). */
		virtual bool RaisesMotionDust() const { return true; }
		/** Its drawn turn stays as it is set, whatever it is asked to do (a shot's; a body stands upright again). */
		virtual bool KeepsTurn() const { return AsShot() != nullptr; }
		/** The stage's colouring areas colour it. */
		virtual bool TakesStageTint() const { return true; }
		/** What the class does once the third pass has renewed its place in the grid: its mark turned (a shot's light
		 * instead). */
		PSYPHERCORE_API virtual void AfterRegister();
		/** What its light lights a dark stage with: one about it (red while it burns); a shot's fall their own way. */
		virtual void CastLights(std::vector<FStageLight>& Lights) const;
		/** Its light where it stands, at a radius that swells by twice a flicker. */
		FStageLight LightHere(float Radius, float Flicker) const;

		// Shots and the places its pose marks.
		/** Looses a shot of a kind from a place along a direction, after a delay, dressed as its class dresses it;
		 * none without a manager. */
		FRefinedShot* LaunchShot(int32 Kind, std::array<float, 2> Place, std::array<float, 2> Direction,
			int32 Delay = 0);
		/** How the class dresses a shot of a kind it looses (the stage's common effects, unless it says otherwise). */
		virtual void DressShot(int32 /*Kind*/, FShotLook& /*Look*/) {}
		/** What the class's dressing does with a shot it looses once the shot is made (its place and way set). */
		virtual void ShotLoosed(FRefinedShot& /*Shot*/) {}
		/** What its blessings and abilities give a shot it looses, once dressed (none but a player's give any). */
		virtual void BlessShot(FRefinedShot& /*Shot*/) {}
		/**
		 * Looses a shot of a kind standing on the floor below a place (with none there, below the place held within the
		 * floor it stands on itself), at a scale; none when that floor lies more than a step from a height (100000:
		 * either, no limit). The floor's height through Floor.
		 */
		FRefinedShot* LaunchGroundShot(int32 Kind, std::array<float, 2> Place, std::array<float, 2> Direction,
			int32 Delay, float Scale, float FromHeight = 100000.0f, float Step = 100000.0f, float* Floor = nullptr);
		/** The height of the first floor at or below a place (100000 for none, or without a stage). */
		float FloorHeightAt(std::array<float, 2> Place) const;
		/** Set on the floor nearest its place, when that is across from it (the nearest floor's end, without one under
		 * it); its motion starts from where it stands, so it is not swept there. */
		void SettleOnFloor();
		/**
		 * A row of such shots along the ground, each a step across further than the last (and the way that step
		 * goes) and a delay later, from the given one of a count on: each on the floor below, its scale growing by a
		 * step (never below none), the row ending at a floor more than a step from the last one's; of several kinds
		 * in turn when given more than one (the kind, the next, and so on, by its place in the row). The shots made, in
		 * the row's order, through Made.
		 */
		void LaunchGroundRow(int32 Kind, std::array<float, 2> Start, float Across, float Step, float Scale,
			float ScaleStep, int32 Count, int32 Delay, int32 DelayStep, int32 First,
			std::vector<FRefinedShot*>* Made = nullptr, int32 Kinds = 1);
		/** The same corner in its body's own space (unturned by its facing, not placed on the stage), or none. */
		std::optional<std::array<float, 2>> LocalBoxCorner(uint32 Kind, uint32 Corner) const;
		/** Its pose newly carries a box of kind 3 this frame (not the last): a hand, mouth or bow posed to loose a
		 * shot. */
		bool ShotPointPosed() const;
		/** The way from one corner of the first posed box of a kind word (or a later one, or one on another sprite) to
		 * another, and the first corner; false without such a box. */
		bool AimAlongBox(uint32 Kind, uint32 From, uint32 To, std::array<float, 2>& Direction,
			std::array<float, 2>& Start, uint32 Occurrence = 0, int32 Sprite = 0) const;
		/** The object faces away from (or level with) another. */
		bool NotFacing(const FRefinedObject* Of) const;
		/** Pushes another body out of its push box, each moved by the other's share of their weights. */
		void PushAgainst(FRefinedObject& Other, int32 Weight, int32 OtherWeight);

		// The down: knocked down by a strike, its flight, landing, lying there, the slide along the ground and getting up.
		/**
		 * Knocked down by a down kind's launch (between its upper and lower launches by the height below its striker,
		 * for a kind that goes by height), sent the way the striker's facing gives; false when it cannot be.
		 */
		bool KnockDown(float Facing, int32 Kind, const FHitRecord* Hit, std::array<float, 2>* Sent = nullptr);
		/** Thrown down past the camera's edge and moving on out, a body of the enemies' side whose down's kind bounces
		 * comes back off the edge: stopped a moment, sent back at the kind's share of its speed (thrown up a little too
		 * when that is fast), the camera jolted across. */
		void BounceOffCamera();
		/** On a stage flown through, carried across by the camera's scroll, unless pinned to the stage. */
		void RideScroll();
		/** On a stage flown through, a body (not of the player's side, nor one never left behind) is marked once it has
		 * stood within the camera's sides, and ended once it falls more than 500 behind the camera's left. */
		void EndIfLeftBehind();
		/** Set down by a launch (its speeds as sent through Sent); false when it cannot be. */
		bool SetUpDown(float Facing, std::array<float, 2> Launch, std::array<float, 2>* Sent = nullptr);
		/** The down (12): thrown, landing (on its back or front), lying for the class's frames, then getting up. */
		virtual void DownAction();
		/** The down's phases at a level of its action (thrown, landing, lying); true once they have run their course.
		 * A floating class may have phases of its own. */
		virtual bool DownPhases(uint32 Level);
		void DownGravity();
		virtual bool DownFlight(uint32 Level);
		bool DownLanding(uint32 Level);
		/** Thrown down by a kind that bounces, it bounces up off the ground it lands on, stopped and shaken a moment. */
		bool BounceOffGround();
		bool DownLying(uint32 Level);
		/** The slide along the ground (13) a class with its pose lands in; the getting up (14). */
		void GroundSlideAction();
		void GetUpAction();
		/** The class's getting up at a level of its action: its pose played (none: at once), its gauges emptied; true
		 * once up. */
		virtual bool GetUpStep(uint32 Level);
		/** The frames the class lies on the ground before it gets up. */
		virtual int32 LyingFrames() const { return 30; }
		/** The frames the class is thrown along the ground before it slides to a stop, however high it is. */
		virtual uint32 SlideFrames() const { return 100000; }
		/** The down kind it was knocked down by; its long and short down timers, which a down sets and the logic
		 * counts down (struck again while the short one runs, a body down is knocked down again). */
		int32 DownKind = 0, DownTimer = -1, DownRecover = -1;

		// Places on the stage.
		/** The stage the object stands on, or none (a test that runs it alone). */
		const FStageCameraLayout* StageLayout() const;
		/** The copy of a place across nearer another the way round a looping stage. */
		float NearerX(float From, float X) const;
		/** Which side of a place another lies: 1 to its right, -1 to its left or level. */
		float SideOf(float X, float OtherX) const;

		// Its own move (the walk and the moves built on it).
		/**
		 * Takes up a move: where it heads (the point by its target), whether it runs from the start and whether the
		 * point lies away from the target it watches. False when it already stands within its width of the point.
		 */
		bool SetUpMove(const FMoveOrder& Order);
		/** Takes up a move and walks it. */
		bool StartMove(const FMoveOrder& Order);
		/**
		 * One frame of the move, its steps at a level of the action's: setting off (or turning), walking or running
		 * until it reaches its point, passes it, meets a wall or runs out of frames, then stopping. True once stopped.
		 */
		virtual bool WalkStep(uint32 Level);
		/** The point a move toward another object heads for: the distance from it on this side, beyond both widths
		 * unless exact; a floater's raised to its height above the floor under it. */
		std::array<float, 2> MoveTargetPoint(float Distance, const FRefinedObject& Target, bool bExact,
			float Height) const;
		/** Steers the body toward the move's point: gaining speed up to the top speed (and set at the point when the
		 * next step would pass it), or losing it. */
		void SteerMove(const FMoveSpeeds& Speeds, bool bFloating, bool bDecelerate);
		/** Steers the body toward a point as the move does toward its own. */
		void SteerToward(std::array<float, 2> Goal, const FMoveSpeeds& Speeds, bool bFloating, bool bDecelerate);
		/** Its speed damped by a rate, held at a least (a speed under it set to it along its way). */
		void DampSpeed(float Rate, float Least);
		/** Its place eased toward a point: a share of the way there, at most so far a frame. */
		void EaseToward(std::array<float, 2> Toward, float Share, float Most);
		/** Its speed's length held to a limit, its way kept. */
		void LimitSpeed(float Limit);
		/** Its speed across the same: held at a rate while above a least, else made that least (its sign kept). */
		void KeepSpeedAcross(float Rate, float Least);
		/** Its speed down the same. */
		void KeepSpeedDown(float Rate, float Least);
		/** A speed gained by a step up to a most, its sign kept. */
		static float GainedSpeed(float Speed, float Step, float Most);
		/** A speed eased by a step toward a floor (nothing, unless given), its sign kept; one under the floor is raised
		 * to it. */
		static float Ease(float Speed, float Step, float Floor = 0.0f);
		/** Both its speeds, across and down, eased toward a floor or gained up to a most. */
		void EaseSpeeds(float Step, float Floor = 0.0f)
		{
			VelocityX = Ease(VelocityX, Step, Floor);
			Body.Ground.VerticalVelocity = Ease(Body.Ground.VerticalVelocity, Step, Floor);
		}
		void GainSpeeds(float Step, float Most)
		{
			VelocityX = GainedSpeed(VelocityX, Step, Most);
			Body.Ground.VerticalVelocity = GainedSpeed(Body.Ground.VerticalVelocity, Step, Most);
		}
		/** A turn, its steps at a level of its action: it stops, turns about and plays its turning pose; true once
		 * played. */
		virtual bool TurnStep(uint32 Level);
		/**
		 * How far its pose carries it this frame: its body posed anew where it stands, the point of its pose's motion
		 * box (kind 11) in its own space against the last frame's, across (never turning back from the way it last
		 * went, mirrored with its sprite) and up. Nothing without such a box or on an animation's first sample.
		 */
		std::array<float, 2> PoseMotion();
		/** The class's walking and running speeds, which a move takes unless its order sets its own. */
		virtual FMoveSpeeds WalkSpeeds() const { return {3.0f, 0.4f, 0.2f}; }
		virtual FMoveSpeeds RunSpeeds() const { return {8.0f, 1.2f, 0.2f}; }
		/** The move under way, its point, whether it has arrived, and the speed it last steered with. */
		FMoveOrder Move;
		std::array<float, 2> MovePoint{};
		bool bMoveArrived = false;
		float MoveSpeed = 0.0f;

		// The common actions.
		/** Idle: its animation, until its timer (set by whoever chose it) runs out. */
		/** A command asked for with mode 2 is refused in a landing, or against some contacts, outside its window. */
		bool CommandWindowOpen() const;
		/** It appears: from here its whole logic runs, and it is set against the stage where it stands; last, its class's
		 * set-up. */
		void Appear();
		/** A body that comes in by no mode of its own is set on the floors as it appears: within their ends, and on the
		 * one nearest it if it stands still. */
		void StandOnStage();
		/** What its class sets up as it appears (none for most). */
		virtual void ClassSetUp() {}
		void IdleAction();
		/** Orders its jump (9) at speeds across and down; true. */
		bool OrderJump(std::array<float, 2> Speed);
		/**
		 * Its jump (9): its crouch played (turned the way it moves, when it moves), then sent off at its jump's speeds (10
		 * ahead and 20 up without any); its rising pose until it comes down; then its landing. True once landed.
		 */
		bool JumpAction();
		/** The fall at a level of its action: its falling pose until it lands, then its landing pose to its end (dragged by
		 * its size); true once played, at once without a landing pose. */
		bool FallToLanding(uint32 Level);
		/** The same with the falling and landing poses given (each an animation, -1 for none). */
		bool FallToLanding(uint32 Level, int32 Falling, int32 Landing);
		/** The actions a plain body has from any object, by the one it is in: its idle, its fall, its flinch, its downs, its
		 * death, its bad states and being held. */
		void RunObjectAction();
		virtual void FlinchAction();
		virtual void DeathAction();
		/** Held: its held pose, while its holder keeps it at its hand. */
		void HeldAction();
		void HeldFlinchAction();
		/** Stunned: it staggers, reels while the stun lasts and comes round (a floater in the air falls down). */
		void StunnedAction();
		/** Frozen solid or bound: it stands encased until let go, then goes on (or falls into a down in the air). */
		void FrozenAction();
		/**
		 * Changed under a curse (29): hidden, held and out of play while it lasts; on entry the change's smoke and a frog
		 * made in its place, on its side and at its level, carrying its mark; it follows the frog until the frog falls
		 * or the curse ends, then comes back where the frog was, taking back the frog's burn, poison and stun.
		 */
		void CursedAction();
		/** The frog it is changed into under a curse (none: it is not, or the frog has gone). */
		FRefinedObject* CurseFrog = nullptr;
		/** A guarded strike's slide; true once it has handed back to the guard. */
		bool GuardKnockbackAction();
		/** Frames the guard holds after a guarded strike. */
		int32 GuardTimer = 0;
		/** The strikes it has guarded in a row: each knockback on its guard counts, a guard keeps the count, anything
		 * else it is asked ends it. */
		int32 GuardKnockbacksInRow = 0;
		/** A striker stood close ahead as it had guarded enough in a row: the next action it is asked while it flinches,
		 * gets up, guards, is knocked back on its guard or dashes is its counter. */
		bool bCounterDue = false;
		/** Its logic pass's look for a striker to counter. */
		void LookForCounter();
		/** The guard gauge, its status's: what its guard has left and the most it holds (100 of 100 as made). A guarded
		 * strike spends its guard damage, an empty gauge crushes the guard, and it comes back while the body is not
		 * guarding. */
		float GuardGauge = 100.0f, GuardGaugeMost = 100.0f;
		/** Sets the guard gauge, held between nothing and its most. */
		void SetGuardGauge(float Value) { GuardGauge = 0.0f <= Value ? (GuardGaugeMost < Value ? GuardGaugeMost : Value) : 0.0f; }
		/** Its strike is big though its attack is not (a player's charged thrust at a charge level): it crushes a guard. */
		virtual bool StrikesBig() const { return false; }
		/** Frames an idle lasts before the class chooses again. */
		int32 IdleFrames = 0;

		// The strike's parts.
		bool RollCritical(const FRefinedObject& Attacker, const FHitRecord& Hit);
		int32 Damage(const FHitRecord& Hit);
		void ApplyHit(FHitRecord& Hit);
		/** A strike's damage before it reaches the body's hit points: what is left for them. */
		virtual int32 TakeDamageFirst(int32 Damage) { return Damage; }
		int32 ChooseReaction(FHitRecord& Hit);
		void Knockback(float Speed, int32 Kind, bool bKeepFacing);
		/** It flinches, pushed back by a kind of knockback; false without a pose to, or while it refuses. */
		bool Flinch(float Facing, int32 Kind);
		bool SetStopTimer(const FRefinedObject* Attacker, int32 Attack, int32 Frames);
		void RegisterStrike(FHitRecord& Hit);
		/** The hit's spark: at a point in the hit's box (a big hit's at the body's centre), spun, of its look. */
		void RaiseHitEffect(const FHitRecord& Hit, int32 Spark, bool bBig);
		/** A guarded strike's flash at a point in the hit's box. */
		void RaiseGuardFlash(const FHitRecord& Hit);
		/** The camera's jolt of the hit's attack (its shake kind), the way its striker faces (or this body without one). */
		void QueueCameraSkill(const FHitRecord& Hit);
		/** The struck body's sound, by the attack's sound group: a draw for most of them. */
		void PlayStruckSound(const FHitRecord& Hit);
		/** A reaction's pose started at once, as the hit leaves it (the next logic pass runs its action). */
		virtual void StartReaction(int32 Reaction);
		/** A flinch, a down begun: what its class does then. */
		virtual void FlinchBegun() {}
		virtual void DownBegun() {}
		/** The damage number: a point in the hit's box. */
		void RaiseDamageNumber(const FHitRecord& Hit);
		/** What it has lost (or, below none, regained, which is heard too) shown from a place. */
		void ShowNumber(int32 Damage, std::array<float, 2> Place);
		/** Numbers rise from it when it is struck or healed (not from a shot, which marks itself one to the stage). */
		bool ShowsNumbers() const { return !bShowsNoNumbers && (ObjectFlags[1] & (1u << 11)) == 0; }
		/** A point in a box, as the framework's draws place it (x then y). */
		std::array<float, 2> PointIn(const FStrikeBox& Box);
		/** The guard faces the striker (or always guards, or the attack's own rule says so). */
		bool FacesStriker(const FHitRecord& Hit) const;
		int32 GuardDamage(const FHitRecord& Hit) const;
		/** The body refuses the stagger gauge's filling and a flinch, or the down gauge's and a down: crouched (low, for
		 * the down), without the pose (10001, 10021), without a threshold, or a player eating under her accessories'
		 * meal guard. */
		bool RefusesStagger();
		bool RefusesDown();
		/** A player eating while her accessories guard her meal: half the damage, no flinch nor down. */
		bool MealGuarded() const;
		/** What a strike adds to this body's stagger gauge: the attack's share, cut by Gwendolyn's shelter, raised by the
		 * striker's owner and the striker's blessings. */
		int32 StaggerShare(const FHitRecord& Hit) const;
		/** The facing a struck body is sent back by. */
		float KnockbackFacing(const FRefinedObject& Attacker, const FHitRecord& Hit) const;
		/** A player struck takes the difficulty's share of the damage (more frozen or small, on the hard ones). */
		float PlayerDamageRate(EDifficulty Difficulty) const;
		/** An attack's bonus adds to its damage against this body as it is now. */
		bool BonusApplies(const FAttackRecord& Record) const;
		/** The damage of a strike on this body as the blessings and accessories on both sides change it, before the
		 * attack's own bonus: the striker's (or its shot's) power, this body's toughness and wards. */
		float BlessedDamage(float Value, const FRefinedObject& Attacker, const FHitRecord& Hit, bool bByShot) const;
		/** Its statuses end. */
		void EndStatuses();
		/** Its hit points full and its statuses ended. */
		void Restore();
		/** Made another variant of its type, while it has hit points: its status that one's at its level, restored; or,
		 * keeping its hit points, with the most and the hit points it had. */
		void BecomeVariant(int32 NewVariant, bool bKeepHitPoints = false);
		/** It goes without dying: spent, it fades from the stage. */
		void Vanish();
		void VanishAction();
		/** Faded from the stage's map a step: whether the map no longer shows it. */
		bool FadeFromMap();
		/** A blow the stage deals the body itself of all its hit points (as a bag that lands, or a spent summon, ends). */
		void TakeFinalBlow();
		/**
		 * Its strike turned back by a guard (a striker so marked): its class's reaction (the common: knocked down the
		 * other way, unless it refuses a down; flinched; dealt the final blow; another action), and a flash at its front.
		 */
		void Repelled();
		/** The reaction a guard's repelling asks of the class (-1 none). */
		virtual int32 RepelledReaction() const { return ObjectAction::Down; }
		/** The player's roll to outlast a lethal hit, whose two draws every hit on the player makes. */
		void RollLastStand(float Value);
		/** Lethal hits the player has outlasted. */
		int32 LastStands = 0;
		/** The last push held one body inside the other across. */
		bool bPushContained = false;
		/** It has appeared on the stage (an enemy's entrance, the player's stage start): its third pass renews its place
		 * in the grid. */
		bool bAppeared = false;
		/** It has stood within the camera's sides on a stage flown through. */
		bool bSeenInView = false;
		/** The grid's cells its bounds were last entered in: left, top, right, bottom (none yet: -1); a new animation
		 * has it entered in all of them anew. */
		std::array<int32, 4> GridCells{-1, -1, -1, -1};
		bool bGridRenewed = false;

		const FSpriteAnimationSet& Animations;
		const FRefinedParameters& Parameters;
		Simulation::FMersenneTwister& Random;
		Simulation::FSprite BodySprite;
		/** Its shadow's figure, which plays what the body plays; and how far that is seen. */
		Simulation::FSprite ShadowFigure;
		float ShadowOpacity = 0.0f;
		/** What the body's keyframes raise: the windows in which a command may cut its animation short. */
		FRefinedSpriteEvents BodyEvents;
		/** Its sprites past its body's, stepped and measured with it; what their keyframes raise is theirs alone. */
		std::vector<Simulation::FSprite> ExtraSprites;
		std::vector<FRefinedSpriteEvents> ExtraEvents;
		/** Its sprites as they are heard: the body's, then those past it. */
		FSpriteVoice BodyVoice;
		std::vector<FSpriteVoice> ExtraVoices;
		/** Its body's animations play without their sounds; what its sprites sound does not fade with distance. */
		bool bBodySilent = false, bSoundsUndamped = false;
		/** Its action's sequence: as with every object's, setting a step lets go of the frame's wait for a landing's
		 * cancel window. */
		class FObjectSequence : public FTaskSequence
		{
		public:
			FObjectSequence(std::array<uint32, 3>& InFlags, uint32 InLanding) : Flags(InFlags), Landing(InLanding) {}
			void SetStep(uint32 Level, uint16 Step)
			{
				Flags[0] &= ~Landing;
				FTaskSequence::SetStep(Level, Step);
			}

		private:
			/** The object's, which are made after this. */
			std::array<uint32, 3>& Flags;
			uint32 Landing;
		};
		FObjectSequence Sequence;

		float FacingX = 1, VelocityX = 0;
		/** The speeds across and down its ordered jump sends it off at. */
		std::array<float, 2> JumpLaunch{};
		/** The rate its animations play at this frame (1, unless its action sets another). */
		float AnimationRate = 1.0f;
		/** The rate its class plays every animation at, beside. */
		float AnimationPace = 1.0f;
		/** The body's scale across and down, and the angle it is turned through (radians), as it is drawn. */
		std::array<float, 2> DrawScale{1.0f, 1.0f};
		/** How far from its place its body is drawn this frame (and its pose's boxes placed): a hover's bob. Each
		 * frame's logic starts it afresh. */
		std::array<float, 2> DrawOffset{};
		/** A struck body shakes to and fro as it is drawn (its boxes with it): the frames it has left and had at first,
		 * and how far across it stands from its place now. */
		int32 ShakeFrames = 0, ShakeLength = 0;
		float ShakeOffset = 0.0f;
		/** The fog the stage's colouring areas lay over it, and where it stood as they last did. */
		FItemColour StageFog{255, 255, 255, 0};
		std::optional<std::array<float, 2>> TintedAt;
		/** The colours it flashes with, and what they lay over its body's sprite and over its extra ones this frame. */
		FBodyFlashes BodyFlashes;
		FBodyFlashes::FShade BodyShade, ExtraShade;
		void BeginFlash(bool bBlinking, int32 Frames, const FFlashColour& Colour, bool bKindsWay);
		/** The flash of a strike that went home (or of a heal that came as one). */
		void FlashStruck(const FHitRecord& Hit);
		/** This frame's shades: its flashes', over them its fall's, its being unseen's and its freezing's. */
		void ShadeSprites();
		/** How far toward the view the body stands: drawn (and its pose's boxes placed) that much lower, a thousandth
		 * of it smaller, and sorted before what stands behind it. */
		float Lift = 0.0f;
		/** The shake's offset for this frame, then a frame of it counted off. */
		void Shake();
		float DrawTurn = 0.0f;
		/** How strongly the stage's map shows it (0-255): faded as its frame's flag asks, else shown again. */
		uint8 MapAlpha = 0xFF;
		static constexpr float DragAsMade = 0.1f, GravityAsMade = 0.7f;
		float Drag = DragAsMade, Gravity = GravityAsMade;
		/** The frame's object flags, three words, and the last frame's. */
		std::array<uint32, 3> ObjectFlags{}, ObjectHistory{};
		/** The contact word's grounded bit as the last ground walk left it, and its push bits as the last logic pass. */
		uint32 ContactHistory = 0;
		int32 AttackId = -1;
		int32 StatusLevel = 0;
		/** A level kept for the status it takes as it appears, and the difficulty it takes it at. */
		bool bLevelAwaited = false;
		EDifficulty AwaitedDifficulty = EDifficulty::Normal;
		FActorStatus CurrentStatus;
		FStrikeBoxes LocalBoxes;
		bool bTaskEnded = false;
		bool bOwnTasksHeldForMenu = false;

		// What its strikes remember.
		/** The targets each attack struck, and the frames before the same attack may strike them again. */
		std::map<std::pair<const FRefinedObject*, int32>, int32> Struck;
		/** The attack of its last strike that landed. */
		int32 LastStrikeAttack = -1;
		/** Whose strike last landed on it, with which attack, for how many frames more. */
		const FRefinedObject* LastStriker = nullptr;
		/** The body its last strike that landed struck. */
		const FRefinedObject* StruckTarget = nullptr;
		/** The body it holds, and the body holding it. */
		FRefinedObject* HeldObject = nullptr;
		FRefinedObject* HolderObject = nullptr;
		/** Where its own action launched it from (none: 100000): an attack so marked knocks it down by its height below
		 * that point rather than below the striker. Every request forgets it. */
		static constexpr float NoLaunchPoint = 100000.0f;
		std::array<float, 2> LaunchPoint{NoLaunchPoint, NoLaunchPoint};
		int32 LastStrikerAttack = -1, LastStrikeFrames = 0;
		/** Who last gave it a stop timer, with which attack, and how many times in a row since it last moved freely. */
		const FRefinedObject* Stopper = nullptr;
		int32 StopperAttack = -1, StopRepeats = 0;
		/** Frames since its stop timer last ran out. */
		int32 FramesSinceStop = 0;

		// Its bad states.
		/** The status's gauge is full: the body takes the status up (reels, is frozen or bound, is changed). */
		void TakeUpStatus(int32 Status);
		/** The action a request becomes under its bad states: a stun's reeling, a freeze's or binding's encasing, a
		 * curse's change. */
		uint16 StatusAction(uint16 Next);
		/** The effects attached to it, as its task's children in the order made (running until they end). */
		std::vector<std::unique_ptr<FAttachedEffect>> Effects;
		/** The effects it carries, in the order attached, and the kinds among them (a bit each). */
		std::vector<FAttachedEffect*> Attached;
		std::array<uint32, 3> AttachedKinds{};
		std::array<FStatusGauge, StatusNumber::Count> Gauges{};
		EBossRank EncounterRank = EBossRank::None;
		/** The size the small state has left it (1 at its full size), which its drawn scale follows while it changes. */
		float ShrunkScale = 1.0f;
		/** Its action is one a freeze's snare and a slow state leave at full pace: a flinch, a down, death, encased (and
		 * any its class adds). */
		virtual bool SnareExempt() const;
	};
}
