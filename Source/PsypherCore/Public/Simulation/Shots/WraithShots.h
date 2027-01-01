#pragma once

#include "Simulation/Shots/RefinedShot.h"

namespace Psypher
{
	/**
	 * A wraith's fanatic: a figure of a ring or a line it calls up, on a side of its own that every side may strike but
	 * that only the wraith (or, for a line's, another line's fanatic) ever does. It stays while the wraith slashes;
	 * struck, it takes the wraith's side and strikes as it goes, so a slash sets off the fanatics in its way.
	 */
	class FFanatic final : public FRefinedShot
	{
	public:
		FFanatic(int32 Kind, FRefinedObject& Owner, const FShotLook& Look, std::array<float, 2> Place,
			std::array<float, 2> Direction, int32 Delay);

		bool CastsNoShadow() const override { return true; }
		bool TakesStrikeFrom(const FRefinedObject& Attacker) const override;
		bool AdmitsStrike(FHitRecord& Hit) override;

	protected:
		void Fly() override;
		void StruckStep() override;
	};

	/** A wraith's insect: gone once the wraith is felled, and harmless to the player while she crouches. */
	class FWraithInsect final : public FRefinedShot
	{
	public:
		using FRefinedShot::FRefinedShot;

	protected:
		void Fly() override;
	};

	/**
	 * A wraith's wall of insects: a wall of the stage, standing in the body's way, that strikes wear down. It grows back
	 * a little each frame (but for a while after a strike), drawn smaller as it is worn; gone once the wraith is felled.
	 */
	class FInsectWall final : public FRefinedShot
	{
	public:
		FInsectWall(int32 Kind, FRefinedObject& Owner, const FShotLook& Look, std::array<float, 2> Place,
			std::array<float, 2> Direction, int32 Delay);

	protected:
		void BeforeSteps() override;
		void AfterHit(FHitRecord& Hit) override;

	private:
		/** Its drawn scale, easing toward its wear's; the frames it holds off growing back after a strike. */
		float WornScale = 1.0f;
		int32 HeldBack = 0;
	};
}
