#pragma once

#include "Simulation/Shots/RefinedShot.h"

#include <array>

namespace Psypher
{
	/** The last dragon's lightning along the ground: the only floors there are for it are those it was loosed along. */
	class FLastDragonBolt final : public FRefinedShot
	{
	public:
		FLastDragonBolt(int32 Kind, FRefinedObject& Owner, const FShotLook& Look, std::array<float, 2> Place,
			std::array<float, 2> Direction, int32 Delay);

		/** The floors it runs along, by the numbers they go by; none after the first that is 0. */
		void RunAlong(const std::array<int32, 5>& InFloors) { Floors = InFloors; }

	private:
		static bool RunsAlong(const FStageFloorSegment& Floor, const void* Bolt);
		std::array<int32, 5> Floors{};
	};

	/** The last dragon's bullet: scattered from its mouth, it gathers with the others at its place about the player, slowing in
	 * the end. */
	class FLastDragonBullet final : public FRefinedShot
	{
	public:
		FLastDragonBullet(int32 Kind, FRefinedObject& Owner, const FShotLook& Look, std::array<float, 2> Place,
			std::array<float, 2> Direction, int32 Delay);

		/** The place it makes for, from the player's. */
		void MakeFor(std::array<float, 2> InBeside) { Beside = InBeside; }

	protected:
		void Accelerate() override;
		void AfterSteps() override;

	private:
		std::array<float, 2> Beside{};
	};
}
