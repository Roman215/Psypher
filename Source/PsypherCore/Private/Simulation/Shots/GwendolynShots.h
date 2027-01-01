#pragma once

#include "Simulation/Shots/HomingShot.h"

namespace Psypher
{
	/** The shots Gwendolyn's skills loose, by their kinds. */
	namespace GwendolynShot
	{
		/** The ice wave's waves along the ground; the ice blitz's homing ice; the frozen spear; the frost over the whole
		 * view (skill 13); the needle strike's barrage. */
		constexpr int32 IceWave = 0xE8, IceBlitz = 0xEA, FrozenSpear = 0xEB, ViewFrost = 0xEC, Needle = 0xED;
		/** Skill 9's burst about her; the smash of skill 10; the comet spear and the blast it lands in; the pain
		 * feather's feathers; the high thrust's strike, tied to her. */
		constexpr int32 Burst = 0xF1, Smash = 0xF2, CometSpear = 0xF3, CometBlast = 0xF4, Feather = 0xF5,
			HighThrust = 0xF6;
	}

	/**
	 * The ice blitz's ice (and Mercedes's hunter shot): loosed in a fan, it slows to a stop for its wait, then sets off
	 * again at its speed and homes on the enemy drawn for it, turning the long way round (up and over her) for its first
	 * frames; it ends once within a frame's flight of it, unless it flies on through.
	 */
	class FIceBlitzShot final : public FHomingShot
	{
	public:
		FIceBlitzShot(int32 Kind, FRefinedObject& Owner, const FShotLook& Look, std::array<float, 2> Place,
			std::array<float, 2> Direction, int32 Delay);

		/** What it homes on (none: nothing), the frames it waits stopped and the degrees it turns a frame at most. */
		void Aim(FRefinedObject* Target, int32 Wait, float Turn);
		/** The frames it waits stopped. */
		void SetStopFrames(int32 Frames) { StopFrames = Frames; }
		/** The frames it turns the long way round, as its dressing gives them. */
		void SetUpperFrames(int32 Frames) { UpperFrames = Frames; }
		/** Its flight does not end as it reaches its target: it flies on through. */
		void FlyThroughTarget() { bThroughTarget = true; }

	protected:
		bool FlightEnds(uint32 Level) override;

	private:
		int32 StopFrames = 0x23;
		/** It steers only once its flight has lasted this long. */
		int32 SteerAfter = 5;
		int32 UpperFrames = 0;
		bool bThroughTarget = false;
		/** Its speeds kept while it waits, and the way it faced as it set off again. */
		float KeptStart = 0.0f, KeptTop = 0.0f;
		float SetOffFacing = 0.0f;
	};

	/** The frost over the view: it stays at the camera's centre, scaled to its zoom, for its frames. */
	class FViewFrost : public FRefinedShot
	{
	public:
		using FRefinedShot::FRefinedShot;

	protected:
		bool FlightEnds(uint32 Level) override;
	};

	/**
	 * The comet spear: as it appears (after its delay) it is placed above her again and heads down at an angle drawn
	 * anew; landing, it shakes the stage and bursts into its blast.
	 */
	class FCometSpear final : public FRefinedShot
	{
	public:
		using FRefinedShot::FRefinedShot;

	protected:
		void OnAppear() override;
		void OnLanding() override;
		void DressShot(int32 Kind, FShotLook& Look) override;
	};

	/** A feather: it drifts weightless until it has all but stopped, then falls, and ends on the ground. */
	class FFeather final : public FRefinedShot
	{
	public:
		using FRefinedShot::FRefinedShot;

	protected:
		bool FlightEnds(uint32 Level) override;
	};
}
