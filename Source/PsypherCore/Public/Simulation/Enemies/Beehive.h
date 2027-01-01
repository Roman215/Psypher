#pragma once

#include "Simulation/Enemies/RefinedEnemy.h"

namespace Psypher
{
	/** The bee's action above the common ones, by the game's own number. */
	namespace BeeAction
	{
		constexpr uint16 Thrust = 100;
	}

	/**
	 * The beehive (type 83): it hangs high above the floor and never attacks. While whole or cracked it sends out a bee
	 * every so often (more often while it burns), as long as fewer than its most are about; struck, it starts its count
	 * again, and as its hit points fall it cracks and then breaks, when it sends out no more. Its idle shows how broken
	 * it is.
	 */
	class FBeehive : public FRefinedEnemy
	{
	public:
		PSYPHERCORE_API FBeehive(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant = 0);

		/** The game's file of its body's animations (the bees'). */
		static constexpr std::string_view BodyFile = "Character/REHD_Beehive.mbs";
		static constexpr int32 Type = 83;

	protected:
		int32 MapAnimation(int32 Request) override;
		bool ChooseAttacking() override { return false; }
		void ClassAction(uint16 /*Action*/) override {}
		void ClassBeforeStep() override;
		bool IdleStep(uint32 Level) override;
		void ActionChanging(uint16 Next) override;
		void EffectMade(FAttachedEffect& Effect) override;
		bool Floats() const override { return true; }
		bool Hovers() const override { return false; }
		bool EvensHeightHeldBack() const override { return false; }

	private:
		/** Its count toward its next bee run on, a bee sent out when it comes round. */
		void SendBees();
		/** Its count started again at its cycle's length. */
		void RestartBees();

		/** How broken it is: whole (0), cracked (1), broken (2). */
		int32 Broken = 0;
		/** Frames left of its bees' cycle (none yet: -1). */
		int32 BeeFrames = -1;
	};

	/**
	 * The bee (type 84): it floats at its height, bobbing (faster while it burns). Near enough to its target and not
	 * too far above or below it, it thrusts at it by a draw (upward, level or downward by where its target lies; a guard
	 * that turns the thrust back kills it); near, it may idle; else it flies to and fro about its target. Struck, it is
	 * thrown and comes to a stop in the air.
	 */
	class FBee : public FRefinedEnemy
	{
	public:
		PSYPHERCORE_API FBee(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant = 0);

		/** The game's file of its body's animations. */
		static constexpr std::string_view BodyFile = "Character/REHD_Beehive.mbs";
		static constexpr int32 Type = 84;

	protected:
		int32 MapAnimation(int32 Request) override;
		bool ChooseAttacking() override;
		void ClassAction(uint16 Action) override;
		void ClassBeforeStep() override;
		std::array<float, 4> Ranges() const override;
		int32 IdleChoiceFrames(uint16 Ended) const override;
		int32 ChoosePart(int32 StageLevel) const override;
		FMoveSpeeds WalkSpeeds() const override;
		FMoveSpeeds RunSpeeds() const override;
		bool Floats() const override { return true; }
		bool Hovers() const override;
		float HoverStep() const override;
		bool DownPhases(uint32 Level) override;
		int32 RepelledReaction() const override { return ObjectAction::Death; }

	private:
		/** Its thrust at a level of its action toward its point: upward, level or downward. True once played. */
		bool Thrust(uint32 Level, std::array<float, 2> Goal);
		/** One way of it at a level: wound up for its start time, sent along the way at its speed and slowed (striking)
		 * to a third of it, then slowed to a stop (or until on the floor). True once stopped. */
		bool ThrustAlong(uint32 Level, float Up, int32 WindUp, int32 Active, int32 End);
	};
}
