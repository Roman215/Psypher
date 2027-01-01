#pragma once

#include "Simulation/Shots/RefinedShot.h"

#include <array>
#include <memory>

namespace Psypher
{
	/** A flame of the battleship's flamethrower: three more flames trail it, each some frames later on its way. */
	class FBattleshipFlame final : public FRefinedShot
	{
	public:
		FBattleshipFlame(int32 Kind, FRefinedObject& Owner, const FShotLook& Look, std::array<float, 2> Place,
			std::array<float, 2> Direction, int32 Delay);

		/** Where it stands off its flamethrower, and its way, kept for what trails it. */
		void Trail(std::array<float, 2> From);

	protected:
		void AnimationSet() override;
		void SyncSprites() override;

	private:
		static constexpr int32 Kept = 64;
		std::array<std::array<float, 2>, Kept> Offs{}, Ways{};
		int32 Newest = 0;
		bool bRound = false;
	};

	/**
	 * A battleship's bomb, and the bomb struck back: it bursts larger than it fell, facing either way; struck, its ship
	 * looses it again on the player's side, spinning up and away.
	 */
	class FBattleshipBomb final : public FRefinedShot
	{
	public:
		using FRefinedShot::FRefinedShot;

		/** It turns by so much each frame it flies (radians). */
		void Spin(float Each) { Turning = Each; }
		bool Reflect() override;
		bool MayHurt(const FHitRecord& Hit) const override;

	protected:
		void ActionChanging(uint16 Next) override;
		void AfterSteps() override;

	private:
		float Turning = 0.0f;
	};

	/**
	 * The battleship's missile: it drops from its hatch, lights and homes on the nearest body hostile to it, keeping off
	 * the ground it meets; where it strikes it bursts in a ring of blasts. Guarded or struck, it is loosed back.
	 */
	class FBattleshipMissile final : public FRefinedShot
	{
	public:
		using FRefinedShot::FRefinedShot;

		int32 StopFrames(const FHitRecord& Hit, int32 Frames) const override;
		bool MayHurt(const FHitRecord& Hit) const override;

	protected:
		bool FlightEnds(uint32 Level) override;
		void OnStruck() override;
		bool AdmitsStrike(FHitRecord& Hit) override;
		void DressShot(int32 Kind, FShotLook& Look) override;

	private:
		/** Turned and sped toward the nearest body hostile to it. */
		void Home();

		/** Frames before the ground it meets turns it again. */
		int32 GroundFrames = 0;
		std::weak_ptr<FStageEffect> Glow;
	};
}
