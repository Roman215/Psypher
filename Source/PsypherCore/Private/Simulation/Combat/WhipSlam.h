#pragma once

#include "Simulation/Combat/AttachedEffects.h"

namespace Psypher
{
	/**
	 * The swing whip's slam still to come: on a body Velvet let go of in the air, it waits for the body to come to
	 * the ground, where her slam (a ground shot of hers, of the kind it was given) rises under it and a mark of hers on
	 * it bursts. It ends with its time, or with either of them gone.
	 */
	class FWhipSlamWatch final : public FAttachedEffect
	{
	public:
		explicit FWhipSlamWatch(FRefinedObject& Owner) : FAttachedEffect(Owner, EffectKind::WhipSlam) {}

		/** Whose slam it is, and the shot's kind. */
		void Watch(FRefinedObject& Thrower, int32 Kind)
		{
			ThrowerObject = &Thrower;
			ShotKind = Kind;
		}
		void Forget(const FRefinedObject& Gone) override;

	protected:
		void Step() override;

	private:
		FRefinedObject* ThrowerObject = nullptr;
		int32 ShotKind = 0x67;
	};
}
