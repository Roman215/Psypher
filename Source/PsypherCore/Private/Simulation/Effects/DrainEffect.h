#pragma once

#include "Simulation/Effects/StageEffects.h"

namespace Psypher
{
	struct FRefinedParameters;

	/**
	 * A drain (the effects of kinds 5-7): it sets off away from the one it drains for, homes on that one's centre ever
	 * more sharply and, there, stops, takes its last look and hands over what it brings; it ends as that look plays out
	 * (at once without one). One held on a body homes where it stands, and comes only to a receiver close by.
	 */
	class FDrainEffect final : public FStageEffect
	{
	public:
		FDrainEffect(FStageEffects& Manager, int32 Kind, uint16 Serial, const FRefinedParameters& Parameters);

		/** The one it drains for, what it brings, and the look it ends in (-1: none). */
		void DrainFor(FRefinedObject& Receiver, int32 Value, int32 LastLook);
		void Forget(const FRefinedObject& Gone) override;

	protected:
		void ClassStep(uint16) override;

	private:
		FRefinedObject* Receiver = nullptr;
		/** Where it homes (its receiver's centre, as last seen). */
		std::array<float, 2> Target{};
		float Pace = 0.0f, FirstShare = 0.0f;
		int32 ShareFrames = 0;
		int32 Brought = 0;
		int32 LastLook = -1;
	};
}
