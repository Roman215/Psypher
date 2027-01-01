#pragma once

#include "Simulation/Enemies/RefinedEnemy.h"

namespace Psypher
{
	/** The griffon's actions above the common ones, by the game's own numbers. */
	namespace GriffonAction
	{
		constexpr uint16 TakeOff = 100, Land = 101, Scratch = 102, Pick = 103, BackKick = 104, Dive = 105, SkyDive = 106;
		constexpr uint16 FeatherSlash = 107, Tornado = 108, RisingStrike = 109, Kick = 110, Combination = 111, Cast = 113;
		/** The common touchdown, which it takes as its landing. */
		constexpr uint16 Touchdown = 21;
	}

	/** The shots a griffon looses, by the game's own numbers. */
	namespace GriffonShot
	{
		/** The gust of its rising strike, its feathers (a feather struck back is the other kind), its back kick's
		 * snowballs, its tornado, its ice bolts and its thunder. */
		constexpr int32 Gust = 0xDE, Feather = 0xDF, ReturnedFeather = 0xE0, Snowball = 0xE1, Tornado = 0xE2;
		constexpr int32 IceBolt = 0xE3, Thunder = 0xE4;
	}

	/**
	 * The griffon (type 75): on the ground for a while, then in the air for a while, by its own clock. On the ground it
	 * scratches, picks, combines its blows, dives at its target, hops, kicks back snowballs at a body behind it, casts ice
	 * bolts or thunder, or rises into the air striking; in the air it slashes feathers at its target, raises a tornado,
	 * dives from the sky when its time aloft is up, or comes down. A draw picks among the choices its place allows.
	 */
	class FGriffon : public FRefinedEnemy
	{
	public:
		PSYPHERCORE_API FGriffon(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant = 0);

		/** The game's file of its body's animations. */
		static constexpr std::string_view BodyFile = "Character/REHD_Griffon.mbs";
		static constexpr int32 Type = 75;

		/** In the air it floats. */
		bool Floats() const override { return bFlying; }

	protected:
		int32 MapAnimation(int32 Request) override;
		bool ChooseAttacking() override;
		void ClassAction(uint16 Action) override;
		void ClassBeforeStep() override;
		void ActionChanging(uint16 Next) override;
		void DressShot(int32 Kind, FShotLook& Look) override;
		bool CastSpell(uint32 Level, int32 Spell) override;
		std::array<float, 4> Ranges() const override;
		int32 IdleChoiceFrames(uint16 Ended) const override;
		FMoveSpeeds WalkSpeeds() const override;
		FMoveSpeeds RunSpeeds() const override;
		std::array<float, 2> HopSpeed() const override { return StepSpeed(); }
		std::array<float, 2> HopBackSpeed() const override { return StepSpeed(); }
		bool Hovers() const override { return false; }

	private:
		/** Its choice on the ground or in the air by the measure; -1 for none. */
		int32 ChooseOnGround(const FTargetMeasure& Of);
		int32 ChooseInAir(const FTargetMeasure& Of);
		/** Its hops' speeds, across and up. */
		std::array<float, 2> StepSpeed() const;

		/** Its time on the ground and its time aloft, each its parameter's seconds. */
		int32 GroundTime() const;
		int32 AirTime() const;
		/** Takes to the air (its clock set to its time aloft, its tornado's wait to its interval, unless already aloft). */
		void Rise();
		/** Comes down to the ground (its clock set to its time on the ground, when it was aloft). */
		void Settle();

		/** Its take-off at a level: its rising pose, then up faster and faster until its height above the floor; true
		 * there (or after 120 frames). */
		bool TakeOffStep(uint32 Level);
		/** Its landing at a level: down until near the floor, its landing pose played; true once played. */
		bool LandingStep(uint32 Level);
		/** Its scratch: its ready pose, one of its two scratches (a draw), its recovery; true once played. */
		bool ScratchStep(uint32 Level);
		/** Its back kick: its ready pose, the kick held a while, its recovery; true once played. */
		bool BackKickStep(uint32 Level);
		/** The kick's snowballs as its foot is newly posed: thrown up behind it, each turned by a draw. */
		void KickSnowballs();
		/** Its dive at a pace onto its point; true once played. */
		bool DiveStep(float Pace, uint32 Level);
		/** Its dive from the sky (its sparkles meanwhile), striking as it comes down and as it lands; true once played. */
		bool SkyDiveStep(uint32 Level, int32 FallingAttack, int32 LandingAttack);
		/** Its feather slash: feathers loosed from its hand as it is newly posed; true once played. */
		bool FeatherSlashStep(uint32 Level);
		/** Its tornado: its wind-up, its gathering for some frames, the tornado loosed ahead, its end; true once played. */
		bool TornadoStep(uint32 Level, uint32 GatherFrames);
		/** Its rising strike: its crouch (unless it goes straight on from a blow), then up with a gust; true once played. */
		bool RisingStrikeStep(uint32 Level, bool bStraightOn);
		/** Its kick: its wind-up, the kick down at 45 degrees until it lands, its landing; true once played. */
		bool KickStep(uint32 Level);
		/** Its combination (111): two scratches, then a pick (on the ground's clock) or its rising strike. */
		void CombinationAction();
		/** Its ice bolts: a glow over its head, then a bolt every few frames thrown down ahead by a draw. */
		bool IceBolts(uint32 Level);
		/** Its thunder: a row of strikes along the ground either way from it, each further and later. */
		bool Thunder(uint32 Level);

		/** It is aloft. */
		bool bFlying = false;
		/** Frames left of its time on the ground or aloft; of its spell's wait; of its tornado's wait. */
		int32 StateFrames = 0, SpellFrames = 0, TornadoFrames = 0;
		/** The spell its cast takes: 0 its ice bolts, 1 its thunder. */
		int32 Spell = 0;
		/** Where its dive goes: its target's centre as it chose. */
		std::array<float, 2> DivePoint{};
	};
}
