#pragma once

#include "Simulation/Enemies/RefinedEnemy.h"

namespace Psypher
{
	/** The berserker's actions above the common ones, by the game's own numbers. */
	namespace BerserkerAction
	{
		/** A guarded move to its point; a slash; a leaping slash at its point; a tackle through its point; a slide; a
		 * shield bash. */
		constexpr uint16 GuardedMove = 100, Slash = 101, LeapSlash = 102, Tackle = 103, Slide = 104, ShieldBash = 105;
		/** Its axe throws: a fan of bouncing axes, the same in the air, one axe straight (raising waves along the ground),
		 * one arched at its point, a fan leaping back; its drumming. */
		constexpr uint16 Throw = 106, AirThrow = 107, StraightThrow = 108, ArchedThrow = 109, LeapingThrow = 110,
			Drumming = 111;
		/** Its drumming, then a roll down onto the deck it came in over (the battleship's). */
		constexpr uint16 RollIn = 112;
	}

	/** The shots a berserker looses, by the game's own numbers. */
	namespace BerserkerShot
	{
		/** Its leaping slash's wave; its bouncing axes thrown and thrown in the air; its straight axe and the waves it
		 * raises; its arched axe and the blast where it lands; its drumming's blast. */
		constexpr int32 SlashWave = 0x23, Axe = 0x24, AirAxe = 0x25, StraightAxe = 0x26, LandWave = 0x27, ArchedAxe = 0x28,
			ArchedBlast = 0x29, DrumBlast = 0x2A;
	}

	/**
	 * The berserker (type 49), a middle boss: an axeman behind a shield. Close in it slashes, bashes with its shield,
	 * slides or hops back; further off it throws fans of bouncing axes (on the ground, in the air, leaping back), an
	 * axe straight that raises waves along the ground or one arched onto its target, leaps at it slashing or tackles
	 * through it, and guards. Its scripted mode drums, calling two pairs of valkyries and two dwarves in from the view's
	 * edges, and takes up items.
	 */
	class FBerserker final : public FRefinedEnemy
	{
	public:
		PSYPHERCORE_API FBerserker(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant = 0);

		static constexpr std::string_view BodyFile = "character/REHD_Berserker.mbs";
		static constexpr int32 Type = 49;

	protected:
		int32 MapAnimation(int32 Request) override;
		bool ChooseAttacking() override;
		bool MayChooseAfter(uint16 Action) const override;
		int32 IdleChoiceFrames(uint16 Ended) const override;
		void ClassBeforeStep() override;
		void ClassAction(uint16 Action) override;
		/** Its counter: its shield bash, without its wind-up's hold. */
		bool CounterStep(uint32 Level) override;
		void DressShot(int32 Kind, FShotLook& Look) override;
		std::array<float, 4> Ranges() const override;
		std::array<float, 2> HopBackSpeed() const override;
		void ChooseScriptedMode() override;
		void ScriptedList(int32 Index) override;

	private:
		/** Its choice by the measure: an action, 8 a walk, 9 a jump, -1 none. */
		int32 Choose(const FTargetMeasure& Of);
		/** The same aboard the battleship that called it, where it only closes in. */
		int32 ChooseAboard(const FTargetMeasure& Of);
		/** Its drumming, then its roll down onto the deck (112). */
		void RollInSteps();
		/** Its tackle (103): the charge at its point, then its end played. True once done. */
		bool TackleSteps(uint32 Level);
		/** As its pose first carries its kind-3 box: a shot of a kind from the box along a way. */
		void ShotAtBox(int32 Kind, std::array<float, 2> Way);
		/** The same as a fan: the shot along the way, then pairs turned either way by steps of the most angle over the
		 * count, each pair's start speed drawn between its own and its top. */
		void FanAtBox(int32 Kind, std::array<float, 2> Way, float MostDegrees, int32 Count);
		/** Its fellows called in after its drumming: valkyries dropped in from above, a dwarf walking in, on a drawn side
		 * and then the left. */
		void SummonFellows();

		/** Frames before it may drum again (counted down each step). */
		int32 DrumWait = 0;
	};
}
