#pragma once

#include "Simulation/Shots/HomingShot.h"

namespace Psypher
{
	/**
	 * The sorsal's sword: it homes on the point its spell gives it and keeps turning about it, while its mage stands
	 * able; once its mage is felled, knocked down, stunned or frozen solid its flight ends, and as it goes its mage
	 * drops a blade from where it hung. With the seeking option it stops at its point, waits, then looks for a target
	 * every so often and has its mage loose a blade at the first it finds, and is gone.
	 */
	class FMageSword final : public FHomingShot
	{
	public:
		FMageSword(int32 Kind, FRefinedObject& Owner, const FShotLook& Look, std::array<float, 2> Place,
			std::array<float, 2> Direction, int32 Delay);

		/** The point it flies to, nothing to home on. */
		void AimAt(std::array<float, 2> Point);
		/** The frames it waits at its point, and how far across it then looks for a target. */
		void SetSearch(int32 Wait, float Range)
		{
			WaitFrames = Wait;
			SearchRange = Range;
		}

	protected:
		bool FlightEnds(uint32 Level) override;
		void VanishStep() override;

	private:
		/** Its step after its flight's steering, at a level of its flight: stopped, its wait out, then a search every
		 * thirty frames; found, a blade loosed at it and the sword gone. True when its mage has gone. */
		bool HoldAndSearch(uint32 Level);

		/** The frames it waits at its point, and how far across it looks for a target. */
		int32 WaitFrames = 0;
		float SearchRange = 0.0f;
	};
}
