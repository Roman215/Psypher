#pragma once

#include "Simulation/Shots/HomingShot.h"

#include <span>
#include <vector>

namespace Psypher
{
	/** A wave Oswald sends along the floor: the first hostile body within 50 across it erupts under it, and it goes. */
	class FGroundWave final : public FRefinedShot
	{
	public:
		using FRefinedShot::FRefinedShot;

	protected:
		bool FlightEnds(uint32 Level) override;
	};

	/** The wave's eruption: it rises straight up. */
	class FEruption final : public FRefinedShot
	{
	public:
		using FRefinedShot::FRefinedShot;

	protected:
		bool FlightEnds(uint32 Level) override;
	};

	/**
	 * The bound grief: a bound that lands where it is made, its foot's effect beside it, and a while later bounds on
	 * ahead (another of its kind, one bound fewer) until its bounds are spent; it goes with its pose.
	 */
	class FGrief final : public FRefinedShot
	{
	public:
		using FRefinedShot::FRefinedShot;

		/** The bounds still to come after it. */
		void SetBounds(int32 Count) { Bounds = Count; }

	protected:
		bool FlightEnds(uint32 Level) override;

	private:
		int32 Bounds = 0;
	};

	/** The eclipse's burst, where its shot went: each enemy it strikes is drained back to Oswald. */
	class FEclipseBurst final : public FRefinedShot
	{
	public:
		using FRefinedShot::FRefinedShot;

	protected:
		void AfterStrike(FHitRecord& Hit) override;
	};

	/** A fire of the gouache bane: it burns where it stands, its flames' step taken once their frames come. */
	class FGouacheFire final : public FRefinedShot
	{
	public:
		using FRefinedShot::FRefinedShot;

	protected:
		bool FlightEnds(uint32 Level) override;
	};

	/**
	 * A shade that leaves a trail of its own kind behind it: it keeps its last five places and ways, and each of its
	 * children (fewer by one each) is placed every frame where the one ahead of it was a few frames before. It swells and
	 * shrinks as it flies; as it vanishes it still strikes, and a while into its vanishing the one ahead of it ends too.
	 */
	class FTrailingShade : public FHomingShot
	{
	public:
		using FHomingShot::FHomingShot;

		/** Its owner's: the first of the trail, with its count of children, powered by the berserk or not. */
		void Lead(int32 Children, bool bBerserk);
		void Forget(const FRefinedObject& Gone) override;

	protected:
		/** Its children's kind, which it dresses itself; whether a child takes the trail only from a place it has. */
		virtual int32 ChildKind() const = 0;
		virtual bool TakesOnlyKeptPlaces() const = 0;
		void DressShot(int32 Kind, FShotLook& Look) override;
		void ShotLoosed(FRefinedShot& Shot) override;
		void VanishStep() override;

		/** The frame's start: its place and way kept, then (a child) its place and way from the one ahead's trail. */
		void FollowTrail();
		/** It swells and shrinks by its own wave (a little larger the first of the trail). */
		void Swell();
		/** Its child, once, made at its place when its frames come. */
		void LooseChild(uint32 Age, uint32 Interval);
		/** A child goes once the one ahead of it has left its flight or is gone. */
		bool LostAhead() const;

		int32 Children = 0;
		bool bLeader = false, bBerserk = false, bChildLoosed = false;
		/** Its flight ends this frame (its child has vanished a while). */
		bool bEnd = false;

	private:
		struct FTrailPoint
		{
			bool bKept = false;
			std::array<float, 2> Place{}, Way{};
		};
		/** The kept place and way some frames back (or the first kept after it). */
		const FTrailPoint& TrailAt(int32 FramesBack) const;

		std::array<FTrailPoint, 5> Trail{};
		int32 TrailNext = 0;
		float Phase = 0.0f;
		/** The shade ahead of it in the trail (none for the first, or once it is gone). */
		FTrailingShade* Ahead = nullptr;
	};

	/** The shade: it flies ahead, then turns about and homes back on Oswald, its four children behind it. */
	class FShade final : public FTrailingShade
	{
	public:
		using FTrailingShade::FTrailingShade;

		/** The one it comes back to. */
		void ReturnTo(FRefinedObject& Home) { HomeObject = &Home; }
		void Forget(const FRefinedObject& Gone) override;

	protected:
		bool FlightEnds(uint32 Level) override;
		int32 ChildKind() const override { return 0x19D; }
		bool TakesOnlyKeptPlaces() const override { return true; }

	private:
		FRefinedObject* HomeObject = nullptr;
	};

	/** The pulser shade: it spirals about a centre that runs on ahead of it, its child behind it. */
	class FPulserShade final : public FTrailingShade
	{
	public:
		FPulserShade(int32 Kind, FRefinedObject& Owner, const FShotLook& Look, std::array<float, 2> Place,
			std::array<float, 2> Direction, int32 Delay);

		/**
		 * Its circle's centre, as Oswald looses it: behind him, far ahead of him above the floor and turning the other
		 * way; else above the highest enemy ahead of him, or with none far ahead and high above the floor.
		 */
		void Circle(const FRefinedObject& Caster, std::span<FRefinedObject* const> Enemies, bool bBehind);

	protected:
		bool FlightEnds(uint32 Level) override;
		int32 ChildKind() const override { return 0x19B; }
		bool TakesOnlyKeptPlaces() const override { return false; }

	private:
		/** Its centre run on by its speed, and its heading steered toward its place on the circle about it. */
		void Spiral(uint32 Level);

		std::array<float, 2> Centre{};
		float Radius = 0.0f, Angle = 90.0f, Turning = 0.0f;
	};
}
