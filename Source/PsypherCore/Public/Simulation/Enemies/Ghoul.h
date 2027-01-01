#pragma once

#include "Simulation/Enemies/ShieldedEnemy.h"

namespace Psypher
{
	/** The ghouls' actions above the common ones, by the game's own numbers. */
	namespace GhoulAction
	{
		/** Its prowl toward its target, and its strike once its target is within its zone. */
		constexpr uint16 Prowl = 100, Strike = 101;
	}

	/**
	 * The ghouls (types 71-73, variants 0 and 1): ghosts behind their ghostly state (a shield: no common strike lands on
	 * them, and touching one hurts) that prowl toward their target, turning about at walls or when it falls far behind,
	 * and once it is within their zone become solid to strike, then turn ghostly again. Each carries a mark that turns by
	 * a draw every frame. The larger variant (1) is a tenth larger and, once solid, stays so.
	 */
	class FGhoul : public FShieldedEnemy
	{
	public:
		PSYPHERCORE_API FGhoul(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Type, int32 Variant);

		/** The game's file of their bodies' animations. */
		static constexpr std::string_view BodyFile = "Character/REHD_Ghouls.mbs";
		static constexpr int32 DogType = 71, FishType = 72, BirdType = 73;

	protected:
		void ClassBeforeStep() override;
		void ClassSetUp() override;
		bool ShieldMayRise() const override;
		bool ChooseAttacking() override;
		const std::array<float, 4>* Zone(int32 Index) const override;

		/** Its target as it last chose, still to be targeted. */
		bool EngagedTargetable() const;
		/** The first two steps of its strike at a level of its action: stopped and its shield lowered (when raised);
		 * then its strike's wind-up played out. Each moves on to the next step once done. */
		void StrikeStart(uint32 Level);
	};

	/** The ghoul dog (71): it creeps up and dashes, solid, at its target for a while. */
	class FGhoulDog final : public FGhoul
	{
	public:
		PSYPHERCORE_API FGhoulDog(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant = 0);

	protected:
		int32 MapAnimation(int32 Request) override;
		void ClassAction(uint16 Action) override;
		std::array<float, 4> Ranges() const override;
		FMoveSpeeds WalkSpeeds() const override;

	private:
		/** Its prowl (100); true once its target is lost. */
		bool Prowl();
		/** Its dash (101); true once its shield is raised again. */
		bool Dash();
	};

	/** The ghoul fish (72): it floats, swimming toward its target on a slow wave, darts at it, then swims back up to
	 * where it first floated. */
	class FGhoulFish final : public FGhoul
	{
	public:
		PSYPHERCORE_API FGhoulFish(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant = 0);

	protected:
		int32 MapAnimation(int32 Request) override;
		void ClassBeforeStep() override;
		void ClassAction(uint16 Action) override;
		std::array<float, 4> Ranges() const override;
		bool Floats() const override { return true; }
		bool Hovers() const override { return false; }

	private:
		/** Its swim toward its target (100); true once its target is lost. */
		bool Prowl();
		/** Its dart (101), then back to its height, where it asks for its swim again. */
		void Dart();
	};

	/** The ghoul bird (73): it floats, flying toward its target, and glides down onto it, then rises back to where it
	 * first flew. */
	class FGhoulBird final : public FGhoul
	{
	public:
		PSYPHERCORE_API FGhoulBird(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant = 0);

	protected:
		int32 MapAnimation(int32 Request) override;
		void ClassAction(uint16 Action) override;
		std::array<float, 4> Ranges() const override;
		bool Floats() const override { return true; }
		bool Hovers() const override;

	private:
		/** Its flight toward its target (100); true once its target is lost. */
		bool Prowl();
		/** Its glide (101) onto its point; true once its shield is raised again. */
		bool Glide();
	};
}
