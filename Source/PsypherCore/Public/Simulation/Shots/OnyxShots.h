#pragma once

#include "Simulation/Shots/RefinedShot.h"

namespace Psypher
{
	/** Onyx's bullet of fire: struck or gone, it bursts; where it lands, a fire burns (the ground shaken as it lands). */
	class FOnyxBullet final : public FRefinedShot
	{
	public:
		using FRefinedShot::FRefinedShot;

	protected:
		void OnStruck() override;
		void OnLanding() override;
		void VanishStep() override;
		void DressShot(int32 Kind, FShotLook& Look) override;
	};

	/**
	 * A seed of Onyx's prominence: thrown up, it falls and roots where it lands, a base that bodies stand on; after a
	 * while it flares, and after a while more Onyx raises a wall of fire there. Onyx gone, it goes.
	 */
	class FOnyxSeed final : public FRefinedShot
	{
	public:
		FOnyxSeed(int32 Kind, FRefinedObject& Owner, const FShotLook& Look, std::array<float, 2> Place,
			std::array<float, 2> Direction, int32 Delay);

	protected:
		void LandedStep() override;
	};

	/** A wall of fire raised from a seed, which bodies stand on, for its frames; Onyx gone, it crumbles. */
	class FOnyxWall final : public FRefinedShot
	{
	public:
		FOnyxWall(int32 Kind, FRefinedObject& Owner, const FShotLook& Look, std::array<float, 2> Place,
			std::array<float, 2> Direction, int32 Delay);

	protected:
		void Fly() override;
		void SpentStep() override;
	};

	/**
	 * One of Onyx's rocket fists, its jet behind it (lessening as its frames run down). It flies at its target and
	 * every so often decides: its frames out, it rises off the top of the view; its target behind it, it turns about or
	 * rises; its target close and level, it dashes at it; its target far below, it rises; else it flies on. Off the top it
	 * waits, then slams straight down on its target (waves running out along the ground either way) or swoops in from
	 * the side, and flies on. Struck down, it tumbles away.
	 */
	class FOnyxFist final : public FRefinedShot
	{
	public:
		FOnyxFist(int32 Kind, FRefinedObject& Owner, const FShotLook& Look, std::array<float, 2> Place,
			std::array<float, 2> Direction, int32 Delay);

		/** The body it flies at. */
		void Aim(FRefinedObject* At) { Target = At; }
		void LogicPass() override;
		void Forget(const FRefinedObject& Gone) override;
		/** Guarded, it is struck down instead. */
		void TurnBackOffGuard(FRefinedObject& Guard) override;

	protected:
		void Fly() override;
		void SpentStep() override;
		void ClassStep() override;
		void SyncSprites() override;
		bool TurnStep(uint32 Level) override;
		void DressShot(int32 Kind, FShotLook& Look) override;

	private:
		/** Its own pose, or its turning pose (the first fist's or the second's). */
		int32 OwnPose(int32 First) const;
		/** Its dash at its target at a level, its burst lasting some frames; true once slowed again. */
		bool DashStep(uint32 Level, uint32 Frames);
		/** Its rise at a level, until it is above the view; true then. */
		bool RiseStep(uint32 Level);
		/** Its slam straight down at its target at a level, and its rise back; true once above the view. */
		bool SlamStep(uint32 Level);
		/** Its swoop in from a side at a level; true once level. */
		bool SwoopStep(uint32 Level);

		FRefinedObject* Target = nullptr;
		/** It has taken its pose as it appears. */
		bool bPosed = false;
	};
}
