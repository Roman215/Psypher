#pragma once

#include "Foundation/Types.h"
#include "Simulation/Effects/StageEffects.h"

#include <array>
#include <memory>

namespace Psypher
{
	class FRefinedObject;
	class FRefinedShot;
	struct FHitRecord;

	/** The kinds of effect an object carries attached to it, by the game's numbers: its bad states. */
	namespace EffectKind
	{
		constexpr int32 Burn = 1, Freeze = 2, Stun = 3, Poison = 4, Curse = 5, Small = 6, Slow = 7;
		/** Held fast in the frozen pose until it wears off or is struggled out of. */
		constexpr int32 Bound = 0x3F;
		/** Gwendolyn's blessings: the one under which she takes no burn and no freeze, and the pain feather's, under
		 * which feathers fall from her. */
		constexpr int32 Ward = 0x22, PainFeather = 0x26;
		/** Cornelius's plasma circle: sparks that stand about him. */
		constexpr int32 PlasmaCircle = 0x28;
		/** Two potions' circles of the same kind: three sparks for a while, or a count of them for as long as they last. */
		constexpr int32 SparkCircle = 0x10, SparkStore = 0x11;
		/** The circles, of which a new one supersedes any other. */
		constexpr int32 Circles[] = {SparkCircle, SparkStore, PlasmaCircle};
		/** Mercedes's blessing under which her bolts cost no POW and her magazine does not empty. */
		constexpr int32 UnlimitedAmmo = 0x30;
		/** Mercedes's march: a mandragora it takes hold of fights for her. */
		constexpr int32 March = 0x32;
		/** Oswald's blessing's mark, a plain timed effect under which he takes no damage and asks no hit stop. */
		constexpr int32 Mark = 0x3A;
		/** Velvet's decoy's mark, a plain timed effect under which she is out of the enemies' sight. */
		constexpr int32 Decoy = 0x34;
		/** A potion's, under which its drinker is out of the enemies' sight until she uses a skill or guards. */
		constexpr int32 Unseen = 0x16;
		/** Velvet's mark on an enemy: her chain bursts under it as it lands from a down she struck. */
		constexpr int32 VelvetMark = 0x37;
		/** The swing whip's slam, waiting for a thrown body to land. */
		constexpr int32 WhipSlam = 0x3E;

		// The blessings of items and abilities, each by its values (the first's share, in percent, unless said).
		/** On a shot: its strikes hurt more. */
		constexpr int32 ShotPower = 0x0C;
		/** On a shot: its strikes stagger more, by a blessing and by Mercedes's ability. */
		constexpr int32 ShotHeaviness = 0x0E, ShotStagger = 0x33;
		/** Strikes hurt more; the POW gauge comes back faster; hurt less. */
		constexpr int32 StrikePower = 0x13, PowQuicken = 0x14, Toughness = 0x17;
		/** Coins struck out of foes, at the first value's chance in a hundred, by the potion's grade (a player's). */
		constexpr int32 Riches = 0x12;
		/** Luck raised by the first value; drops more likely by the second (a rate). */
		constexpr int32 Fortune = 0x1A;
		/** Poison refused (a player's). */
		constexpr int32 Antidote = 0x19;
		/** The experience she gains raised (a player's). */
		constexpr int32 Experience = 0x1B;
		/** Wards against freezing attacks and burning ones (an attack's own status): half their damage, and their
		 * status refused. */
		constexpr int32 IceWard = 0x1E, FireWard = 0x1F;
		/** Gwendolyn's: her strikes in the air hurt more; her freezing strikes hurt more and freeze longer (by the
		 * second value); she is hurt less and staggered less (by the second value). */
		constexpr int32 AirStrikePower = 0x23, IcePower = 0x24, Shelter = 0x25;
		/** Strikes hurt more through the next attack's sequence: Gwendolyn's guard's, a meal's, Velvet's guard's, and
		 * one more alike. */
		constexpr int32 GuardStrike = 0x27, MealStrike = 0x2A, VelvetGuardStrike = 0x39, ComboStrike = 0x3C;
		/** Risen from a fall with the first value's share of her most hit points, once. */
		constexpr int32 Rescue = 0x3D;
		/** Risen from a fall by an accessory, used up for it. */
		constexpr int32 Revive = 0x41;
		/** Kept while she eats a pallet of food one after the other, with their number: the cockpit tells by it how many
		 * are still to come. */
		constexpr int32 FoodInTurn = 0x40;
	}

	/**
	 * The bad states by the number an attack's record gives its status, which is also its gauge's: an attack fills a
	 * status's gauge, and a full gauge attaches the status's effect.
	 */
	namespace StatusNumber
	{
		constexpr int32 Burn = 0, Freeze = 1, Poison = 2, Stun = 3, Curse = 4, Small = 5, Slow = 6, Bound = 7;
		constexpr int32 Count = 8;
		/** The effect kind of a status, or 0 for none. */
		PSYPHERCORE_API int32 EffectOf(int32 Status);
		/** The status an effect kind is, or -1 (an effect that is no bad state). */
		PSYPHERCORE_API int32 OfEffect(int32 Kind);
	}

	/** A status gauge a strike fills: what it holds, the most it holds and the threshold at which it is full (both times
	 * its rate; a negative threshold never fills). A body is made with a hundred of each; its row sets the first five's. */
	struct FStatusGauge
	{
		float Value = 0.0f, Cap = 100.0f, Threshold = 100.0f, Rate = 1.0f;
	};

	/**
	 * An effect attached to an object: a bad state it suffers. Its time left counts down by its kind's rate in the logic
	 * pass after its object's own (not while the objects are paused), a hundred of it to each of its levels; at none it
	 * ends and is let go of. Some kinds hurt their object as they run, and a player struggles out of some.
	 */
	class FAttachedEffect
	{
	public:
		/** An effect of a kind, attached to its object (which keeps it, after those already attached). */
		static std::unique_ptr<FAttachedEffect> Make(FRefinedObject& Owner, int32 Kind);
		virtual ~FAttachedEffect();
		FAttachedEffect(const FAttachedEffect&) = delete;
		FAttachedEffect& operator=(const FAttachedEffect&) = delete;

		int32 Kind() const { return EffectKind; }
		float Time() const { return Remaining; }
		/** Its level: its time left in hundreds, rounded up (a status's runs from 1 to 3). */
		PSYPHERCORE_API int32 Level() const;
		bool Ended() const { return bEnded; }
		/** It was attached when the stage was held for a menu: it stands until play goes on. */
		bool bHeldForMenu = false;

		/** Sets its time left as given; or held within its most (unless negative); or moved by an amount, held within
		 * none and its most. */
		void SetTime(float Time) { Remaining = Time; }
		void LimitTime(float Time);
		void AddTime(float Amount);

		/** The three values it was made with (a skill's record's, for a blessing). */
		std::array<float, 3> Values{};
		/** The grade of the item it came from (0 without one), and the time it was made with. */
		int8 Grade = 0;
		float TimeMade = 0.0f;
		/** How much of it is left, as the interface shows it: its time of the time it was made with. */
		virtual float ShareLeft() const;
		/** The common effects' animation a kind wears as its glow as long as it is attached, or -1 for none (the bad
		 * states wear looks of their own). */
		PSYPHERCORE_API static int32 GlowOf(int32 Kind);
		/** Its kind's setup as it is made (or made anew), once its values and time are set. */
		virtual void Begin() {}

		/** The logic pass's run of it: its kind's frame; while the objects are paused or its owner is in an event, what
		 * its kind does held. */
		void Logic();
		/** Its task ends: what its kind ends with it, then it is let go of by its object. */
		void End();
		/** Ended, it is freed as the frame ends, its object still about: what its kind leaves behind. */
		virtual void Freed() {}
		/** An object it keeps has gone. */
		virtual void Forget(const FRefinedObject& /*Gone*/) {}
		/** An effect of a kind that supersedes it is made: it is let go of by its object, and winds down by its kind's
		 * rule. */
		virtual void Supersede() {}
		/** A strike on its owner that it shields it from (none but a store of sparks shields). */
		virtual void Shield(FHitRecord& /*Hit*/) {}

	protected:
		FAttachedEffect(FRefinedObject& Owner, int32 Kind);

		/** The kind's frame: its time counted down, at none its end; then what the kind does while it runs. */
		virtual void Step();
		/** What its kind does while the pause holds it (or its owner is in an event) in place of its frame. */
		virtual void Hold() {}
		/** What its kind ends with it as it ends. */
		virtual void Ending() {}
		/** Looses a shot of its owner's, as its owner looses its own. */
		FRefinedShot* LaunchShot(int32 Kind, std::array<float, 2> Place, std::array<float, 2> Direction);
		/** Looses a shot of another object's on the floor below a place, as that object looses its own. */
		static FRefinedShot* LaunchGroundShotOf(FRefinedObject& Thrower, int32 Kind, std::array<float, 2> Place,
			std::array<float, 2> Direction);
		/** Raises an effect of another object's own animations, as that object raises its own. */
		static FStageEffect* RaiseOwnEffectOf(FRefinedObject& Raiser, int32 Animation);
		/** Its time counted down a frame (by one, unless its kind's rate is another). */
		virtual void CountDown();
		/** Takes off its time left the share a struggling player's presses earn (its owner's presses this frame
		 * times the rate), shaking its owner; true when it had presses to count. */
		bool Struggle(float Rate, bool bShake);
		/** The time counted down a frame, then its end at none: the frame every kind's begins with. */
		void CountDownToEnd();

		/** Its look is to be made: it has none, and its owner is no player in an event. */
		bool LacksLook() const;
		/** One of the common effects made its look, which stands with its owner, at its drawn centre or its place, and
		 * faces as it does; false when none could be. */
		bool Wear(int32 Animation, bool bAtCentre);
		/** Its look in its owner's own layer, behind or before others as its owner is. */
		void SortLookWithOwner();
		/** Its look on its way to white and opaque, or to clear. */
		void FadeLook(bool bShown, int32 Frames);
		/** Its owner's body posed as it has come to stand, for the boxes of that pose. */
		void PoseOwner();
		/** Whether its owner is drawn and has a body box this frame. */
		bool OwnerSeen() const;
		/** What shows it on its owner, a stage's effect made on the first of its frames without one. */
		FStageEffectLink Look;
		/** Its level as its frame began, and as the frame before did (-1: none yet). */
		int32 LevelNow = -1, LevelBefore = -1;
		/** The owner's class for a status's pace and hurt: the player, the round's boss, a middle boss, or another (a
		 * few kinds of character hurt as the round's boss does). */
		int32 OwnerClass(bool bHurt = false) const;
		/** A draw of its owner's generator. */
		uint32 Draw() const;
		/** How much faster its owner's accessories let a bad state of hers wear off, by their bonus of a kind (1 none). */
		float WornRecovery(int32 Kind) const;

		FRefinedObject* Owner;
		float Remaining = 0.0f;
		/** The longest it may run. */
		float Longest = 100000.0f;

	private:
		int32 EffectKind;
		bool bEnded = false;
	};
}
