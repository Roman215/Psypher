#pragma once

#include "Simulation/Shots/BouncingShot.h"

namespace Psypher
{
	/**
	 * A grain of Belial's dust: it bounces along the ground, losing speed, until it lies there; any side's strike meets
	 * it. Struck by the player, Belial looses a struck grain from where it was (a grain her side owns); struck by
	 * Belial's tackle it flies off; met by Belial's vacuum while it flies, Belial eats it. Drawn by a force zone it
	 * strikes for the zone's owner's side and springs off the ground drawn toward it.
	 */
	class FBelialDust final : public FRefinedShot
	{
	public:
		FBelialDust(int32 Kind, FRefinedObject& Owner, const FShotLook& Look, std::array<float, 2> Place,
			std::array<float, 2> Direction, int32 Delay);

		bool AdmitsStrike(FHitRecord& Hit) override;

	protected:
		void Fly() override;
		void LandedStep() override;
		void FaceAlongFlight(std::array<float, 2> Velocity) override;

	private:
		/** Whether a force zone drew it last frame. */
		bool WasDrawn() const;
		/** On a side, any side's strike meeting it. */
		void TakeSide(int32 Side);
	};

	/**
	 * Belial's dust ball: it bounces, and breaks into dust where it lands. Turned back by the player's strike it is
	 * loosed again at Belial as a struck ball (her side's), which breaks into her side's dust where it strikes.
	 * Belial's vacuum does not meet it.
	 */
	class FBelialDustBall final : public FBouncingShot
	{
	public:
		FBelialDustBall(int32 Kind, FRefinedObject& Owner, const FShotLook& Look, std::array<float, 2> Place,
			std::array<float, 2> Direction, int32 Delay);

		bool AdmitsStrike(FHitRecord& Hit) override;
		bool Reflect() override;
		/** Guarded, it is turned back as though struck. */
		void TurnBackOffGuard(FRefinedObject& Guard) override;
		void AfterStrike(FHitRecord& Hit) override;

	protected:
		void DressShot(int32 Kind, FShotLook& Look) override;
		void OnLanding() override;
		void Bounce() override;

	private:
		/** Its dust about its body box, each grain on a side (its own, unless given). */
		void BreakUp(int32 Side);

		int32 Pieces = 0;
	};
}
