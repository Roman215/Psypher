#pragma once

#include "Simulation/Enemies/RefinedEnemy.h"

#include <memory>
#include <vector>

namespace Psypher
{
	class FStageEffect;

	/** The steel armour's actions above the common ones, by the game's own numbers. */
	namespace SteelArmorAction
	{
		/** A step on its guard (which comes straight to the guard); its thrust; its swing; its upward swing; its stamp;
		 * its shield bash. */
		constexpr uint16 GuardMove = 100, Thrust = 101, Swing = 102, UpperSwing = 103, Stamp = 104, ShieldBash = 105;
		/** Its run of thrusts; its rushing thrusts ending in a sonic swing; its thrust loosing a wave; its sonic swing;
		 * its upward swing loosing a wave; its stamp loosing a shock along the ground. */
		constexpr uint16 ThrustCombo = 106, ThrustRush = 107, ThrustWave = 108, SonicSwing = 109, UpperSwingWave = 110;
		constexpr uint16 PowerStamp = 111;
	}

	/** The shots a steel armour looses, by the game's own numbers. */
	namespace SteelArmorShot
	{
		/** The wave its thrust looses ahead; the wave its upward swing looses; the shock its stamp sends along the
		 * ground. */
		constexpr int32 ThrustWave = 0x1DE, UpperSwingWave = 0x1DF, PowerStamp = 0x1E0;
	}

	/**
	 * The steel armour (type 78, variants 0-2): a knight in armour that keeps its guard and closes in with thrusts,
	 * swings, stamps and a shield bash, by the gap to its target and the height between them; the second (variant 1)
	 * quicker and with more of them, the third (variant 2, the slowest) with its runs of thrusts and the waves and shocks
	 * they loose. On a looping stage the third comes with four of the others about it, and once they are all felled it
	 * fights on alone, wreathed in light, barely idling and with rushing thrusts and sonic swings besides.
	 */
	class FSteelArmor : public FRefinedEnemy
	{
	public:
		PSYPHERCORE_API FSteelArmor(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant = 0);

		/** The game's file of its body's animations. */
		static constexpr std::string_view BodyFile = "Character/REHD_Steelarmor.mbs";
		static constexpr int32 Type = 78;

		/** The third, its four about it all felled, fights on alone. */
		bool FightsAlone() const { return bAlone; }

		PSYPHERCORE_API void Forget(const FRefinedObject& Gone) override;

	protected:
		int32 MapAnimation(int32 Request) override;
		uint16 HiddenParts() const override;
		void ClassSetUp() override;
		bool ChooseAttacking() override;
		void ClassAction(uint16 Action) override;
		/**
		 * Its counter: a target it does not face, its swing; facing one, variants 1 and 2 draw among its thrust, swing,
		 * stamp and shield bash, the others thrust; no target, its thrust.
		 */
		bool CounterStep(uint32 Level) override;
		void DressShot(int32 Kind, FShotLook& Look) override;
		std::array<float, 4> Ranges() const override;
		FMoveSpeeds WalkSpeeds() const override;
		FMoveSpeeds RunSpeeds() const override;
		float RunFrom() const override;
		int32 IdleChoiceFrames(uint16 Ended) const override;
		bool MayChooseAfter(uint16 Action) const override;
		std::array<float, 2> DashSpeed() const override;
		std::array<float, 2> DashSlowing() const override;
		void Felled() override;
		void RunOwnTasks() override;

	private:
		/** The choice by the measure, by its variant (the third, alone, its own). */
		int32 Choose(const FTargetMeasure& Of);
		int32 ChooseFirst(const FTargetMeasure& Of);
		int32 ChooseSecond(const FTargetMeasure& Of);
		int32 ChooseThird(const FTargetMeasure& Of);
		int32 ChooseAlone(const FTargetMeasure& Of);
		/** Its variant's value of a parameter given for each of the three. */
		float ByVariant(std::size_t First) const;

		/**
		 * Its readying at a level of its action: weightless, its readying pose played out, then its held pose until it
		 * has held some frames and the pose's strike event is raised. True once ready.
		 */
		bool Ready(uint32 Level, int32 Frames);
		/** Thrusts at a level of its action, each a pose of three in turn and each attack of two in turn, until the
		 * count has been played out. True once played. */
		bool Thrusts(uint32 Level, int32 Count, int32 FirstAttack, int32 SecondAttack);
		/** Its run of thrusts (106): readied, quickened thrusts, then their end. True once done. */
		bool PlayThrustCombo();
		/** Its rushing thrusts (107): readied, quickened thrusts as it pushes on, after-images behind it, then a sonic
		 * swing without its readying. True once done. */
		bool PlayThrustRush();
		/** Its sonic swing at a level of its action (readied unless asked not to): sent ahead, the swing as it slows,
		 * after-images behind it, then its end. True once done. */
		bool PlaySonicSwing(uint32 Level, bool bUnready);
		/** Its thrust loosing a wave (108), kicked back as it strikes. True once done. */
		bool PlayThrustWave();
		/** Its upward swing loosing a wave (110). True once done. */
		bool PlayUpperSwingWave();
		/** Its stamp sending a shock along the ground (111), a charge about it as it holds. True once done. */
		bool PlayPowerStamp();
		/** The after-image it leaves as it rushes and swings. */
		void LeaveAfterImage(std::size_t Every, std::size_t Frames, std::size_t Fade);

		/** The third's four, while each is about with hit points left; whether it came with them. */
		std::vector<const FRefinedObject*> Companions;
		bool bLeads = false;
		/** The third alone, and the light about it. */
		bool bAlone = false;
		std::weak_ptr<FStageEffect> Light;
	};
}
