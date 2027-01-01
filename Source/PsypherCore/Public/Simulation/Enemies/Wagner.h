#pragma once

#include "Simulation/Effects/StageEffects.h"
#include "Simulation/Enemies/RefinedEnemy.h"

namespace Psypher
{
	/** Wagner's actions above the common ones, by the game's own numbers. */
	namespace WagnerAction
	{
		/** Its take-off (on the ground) or landing (aloft); its short step toward or back from its point. */
		constexpr uint16 TakeOff = 100, ShortStep = 101;
		/** Its bite, its upper, and its combo of a bite, an upper and a swing. */
		constexpr uint16 Bite = 102, Upper = 103, Combo = 104;
		/** Its dive at the ground and the skim along it. */
		constexpr uint16 DivingTackle = 105;
		/** Its fire breath, its rain of fire, its tornado. */
		constexpr uint16 FireBreath = 106, FireRain = 107, Tornado = 108;
		/** Its tackle about a looping stage, its fireballs, its row of tornadoes. */
		constexpr uint16 CirclingTackle = 109, Fireballs = 110, TornadoRow = 111;
	}

	/** The shots Wagner looses, by the game's own numbers. */
	namespace WagnerShot
	{
		/** A flame of its breath; a drop of its fire rain; a tornado; a fireball, and the blaze it leaves as it lands. */
		constexpr int32 Flame = 0x21D, FireRain = 0x21E, Tornado = 0x21F, Fireball = 0x220, Blaze = 0x221;
	}

	/**
	 * Wagner (type 35), the fire dragon: on the ground it bites, swings, steps in and out and breathes fire as it
	 * comes on; aloft it bites, rains fire and throws fireballs, dives at the ground and skims along it, and on a looping
	 * stage tackles right about it. Its breath and its fire call up fire elementals; its tornadoes send them out.
	 */
	class FWagner final : public FRefinedEnemy
	{
	public:
		PSYPHERCORE_API FWagner(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant = 0);

		static constexpr std::string_view BodyFile = "Character/REHD_Wagner.mbs";
		static constexpr int32 Type = 35;

		/** Aloft it floats; on the ground it stands. */
		bool Floats() const override { return bAloft; }
		/** Aloft it never bobs. */
		bool Hovers() const override { return false; }

	protected:
		int32 MapAnimation(int32 Request) override;
		bool ChooseAttacking() override;
		int32 IdleChoiceFrames(uint16 Ended) const override;
		bool MayChooseAfter(uint16 Action) const override;
		void ClassBeforeStep() override;
		void ActionChanging(uint16 Next) override;
		void ClassAction(uint16 Action) override;
		void DressShot(int32 Kind, FShotLook& Look) override;
		std::array<float, 4> Ranges() const override;
		FMoveSpeeds WalkSpeeds() const override;

	private:
		/** Its choice aloft and on the ground by its target's measure: an action, a walk (8), a turn (20) or none
		 * (-1). */
		int32 ChooseAloft(const FTargetMeasure& Of);
		int32 ChooseOnGround(const FTargetMeasure& Of);
		/** Whether its row of tornadoes is due: on the harder difficulties, by the stage manager's mode and round. */
		bool RowDue() const;
		/** The frames between the larger elementals its row's tornadoes make outright, by the difficulty, the stage
		 * manager's mode and round (none: never). */
		int32 RowSecondEvery() const;

		/** Its landing and its take-off, at a level of its action; true once done. */
		bool LandSteps(uint32 Level);
		bool TakeOffSteps(uint32 Level);
		/** Its short step toward or back from its point (the action's whole); true once done. */
		bool ShortStepSteps(uint32 Level);
		/** Its combo (the action's whole). */
		void ComboAction();
		/** Its dive at the ground, the skim along it and its rise or stop, at a level of its action; true once done. */
		bool DiveSteps(uint32 Level);
		/** Its skim along the ground begins (in the dive or the tackle about the stage): on the ground, its trail of dust
		 * raised and attached. */
		void BeginSkim();
		/** Its fire breath at a level of its action; true once done. */
		bool BreathSteps(uint32 Level);
		/** Its fire rain (the action's whole). */
		void FireRainAction();
		/** Its tornado, or its row of them, at a level of its action; true once done. */
		bool TornadoSteps(uint32 Level, bool bRow);
		/** Its tackle about the stage at a level of its action; true once done. */
		bool CirclingSteps(uint32 Level);
		/** Its fireballs (the action's whole). */
		void FireballsAction();
		/** The fire its mouth spits as it rains fire or throws fireballs, at a place. */
		void MouthFire(std::array<float, 2> Place);

		bool bAloft = false;
		/** Its trail of dust as it skims the ground. */
		FStageEffectLink Trail;
		/** Frames since its last row of tornadoes (counted outside the row itself). */
		int32 RowWait = 0;
	};
}
