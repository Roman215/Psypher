#pragma once

#include "Simulation/Effects/StageEffects.h"

namespace Psypher
{
	class FRefinedPlayer;
	struct FRefinedParameters;

	/**
	 * The player's critical as it lands: a faint bright copy of her body over her, drawn larger than she is and shrinking
	 * to her own size, then another a few frames later, so many in all. It moves as she does until her pose reaches the
	 * strike, where it stands.
	 */
	class FCriticalFlash final : public FStageEffect
	{
	public:
		FCriticalFlash(FStageEffects& Manager, int32 Kind, uint16 Serial, FRefinedPlayer& Player,
			const FRefinedParameters& Parameters, int32 More);

		/** One over a player, with so many more to come after it. */
		static void Raise(FStageEffects& Manager, FRefinedPlayer& Player, const FRefinedParameters& Parameters, int32 More);

		void Forget(const FRefinedObject& Gone) override;

	protected:
		void ClassStep(uint16) override;

	private:
		FRefinedPlayer* Player;
		const FRefinedParameters& Parameters;
		const int32 More;
		/** Her height, about whose middle it shrinks. */
		float Height = 0.0f;
		bool bStands = false;
	};
}
