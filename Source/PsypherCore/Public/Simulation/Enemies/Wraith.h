#pragma once

#include "Simulation/Enemies/RefinedEnemy.h"

namespace Psypher
{
	/** The wraith's actions above the common ones, by the game's own numbers. */
	namespace WraithAction
	{
		/** It dives into the ground; it bounces out beside its target; it tackles on past its point. */
		constexpr uint16 Dive = 100, BounceOut = 101, TackleOver = 102;
		/** Its casts: a swarm of insects, a wall of them, its crystal's soul bullets, phozon burst and poison cloud, a
		 * small arm out of the ground and a large one. */
		constexpr uint16 Insects = 103, InsectWall = 104, SoulBullets = 105, PhozonBurst = 106, PoisonCloud = 107,
			SmallArm = 108, LargeArm = 109;
		/** Its slash about itself with a ring of fanatics, and its slash along a line of them. */
		constexpr uint16 SlashAround = 110, SlashLine = 111;
	}

	/** The shots a wraith looses, by the game's own numbers. */
	namespace WraithShot
	{
		/** Its small and large arms out of the ground, and the waves each sends along it. */
		constexpr int32 SmallArm = 0x228, SmallArmWave = 0x229, LargeArm = 0x22A, LargeArmWave = 0x22B;
		/** Its insects, and their wall. */
		constexpr int32 Insect = 0x22C, InsectWall = 0x22D;
		/** Its fanatics: the ring's three heights, and the line's two rows. */
		constexpr int32 FanaticLow = 0x22E, FanaticHigh = 0x22F, FanaticLevel = 0x230, FanaticFar = 0x231,
			FanaticNear = 0x232;
		/** Its crystal's homing soul bullets, phozon burst and poison cloud. */
		constexpr int32 SoulBullet = 0x233, PhozonBurst = 0x234, PoisonCloud = 0x235;
	}

	/**
	 * The wraith (type 58), a middle boss, or in pairs a round's boss: a hooded spirit that floats down slowly, dives into
	 * the ground and bounces out beside its target, tackles on past it, casts insects and a wall of them, homing soul
	 * bullets, a phozon burst, a poison cloud and arms out of the ground, and slashes through rings and lines of
	 * fanatics it calls up. Knocked down it flies off to one side of its target instead of falling; a round's boss calls
	 * up geists. It lights itself on a dark stage.
	 */
	class FWraith final : public FRefinedEnemy
	{
	public:
		PSYPHERCORE_API FWraith(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant = 0);

		static constexpr std::string_view BodyFile = "character/REHD_Wraith.mbs";
		static constexpr int32 Type = 58;

	protected:
		int32 MapAnimation(int32 Request) override;
		bool ChooseAttacking() override;
		bool MayChooseAfter(uint16 Action) const override;
		int32 IdleChoiceFrames(uint16 Ended) const override;
		void ClassBeforeStep() override;
		void ClassAfterSequence() override;
		void ClassAction(uint16 Action) override;
		/**
		 * Its counter, from anywhere: near its target, a strike and then its bounce out; far across, it sinks and comes
		 * up beside the target on a drawn side, striking.
		 */
		bool CounterStep(uint32 Level) override;
		int32 CounterAttack() const override { return 0x717; }
		float CounterReach() const override { return 100000.0f; }
		void DressShot(int32 Kind, FShotLook& Look) override;
		void ShotLoosed(FRefinedShot& Shot) override;
		std::array<float, 4> Ranges() const override;
		float RunFrom() const override;
		FMoveSpeeds WalkSpeeds() const override;
		FMoveSpeeds RunSpeeds() const override;
		bool CastSpell(uint32 Level, int32 Spell) override;
		bool DownPhases(uint32 Level) override;
		bool DeathSequence(uint32 Level) override;
		bool VanishesAtOnce() const override { return true; }
		bool FallsStunnedAloft() const override { return false; }

	private:
		/** Its choice by the measure: an action, 8 a walk, -1 none. */
		int32 Choose(const FTargetMeasure& Of);
		/** It bounces out of the ground (101): beside its target on a drawn side, or where it went down. */
		void BounceOutAction();
		/** The tackle at a level: its wind-up first (or straight off), then charged at a point; true once done. */
		bool Tackle(uint32 Level, std::array<float, 2> To, bool bWindUp);
		/** The slash about itself at a level: a ring of fanatics, a wait, then the slash or a tackle at a target ahead. */
		bool SlashAroundSteps(uint32 Level);
		/** The slash along a line at a level: a line of fanatics toward its target, a warp to the line's end, the
		 * slash. */
		bool SlashLineSteps(uint32 Level);
		/** Its flight to a point while knocked down, at a level: true once it has got there and turned about. */
		bool FlyToPoint(uint32 Level, std::array<float, 2> To);
		/** Its geists, while a round's boss: called up beside its target, two at most, every so often. */
		void CallGeists();
		/** A ring of fanatics about a centre, each at its height and turned its way. */
		void FanaticRing(std::array<float, 2> Centre, int32 Count);
		/** Two rows of fanatics along a line, each pair a little later than the last, ended where the floor runs out. */
		void FanaticLine(float Way, std::array<float, 2> Start, int32 Count);
		/** Its casts' shots, each a frame at a level: true once over. */
		bool InsectSpell(int32 Kind);
		bool SoulBulletSpell(uint32 Level);
		bool PhozonBurstSpell(uint32 Level);
		bool PoisonCloudSpell(uint32 Level);
		bool ArmSpell(int32 Arm, int32 Wave, std::size_t Count, std::size_t Interval, std::size_t Spacing,
			std::size_t Step);
		/** The nearest wraith of its own variant beside it, if any. */
		const FRefinedObject* Partner() const;

		/** Its geists' wait, and the last wait set. */
		int32 GeistWait = 0, GeistInterval = 0;
		/** Where its slash along a line warps it to, and the way it faces there. */
		std::array<float, 2> WarpPlace{};
		float WarpFacing = 0.0f;
	};
}
