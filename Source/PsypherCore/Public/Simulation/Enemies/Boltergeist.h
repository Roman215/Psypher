#pragma once

#include "Simulation/Effects/StageEffects.h"
#include "Simulation/Enemies/RefinedEnemy.h"
#include "Simulation/TaskSequence.h"

#include <vector>

namespace Psypher
{
	class FBoltergeist;
	class FBoltergeistRing;

	/** The boltergeist's actions above the common ones, by the game's own numbers. */
	namespace BoltergeistAction
	{
		/** Its tentacles lashing up, to the side, down and ahead; its maggots spat out; its sinking out of sight and its
		 * coming up elsewhere; its ring raised; its ring set to an act. */
		constexpr uint16 UpperTentacle = 100, SideTentacle = 101, LowerTentacle = 102, FrontTentacle = 103,
			Maggots = 104, Sink = 105, Warp = 106, RaiseRing = 107, RingAct = 108;
	}

	/** The actions of the things in its ring, by the game's own numbers. */
	namespace BoltergeistRingAction
	{
		/** Let go (gone as it fades); following the ring; turning round it fast; turning slowly; carried by its keeper's
		 * tentacles; loosing its shots. */
		constexpr uint16 Vanish = 100, Follow = 101, Circle = 102, Drift = 103, Carried = 104, Shoot = 105;
	}

	/** The shots the boltergeist and its ring loose, by the game's own numbers. */
	namespace BoltergeistShot
	{
		/** A maggot; a seed that grows into creeps where it lands; a ghoul of its ring's three kinds flung out; a sickle
		 * bouncing along the ground; a dragon's fireball, and its burst; a candle's flame, and the flame it is struck back
		 * as; a spear falling from the roof, and its impact. */
		constexpr int32 Maggot = 0x2B, CreepsSeed = 0x2C, Ghoul = 0x2D, LastGhoul = 0x2F, Sickle = 0x30,
			Fireball = 0x31, FireballBurst = 0x32, CandleFlame = 0x33, StruckFlame = 0x34, Spear = 0x35,
			SpearImpact = 0x36;
	}

	/**
	 * The ring a boltergeist raises about itself (its own task, run after it each frame): five kinds of things (ghouls,
	 * sickles, dragons, candles, spears), set round a circle that follows it, shown in perspective. The circle grows and
	 * shrinks and turns faster or slower by the act it is set to: closing about the boltergeist (its damage halved while
	 * they are near), sweeping wide round it, one by one carried off by its tentacles, or loosing their shots before they
	 * go. Things struck down leave the circle; none left, it is gone.
	 */
	class FBoltergeistCircle
	{
	public:
		explicit FBoltergeistCircle(FBoltergeist& Owner);

		/** Its kinds: ghouls, sickles, dragons, spears, candles (none: -1). */
		enum EKind : int32 { None = -1, Ghouls = 0, Sickles = 1, Dragons = 2, Spears = 3, Candles = 4 };

		/** A frame of it: its step, then its circle moved and its things placed. */
		void Tick();
		/** Its things made anew round its keeper, of a kind (any it held let go first). */
		void Raise(int32 Kind);
		/** Every thing let go, and the circle at rest. */
		void Dismiss();
		/** Set to an act (its step), and whether it may be set to one now (at rest, or circling idly). */
		void SetStep(uint16 Step) { Sequence.SetStep(0, Step); }
		uint16 Step() const { return Sequence.Steps()[0]; }
		bool Ready() const { return (Step() & ~2u) == 0; }
		/** A body is gone from the stage: a thing of its, or an effect it held, let go. */
		void Forget(const FRefinedObject& Gone);

		int32 Kind() const { return CircleKind; }
		/** The frames since it was raised, and its things still about and in all. */
		int32 Age() const { return CircleAge; }
		int32 Live() const { return LiveCount; }
		int32 Count() const { return static_cast<int32>(Entries.size()); }
		/** Its things have closed about the boltergeist. */
		bool Gathered() const { return bGathered; }

	private:
		/** A place in the circle: where it is (and its lift toward the view), the thing at it, the tentacle carrying
		 * it and where that tentacle's hold last was, the tentacle's kind, and its angle now and a frame before. */
		struct FEntry
		{
			std::array<float, 2> Place{};
			float Lift = 0.0f;
			FBoltergeistRing* Thing = nullptr;
			FStageEffectLink Tentacle;
			std::array<float, 2> Hold{};
			int32 TentacleKind = -1;
			float Angle = 0.0f, LastAngle = 0.0f;
		};

		/** Its steps: at rest, coming out, circling idly; closing about it, about its foot, about its top (small and
		 * middling), sweeping wide; letting go; its tentacles' seven sweeps. */
		void Run(uint16 Step);
		void AppearStep();
		void IdleStep();
		/** Grown to a radius, turned at a speed some frames, then drawn in again; true once back to its idle radius. */
		bool SweepSteps(float Radius, float Turn, uint32 Level, uint32 Frames);
		/** Its things loosing their shots; true once each has. */
		bool ShootSteps(uint32 Level);
		/** Its things taken one by one by a tentacle as they pass an angle; true once each is let go. */
		bool CarrySteps(float Angle, uint32 Level, int32 Tentacle);
		/** Its circle moved toward its point, its radius and turn eased, each thing placed. */
		void Place();
		/** An entry let go: its thing asked to vanish, its tentacle ended. */
		void Release(FEntry& Entry);
		/** Every thing alive asked an action. */
		void AskAll(uint16 Action);

		FBoltergeist& Owner;
		FTaskSequence Sequence;
		std::vector<FEntry> Entries;
		int32 CircleKind = None;
		int32 CircleAge = 0, LiveCount = 0;
		bool bGathered = false;
		/** Its centre, the point it moves toward, and its pace. */
		std::array<float, 2> Centre{}, Goal{};
		float Pace = 5.0f;
		/** Its radius, the step it eases by and the radius it eases toward. */
		float Radius = 300.0f, RadiusStep = 1.0f, GoalRadius = 300.0f;
		/** Its turn each frame (degrees), the step it eases by and the turn it eases toward; and its way round. */
		float Turn = 2.0f, TurnStep = 0.01f, GoalTurn = 2.0f, Way = 1.0f;
	};

	/**
	 * The boltergeist (type 54), a middle boss of Endelphia: a spirit wrapped in tentacles that lashes them up, aside,
	 * down and ahead, spits maggots, sinks away and comes up beside its target, sows creeps as it lies down, and raises a
	 * ring of haunted things about itself (ghouls first, sickles, and when worn dragons, spears and candles), which it
	 * sets turning, sweeping, carried off by its tentacles or loosing their shots.
	 */
	class FBoltergeist final : public FRefinedEnemy
	{
		friend class FBoltergeistCircle;

	public:
		PSYPHERCORE_API FBoltergeist(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant = 0);

		static constexpr std::string_view BodyFile = "character/REHD_Boltergeist.mbs";
		static constexpr int32 Type = 54;
		/** The creeps its seeds grow into. */
		static constexpr int32 CreepsVariant = 1;

		/** Its ring's things are made by it, on its side; and their shots are its own, as it dresses them. */
		FBoltergeistRing* MakeRingThing(int32 Variant, int32 Index);
		FRefinedShot* LooseForRing(int32 Kind, std::array<float, 2> From, std::array<float, 2> Direction)
		{
			return LaunchShot(Kind, From, Direction);
		}
		const FBoltergeistCircle& Circle() const { return Ring; }
		void Forget(const FRefinedObject& Gone) override;

	protected:
		int32 MapAnimation(int32 Request) override;
		bool ChooseAttacking() override;
		int32 IdleChoiceFrames(uint16 Ended) const override;
		void ClassBeforeStep() override;
		void ClassAction(uint16 Action) override;
		void ActionChanging(uint16 Next) override;
		bool DownPhases(uint32 Level) override;
		float ClassDamage(float Value, const FHitRecord& Hit) override;
		void HitFlashColour(FFlashColour& Colour) const override;
		void DressShot(int32 Kind, FShotLook& Look) override;
		void RunOwnTasks() override;
		std::array<float, 4> Ranges() const override;
		FMoveSpeeds WalkSpeeds() const override;

	private:
		/** Its choice outside its ring's acts: an action, 8 a walk, 20 a turn, -1 none. */
		int32 Choose(const FTargetMeasure& Of);
		/** Its ring's next act by the measure: an act, -2 sinking away, -1 none. */
		int32 ChooseAct(const FTargetMeasure& Of);
		/** A kind of ring by its hit points: ghouls or sickles, dragons, spears and candles once worn enough. */
		int32 ChooseKind();
		void MaggotsStep();
		void WarpStep();
		void RaiseRingStep();
		void RingActStep();
		/** The act its cast sets its ring to, as the cast's spell; true once the ring is ready again. */
		bool CastSpell(uint32 Level, int32 Spell) override;

		FBoltergeistCircle Ring;
		/** The act its ring is next set to (none: -1). */
		int32 Act = 0;
		/** Frames before another ring, before its ring's next act, and before it spits maggots again. */
		int32 RingWait = 0, ActWait = 0, MaggotWait = 0;
	};

	/**
	 * A thing of a boltergeist's ring (type 55): ghouls of three kinds (variants 0-2), a sickle (3), a dragon (4), a
	 * candle (5) and a spear (6), each floating where its ring places it, striking as it turns past, and loosing its own
	 * shot when the ring lets it go: a ghoul flung out, a bouncing sickle, a dragon's fireball, a candle's flames, a
	 * spear that rises out of sight and falls from the roof.
	 */
	class FBoltergeistRing final : public FRefinedEnemy
	{
	public:
		PSYPHERCORE_API FBoltergeistRing(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant);

		static constexpr int32 Type = 55;
		/** Its kinds by variant. */
		static constexpr int32 Sickle = 3, Dragon = 4, Candle = 5, Spear = 6;

		/** The boltergeist whose ring holds it, and its place in the ring. */
		FBoltergeist* Keeper = nullptr;
		int32 Index = 0;
		/** Asked an action by its ring, unless it is dying. */
		void Ask(uint16 Action);
		/** Placed by its ring. */
		void PlaceAt(std::array<float, 2> Place, float InLift, float Turn);
		void FaceWay(float Way) { FacingX = Way; }
		bool CastsNoShadow() const override { return true; }
		void Forget(const FRefinedObject& Gone) override;

	protected:
		int32 MapAnimation(int32 Request) override;
		bool ChooseAttacking() override { return false; }
		bool Floats() const override { return true; }
		bool Hovers() const override { return Action() == BoltergeistRingAction::Follow; }
		bool EvensHeightHeldBack() const override { return false; }
		void ClassBeforeStep() override;
		void AfterStep() override;
		void ClassAction(uint16 Action) override;
		void EndAction(int32 Reason) override;

	private:
		/** Its shot loosed: its wait out (by its place in the ring), then its own shot. */
		void ShootStep();
		/** The attack it strikes with as it follows, circles, and is carried. */
		int32 FollowAttack() const;
		int32 CircleAttack() const;
		int32 CarriedAttack() const;
		/** Its shot from its place, owned by its keeper, raised to its lift, with the shot's flash. */
		FRefinedShot* Loose(int32 Kind, std::array<float, 2> From, std::array<float, 2> Direction, bool bFlash,
			std::optional<float> FlashScale);

		/** The action its step began with, and a candle's wait between flames. */
		uint16 StepAction = 0;
		int32 FlameWait = 0;
	};
}
