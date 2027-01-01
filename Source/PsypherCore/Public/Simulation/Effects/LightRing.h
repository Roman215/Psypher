#pragma once

#include "Simulation/Effects/StageEffects.h"

namespace Psypher
{
	/** A ring of light drawn as a shape, not a sprite: one spreading outward as it fades, or one closing on its place. */
	class FLightRing final : public FStageEffect
	{
	public:
		enum class EWay : uint8 { Spreading, Closing };

		FLightRing(FStageEffects& Manager, int32 Kind, uint16 Serial, EWay InWay);

		void DrawShapes(Presentation::FDisplayList& List) const override;

	protected:
		void ClassStep(uint16 Step) override;

	private:
		uint32 Lasts() const { return Way == EWay::Closing ? 15 : 60; }
		const EWay Way;
	};
}
