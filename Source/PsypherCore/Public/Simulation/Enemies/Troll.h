#pragma once

#include "Simulation/Enemies/RefinedEnemy.h"

namespace Psypher
{
	/** The troll's actions above the common ones, by the game's own numbers. */
	namespace TrollAction
	{
		constexpr uint16 Punch = 100, Upper = 101, Stamp = 102, Throw = 103, Roll = 104, Dive = 105, Surface = 106;
	}

	/** The shots a troll looses, by the game's own numbers. */
	namespace TrollShot
	{
		/** The small snowball it throws; the big one it rolls along the ground. */
		constexpr int32 ThrownSnowball = 0x1E2, RollingSnowball = 0x1E3;
	}

	/**
	 * The troll (type 80): more often than not it rolls a big snowball along the ground at its target; else, by the gap
	 * to its target and the height between them, it punches, strikes upward, leaps onto its target and stamps, throws a
	 * small snowball, dives under the ground to come up beside its target, walks or hops back. A draw picks among each
	 * place's choices, each weighed. It runs from its long range in.
	 */
	class FTroll : public FRefinedEnemy
	{
	public:
		PSYPHERCORE_API FTroll(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant = 0);

		/** The game's file of its body's animations. */
		static constexpr std::string_view BodyFile = "Character/REHD_Troll.mbs";
		static constexpr int32 Type = 80;

	protected:
		int32 MapAnimation(int32 Request) override;
		bool ChooseAttacking() override;
		void ClassAction(uint16 Action) override;
		/** Its counter: an upper at its upper's speed. */
		bool CounterStep(uint32 Level) override;
		int32 CounterAttack() const override { return 0x5B1; }
		void DressShot(int32 Kind, FShotLook& Look) override;
		std::array<float, 4> Ranges() const override;
		std::array<float, 2> HopBackSpeed() const override;
		FMoveSpeeds WalkSpeeds() const override;
		FMoveSpeeds RunSpeeds() const override;
		float RunFrom() const override;
		int32 IdleChoiceFrames(uint16 Ended) const override;
		bool MayChooseAfter(uint16 Action) const override;

	private:
		/** The choice by the measure: the rolling snowball by a draw, else a draw among its place's choices. */
		int32 Choose(const FTargetMeasure& Of);
		/** Its walk's stop and its step back's stop: the pose of the foot it stands on as it stops. */
		int32 StopPose(int32 Moving, int32 Stop, int32 OtherStop, int32 FirstTime) const;
		/** Its punch (100): its wind-up played, then the punch. True once played. */
		bool Punch();
		/** Its throw (103): wound up; as its hand rises, a small snowball lobbed onto its point (its target's centre when
		 * that stands ahead between its middle and long ranges). */
		void Throw();
		/** Its roll (104): as its hand rises, the big snowball sent along the ground. */
		void Roll();
		/** Its coming up (106): beside its target, between its short and long ranges either side; then risen. */
		void Surface();
	};
}
