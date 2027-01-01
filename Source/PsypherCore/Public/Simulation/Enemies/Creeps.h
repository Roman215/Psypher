#pragma once

#include "Simulation/Enemies/RefinedEnemy.h"

namespace Psypher
{
	/** The creeps' actions above the common ones, by the game's own numbers. */
	namespace CreepsAction
	{
		/** Its dive under the ground; its rising beside its target. */
		constexpr uint16 Dive = 100, Rise = 101;
		/** Its lashes: ahead low and high, behind low and high, and straight up. */
		constexpr uint16 FrontLow = 102, FrontHigh = 103, BackLow = 104, BackHigh = 105, Overhead = 106;
	}

	/**
	 * The creeps (type 70, variants 0 and 1, which differ only in colour): a plant rooted in the ground in one of three
	 * looks its making draws. It never walks nor turns: near its target it lashes ahead or behind, low or high by its
	 * target's height, or straight up at one above it; further off it may dive under the ground and rise beside its
	 * target.
	 */
	class FCreeps : public FRefinedEnemy
	{
	public:
		PSYPHERCORE_API FCreeps(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant = 0);

		/** The game's file of its body's animations. */
		static constexpr std::string_view BodyFile = "Character/REHD_Creeps.mbs";
		static constexpr int32 Type = 70;

	protected:
		int32 MapAnimation(int32 Request) override;
		bool ChooseAttacking() override;
		bool MayChooseAfter(uint16 Action) const override;
		void ClassAction(uint16 Action) override;
		bool ReadiedStep(uint32 Level) override;
		std::array<float, 4> Ranges() const override;
		int32 IdleChoiceFrames(uint16 Ended) const override;
		const std::array<float, 4>* Zone(int32 Index) const override;

	private:
		/** Its choice by the measure. */
		int32 Choose(const FTargetMeasure& Of);
		/** Its rising beside its engaged target (a draw of a distance and of a side), else where it sank. */
		bool PlayRise();
		/** A lash at a level of its action: its wind-up until it loops or strikes, some frames held, its strike with
		 * its attack until it strikes, its end, its recovery. True once played. */
		bool PlayLash(uint32 Level, int32 Strike, int32 Recovery, int32 Frames, int32 Attack);

		/** Its look, of three: a draw its making took. */
		int32 Look = 0;
	};
}
