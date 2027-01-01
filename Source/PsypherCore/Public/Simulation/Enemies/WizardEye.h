#pragma once

#include "Simulation/Enemies/RefinedEnemy.h"

namespace Psypher
{
	/** The wizard eye's actions above the common ones, by the game's own numbers. */
	namespace WizardEyeAction
	{
		/** Its beam, loosed up, level or down at its target; its tackle through its target; its roll. */
		constexpr uint16 Beam = 100, Tackle = 101, Roll = 102;
	}

	/** The shots a wizard eye looses, by the game's own numbers. */
	namespace WizardEyeShot
	{
		/** Its beam: the wizard eye's, which homes; the beholder's, a plain shot that flies straight (unless the port's
		 * option makes it home). */
		constexpr int32 Beam = 0x225, BeholderBeam = 0x227;
		/** The plain beams its dressing also gives a look (no routine of either looses them). */
		constexpr int32 PlainBeam = 0x224, BeholderPlainBeam = 0x226;
	}

	/**
	 * The wizard eye (type 60, variants 0 and 1, the second the beholder in a body of its own): an eye that floats at its
	 * height and keeps its distance, looses a beam up at its target, level or down at it (the wizard eye's homing on
	 * it), rises or sinks to its target's height and tackles through it, or rolls where it floats. Felled, it drops to
	 * the floor.
	 */
	class FWizardEye : public FRefinedEnemy
	{
	public:
		PSYPHERCORE_API FWizardEye(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant = 0);

		/** The game's files of its body's animations: the wizard eye's, the beholder's (variant 1). */
		static constexpr std::string_view BodyFile = "Character/REHD_Wizerdeye.mbs";
		static constexpr std::string_view BeholderBodyFile = "Character/REHD_Beholder.mbs";
		static constexpr int32 Beholder = 1;
		static constexpr int32 Type = 60;

	protected:
		int32 MapAnimation(int32 Request) override;
		bool ChooseAttacking() override;
		void ClassFrameFlags() override;
		void ClassAction(uint16 Action) override;
		void DressShot(int32 Kind, FShotLook& Look) override;
		bool DeathSequence(uint32 Level) override;
		std::array<float, 4> Ranges() const override;
		FMoveSpeeds WalkSpeeds() const override;
		bool Floats() const override { return true; }
		bool Hovers() const override;

	private:
		/** Its choice by the measure. */
		int32 Choose(const FTargetMeasure& Of);
		/** Its beam at a level of its action: up at its target well above it, down at one below within its middle range,
		 * else level; its pose's shot point looses it. True once played. */
		bool PlayBeam(uint32 Level);
		/** Its tackle at a level of its action: risen or sunk to its target's height (its target ahead), then charged
		 * across to its point. True once done. */
		bool PlayTackle(uint32 Level);

		/** Where it first rises or sinks to. */
		std::array<float, 2> Approach{};
	};
}
