#pragma once

#include "Simulation/Enemies/RefinedEnemy.h"

namespace Psypher
{
	/** The Cauldron's drone's actions above the common ones, by the game's own numbers. */
	namespace CauldronDroneAction
	{
		constexpr uint16 FlyUp = 100, Rush = 101, Slash = 102, Laser = 103, Missiles = 104;
	}

	/** The shots a Cauldron's drone looses, by the game's own numbers. */
	namespace CauldronDroneShot
	{
		constexpr int32 Laser = 0x47, Missile = 0x48;
	}

	/**
	 * A drone (type 37) the Cauldron sends out: it floats ahead of the Cauldron or behind it at the height the Cauldron
	 * stands by, and from there rushes down at its target, slashes, shoots, or looses a fan of missiles that gather speed
	 * and home.
	 */
	class FCauldronDrone final : public FRefinedEnemy
	{
	public:
		PSYPHERCORE_API FCauldronDrone(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant = 0);

		/** The game's file of its body's animations. */
		static constexpr std::string_view BodyFile = "character/REHD_CauldronDrone.mbs";
		static constexpr int32 Type = 37;

	protected:
		int32 MapAnimation(int32 Request) override;
		bool KeepsAttack() const override { return true; }
		void ClassFrameFlags() override;
		int32 IdleChoiceFrames(uint16 Ended) const override;
		bool MayChooseAfter(uint16 Action) const override;
		bool ChooseAttacking() override;
		void ClassAction(uint16 Action) override;
		void DressShot(int32 Kind, FShotLook& Look) override;

	private:
		/** Where it floats to, across the stage or above the floor: the place, how near it is near enough, and how its
		 * speed is gained, up to what, and lost. */
		struct FFloat
		{
			float To = 0.0f, Room = 0.0f, Gain = 0.0f, Most = 0.0f, Loss = 0.0f;
		};

		/** A float by its parameters (its gain the first of them) to a place. */
		FFloat FloatBy(float To, std::size_t Room, std::size_t Gain, std::size_t Most, std::size_t Loss) const;
		/** The height its Cauldron's stance has it fly at. */
		float FlyingHeight() const;
		/** It floats to where it is to, at a level of its action; true once it is there and still. */
		bool FloatStep(uint32 Level);
		/** Its height's part of that. */
		bool FloatUpStep();

		void SetOut();
		bool RushStep(uint32 Level);
		/** Its float over a place, as its rush begins and as it ends. */
		void FloatOver(float X);
		bool LaserStep(uint32 Level);
		bool MissilesStep(uint32 Level);

		FFloat Across, Up;
		/** Its target's place as its rush began. */
		std::array<float, 2> RushAt{};
		int32 MissilesLoosed = 0, MissilesToLoose = 0;
	};
}
