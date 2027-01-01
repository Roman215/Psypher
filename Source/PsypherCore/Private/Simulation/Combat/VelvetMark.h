#pragma once

#include "Simulation/Combat/AttachedEffects.h"

namespace Psypher
{
	/**
	 * Velvet's mark on an enemy (her blessing's): a timed effect, kept linked to her. When the marked body lands from a
	 * down she struck, her chain bursts up under it, once each time it is struck down.
	 */
	class FVelvetMark final : public FAttachedEffect
	{
	public:
		explicit FVelvetMark(FRefinedObject& Owner) : FAttachedEffect(Owner, EffectKind::VelvetMark) {}

		/** The body that marked it (its chain is drawn to her). */
		void MarkedBy(FRefinedObject& Marker) { MarkerObject = &Marker; }
		/** Its body lands from a down a striker struck (the striker's own, or its shot's owner): when that is its
		 * marker, her burst rises under it, unless it has already risen this down. */
		void Burst(const FRefinedObject* Striker);
		void Forget(const FRefinedObject& Gone) override;

	protected:
		/** Its time counted down; out of its struck and down actions its burst may rise again. */
		void Step() override;

	private:
		/** The sign of it raised over its body, when there is none, from her own animations. */
		void ShowSign();

		FRefinedObject* MarkerObject = nullptr;
		bool bBurst = false;
	};
}
