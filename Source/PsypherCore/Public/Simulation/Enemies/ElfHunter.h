#pragma once

#include "Simulation/Enemies/RefinedEnemy.h"

namespace Psypher
{
	/** The elf hunter's actions above the common ones, by the game's own numbers. */
	namespace ElfHunterAction
	{
		constexpr uint16 AimedArrow = 100, PowerArrow = 101, ArrowRain = 102, WaveArrow = 103, Kick = 104;
		constexpr uint16 Somersault = 105;
	}

	/** The shots the elf hunter looses, by their kinds. */
	namespace ElfHunterShot
	{
		constexpr int32 Arrow = 0xA7, PowerArrow = 0xA8, RainArrow = 0xA9, WaveArrow = 0xAA, LandWave = 0xAB;
	}

	/**
	 * The elf hunter (type 64), the archer of Gwendolyn's first book: it floats at its height above the floor, aims at
	 * its target through its aiming poses and looses arrows that fall as they fly; by where its target stands in its
	 * zones it also looses a power arrow, a rain of arrows or an arrow that raises a wave along the ground where it
	 * lands, kicks or somersaults away. Each choice is a draw of the generator.
	 */
	class FElfHunter : public FRefinedEnemy
	{
	public:
		PSYPHERCORE_API FElfHunter(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant = 0);

		/** The game's file of its body's animations. */
		static constexpr std::string_view BodyFile = "Character/REHD_Elfhunter.mbs";
		static constexpr int32 Type = 64;

	protected:
		int32 MapAnimation(int32 Request) override;
		int32 ChoosePart(int32 StageLevel) const override;
		bool ChooseAttacking() override;
		void ClassAction(uint16 Action) override;
		int32 IdleChoiceFrames(uint16 Ended) const override;
		std::array<float, 4> Ranges() const override;
		float RunFrom() const override;
		FMoveSpeeds WalkSpeeds() const override;
		FMoveSpeeds RunSpeeds() const override;
		bool Floats() const override { return true; }
		bool Hovers() const override { return false; }
		const std::array<float, 4>* Zone(int32 Index) const override;
		void DressShot(int32 Kind, FShotLook& Look) override;

	private:
		/** The choice by the measure: a draw or more of the generator; -1 for none. */
		int32 Choose(const FTargetMeasure& Of);
		/** Its aimed arrow (100): the aiming poses turned toward the target, then the arrow loosed from the bow. */
		bool AimedArrowAction();
		/** The aim, at a level of its action: raising the bow, turning through the aiming poses until the target
		 * stands in the pose's zone (or the aim is held), then the shot's attack sequence. */
		bool Aim(uint32 Level, bool bHold);
		/** Its power arrow (101): it drifts to its aim's height, draws and looses a straight arrow. */
		bool PowerArrowAction();
		/** Its rain of arrows (102): a fan of arrows loosed upward. */
		bool ArrowRainAction();
		/** Its wave arrow (103): an arrow whose landing raises a wave along the ground. */
		bool WaveArrowAction();
		/** Its kick (104) and somersault (105). */
		bool KickAction();
		bool SomersaultAction();

		/** Where it aims (its target's centre, or its place for the power arrow). */
		std::array<float, 2> AimPoint{};
	};
}
