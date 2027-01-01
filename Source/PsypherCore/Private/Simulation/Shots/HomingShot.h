#pragma once

#include "Simulation/Shots/RefinedShot.h"

namespace Psypher
{
	/**
	 * A shot that homes, as the original's homing shot class flies: after its wait it turns its heading toward its
	 * point (the object it homes on, by its damage centre) by at most its turn a frame, keeping its speed, until its
	 * steering frames are out; then its flight ends.
	 */
	class FHomingShot : public FRefinedShot
	{
	public:
		FHomingShot(int32 Kind, FRefinedObject& Owner, const FShotLook& Look, std::array<float, 2> Place,
			std::array<float, 2> Direction, int32 Delay);

		void Forget(const FRefinedObject& Gone) override;

	protected:
		bool FlightEnds(uint32 Level) override;
		/** Before it steers, a frame of its wait at a level of its flight; true where its wait is over. */
		virtual bool WaitFrame(uint32 /*Level*/) { return false; }
		/** A frame of its steering at a level of its flight. */
		virtual void SteerFrame(uint32 /*Level*/) { SteerAt(HomingPoint(), Homing.Turn); }
		/** Its steering frames out, what follows at a level of its flight: by default its flight ends (true). */
		virtual bool SteeringEnds(uint32 /*Level*/) { return true; }

		/** What it homes on, how, and its generation, as its look gave them. */
		FShotLook::FHoming Homing;

		/** The point it homes on: its target's damage centre, else its point (none at the origin). */
		std::array<float, 2> HomingPoint() const;
		/** The way to a point the stage's way round (a unit vector, none from the point itself), and how far it lies. */
		std::array<float, 2> WayTo(const std::array<float, 2>& Point, float& Distance) const;
		/** The angle in degrees from its heading to a way. */
		float DegreesTo(const std::array<float, 2>& Way) const;
		/** Its heading turned by an angle in degrees and made a unit vector again; its speed set along it. */
		void TurnHeading(float Degrees);
		/** Its speed set along its heading. */
		void FlyAlongHeading();
		float Speed() const;
		/** Turns its heading toward a point (none at the origin) by at most a turn in degrees, and flies on along it at
		 * its speed, unless it is already within a frame's flight of the point. */
		void SteerAt(const std::array<float, 2>& Point, float Turn);
	};
}
