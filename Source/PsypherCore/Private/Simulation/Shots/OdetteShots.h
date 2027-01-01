#pragma once

#include "Simulation/Shots/HomingShot.h"

#include <array>

namespace Psypher
{
	/**
	 * Odette's thrown scythe: each frame a blade rides each of the two kind-3 boxes its pose carries, from the box's
	 * first corner along the way to its fourth, and goes once the box does; as the scythe goes, so do its blades.
	 */
	class FOdetteScythe final : public FRefinedShot
	{
	public:
		FOdetteScythe(int32 Kind, FRefinedObject& Owner, const FShotLook& Look, std::array<float, 2> Place,
			std::array<float, 2> Direction, int32 Delay);

		bool CastsNoShadow() const override { return true; }
		void Forget(const FRefinedObject& Gone) override;

	protected:
		bool FlightEnds(uint32 Level) override;
		void VanishStep() override;
		void DressShot(int32 Kind, FShotLook& Look) override;

	private:
		std::array<FRefinedShot*, 2> Blades{};
	};

	/** Her shadow moon: a second sprite plays beside its pose (the next animation of her set), drawn over it. */
	class FOdetteShadowMoon final : public FRefinedShot
	{
	public:
		FOdetteShadowMoon(int32 Kind, FRefinedObject& Owner, const FShotLook& Look, std::array<float, 2> Place,
			std::array<float, 2> Direction, int32 Delay);

	protected:
		bool CastsNoShadow() const override { return true; }
		void AnimationSet() override;
		void SyncSprites() override;
	};

	/**
	 * Her summoning circle: as its pose first carries its kind-3 box, it brings in its body (a type and variant, -1
	 * none) at the box's corner, offset the way it heads, facing that way; its flight ends once that body is gone or
	 * has begun to act. Its pose sets the layer it is drawn in.
	 */
	class FOdetteSummonCircle final : public FRefinedShot
	{
	public:
		using FRefinedShot::FRefinedShot;

		/** The body it brings in, with the poses, scale and offset its type takes. */
		void Summons(int32 Type, int32 OfVariant);
		bool CastsNoShadow() const override { return true; }
		void Forget(const FRefinedObject& Gone) override;

	protected:
		bool FlightEnds(uint32 Level) override;
		void AnimationSet() override;

	private:
		int32 SummonType = -1, SummonVariant = 0;
		std::array<float, 2> Offset{};
		/** The body it brought in, while it stays. */
		FRefinedObject* Made = nullptr;
	};

	/**
	 * Her summons' bullet: it homes on the point it is sent to, and however its flight ends (struck, on the ground,
	 * landing or vanishing) it opens a summoning circle there for its body, facing as Odette faces, and is gone.
	 */
	class FOdetteSummonBullet final : public FHomingShot
	{
	public:
		using FHomingShot::FHomingShot;

		/** Sent to a point, nothing to home on, for a body of a type and variant. */
		void SendTo(std::array<float, 2> Point, int32 Type, int32 OfVariant);

	protected:
		bool CastsNoShadow() const override { return true; }
		void OnStruck() override;
		void OnGrounded() override;
		void OnLanding() override;
		void VanishStep() override;
		void DressShot(int32 Kind, FShotLook& Look) override;

	private:
		void OpenCircle();

		int32 SummonType = -1, SummonVariant = 0;
	};

	/**
	 * Her bone hands, rising from the view's edge: one looses soul bullets every way about it after a while, one
	 * breathes poison clouds either way, one fires a phozon burst once.
	 */
	class FOdetteBoneHand final : public FRefinedShot
	{
	public:
		FOdetteBoneHand(int32 Kind, FRefinedObject& Owner, const FShotLook& Look, std::array<float, 2> Place,
			std::array<float, 2> Direction, int32 Delay);

	protected:
		bool CastsNoShadow() const override { return true; }
		bool FlightEnds(uint32 Level) override;
		void DressShot(int32 Kind, FShotLook& Look) override;

	private:
		void SoulSteps(uint32 Level);
		void PoisonSteps(uint32 Level);
		void BurstSteps(uint32 Level);
	};
}
