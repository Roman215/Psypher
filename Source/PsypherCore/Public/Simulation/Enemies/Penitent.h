#pragma once

#include "Simulation/Enemies/RefinedEnemy.h"

namespace Psypher
{
	/** The penitent's action above the common ones, by the game's own number. */
	namespace PenitentAction
	{
		constexpr uint16 Wander = 100;
	}

	/**
	 * The penitent (types 86 and 87): a soul out of play, pushed by no one and out of the enemies' sight, that no strike
	 * reaches. The wandering one (86's second variant) walks to and fro for ever, turning at a wall or where its floor
	 * runs out; the others idle.
	 */
	class FPenitent : public FRefinedEnemy
	{
	public:
		PSYPHERCORE_API FPenitent(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Type, int32 Variant);

		/** The game's file of its body's animations. */
		static constexpr std::string_view BodyFile = "Character/REHD_Penitente.mbs";
		static constexpr int32 Type = 86, OtherType = 87;
		/** The one that wanders. */
		static constexpr int32 Wandering = 1;

	protected:
		int32 MapAnimation(int32 Request) override;
		void EndAction(int32 Reason) override;
		bool ChooseAttacking() override { return false; }
		void ClassAction(uint16 Action) override;
		void AfterStep() override;

	private:
		/** Its wander (100): its setting off played, then its walk at its pace until a wall or its floor's end ahead,
		 * where it turns about and sets off again. */
		void WanderAction();
	};
}
