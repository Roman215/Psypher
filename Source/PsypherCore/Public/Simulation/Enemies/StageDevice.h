#pragma once

#include "Simulation/Enemies/RefinedEnemy.h"
#include "Simulation/Shots/RefinedShot.h"

namespace Psypher
{
	/** The stage device's actions, by the game's own numbers. */
	namespace StageDeviceAction
	{
		/** Lava fired up from where it stands, each kind at its own interval; the scroll's speed changed. */
		constexpr uint16 Lava = 100, ScrollSpeed = 104;
	}

	/** The stage device's shots: lava fired up at the shorter interval and at the longer. */
	namespace StageDeviceShot
	{
		constexpr int32 FirstLava = 0x1C1, Lava = 0x1C2, LateLava = 0x1C3;
	}

	/**
	 * The device a stage flown through places (type 95): never drawn, never struck, kept where it stands as the stage
	 * scrolls. Its arrangement's word names what it does: `SCROLLSPD` changes the scroll's speed to its first number
	 * over its second's frames, then it is gone; `LAVA_SHOT` fires lava up for good; `VULCAN_APPEAR01`-`03` send the
	 * flown Vulcan to where it stands, into one of its actions, and it is gone at once.
	 */
	class FStageDevice final : public FRefinedEnemy
	{
	public:
		PSYPHERCORE_API FStageDevice(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random);

		static constexpr int32 Type = 95;

		PSYPHERCORE_API void DrawPass() override;

	protected:
		int32 MapAnimation(int32) override { return -1; }
		void ClassSetUp() override;
		void ClassBeforeStep() override;
		bool Floats() const override { return true; }
		bool Hovers() const override { return false; }
		bool ChooseAttacking() override { return false; }
		void ClassAction(uint16 Action) override;
		void DressShot(int32 Kind, FShotLook& Look) override;

	private:
		/** The scroll's speed changed a step a frame to its target, quickened or slowed; gone once it is there. */
		void ChangeScrollSpeed();

		/** The scroll's speed it changes to, over how many frames, and the step each frame. */
		int32 TargetSpeed = 0, SpeedFrames = 0;
		float SpeedStep = 0.0f;
	};

	/** The device's lava: kept where it is as the stage scrolls. */
	class FStageLava final : public FRefinedShot
	{
	public:
		using FRefinedShot::FRefinedShot;

	protected:
		void ClassStep() override;
	};
}
