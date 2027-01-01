#pragma once

#include "Simulation/Shots/BouncingShot.h"
#include "Simulation/Shots/HomingShot.h"

namespace Psypher
{
	/**
	 * Odin's beam: it homes on his target a while; its steering over, it flies on straight as a bolt at the bolt's
	 * speed, in the bolt's poses, with the bolt's attack (struck back, a bolt of its own).
	 */
	class FOdinBeam final : public FHomingShot
	{
	public:
		using FHomingShot::FHomingShot;

	protected:
		bool SteeringEnds(uint32 Level) override;
	};

	/**
	 * The Balor's ball: three sprites more play with its body; each bounce shakes the ground and, beyond the view's
	 * side, turns it back toward its owner's target; landed, it flies up out of the view. It strikes nothing once its
	 * owner is gone or has fallen.
	 */
	class FOdinBall final : public FBouncingShot
	{
	public:
		FOdinBall(int32 Kind, FRefinedObject& Owner, const FShotLook& Look, std::array<float, 2> Place,
			std::array<float, 2> Direction, int32 Delay);

	protected:
		void AnimationSet() override;
		void BeforeSteps() override;
		void LandedStep() override;
		void Bounce() override;
		void SyncSprites() override;
	};
}
