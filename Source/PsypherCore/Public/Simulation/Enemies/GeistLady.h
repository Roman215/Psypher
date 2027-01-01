#pragma once

#include "Simulation/Enemies/ShieldedEnemy.h"

namespace Psypher
{
	/** The geist lady's actions above the common ones, by the game's own numbers. */
	namespace GeistLadyAction
	{
		constexpr uint16 WarpOut = 100, WarpIn = 101, Slash = 102, SoulBullet = 103, HeartShot = 104;
		/** The scripted modes her choices hand on: her first list (shielded, three soul bullets) and her second (bare,
		 * to her short range and a slash). */
		constexpr uint16 FirstList = 140, SecondList = 141;
	}

	/** The shots a geist lady looses, by the game's own numbers. */
	namespace GeistLadyShot
	{
		/** The soul bullet she looses, homing on her target, and what it becomes when it is turned back on her; the heart
		 * she looses at her target, homing on it. */
		constexpr int32 SoulBullet = 0xD4, TurnedSoulBullet = 0xD5, Heart = 0xD6;
	}

	/**
	 * The geist lady (type 69): a floater behind a shield. Shielded, by the gap to her target she lowers the shield,
	 * fades out and back in beside or behind it, looses a homing heart or three soul bullets one after another, closes
	 * in or turns about; unshielded, she slashes at a target close ahead (then not again for a while), keeps to her
	 * middle or long range, closes in to slash, or raises her shield again. Near her target while idling or walking
	 * she stops to choose again. A draw picks among each place's choices, each weighed (some taken out again, their
	 * weight shared among the rest). Knocked down, she raises a burst of her own; getting up, she rises to where her
	 * pose leaves her.
	 */
	class FGeistLady : public FShieldedEnemy
	{
	public:
		PSYPHERCORE_API FGeistLady(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant = 0);

		/** The game's file of her body's animations, which the geist's share. */
		static constexpr std::string_view BodyFile = "Character/REHD_Geist.mbs";
		static constexpr int32 Type = 69;

	protected:
		int32 MapAnimation(int32 Request) override;
		bool ChooseAttacking() override;
		void ClassAction(uint16 Action) override;
		void ClassBeforeStep() override;
		void ActionChanging(uint16 Next) override;
		void DressShot(int32 Kind, FShotLook& Look) override;
		bool GetUpStep(uint32 Level) override;
		void Idle() override;
		std::array<float, 4> Ranges() const override;
		FMoveSpeeds WalkSpeeds() const override;
		int32 IdleChoiceFrames(uint16 Ended) const override;
		bool Floats() const override { return true; }
		bool Hovers() const override { return false; }
		void ScriptedList(int32 Index) override;
		bool DeathSequence(uint32 Level) override;

	private:
		/** Her choice behind her shield and without it, by the measure: a draw; -1 for none. */
		int32 ChooseShielded(const FTargetMeasure& Of);
		int32 ChooseUnshielded(const FTargetMeasure& Of);
		/** Her fading out (100): her pose played, then out of sight for some frames; then her warp in. */
		void WarpOut();
		/** Her fading in (101): set behind or beside her target, a draw above the floor there, facing it; her pose. */
		void WarpIn();
		/** Her slash (102): drawn toward her target's centre as she strikes; true once played. */
		bool Slash();
		/** Her heart (104): wound up; a flash at her hand's box as it rises, the heart loosed as her pose raises it. */
		void HeartShot();
		/** Her soul bullet (103): loosed as she begins, then drawn back away from her target; over after 60 frames. */
		void SoulBullet();
		/** A body's place, across the nearer way round from the view. */
		std::array<float, 2> PlaceNearerTheView(const FRefinedObject& Of) const;
		/** A soul bullet's look: four draws of the common effects' two looks of each stage. */
		void DressSoulBullet(FShotLook& Look);

		/** Frames before she may slash again, and before closeness to her target stops her idle or walk again (-1: it
		 * has not yet). */
		int32 SlashRest = 0, NearRest = -1;
	};
}
