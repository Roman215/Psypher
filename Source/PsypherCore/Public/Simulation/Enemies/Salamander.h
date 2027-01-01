#pragma once

#include "Simulation/Enemies/RefinedEnemy.h"

namespace Psypher
{
	/** The salamander's actions above the common ones, by the game's own numbers. */
	namespace SalamanderAction
	{
		constexpr uint16 Bite = 100, Upper = 101, Spit = 102, FireBreath = 103, Dive = 104, BounceOut = 105, Smash = 106;
	}

	/** The shots a salamander looses, by the game's own numbers. */
	namespace SalamanderShot
	{
		/** Its spit, and the larger one's; the fire each leaves where it lands. */
		constexpr int32 Spit = 0x1BD, LargeSpit = 0x1BF, Fire = 0x1BE, LargeFire = 0x1C0;
	}

	/**
	 * The salamander (type 77): by the gap to its target and the height between them it turns, walks, hops back, bites,
	 * bites upward after a crouch, and spits at its target; the larger one (variant 1, half as large again, with its own
	 * ranges and longer crouches) also breathes fire, dives under the ground to come up beneath its target, and leaps onto
	 * it. A draw picks among each place's choices.
	 */
	class FSalamander : public FRefinedEnemy
	{
	public:
		PSYPHERCORE_API FSalamander(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant = 0);

		/** The game's file of its body's animations. */
		static constexpr std::string_view BodyFile = "Character/REHD_Salamander.mbs";
		static constexpr int32 Type = 77;
		/** The larger salamander's variant. */
		static constexpr int32 Larger = 1;

	protected:
		int32 MapAnimation(int32 Request) override;
		bool ChooseAttacking() override;
		void ClassAction(uint16 Action) override;
		bool IdleStep(uint32 Level) override;
		bool GetUpStep(uint32 Level) override;
		void DressShot(int32 Kind, FShotLook& Look) override;
		std::array<float, 4> Ranges() const override;
		float RunFrom() const override;
		int32 IdleChoiceFrames(uint16 Ended) const override;
		FMoveSpeeds RunSpeeds() const override;
		const std::array<float, 4>* Zone(int32 Index) const override;

		bool Large() const { return Variant == Larger; }
		/** Its upward bite at level 1 after a crouch of some frames (none: straight up); true once played. */
		bool UpperBite(int32 Frames);
		/** Its spit's attack sequence at level 1; true once played. */
		bool SpitSteps();
		/** Its spit loosed from its mouth onto its point, as its spit is posed. */
		void SpitShot();
		/** Its breath at level 1, its wind-up and its breath held some frames each; true once played. */
		bool Breathe(int32 Charge, int32 Time);

	private:
		/** The choice by the measure, the plain one's and the larger one's; a draw; -1 for none. */
		int32 Choose(const FTargetMeasure& Of);
		int32 ChooseLarge(const FTargetMeasure& Of);
		/** Its upward bite at a level of its action: crouched for some frames (none: straight up), rising, then the bite
		 * played; true once played. */
		bool Upper(uint32 Level, int32 Frames);
		/** Its coming up (105): beneath its target, its waiting pose held, then its bite upward. */
		void BounceOut();
	};

	/** The arranged salamander's actions above the common ones, by the game's own numbers. */
	namespace ArrangedSalamanderAction
	{
		/** Its upward bite; its spit, after which it goes; its breath; its going down for good. */
		constexpr uint16 Upper = 100, Spit = 101, FireBreath = 102, Gone = 103;
	}

	/**
	 * The salamander its arrangement sets a part (type 92; the larger, variant 1, half as large again): kept where it
	 * stands as a stage flown through scrolls, it turns to a target behind it, and otherwise keeps to its part once it is
	 * in the view and the frames its arrangement gives have passed since it was made. Spitting ("FIREBALL", none named or
	 * a word it does not know), it spits once at its target, then goes down and is gone; breathing ("FIREBREATH"), it
	 * breathes fire; running ("RUNNER"), it runs far ahead, then spits.
	 */
	class FArrangedSalamander final : public FSalamander
	{
	public:
		PSYPHERCORE_API FArrangedSalamander(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant);

		static constexpr int32 Type = 92;

	protected:
		void ClassSetUp() override;
		void ClassFrameFlags() override;
		bool KeepsAttack() const override { return true; }
		void ClassBeforeStep() override;
		bool ChooseAttacking() override;
		bool MayChooseAfter(uint16 Action) const override;
		void ClassAction(uint16 Action) override;
		int32 IdleChoiceFrames(uint16 Ended) const override;
		FMoveSpeeds RunSpeeds() const override;

	private:
		enum class EPart : uint8 { Spitting, Breathing, Running, Going };

		/** Its body within the view. */
		bool InView() const;

		EPart Part = EPart::Spitting;
		/** Its frames since it was made, counted up to its wait (its arrangement's first number). */
		int32 Frames = 0, Wait = 100;
	};
}
