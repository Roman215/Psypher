#pragma once

#include "Simulation/Shots/RefinedShot.h"

namespace Psypher
{
	/** A myconid's spit: however it ends (struck, on the ground, landed or gone), it splashes where it is. */
	class FMyconidSpit final : public FRefinedShot
	{
	public:
		using FRefinedShot::FRefinedShot;

	protected:
		void DressShot(int32 Kind, FShotLook& Look) override;
		void OnStruck() override { Splash(); }
		void OnGrounded() override { Splash(); }
		void OnLanding() override { Splash(); }
		void VanishStep() override;

	private:
		/** Its splash loosed along its heading, and it is gone. */
		void Splash();
	};

	/**
	 * A mushroom a myconid sows: while its sower stays in the act of sowing, it waits harmless and out of play in its
	 * waiting pose until the sower sets it off, then flies; once the sower has moved on it flies as any shot.
	 */
	class FMyconidMushroom final : public FRefinedShot
	{
	public:
		using FRefinedShot::FRefinedShot;

		/** Sown during an action of its sower's, which it waits through. */
		void SowDuring(uint16 Action) { SowerAction = Action; }
		void SetOff() { bSetOff = true; }

	protected:
		bool FlightEnds(uint32 Level) override;

	private:
		int32 SowerAction = -1;
		bool bSetOff = false;
	};
}
