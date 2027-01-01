#pragma once

#include "Simulation/Shots/RefinedShot.h"

namespace Psypher
{
	/**
	 * The phoenix rider's volcano: the burning ground its volcanic swing raises. Once its pose has played a while it
	 * rains drops of lava out of its way, a burst first and then a few every so often, for as long as it stands.
	 */
	class FPhoenixVolcano final : public FRefinedShot
	{
	public:
		using FRefinedShot::FRefinedShot;

	protected:
		bool CastsNoShadow() const override { return true; }
		bool FlightEnds(uint32 Level) override;
		void DressShot(int32 Kind, FShotLook& Look) override;

	private:
		/** A number of drops of lava loosed about it, each out of its way, after a drawn wait, at a drawn start. */
		void RainLava(int32 Count);
	};

	/**
	 * The lava the phoenix bounces out of: a second sprite (its splash) plays beside its body, taking its body's drawing
	 * state but its layer, drawn before it. As it goes, its rider's volcanic swing waits its whole wait again.
	 */
	class FPhoenixBounceOut final : public FRefinedShot
	{
	public:
		FPhoenixBounceOut(int32 Kind, FRefinedObject& Owner, const FShotLook& Look, std::array<float, 2> Place,
			std::array<float, 2> Direction, int32 Delay);

		/** Its pose has raised its eruption (event 9): the phoenix comes out of it. */
		bool Erupted() const { return (BodyEvents.Flags & 32u) != 0; }

	protected:
		bool CastsNoShadow() const override { return true; }
		void AnimationSet() override;
		void SyncSprites() override;
		int32 SpritesDrawnBeforeBody() const override { return 1; }
	};

	/** A drop of lava: where it is struck or falls on the ground it splashes, and where it lands it burns. */
	class FPhoenixLava final : public FRefinedShot
	{
	public:
		using FRefinedShot::FRefinedShot;

	protected:
		void OnStruck() override;
		void OnGrounded() override;
		void OnLanding() override;
		void DressShot(int32 Kind, FShotLook& Look) override;
	};
}
