#pragma once

#include "Simulation/Shots/RefinedShot.h"

namespace Psypher
{
	/** The fire of Oswald's drain (fought as an enemy): as it goes, a living Oswald is healed a share of his most hit
	 * points and given phozons. */
	class FOswaldDrainFire final : public FRefinedShot
	{
	public:
		bool CastsNoShadow() const override { return true; }
		using FRefinedShot::FRefinedShot;

	protected:
		void VanishStep() override;
	};

	/** A spell of Oswald's (fought as an enemy): a second sprite plays the next animation of his set over its pose. */
	class FOswaldLayeredShot final : public FRefinedShot
	{
	public:
		FOswaldLayeredShot(int32 Kind, FRefinedObject& Owner, const FShotLook& Look, std::array<float, 2> Place,
			std::array<float, 2> Direction, int32 Delay);

	protected:
		bool CastsNoShadow() const override { return true; }
		void AnimationSet() override;
		void SyncSprites() override;
	};

	/**
	 * A wave of Oswald's fire wave (fought as an enemy), its flame's glow drawn over it: a while after it appears it
	 * looses the row's next ahead of it (a little nearer or farther at random), and the row's last a larger wave a little
	 * farther still.
	 */
	class FOswaldFireWave final : public FRefinedShot
	{
	public:
		FOswaldFireWave(int32 Kind, FRefinedObject& Owner, const FShotLook& Look, std::array<float, 2> Place,
			std::array<float, 2> Direction, int32 Delay);

	protected:
		bool CastsNoShadow() const override { return true; }
		void AnimationSet() override;
		void SyncSprites() override;
		void DressShot(int32 Kind, FShotLook& Look) override;
		bool FlightEnds(uint32 Level) override;

	private:
		void LooseNext();

		FShotLook::FWaveRow Row;
	};
}
