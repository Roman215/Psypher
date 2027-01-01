#pragma once

#include "Simulation/Enemies/RefinedEnemy.h"

namespace Psypher
{
	/** The valkyrie's actions above the common ones, by the game's own numbers. */
	namespace ValkyrieAction
	{
		constexpr uint16 GuardedMove = 100, GlideAttack = 101, Slash = 102, SecondSlash = 103, RisingSlash = 104;
		constexpr uint16 JumpSlash = 105, Combination = 106, Thrust = 107, RollSwing = 108, LeapRollSwing = 109;
		/** Made by a carrier taking up arms: its readying pose, played once in place of its first idle. */
		constexpr uint16 Arming = 125;
	}

	/**
	 * The valkyrie (type 90): its plain form (variant 0) and its leader (variant 1), which runs faster, idles less,
	 * chooses from more and closes its combination with a dive. By the gap to its target and the height between them
	 * it turns, walks, guards, moves on its guard, glides overhead and dives, slashes, thrusts and swings rolling; a
	 * draw picks among each place's choices. One a carrier becomes plays its readying pose before anything else.
	 */
	class FValkyrie : public FRefinedEnemy
	{
	public:
		PSYPHERCORE_API FValkyrie(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant = 0);

		/** The game's file of its body's animations. */
		static constexpr std::string_view BodyFile = "Character/REHD_Valkyie.mbs";
		static constexpr int32 Type = 90;
		/** The variant that leads. */
		static constexpr int32 Leader = 1;

		/** Made by a carrier taking up arms: its first idle is its readying pose instead. */
		void TakeUpArms() { bArming = true; }

	protected:
		void Request(uint16 Action) override;
		int32 MapAnimation(int32 Request) override;
		bool ChooseAttacking() override;
		void ClassAction(uint16 Action) override;
		/**
		 * Its counter: a target ahead within its nearest range across and down draws its combination or its shield bash
		 * (the leader the combination more often); else its thrust (the leader's roll swing).
		 */
		bool CounterStep(uint32 Level) override;
		std::array<float, 4> Ranges() const override;
		int32 IdleChoiceFrames(uint16 Ended) const override;
		FMoveSpeeds WalkSpeeds() const override;
		FMoveSpeeds RunSpeeds() const override;
		std::array<float, 2> DashSpeed() const override;
		std::array<float, 2> DashSlowing() const override;

		/**
		 * The glide at a level of its action, toward a place across: its crouch, a rise sent off at a speed, the glide
		 * gaining speed to a top, turning back past the place or slowing near it, until slowed to a stop speed or
		 * landed. True once done.
		 */
		bool Glide(float PlaceX, float Top, float Gain, float Slowing, float StopAt, uint32 Level,
			std::array<float, 2> SetOff);
		/** The dive at a level: back and up at a speed, slowed, its pose at a rate, until it strikes; then down and
		 * ahead until it lands; its landing played. True once played. */
		bool Dive(float Rise, float Rate, uint32 Level);
		bool Leads() const { return Variant == Leader; }

	private:
		/** The choice by the measure, the plain form's or the leader's; a draw; -1 for none. */
		int32 Choose(const FTargetMeasure& Of);
		int32 ChooseLeading(const FTargetMeasure& Of);
		/** Its glide attack (101): the glide to its point, then the dive onto a target close below it, or a landing. */
		bool GlideAttack();
		/** Its rising slash (104): its two wind-ups, then up and ahead slashing, a fall asked as it ends or lands. */
		void RisingSlash(uint32 Level);
		/** Its jumping slash (105): the jumping attack leapt onto its point. */
		bool JumpSlash();
		/** Its combination (106): two slashes; the leader's a slash, a rising slash and its dive. */
		bool Combination(uint32 Level);
		/** Its shield bash at a level: the bash, then its pose after played out. True once played. */
		bool ShieldBash(uint32 Level);
		/** Its roll swing at a level, from where it stands. */
		bool Swing(uint32 Level);
		/** Its leaping roll swing (109): its crouch, a leap onto its point, then the roll swing. */
		bool LeapRollSwing();

		/** Its first idle is to be its readying pose. */
		bool bArming = false;
	};

	/** The flown valkyrie's actions above the common ones, by the game's own numbers. */
	namespace FlownValkyrieAction
	{
		/** The leader's call as it comes into the view; the pass that carries it out of the view; its swoop. */
		constexpr uint16 Call = 100, Pass = 101, Swoop = 102;
	}

	/**
	 * The valkyrie on a stage flown through (type 105): kept where it is as the stage scrolls, it runs back a little,
	 * glides back out of the view and hides there; then it comes in again from behind, high in the view, and swoops
	 * ahead. The plain form brakes by its target or past the view's middle and dives on; the leader (variant 1), which
	 * first calls as it comes into the view, turns about short of the view's right and dives back. Gone once its dive
	 * is done or it is below the view.
	 */
	class FFlownValkyrie final : public FValkyrie
	{
	public:
		PSYPHERCORE_API FFlownValkyrie(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant);

		static constexpr int32 Type = 105;

	protected:
		void Request(uint16 Action) override;
		void ClassSetUp() override;
		void ClassFrameFlags() override;
		void AfterStep() override;
		bool ChooseAttacking() override;
		bool MayChooseAfter(uint16 Action) const override;
		void ClassAction(uint16 Action) override;
		bool CounterStep(uint32 Level) override;
		int32 IdleChoiceFrames(uint16 Ended) const override;

	private:
		/** Its course: the leader waiting to come into the view, its run back and pass, its swoop, done. */
		enum class ECourse : uint8 { Waiting, RunBack, Swoop, Done };

		/** The swoop's approach at a level: gaining speed ahead until near enough, then braking (the plain form) or
		 * turning about (the leader). True once braked or turned. */
		bool Approach(uint32 Level);

		ECourse Course = ECourse::Waiting;
	};
}
