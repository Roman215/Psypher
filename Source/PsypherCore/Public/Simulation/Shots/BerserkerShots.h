#pragma once

#include "Simulation/Shots/RefinedShot.h"

namespace Psypher
{
	/**
	 * The berserker's axe thrown straight (0x26): every few frames of its flight a flash where it flies and, while it
	 * flies low enough, a wave along the ground under it, its way.
	 */
	class FStraightAxe final : public FRefinedShot
	{
	public:
		using FRefinedShot::FRefinedShot;

	protected:
		bool FlightEnds(uint32 Level) override;
		void DressShot(int32 Kind, FShotLook& Look) override;
	};

	/** The berserker's arched axe (0x28): where it lands, a blast along the ground its way. */
	class FArchedAxe final : public FRefinedShot
	{
	public:
		using FRefinedShot::FRefinedShot;

	protected:
		void OnLanding() override;
		void DressShot(int32 Kind, FShotLook& Look) override;
	};
}
