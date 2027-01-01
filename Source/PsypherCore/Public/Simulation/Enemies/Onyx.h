#pragma once

#include "Simulation/Enemies/RefinedEnemy.h"

namespace Psypher
{
	class FRefinedShot;

	/** Onyx's actions above the common ones, by the game's own numbers. */
	namespace OnyxAction
	{
		/** An uppercut that throws up bullets, a swing back that throws them behind and raises a row of waves, a
		 * smash. */
		constexpr uint16 Uppercut = 100, SwingBack = 101, Smash = 102;
		/** Straight punches where he stands, on the move, and a rush that ends in one. */
		constexpr uint16 Straights = 103, MovingStraights = 104, Rush = 105;
		/** A jump press, a charging tackle, a small and a large splash of fire. */
		constexpr uint16 JumpPress = 106, Tackle = 107, SmallSplash = 108, LargeSplash = 109;
		/** Seeds of fire thrown up that root as walls of fire; his fists launched as rockets; his fists back. */
		constexpr uint16 Prominence = 110, RocketPunch = 111, FistsBack = 112;
	}

	/** The shots Onyx looses, by the game's own numbers. */
	namespace OnyxShot
	{
		/** The wave of his swing back's row (one of the common kinds). */
		constexpr int32 SwingWave = 0x5C;
		/** His small and large splashes. */
		constexpr int32 SmallSplash = 0x17A, LargeSplash = 0x17B;
		/** A bullet of fire; its burst (struck or gone); its fire where it lands. */
		constexpr int32 Bullet = 0x17C, BulletBurst = 0x17D, BulletFire = 0x17E;
		/** A prominence's seed, and the wall of fire it raises. */
		constexpr int32 Seed = 0x17F, Wall = 0x181;
		/** His two rocket fists, and the waves a fist's slam raises. */
		constexpr int32 FirstFist = 0x182, SecondFist = 0x183, FistWave = 0x184;
	}

	/**
	 * Onyx (type 27, the fire king, as a round's boss of the Volkenon): a brawler on the ground. Near, he uppercuts,
	 * smashes, punches straight, rushes, splashes fire, or swings back at a target behind him; further off he punches on
	 * the move, tackles, jump-presses or throws up a prominence of seeds that root as walls of fire. Every so often he
	 * launches both fists as rockets: they fly at his target, dash, slam the ground from above or swoop in from the side
	 * until their frames are out, while he fights on without them (his body drawn fistless); once both are gone, he grows
	 * them back. His gauge broken, he throws up a prominence.
	 */
	class FOnyx final : public FRefinedEnemy
	{
	public:
		PSYPHERCORE_API FOnyx(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant = 0);

		/** The game's file of its body's animations. */
		static constexpr std::string_view BodyFile = "Character/REHD_Onyx.mbs";
		static constexpr int32 Type = 27;

		/** His fists are out as rockets: his body's fists are hidden. */
		uint16 HiddenParts() const override { return Hidden; }
		bool FistsOut() const { return bFistsOut; }
		PSYPHERCORE_API void Forget(const FRefinedObject& Gone) override;

	protected:
		int32 MapAnimation(int32 Request) override;
		int32 RemapPose(int32 Index) const override;
		bool ChooseAttacking() override;
		void ClassAction(uint16 Action) override;
		/** His counter: his smash after its wind-up's frames. */
		bool CounterStep(uint32 Level) override;
		void ClassBeforeStep() override;
		void AfterStep() override;
		void DressShot(int32 Kind, FShotLook& Look) override;
		bool DownPhases(uint32 Level) override;
		std::array<float, 4> Ranges() const override;
		int32 IdleChoiceFrames(uint16 Ended) const override;
		const std::array<float, 4>* Zone(int32 Index) const override;
		std::array<float, 2> HopSpeed() const override { return {20.0f, -20.0f}; }
		std::array<float, 2> HopBackSpeed() const override { return {20.0f, -20.0f}; }

	private:
		/** His choice by the measure: his fists home, then out. */
		int32 ChooseWithFists(const FTargetMeasure& Of);
		int32 ChooseWithoutFists(const FTargetMeasure& Of);

		/** His uppercut and swing back; true once played. */
		bool UppercutStep();
		bool SwingBackStep();
		/** Straight punches at a level, so many of them; true once played. */
		bool StraightsStep(uint32 Level, int32 Count);
		void MovingStraightsAction();
		/** His rush at a level, for some frames; true once played. */
		bool RushStep(uint32 Level, int32 Frames);
		/** His tackle at a level, out of its frames as an action; true once played. */
		bool TackleStep(uint32 Level, bool bOverlong);
		/** A splash: its poses, its wind and its shot. */
		void SplashAction(int32 WindUp, int32 Active, int32 Recovery, std::size_t Wind, int32 Shot);
		/** His prominence at a level, so many seeds; true once played. */
		bool ProminenceStep(uint32 Level, int32 Seeds);
		/** His rocket punch at a level; true once played. */
		bool RocketPunchStep(uint32 Level);
		void FistsBackAction();
		/** A bullet loosed from a place along a way, its speed drawn between its start and top. */
		void LooseBullet(std::array<float, 2> From, std::array<float, 2> Way);
		/** One of his body's animations played as an effect at a place (unturned by his facing). */
		void RaiseEffectAt(int32 Animation, std::array<float, 2> Place);

		/** His fists are out as rockets. */
		bool bFistsOut = false;
		/** Frames before he may launch his fists again. */
		int32 RocketWait = 0;
		/** His fists in flight. */
		FRefinedShot* Fists[2]{};
		/** His body's part groups hidden. */
		uint16 Hidden = 0;
	};
}
