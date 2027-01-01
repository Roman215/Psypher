#pragma once

#include "Simulation/Enemies/RefinedEnemy.h"

namespace Psypher
{
	/** The grizzly's actions above the common ones, by the game's own numbers. */
	namespace GrizzlyAction
	{
		constexpr uint16 Scratch = 100, SecondScratch = 101, Combination = 102, JumpScratch = 103, DashScratch = 104;
		constexpr uint16 Roll = 105, RollingCharge = 106, Throw = 107, Lick = 108;
	}

	/** The shots a grizzly looses, by the game's own numbers. */
	namespace GrizzlyShot
	{
		/** The waves the wave-raising grizzly's scratches send along the ground; the honey pot it throws. */
		constexpr int32 Wave = 0xAC, OtherWave = 0xAD, HoneyPot = 0xE5;
	}

	/**
	 * The grizzly (type 74): by the gap to its target and the height between them it idles, walks, guards, scratches,
	 * combines its scratches, leaps or dashes at its target scratching, rolls at it, charges it rolling (a guard turns the
	 * charge back), or throws a honey pot; a body the honey binds it goes to and licks. Its second variant's scratches
	 * raise waves along the ground. A draw picks among the choices its place allows, each weighed.
	 */
	class FGrizzly : public FRefinedEnemy
	{
	public:
		PSYPHERCORE_API FGrizzly(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant = 0);

		/** The game's file of its body's animations. */
		static constexpr std::string_view BodyFile = "Character/REHD_Grizzly.mbs";
		static constexpr int32 Type = 74;
		/** The grizzly whose scratches raise waves. */
		static constexpr int32 WaveRaising = 1;

		PSYPHERCORE_API void Forget(const FRefinedObject& Gone) override;

	protected:
		int32 MapAnimation(int32 Request) override;
		bool ChooseAttacking() override;
		void ClassAction(uint16 Action) override;
		/** Its counter: its upper. */
		bool CounterStep(uint32 Level) override;
		int32 CounterAttack() const override { return 0x232; }
		void DressShot(int32 Kind, FShotLook& Look) override;
		std::array<float, 4> Ranges() const override;
		int32 ChoosePart(int32 StageLevel) const override;
		bool GuardsHeldBack() const override;
		bool MayChooseAfter(uint16 Action) const override;

	private:
		/** The choice by the measure: the choices its place allows, each weighed, and a draw; -1 for none. */
		int32 Choose(const FTargetMeasure& Of);
		/** A body under the honey's bind it may go to (the nearest of the hostile ones about), or none. */
		FRefinedObject* FindBound() const;
		/** The body it is set on: the bound one it went to, else its target. */
		FRefinedObject* Engaged() const { return Prey != nullptr ? Prey : Target; }

		/** Its ready pose before a combination or a dash (the nth, of three at most), played; true once played. */
		bool Ready(uint32 Level, uint32 Nth);
		/** Its scratches (the first, second or third) at a rate, with or without their recovery; the wave-raising one
		 * looses a wave from its hand as each strikes. True once played. */
		bool Scratch(int32 Which, float Rate, uint32 Level, bool bNoRecovery);
		bool Upper(uint32 Level);
		/** Its combination (102): its ready pose, three quickened scratches leaving after-images, its upward blow. */
		bool Combination();
		/** Its jumping scratch: a leap onto a point in whole frames (30 at least), scratching as it comes down. */
		bool JumpScratch(float Pace, uint32 Level, std::array<float, 2> Point);
		/** Its dashing scratch: set off, run at its point until near, a slide, the lunge, its end slowed, its finish. */
		bool DashScratch(float Pace, uint32 Level, std::array<float, 2> Point);
		/** Its roll at its point: the charge, slowed over the length of its rolling pose, turned about at its end. */
		bool Roll(float Pace, uint32 Level, std::array<float, 2> Point);
		/** Its rolling charge: curled, charged for some frames, sent at its target (or its point) at a speed, landing
		 * and its end. True once played. */
		bool RollingCharge(float Speed, uint32 Level, std::array<float, 2> Point, uint32 ChargeFrames);
		/** Its throw (107): the throw's pose, the honey pot loosed from its hand onto its point (its target's centre
		 * when that stands between its middle and long ranges ahead). */
		void ThrowAction();
		/** Its licking (108): to the bound body, then its licking held beside it; the bind gone, it tumbles. */
		void Lick();

		/** The bound body it went to (none: its target). */
		FRefinedObject* Prey = nullptr;
	};
}
