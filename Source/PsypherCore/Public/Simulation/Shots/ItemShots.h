#pragma once

#include "Simulation/Shots/RefinedShot.h"

namespace Psypher
{
	class FRefinedObjects;

	/** The shots items loose, by the game's numbers (each kind with a twin for a user of the enemies' side, one on). */
	namespace ItemShot
	{
		/** A fire on the ground; a freezing mist; a bottle's drain. */
		constexpr int32 Fire = 0x50, Mist = 0x53, Drain = 0x56;
		/** The circles' sparks. */
		constexpr int32 CircleSpark = 0x57, StoreSpark = 0x58;
		/** A killing cloud; a row of stones; a burst and its glow; a row of smoke. */
		constexpr int32 KillerCloud = 0x59, StoneRow = 0x5B, Burst = 0x5D, BurstGlow = 0x5F, Smoke = 0x60;
		/** A cursing cloud, and the curse the player's leaves where it goes. */
		constexpr int32 CurseCloud = 0x62, CurseLeft = 0x64;
		/** A whirlwind; the seeds. */
		constexpr int32 Whirlwind = 0x66, Seed = 0x68, LastSeed = 0x69;
	}

	/**
	 * How the stage dresses a shot of a kind (the items', the circles' sparks and a few more) before its owner's class
	 * does: its animation set, its poses and its scale. Nothing for any other kind.
	 */
	void DressCommonShot(int32 Kind, FShotLook& Look, const FRefinedObjects& Objects, Simulation::FMersenneTwister& Random);

	/**
	 * A bottle's drain (0x56): a strike on an enemy that leaves it alive, or kills it, releases phozons from it and
	 * sends its owner a drain of hit points. It goes on through what it strikes.
	 */
	class FDrainShot final : public FRefinedShot
	{
	public:
		using FRefinedShot::FRefinedShot;

		/** The hit points each strike sends its owner, and the phozons it releases. */
		void SetDrain(int32 Drained, int32 Phozons)
		{
			DrainedHitPoints = Drained;
			ReleasedPhozons = Phozons;
		}

	protected:
		void AfterStrike(FHitRecord& Hit) override;

	private:
		int32 DrainedHitPoints = 0, ReleasedPhozons = 0;
	};

	/**
	 * A cursing cloud (0x62-0x65): it strikes enemies and players only, none held and no player using a skill, and
	 * curses them by its amount; a cursed player of its own side has her curse taken away instead (and one without a
	 * curse is cursed only in the original's way, `ECurseLeftover`).
	 */
	class FCurseShot final : public FRefinedShot
	{
	public:
		using FRefinedShot::FRefinedShot;

		/** What its curse fills, lasts and extends by. */
		int32 Amount() const { return CurseAmount; }
		void SetAmount(int32 Value) { CurseAmount = Value; }

	protected:
		bool StrikesTarget(const FRefinedObject& Target) const override;
		void AfterStrike(FHitRecord& Hit) override;

	private:
		int32 CurseAmount = 0;
	};

	/** A whirlwind (0x66): three times as wide, it draws the bodies in a box about its foot in, every frame it flies. */
	class FWhirlwindShot final : public FRefinedShot
	{
	public:
		using FRefinedShot::FRefinedShot;

	protected:
		bool FlightEnds(uint32 Level) override;
	};

	/** A burst's glow (0x5F): a light that grows as it begins, then warms, its phase turned as a body's is, with no
	 * flicker. */
	class FBurstGlow final : public FRefinedShot
	{
	public:
		FBurstGlow(int32 Kind, FRefinedObject& Owner, const FShotLook& Look, std::array<float, 2> Place,
			std::array<float, 2> Direction, int32 Delay)
			: FRefinedShot(Kind, Owner, Look, Place, Direction, Delay)
		{
			BodyLight = {true, {}, {255, 255, 255, 255}, 0.0f};
		}

	protected:
		bool FlightEnds(uint32 Level) override;
		void AfterRegister() override { FRefinedObject::AfterRegister(); }
		void CastLights(std::vector<FStageLight>& Lights) const override { FRefinedObject::CastLights(Lights); }
	};

	/**
	 * A circle's spark (0x57, 0x58): held in its circle's place, it plays its rising look then holds its last for as long
	 * as its circle keeps it (its own frames never run out). The first strikes with its kind's attack, its strikes
	 * playing nothing out; the second, out of play, strikes with none. Struck out by its circle, the first plays its
	 * going look and is gone; the second goes as any shot. A light in flight; world items turn it away.
	 */
	class FCircleSpark final : public FRefinedShot
	{
	public:
		using FRefinedShot::FRefinedShot;

	protected:
		void Fly() override;
		void StruckStep() override;
		void UpdateLight() override;
		bool TurnsFromItems() const override { return true; }
		void AfterStrike(FHitRecord&) override {}
	};

	/** A seed (0x68, 0x69): light, it hops along the ground until it meets a wall. */
	class FSeedShot final : public FRefinedShot
	{
	public:
		using FRefinedShot::FRefinedShot;

	protected:
		bool FlightEnds(uint32 Level) override;
	};
}
