#pragma once

#include "Simulation/Objects/RefinedObject.h"
#include "Simulation/Objects/RefinedObjects.h"

namespace Psypher
{
	class FHangingFruit;
	struct FFruitBearing;

	/** The items the game's rules know by number: money, and the key of the locked chests. */
	namespace ItemNumber
	{
		constexpr int32 Coin = 414, Gold = 416, ChestKey = 632;
	}

	/** An item's kind, by its number: what it is (0 the first consumables, 7 money, 14 mandragoras), -1 for none. */
	PSYPHERCORE_API int32 ItemKind(int32 Item);

	/** The frames a planted seed's plant holds its fruit before it withers, by the difficulty (the fix's Hardest Hard's). */
	PSYPHERCORE_API uint32 FruitFrames(EDifficulty Difficulty, EFruitTime Rule);

	/**
	 * An item lying on the stage (character type 5): an enemy's drop or a chest's, flying out, bouncing to rest and
	 * waiting to be taken. Its look is the item's own animation of the stage's on-memory sprite. The same item as an
	 * enemy takes it up (type 6, never to be taken) is held in its hand, opened and drunk there, or let go and thrown.
	 */
	class FWorldItem : public FRefinedObject
	{
	public:
		static constexpr int32 Type = 5, HeldType = 6;

		/** The item a number names, at a grade, made by the stage's factory (an enemy's to use: of the held type). */
		PSYPHERCORE_API FWorldItem(const FSpriteAnimationSet& OnMemory, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Item, int8 Grade, bool bForUse = false);

		/** It enters the stage at a place, sent off at a speed (its entrance runs as its first logic pass). */
		PSYPHERCORE_API void Enter(std::array<float, 2> Place, std::array<float, 2> Speed);

		int32 Item() const { return Number; }
		int8 Grade() const { return ItemGrade; }
		/** The times it has bounced since it was last sent off. */
		uint8 Bounces() const { return BounceCount; }
		int32 Kind() const { return ItemKind(Number); }
		/** A thing lying about is a mark on the radar, a seed planted the plant it grows into. */
		ERadarSign RadarSign() const override { return Sign; }
		/** The coins' kind, and how one rings. */
		static constexpr int32 CoinKind = 7, CoinSound = 291;
		/** It may be taken now: at rest, or once it has bounced. */
		PSYPHERCORE_API virtual bool MayBeTaken() const;
		/** The player has taken it: its task ends. */
		void Taken() { bTaskEnded = true; }
		float ShadowDepth() const override;
		bool IsWorldItem() const override { return true; }
		bool GripsAtPlace() const override { return true; }
		/** A thing with a right way round (money, a potion, an ingredient) is drawn and measured so, whichever way it
		 * faces. */
		PSYPHERCORE_API void DrawPass() override;

		// Held by an enemy that uses it.
		/** Held in a hand (its every action its held one), or not. */
		/** How hard it flies up as it drops, for a size class without a speed of its own. */
		void SetLaunch(float Speed) { LaunchBase = Speed; }
		void SetHeld(bool bInHand) { bHeld = bInHand; }
		bool Held() const { return bHeld; }
		/** The body that took it up, whose use it is. */
		FRefinedObject* User = nullptr;
		/** Let go to stand still where it is (its let-go action, at once unless it is still being readied). */
		PSYPHERCORE_API void LetGo();
		/** Thrown from a place at a speed, falling by a pull (its thrown action, at once unless it is being readied). */
		PSYPHERCORE_API void Throw(std::array<float, 2> From, std::array<float, 2> Speed, float Pull);
		/** Its hand's steps asked: opened (1), raised (2), tipped (3), emptied (5). */
		void AskHeld(int32 Step) { HeldAsk = Step; }
		/** Opened in the hand, its first step played. */
		bool Opened() const { return bOpened; }
		/** Opening asked anew. */
		void Open()
		{
			bOpened = false;
			HeldAsk = 1;
		}
		/** The times it has been used, and the most it may be (a potion's own, else once). */
		int32 TimesUsed = 0;
		PSYPHERCORE_API int32 MostUses() const;
		/** It has been used; and it breaks when it next bounces. */
		bool bUsed = false;
		bool bBreaksOnBounce = false;
		/** Another item in its place (an emptied bottle's). */
		void BecomeItem(int32 Item) { Number = Item; }
		/** A bag's record copied in: its item, grade and the times it has been used. */
		void TakeRecord(int32 Item, int8 Grade, int32 Uses)
		{
			Number = Item;
			ItemGrade = Grade;
			TimesUsed = Uses;
		}
		/** Held up in its user's hand and used there (its held-up action, 106, at once unless it is being readied). */
		PSYPHERCORE_API void HoldUp();
		/** Held out of sight, as a row's other seeds are (its stowed action, at once unless it is being readied). */
		PSYPHERCORE_API void Stow();
		/** Turned to face a way, as its user turns it. */
		void FaceWay(float Way) { FacingX = Way; }
		/** Its task ends (its user done with it). */
		void EndTask() { bTaskEnded = true; }
		/** Let fall from a hand: no throw or planting pending, and at rest (its idle, as its request has it). */
		void Fall()
		{
			bHeld = false;
			NextAction = 4;
			Request(ObjectAction::Idle);
		}

		// Planted.
		static constexpr uint16 Planted = 0x65;
		/** The action it takes once readied, in place of its rest (its planting: a seed left in the ground). */
		int32 ReadiedAction = -1;
		/** A chicken has it in mind to peck up. */
		bool bPecked = false;
		/** A seed in its planted action, which phozons released for the seeds go to first. */
		bool IsPlantedSeed() const override { return Kind() == 0 && Action() == Planted; }
		/** Its plant has come to bear its fruit. */
		bool Bearing() const { return bBearing; }
		/** It takes no phozons once it has taken its plant's whole need (an item other than a seed needs none). */
		PSYPHERCORE_API bool RefusesPhozons() const override;
		/** A fruit of the plant it has become has been struck down. */
		bool FruitTaken() const { return FruitsDown != 0; }
		/** Planted, it draws phozons in from beyond the usual reach (any absorber but one drawing them in itself). */
		int32 PhozonReach() const override { return PlantedReach; }
		PSYPHERCORE_API void Forget(const FRefinedObject& Gone) override;
		std::vector<FLeftThing> LeftBehind() const override;
		/** Made again as it was left: its record and what it had taken; planted, its plant grows back at once. */
		void TakeLeft(const FLeftThing& Thing);

	protected:
		/** A character of the stage's made as an item is (its type, of the enemies' side). */
		FWorldItem(const FSpriteAnimationSet& Animations, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 CharacterType);
		ERadarSign Sign = ERadarSign::Mark;
		void ActionChanging(uint16 Next) override;
		/** Its rest (its idle): an item's, unless its class rests its own way. */
		virtual void Rest() { IdleAction(); }
		/** The actions it runs as a drop: its entrance, its readying, resting, falling, struck and knocked away. */
		void RunDropAction();
		int32 MapAnimation(int32 Request) override;
		void Request(uint16 Action) override;
		void EndAction(int32 Reason) override;
		void RunActions() override;
		std::array<float, 2> AbsorbPoint(const FPhozon&) const override { return Body.Motion.Position; }
		/** It turns away a shot whose own rules say so. */
		bool AdmitsStrike(FHitRecord& Hit) override;
		/** Its landings raise their own dust, not the motion's. */
		bool RaisesMotionDust() const override { return false; }
		/** As every character the factory makes but the player, the growth's alternate tables. */
		FStatusRules StatusRules() const override
		{
			FStatusRules Rules;
			Rules.bAlternateGrowth = true;
			return Rules;
		}

	private:
		/** One pass of its action: what it raises in every one, then the action's own. */
		void Step();
		/** Its idle: at rest, its animation; off the ground, it falls. */
		void IdleAction();
		/** Knocked away: off a wall it rebounds by a draw, its speed held to its limit; then it flies. */
		void KnockAwayAction();
		/**
		 * Its flight at a step level: sent off on entry (up by a draw past its launch, across by another), then the fall,
		 * and each landing a bounce at half the speed it came down at (a surface's dust for the first two, a coin's ring),
		 * true once it comes to rest.
		 */
		bool Flight(float Scale, uint32 Level);
		/** Its size class as its launch reads it: none on the frame it is readied. */
		int32 LaunchClass() const;
		/** Held (100): kept still in the hand, hidden without a holder, its poses as its user asks them. */
		void HeldAction();
		/** Let go (107): it stands still, out of play and out of reach. */
		void LetGoAction();
		/** Thrown (102): set off from where it was let go, spinning (a potion), until it lands, where it is used. */
		void ThrownAction();
		/** Its drop (105): thrown away from the item menu, it falls where it was left and lies there. */
		void DropAction();
		/** Held up (106): still, its bottle opened, raised and emptied as its user asks (4 raised, 5 emptied). */
		void HeldUpAction();
		/** Its pose in the hand (a potion's held bottle, else the item's own next animation), -1 without one. */
		int32 HeldPose() const;

		// Planted (PlantedItem.cpp).
		/** Planted (101): out of play and still; a seed registered to draw phozons in, set apart from the other planted
		 * items, held within its floor and listed among them; then its plant's stages, its last one's end its own. */
		void PlantedAction();
		/** A seed set apart from the planted items about it, then held within its floor. */
		void SetPlantedApart();
		/** A stage that grows as its plant takes phozons: its pose until it has taken the stage's need, then its growing
		 * pose played through (true: done). */
		bool GrowStage(uint32 Level, int32 Pose, int32 Grown, int32 Need);
		/** The stage that bears fruit: ripening once it has taken its need and its track has come round, ripened, then
		 * bearing; withered at last (true: done). */
		bool FruitStage(uint32 Level, const FFruitBearing& Stage, int32 Need);
		/** Bearing: its fruit hung; each struck down as an item, its pose by what is left; every fruit down (or one, of a
		 * plant of one) or its time up, it withers. */
		void BearFruit(uint32 Level, const FFruitBearing& Stage);
		/** The napple's last stage: two napples grown at its hand's corners and ripened, struck down or, as it withers,
		 * dried and dropped (true: done). */
		bool NappleStage(uint32 Level, int32 Need);
		/** The rosemile's whole growth: its bloom, then its phozons given off one at a time, then it fades (true: done). */
		bool RosemileStage(uint32 Level);
		/** A baromett's bearing stages: grown as any stage, a sheep born at its hand as its pose shows it there. */
		bool BaromettStage(uint32 Level, int32 Pose, int32 Grown, int32 Need);
		/** The egg: a while still, then it hatches a chick (true: done). */
		bool EggStage(uint32 Level);
		/** A fruit hung at a place about it, in a slot. */
		FHangingFruit* HangFruit(std::size_t Slot, std::array<float, 2> Offset);
		/** A slot's fruit, if struck: the camera shaken and the stage stopped a moment, the fruit come down as an item
		 * thrown up (none: -1); whether it was. */
		bool TakeStruckFruit(std::size_t Slot, int32 Item);
		/** A slot's fruit come down: its bit marked, the item made where it hung at a speed down (none: -1), the fruit
		 * gone. */
		void FruitFalls(std::size_t Slot, int32 Item, float Fall);

		/** The fruit hanging on its plant, and those that have come down (a bit each; the baromett's sheep, counted). */
		std::array<FHangingFruit*, 2> Fruits{};
		uint32 FruitsDown = 0;
		/** Its plant has come to bear its fruit (a lesson waits for it). */
		bool bBearing = false;
		/** The rosemile's phozons left to give. */
		int32 RosemileLeft = 0;
		/** Its plant has borne its fruit, or given its last: not kept any more. Made again as it was left, it grows through
		 * the stages it has taken its need of. */
		bool bSpent = false, bGrowsBack = false;
		/** How far it draws phozons in from (a planted item's beyond the usual). */
		int32 PlantedReach = 0;

		int32 Number = 0;
		int8 ItemGrade = 0;
		uint8 BounceCount = 0;
		/** Its own launch speed, for a size class without one. */
		float LaunchBase = 15.0f;
		/** The action a throw or a planting has it take next (4: none), and whether it is held. */
		int32 NextAction = 4;
		bool bHeld = false;
		/** The step its user asks of its hand (0 none), and whether its opening has played. */
		int32 HeldAsk = 0;
		bool bOpened = false;
		/** Where it is thrown from, its speed and its pull. */
		std::array<float, 2> ThrownFrom{}, ThrownSpeed{};
		float ThrownPull = 0.0f;
	};
}
