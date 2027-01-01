#pragma once

#include "Simulation/Effects/LightTrail.h"
#include "Simulation/Shots/HomingShot.h"

#include <array>

namespace Psypher
{
	/** The shots Mercedes's crossbow and her skills loose, by their kinds. */
	namespace MercedesShot
	{
		/** Her bolt, the charged shot's homing bolts, the power bolt (the first after a refill, or under the power aura)
		 * and the charged shot's crawler along the floor. */
		constexpr int32 Bolt = 0x10B, ChargedBolt = 0x10D, PowerBolt = 0x110, Crawler = 0x131;
		/** The burst a charged bolt raises where it lands. */
		constexpr int32 ChargedBurst = 0x10E;
		/** The round shot's three bolts, largest first; the energy shot's blast before her; the hunter shot's homing
		 * bolts; the spread shot's bolts; the phozon burst; the flash shot, which bursts where its flight ends. */
		constexpr int32 RoundShot = 0x111, RoundShotSmaller = 0x112, RoundShotSmallest = 0x113, EnergyShot = 0x114,
			HunterShot = 0x115, SpreadShot = 0x116, PhozonBurst = 0x11C, FlashShot = 0x122;
		/** Burst rain's sprinkler and the bolts it rains; the pixie's mortar and the burst it lands in. */
		constexpr int32 Sprinkler = 0x134, SprinklerBolt = 0x135, Mortar = 0x136, MortarBurst = 0x137;
		/** Spirit call's spirits and the bolt each looses beside hers. */
		constexpr int32 Spirit = 0x138, SpiritBolt = 0x139;
		/** Earth roar's charge along the ground and the shockwaves it lands in. */
		constexpr int32 EarthRoar = 0x13A, Shockwave = 0x13B;
		/** Banshee call's pod and the bouncing shot it looses; pixie call's pod. */
		constexpr int32 BansheePod = 0x13F, BounceShot = 0x140, PixiePod = 0x143;
		/** The lunarside shot's bolts and the slip slide's; the mandragora march's shots. */
		constexpr int32 LunarsideBolt = 0x144, SlipSlideBolt = 0x145, MarchShot = 0x148;
		/** One of Brionac's, down on the stage. */
		constexpr int32 Brionac = 0x11B;
	}

	/**
	 * Her power bolt and her round shot's bolts: each goes on through the bodies it strikes, three at most, striking the
	 * last of them with its heavier attack.
	 */
	class FMercedesPowerBolt final : public FRefinedShot
	{
	public:
		using FRefinedShot::FRefinedShot;

		/** The attack it strikes its last body with, as its owner dresses it. */
		void SetLastAttack(int32 Attack) { LastAttack = Attack; }

	protected:
		bool FlightEnds(uint32 Level) override;
		bool PassesThrough(const FHitRecord& Hit) override;

	private:
		/** The bodies it has struck, the most it goes through, and the attack it strikes the last with. */
		int32 Strikes = 0;
		static constexpr int32 MostStrikes = 3;
		int32 LastAttack = 0x344;
	};

	/**
	 * Her charged shot's homing bolt: it homes on the enemy it was given, falls once that is gone, and its flight ends
	 * once it has slowed below a step a frame. It trails light as wide as it is large.
	 */
	class FMercedesChargedBolt final : public FHomingShot
	{
	public:
		using FHomingShot::FHomingShot;

	protected:
		bool FlightEnds(uint32 Level) override;

	private:
		FLedTrail Wake{{255, 0, 55, 255}, 0.95f};
	};

	/** The flash shot: it flies harmless, and where its flight ends (or it goes) it bursts, striking, at its scale. */
	class FFlashShot final : public FRefinedShot
	{
	public:
		using FRefinedShot::FRefinedShot;

	protected:
		bool FlightEnds(uint32 Level) override;
		void StruckStep() override;
		void VanishStep() override { StruckStep(); }
	};

	/** Burst rain's sprinkler: it slows to a stop, then rains its owner's bolts down at random about it while she is
	 * about; without her its flight ends. */
	class FSprinkler final : public FRefinedShot
	{
	public:
		using FRefinedShot::FRefinedShot;

	protected:
		bool FlightEnds(uint32 Level) override;
	};

	/**
	 * Spirit call's spirit: it trails the one before it in the line (the first trails Mercedes), a few of their last
	 * places behind, at its leader's scale and facing, glowing every sixteenth frame. Each bolt she looses, it looses one
	 * of its own along the same way.
	 */
	class FSpirit final : public FRefinedShot
	{
	public:
		using FRefinedShot::FRefinedShot;

		/** The one it trails. */
		void Follow(FRefinedObject& One) { Leader = &One; }
		/** A bolt of its owner's from its point (else its place) along a way. */
		void LooseBolt(std::array<float, 2> Way);
		void Forget(const FRefinedObject& Gone) override;

	protected:
		bool FlightEnds(uint32 Level) override;

	private:
		FRefinedObject* Leader = nullptr;
		/** Its leader's last places (each moved more than 20 from the one before), and the newest's index. */
		std::array<std::array<float, 2>, 128> Trail{};
		uint32 Newest = 0;
		bool bTrailFilled = false;
	};

	/**
	 * A pod of banshee call or pixie call: it stands above and behind its owner (the second further), at her scale and
	 * facing, glowing as it moves. Each bolt she looses, once its wait is out it looses its own shot and waits again.
	 */
	class FPod final : public FRefinedShot
	{
	public:
		using FRefinedShot::FRefinedShot;

		/** Its place in her pair (0 or 1) and the frames between its shots (its skill's value). */
		void Station(int32 Slot, int32 Interval)
		{
			PodSlot = Slot;
			Wait = Interval;
		}
		int32 Slot() const { return PodSlot; }
		/** Its shot, unless it still waits: the banshee's bouncing shot, or the pixie's mortar turned up by its slot. */
		void Loose();

	protected:
		bool FlightEnds(uint32 Level) override;

	private:
		int32 PodSlot = 0;
		int32 Wait = 0;
		int32 WaitLeft = 0;
		bool bPlaced = false;
	};

	/**
	 * The mandragora march's shot: it homes on the mandragora given it and strikes only mandragoras, playing its strike
	 * out once one lands; without one it falls and may land.
	 */
	class FMarchShot final : public FHomingShot
	{
	public:
		using FHomingShot::FHomingShot;

		/** The mandragora it homes on, the frames it waits and steers, the degrees it turns a frame at most. */
		void Aim(FRefinedObject* Target, int32 Wait, int32 Steer, float Turn)
		{
			Homing.Target = Target;
			Homing.Point = {};
			Homing.Wait = Wait;
			Homing.Steer = Steer;
			Homing.Turn = Turn;
		}

	protected:
		bool FlightEnds(uint32 Level) override;
		bool StrikesTarget(const FRefinedObject& Target) const override;
		void AfterStrike(FHitRecord& Hit) override;
	};
}
