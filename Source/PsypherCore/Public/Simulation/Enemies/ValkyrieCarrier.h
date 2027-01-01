#pragma once

#include "Simulation/Enemies/Valkyrie.h"

namespace Psypher
{
	class FBrigand;

	/** A carrier's actions above the common ones, by the game's own numbers. */
	namespace ValkyrieCarrierAction
	{
		/** Its hand-over; taking up arms as a valkyrie; its glide toward its point. */
		constexpr uint16 HandOver = 100, TakeUpArms = 101, Glide = 102;
	}

	/** The shot a pot's carrier drops as it is felled, by the game's own number. */
	namespace ValkyrieCarrierShot
	{
		constexpr int32 Pot = 0x1EB;
	}

	/**
	 * The brigand's valkyries (type 90): one brings it a pot of liqueur (variant 2), others a shield each (variant 3).
	 * Each makes for its hand-over point by the brigand, gliding or walking, waits until the brigand stands ready for
	 * it, hands over and then takes up arms as a valkyrie (the pot's carrier as the leader) at its share of its hit
	 * points. Without a brigand that wants what it brings it takes up arms at once; felled on the way, it drops its
	 * pot, or its shield falls.
	 */
	class FValkyrieCarrier final : public FValkyrie
	{
	public:
		PSYPHERCORE_API FValkyrieCarrier(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant);

		/** The game's file of its body's animations. */
		static constexpr std::string_view BodyFile = "character/REHD_ValkyieAnother.mbs";
		static constexpr int32 PotVariant = 2, ShieldVariant = 3;

		/** Sent by a brigand, a shield's carrier with the shield's place on the brigand's body. */
		void Serve(FBrigand& By, int32 ShieldIndex);
		PSYPHERCORE_API void Forget(const FRefinedObject& Gone) override;

	protected:
		void Request(uint16 Action) override;
		int32 MapAnimation(int32 Request) override;
		bool ChooseAttacking() override;
		void ClassAction(uint16 Action) override;
		void ClassBeforeStep() override;
		void DressShot(int32 Kind, FShotLook& Look) override;
		std::array<float, 4> Ranges() const override;
		int32 IdleChoiceFrames(uint16 Ended) const override;
		FMoveSpeeds WalkSpeeds() const override;

	private:
		bool BringsPot() const { return Variant == PotVariant; }
		bool BringsShield() const { return Variant == ShieldVariant; }
		/** Its hand-over point the nearer way round (none without its brigand). */
		std::array<float, 2> HandOverPoint() const;
		/** Where it heads as it closes on the hand-over: a step short of the point on its own side (the pot's behind
		 * the brigand), the step measured along the floor. */
		std::array<float, 2> Approach(std::array<float, 2> Over) const;
		/** Its hand-over (100): the pot's carrier closes on the brigand, turning as it must, and hands the pot over
		 * once it waits for it; the shield's hands its shield over. True once done. */
		bool CarryPot(uint32 Level);
		bool CarryShield(uint32 Level);
		/** Taking up arms (101): a valkyrie made in its place at its share of its hit points; it goes. */
		void TakeUpArmsAction();
		/** Its glide (102) toward its point, then its landing. */
		void GlideAction();

		/** The brigand it serves, and the valkyrie it became. */
		FBrigand* Brigand = nullptr;
		FRefinedEnemy* Armed = nullptr;
		/** It has handed over what it brought (or its fall has dropped it). */
		bool bDelivered = false;
		/** The shield it brings: its place on the brigand's body. */
		int32 Shield = 0;
	};
}
