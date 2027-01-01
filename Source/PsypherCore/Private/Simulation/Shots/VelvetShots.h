#pragma once

#include "Simulation/Shots/RefinedShot.h"

namespace Psypher
{
	/**
	 * A link of Velvet's dive chain: thrown down ahead of her at a slant, each link looses the next a step further down
	 * and ahead (a few links in all, or until one comes near the floor, which lands the whole chain), stands a while and
	 * goes, the next going as its own going pose marks it. A link stays where the one before it hangs.
	 */
	class FVelvetChain final : public FRefinedShot
	{
	public:
		using FRefinedShot::FRefinedShot;

		/** The links it has still to loose (its thrower gives the first its count). */
		void SetLinksToGo(int32 Count) { LinksToGo = Count; }
		/** The chain has come near the floor. */
		bool Landed() const { return bLanded; }
		/** The link it loosed. */
		const FVelvetChain* Next() const { return NextLink; }
		const std::array<float, 2>& Place() const { return Body.Motion.Position; }
		float Facing() const { return FacingX; }
		/** Held at a place (its thrower's hand, for the first). */
		void PlaceAt(std::array<float, 2> Place) { Body.Motion.Position = Place; }

		void Forget(const FRefinedObject& Gone) override;

	protected:
		/** After each pass of its step: going, it takes the next link with it (while its flight's mark still stands);
		 * it hangs a step on from the link before it. */
		void ClassStep() override;
		/** In flight it looses the next link (at once, or at its pose's mark), then stands its frames and goes. */
		bool FlightEnds(uint32 Level) override;
		/** The next link wears its thrower's looks. */
		void DressShot(int32 Kind, FShotLook& Look) override;

	private:
		/** The next link, a step on: near the floor (or where there is none) it lands the chain. */
		void LooseNext();

		FVelvetChain* PreviousLink = nullptr;
		FVelvetChain* NextLink = nullptr;
		int32 LinksToGo = 0;
		bool bLanded = false;
	};

	/**
	 * Velvet's decoy trap, set where her evade begins: it waits where it was set, and when it strikes, or its time is
	 * out, it bursts at its own scale with its own attack.
	 */
	class FDecoyTrap final : public FRefinedShot
	{
	public:
		using FRefinedShot::FRefinedShot;

		/** The burst's attack and scale (its setter's skill gives them). */
		void SetBurst(int32 Attack, float Scale)
		{
			BurstAttack = Attack;
			BurstScale = Scale;
		}

	protected:
		void StruckStep() override;
		void VanishStep() override { StruckStep(); }

	private:
		int32 BurstAttack = -1;
		float BurstScale = 1.0f;
	};

	/** The swing whip's slam, risen from the floor under the body she swung down: it jolts the view as it rises. */
	class FWhipSlam final : public FRefinedShot
	{
	public:
		using FRefinedShot::FRefinedShot;

	protected:
		bool FlightEnds(uint32 Level) override;

	private:
		bool bJolted = false;
	};

	/** Velvet's tornado: its speed falls by its gain through none and on, so that it turns about and comes back
	 * gathering speed. */
	class FTornado final : public FRefinedShot
	{
	public:
		using FRefinedShot::FRefinedShot;

	protected:
		void Accelerate() override;
	};

	/** Velvet's fire: each strike it lands slows it, never below a step a frame. */
	class FVelvetFire final : public FRefinedShot
	{
	public:
		using FRefinedShot::FRefinedShot;

	protected:
		void AfterStrike(FHitRecord& Hit) override;
	};

	/** Velvet's chain shot: the first moment its pose strikes, the play stops a while and the view jolts both ways. */
	class FChainShot final : public FRefinedShot
	{
	public:
		using FRefinedShot::FRefinedShot;

	protected:
		bool FlightEnds(uint32 Level) override;

	private:
		bool bStruck = false;
	};
}
