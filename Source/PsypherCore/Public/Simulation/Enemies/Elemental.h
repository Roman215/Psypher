#pragma once

#include "Simulation/Enemies/RefinedEnemy.h"

namespace Psypher
{
	/**
	 * An elemental (type 66): a wisp of fire or ice that floats, drifts toward its target and strikes it by touch while
	 * it idles or drifts; a strike spends it, and it vanishes. The elf caster's ice spell summons a ring of them.
	 */
	class FElemental : public FRefinedEnemy
	{
	public:
		PSYPHERCORE_API FElemental(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant = 0);

		/** The game's file of its body's animations. */
		static constexpr std::string_view BodyFile = "Character/REHD_Elemental.mbs";
		static constexpr int32 Type = 66;
		/** The height of the way its maker sends it out (its facing's), as a bugbear or a frost giant summons it. */
		void SetFacingHeight(float Value) { FacingHeight = Value; }

	protected:
		int32 MapAnimation(int32 Request) override;
		bool ChooseAttacking() override;
		void ClassAction(uint16) override {}
		void ClassBeforeStep() override;
		void WhileDying() override;
		void AfterStrike(FHitRecord& Hit) override;
		bool VanishesAtOnce() const override { return true; }
		float RunFrom() const override;
		FMoveSpeeds WalkSpeeds() const override;
		FMoveSpeeds RunSpeeds() const override;
		bool Floats() const override { return true; }
		/** Summoned by a bugbear or a frost giant, it is sent out from it before it readies. */
		bool ReadiedStep(uint32 Level) override;
		/** Its element by its variant: fire (0) or ice (1). */
		virtual int32 Element() const;
		/** It strikes by touch whatever it is doing, not only while it idles or drifts. */
		virtual bool TouchesAlways() const { return false; }

	private:
		/** The height of its facing: the way it was sent out, level again once it stops. */
		float FacingHeight = 0.0f;
	};

	/** The flown elemental's actions above the common ones, by the game's own numbers. */
	namespace FlownElementalAction
	{
		/** Its waft along a wave; its rush once near the view's middle; its circle, which does nothing. */
		constexpr uint16 Waft = 100, Rush = 101, Circle = 102;
	}

	/**
	 * The elemental on a stage flown through (type 91; variant 1 of ice, any other of fire): kept where it is as the
	 * stage scrolls and striking by touch all the while, it keeps to the mode its arrangement names. Wafting
	 * ("SINMOVE"), it drifts ahead bobbing on a wave until it lies left of the view. Rushing ("BULLET", or none named),
	 * it backs off slowly until near the view's middle, then rushes toward the height she stood at, flung back and then
	 * ever faster ahead, until a wall ends it. Circling ("CIRCLE"), it does nothing.
	 */
	class FFlownElemental final : public FElemental
	{
	public:
		PSYPHERCORE_API FFlownElemental(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant);

		static constexpr int32 Type = 91;

	protected:
		void ClassSetUp() override;
		bool ChooseAttacking() override;
		void ClassAction(uint16 Action) override;
		bool Hovers() const override;
		bool ReadiedStep(uint32) override { return true; }
		int32 Element() const override;
		bool TouchesAlways() const override { return true; }

	private:
		void Waft();
		void Rush();

		/** The action its arrangement keeps it to (a word it does not know: the waft). */
		uint16 Mode = FlownElementalAction::Waft;
	};
}
