#pragma once

#include "Simulation/Effects/StageEffects.h"

#include <memory>

namespace Psypher
{
	class FRefinedObjects;

	/**
	 * An item being mixed: its icon shrinks where it was laid, sets off as a streak a little to either side, homes on the
	 * base ever more sharply and bursts on it. It is the interface's: its places are the interface's, and no stage's.
	 */
	class FMixedItemEffect final : public FStageEffect
	{
	public:
		FMixedItemEffect(FStageEffects& Manager, int32 Kind, uint16 Serial, const FRefinedObjects& Objects, int32 Item,
			int8 Grade, std::array<float, 2> Target);

	protected:
		void ClassStep(uint16 Step) override;

	private:
		void Shrink();
		void SetOff();
		void Home();
		void Burst();

		const FRefinedObjects& Objects;
		const int32 Number;
		const int8 ItemGrade;
		const std::array<float, 2> Target;
		std::weak_ptr<FStageEffect> Glow;
	};

	/** An item sent off from a place of the interface's, at a scale, to be mixed into what stands at another. */
	void SendMixedItem(FRefinedObjects& Objects, int32 Item, int8 Grade, std::array<float, 2> From, float Scale,
		std::array<float, 2> Target);
}
