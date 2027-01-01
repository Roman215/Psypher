#pragma once

#include "Simulation/Shots/HomingShot.h"

namespace Psypher
{
	/**
	 * Skulldy's spark: it homes on its target after its wait, growing as it flies, and however its flight ends (struck,
	 * spent, on the ground, against a wall, landing or vanishing) it bursts there and is gone: the larger burst the
	 * longer it flew, a quarter of its frames each.
	 */
	class FSkulldySpark final : public FHomingShot
	{
	public:
		FSkulldySpark(int32 Kind, FRefinedObject& Owner, const FShotLook& Look, std::array<float, 2> Place,
			std::array<float, 2> Direction, int32 Delay);

	protected:
		bool FlightEnds(uint32 Level) override;
		void OnStruck() override;
		void OnGrounded() override;
		void OnLanding() override;
		void BounceOffWall() override;
		void VanishStep() override;
		void DressShot(int32 Kind, FShotLook& Look) override;

	private:
		/** It bursts where it is, by how long it flew, and is gone. */
		void Burst();
	};

	/**
	 * Skulldy's wall: it rises from the ground and stands there as part of the stage, barring the way, until enough
	 * strikes bring it down; the ground shakes as it rises and as it falls.
	 */
	class FSkulldyWall final : public FRefinedShot
	{
	public:
		FSkulldyWall(int32 Kind, FRefinedObject& Owner, const FShotLook& Look, std::array<float, 2> Place,
			std::array<float, 2> Direction, int32 Delay);

	protected:
		void LandedStep() override;
		void SpentStep() override;
	};
}
