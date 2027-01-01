#pragma once

#include "Simulation/Shots/RefinedShot.h"

namespace Psypher
{
	/** The shots Cornelius's skills and his lightning saber loose, by their kinds. */
	namespace CorneliusShot
	{
		/** The strike ray held at his hand; the whirling blade's whirlwind about him; the tempest's spinning blade. */
		constexpr int32 StrikeRay = 0x70, Whirlwind = 0x72, Tempest = 0x76;
		/** The spark bolt; the mega spark; the spark ball his lightning saber's strikes loose; the plasma circle's sparks;
		 * the thundercloud. */
		constexpr int32 SparkBolt = 0x7A, MegaSpark = 0x7B, SaberSpark = 0x7C, PlasmaSpark = 0x7D, Thundercloud = 0x7E;
		/** The thundercloud's bolt of lightning. */
		constexpr int32 Lightning = 0x7F;
		/** The brave hurl's blade along the ground; the teleport's streak and the trail beside it; the streak slash's
		 * cross slashes. */
		constexpr int32 BraveHurl = 0x80, TeleportStreak = 0x81, TeleportTrail = 0x82, CrossSlash = 0x83;
	}

	/**
	 * The whirling blade's whirlwind: it stays about him (he keeps it at his place) striking with its first attack until
	 * he finishes it; then it strikes with its last, swells by its growth to its most and lasts its frames, shaking the
	 * view and stopping the play the first time it strikes.
	 */
	class FCorneliusWhirlwind final : public FRefinedShot
	{
	public:
		using FRefinedShot::FRefinedShot;

		/** Its finish: its growth a frame across and down, the most it grows to, and its frames. */
		void Finish(std::array<float, 2> Growth, std::array<float, 2> Most, int32 Frames);

	protected:
		void Fly() override;

	private:
		bool bFinishing = false;
	};

	/** The strike ray: held at his hand, striking with its kind's attack until he ends it; it never ends its flight
	 * itself. */
	class FStrikeRayShot final : public FRefinedShot
	{
	public:
		using FRefinedShot::FRefinedShot;

	protected:
		void Fly() override;
	};

	/**
	 * The thundercloud: it keeps two to four hundred above the floor under its owner, drifts toward the nearest enemy,
	 * and while it hangs over one, low enough, strikes down a bolt of lightning beneath it at its pace.
	 */
	class FThundercloud final : public FRefinedShot
	{
	public:
		using FRefinedShot::FRefinedShot;

		/** The frames between its bolts, the first among them. */
		void SetBoltPace(int32 Frames)
		{
			BoltPace = Frames;
			BoltWait = Frames;
		}

	protected:
		/** Its drift and its bolts; it never ends its flight itself. */
		bool FlightEnds(uint32 Level) override;
		/** Its bolt wears its owner's body. */
		void DressShot(int32 Kind, FShotLook& Look) override;

	private:
		int32 BoltPace = 0, BoltWait = 0;
	};

	/** The plasma circle's spark: a plain shot lit only while it flies, with no flicker, which world items turn away. */
	class FPlasmaSpark final : public FRefinedShot
	{
	public:
		using FRefinedShot::FRefinedShot;

	protected:
		void UpdateLight() override;
		bool TurnsFromItems() const override { return true; }
	};
}
