#pragma once

#include "Simulation/Enemies/RefinedEnemy.h"

#include <optional>

namespace Psypher
{
	/** Odette's actions above the common ones, by the game's own numbers. */
	namespace OdetteAction
	{
		/** Her spider form taken or left; a pose of hers (a summons that found nothing to call); her summons cast; her
		 * shadow moon; her somersault and its scythe; her spider hidden in the mist, rising under her target or running
		 * at it; her phozon burst; in her spider form, its dash and its healing. */
		constexpr uint16 Transform = 100, Pose = 101, Summon = 102, ShadowMoon = 103, Somersault = 104, Ambush = 105,
			SpiderRun = 106, PhozonBurst = 107, SpiderDash = 108, SpiderHeal = 109;
	}

	/** The shots Odette looses, by the game's own numbers. */
	namespace OdetteShot
	{
		/** Her somersault's scythe and the two blades it holds; her shadow moon; a summons' bullet and the circle a
		 * summoned body rises from; her soul bullet; her phozon burst; her hidden spider's legs rising (near, middle
		 * and far) and running; her spider's trampling; her bone hands (of soul bullets, poison and a phozon burst)
		 * and what they loose. */
		constexpr int32 Scythe = 0x168, ScytheBlade = 0x169, ShadowMoon = 0x16A, SummonBullet = 0x16B,
			SummonCircle = 0x16C, SoulBullet = 0x16D, PhozonBurst = 0x16E, NearLeg = 0x16F, MiddleLeg = 0x170,
			FarLeg = 0x171, RunningLeg = 0x172, Trample = 0x173, SoulHand = 0x174, PoisonHand = 0x175, BurstHand = 0x176,
			HandSoulBullet = 0x177, PoisonCloud = 0x178, HandBurst = 0x179;
	}

	/**
	 * Odette (type 26), a round's boss and the boss rush's middle one: the queen of the dead. She swings her scythe in a
	 * somersault, looses her shadow moon (a step back as she does, once weak), bursts the phozons she holds, draws more
	 * in, and casts summons: rows of creeps, geists, haunts and dogs, or bullets that become fish, birds and geist
	 * ladies; soul bullets leave her as she stands and bone hands rise about her target once she is weak. Knocked down
	 * she turns to mist and comes again elsewhere. Weaker still she hides as a spider in the mist, rising under her
	 * target or running at it, and takes her spider form for a while: it walks, dashes, hops back and heals.
	 */
	class FOdette final : public FRefinedEnemy
	{
	public:
		PSYPHERCORE_API FOdette(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant = 0);

		static constexpr std::string_view BodyFile = "character/REHD_Odet.mbs";
		static constexpr int32 Type = 26;

		bool CastsNoShadow() const override { return true; }
		std::array<float, 2> AbsorbPoint(const FPhozon& Phozon) const override;

	protected:
		int32 MapAnimation(int32 Request) override;
		void AnimationSet() override;
		int32 SpritesDrawnBeforeBody() const override { return 2; }
		bool ChooseAttacking() override;
		bool MayChooseAfter(uint16 Action) const override;
		int32 IdleChoiceFrames(uint16 Ended) const override;
		int32 ChoosePart(int32 StageLevel) const override;
		void ClassBeforeStep() override;
		void ClassAction(uint16 Action) override;
		/** Her counter: a strike from her counter's poses after its wind-up's frames. */
		bool CounterStep(uint32 Level) override;
		int32 CounterAttack() const override { return 0x408; }
		bool CastSpell(uint32 Level, int32 Spell) override;
		void DressShot(int32 Kind, FShotLook& Look) override;
		std::array<float, 4> Ranges() const override;
		FMoveSpeeds WalkSpeeds() const override;
		std::array<float, 2> HopBackSpeed() const override;
		const std::array<float, 4>* Zone(int32 Index) const override;
		bool AbsorbDone(uint32 Age) const override;
		bool WalkStep(uint32 Level) override;
		bool DownPhases(uint32 Level) override;
		bool GetUpStep(uint32 Level) override;

	private:
		/** Her choice as she stands and in her spider form: an action, 8 a walk, 102 a summons, -1 none. */
		int32 ChooseStanding(const FTargetMeasure& Of);
		int32 ChooseAsSpider(const FTargetMeasure& Of);
		/** The summons she casts (0 creeps, 1 geists, 2 haunts, 3 dogs, 4 fish, 5 birds, 6 geist ladies; -1 none):
		 * one by a draw among those she lacks and may call. */
		int32 ChooseSummons(const FTargetMeasure& Of);
		/** The phozons within one of her zones. */
		int32 PhozonsAbout(int32 Zone) const;
		/** She would draw phozons in: in her whole part, worn to a share, with enough of them about her. */
		bool WantsPhozons() const;
		/** Each step: her soul bullets, as her pose (or her third sprite's) carries their box; her bone hands. */
		void LooseSoulBullets();
		void RaiseBoneHand();
		/** Her target is one she may set upon. */
		bool EngagedTargetable() const;
		/** As her pose first carries its kind-3 box: the box's corner, or none. */
		std::optional<std::array<float, 2>> ShotPoint() const;

		// Her actions.
		void TransformAction();
		void PoseAction();
		/** Her shadow moon: wound up, the moon loosed (and, moving, a step back faded among after-images, then faded
		 * in again), its recovery. True once done. */
		bool ShadowMoonSteps(uint32 Level, bool bMove);
		bool SomersaultSteps(uint32 Level);
		/** Her spider rising under her target: gone into mist, there, its legs loosed, back out of the mist. */
		bool AmbushSteps(uint32 Level);
		/** Her spider running at her target from beyond it, legs loosed as it goes. */
		bool SpiderRunSteps(uint32 Level);
		void BurstAction();
		bool SpiderDashSteps(uint32 Level);
		bool SpiderHealSteps(uint32 Level);
		/** Into the mist: her pose until it is played, then out of sight for some frames. True once they are out. */
		bool MistOut(uint32 Level, uint32 Frames);
		/** Out of the mist, on the floor under her and facing her target. True once played. */
		bool MistIn(uint32 Level);
		/** Knocked down: as mist to a point by her target, between her middle and long ranges either side of it. */
		bool MistMove(uint32 Level);
		/** As mist to a point, then her pose of coming together, turned to her target. True once played. */
		bool MistSteer(uint32 Level, std::array<float, 2> Goal);

		// Her summons' spells.
		/** The creeps' rows either way from her hand, on the floor under her. True once her pose has ended. */
		bool CreepsRows();
		/** A row of a type ahead of her hand, on the floor under her. True once her pose has ended. */
		bool SummonRow(int32 Count, int32 Every, float Apart, int32 SummonType);
		/** Bullets of a type sent every some frames toward points within a zone of hers. True once her frames are out. */
		bool SummonBullets(uint32 Level, bool bEnded, int32 Every, int32 ZoneIndex, int32 SummonType);

		/** Her soul bullets' box's first corner as it was last frame (none while it was not posed). */
		std::array<float, 2> SoulStart{};
		/** The frames before her next soul bullet; her waits before her spider hides, her shadow moon, her somersault
		 * and her next bone hand. */
		int32 SoulWait = 0, HideWait = 0, MoonWait = 0, SomersaultWait = 0, HandWait = 0;
		/** In her spider form, and the frames it lasts or before she may take it again. */
		bool bSpider = false;
		int32 SpiderFrames = 0;
		/** The summons she casts. */
		int32 SummonKind = 0;
	};
}
