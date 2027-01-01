#pragma once

#include "Simulation/Shots/RefinedShot.h"

#include <vector>

namespace Psypher
{
	/**
	 * The head of one of Velvet's long chains: it remembers where it set out and each place it turned, and when it is
	 * done it is drawn back along them to where it began, facing the way it came.
	 */
	class FChainHead : public FRefinedShot
	{
	public:
		using FRefinedShot::FRefinedShot;

		/** Where it stands is where its chain begins. */
		void Anchor() { Trail.push_back(Body.Motion.Position); }
		const std::array<float, 2>& Place() const { return Body.Motion.Position; }

		std::optional<FThrownChain> ChainAfter() const override;

	protected:
		std::array<float, 2> FacedWay(std::array<float, 2> Vector) const override;
		/** Its links run on along it, back as it is drawn back. */
		void ClassStep() override;
		/** Its return begins: stopped across, turned about, in its returning pose. */
		void TurnBack();
		/** A frame of its return, its speed the step back along its chain: true once it is back where it began. */
		bool StepBack();
		/** What a shot of hers is to the stage as it flies: unpushed, through the floors. */
		void FlyFree();

		/** The places its chain runs through, from where it began. */
		std::vector<std::array<float, 2>> Trail;

	private:
		/** The place a length back along the trail from a place, the turns passed dropped; true at the trail's start. */
		bool Retract(float Length, std::array<float, 2> From, std::array<float, 2>& Place);

		bool bReturning = false;
		float LinksRun = 0.0f;
	};

	/**
	 * Velvet's lasso chain: it weaves ahead through the enemies before it, about each one's middle and between each
	 * pair, strikes as it goes, lasts longer for each strike it lands, and is drawn back to her hand. It goes when she
	 * leaves her skill.
	 */
	class FLassoChain final : public FChainHead
	{
	public:
		using FChainHead::FChainHead;

	protected:
		bool FlightEnds(uint32 Level) override;
		void AfterStrike(FHitRecord& Hit) override;

	private:
		/** The places it weaves through, from the enemies ahead of it. */
		void PlanCourse();
		/** Its speed turned toward the place it weaves to next. */
		void SteerToNext();
		/** Its weave: on through its course, then slowing to a stop. */
		void Weave(uint32 Level);

		std::vector<std::array<float, 2>> Course;
		std::size_t Next = 0;
		/** The frames it weaves on. */
		int32 Frames = 0;
	};

	/**
	 * One of Velvet's homing chains: aimed through an enemy's middle at a slant, it flies from one side of it to the
	 * other, stops there with a jolt, stands a while unseen and goes.
	 */
	class FHomingChain final : public FChainHead
	{
	public:
		using FChainHead::FChainHead;

		/** Aimed through a body's middle (moved by an offset): from a slant's one end to its other, the slant leaning
		 * back or (the second of a pair) crossing the first. */
		void Aim(const FRefinedObject& Target, bool bLeanBack, bool bSecond, std::array<float, 2> Offset);
		std::optional<FThrownChain> ChainAfter() const override;

	protected:
		bool FlightEnds(uint32 Level) override;
		void ClassStep() override;
		/** With the port's fix it starts where it was aimed, under the floor or not. */
		bool SettlesAppearing() const override;

	private:
		std::array<float, 2> From{}, To{};
	};
}
