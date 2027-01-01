#pragma once

#include "Simulation/Enemies/RefinedEnemy.h"

namespace Psypher
{
	/** The elf caster's actions above the common ones, by the game's own numbers. */
	namespace ElfCasterAction
	{
		constexpr uint16 Cast = 100, Blow = 101;
	}

	/** The elf caster's spells, as it numbers them. */
	enum class ECasterSpell : int32 { Firebolt, IceElements, Spark, Whirlwind, Healing };

	/** The shots the elf caster's spells loose, by their kinds. */
	namespace ElfCasterShot
	{
		constexpr int32 Firebolt = 0xA1, Spark = 0xA2, SplitSpark = 0xA3, Whirlwind = 0xA4, Fruit = 0xA5;
		constexpr int32 HealingLight = 0xA6;
	}

	/**
	 * The elf caster (type 63), the mage of Gwendolyn's first book: it floats at its height above the floor and, by its
	 * variant and its part on the stage, chants one of its spells (a fan of firebolts, a ring of ice elementals it
	 * summons, a homing spark that splits where it strikes, a whirlwind along the ground, healing lights for its
	 * allies); close by it strikes out with its staff, or leaps back. One caster at a time casts.
	 */
	class FElfCaster : public FRefinedEnemy
	{
	public:
		PSYPHERCORE_API FElfCaster(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant = 0);

		/** The game's file of its body's animations. */
		static constexpr std::string_view BodyFile = "Character/REHD_Elfcaster.mbs";
		static constexpr int32 Type = 63;
		/** The elementals its ice spell summons: their type and variant. */
		static constexpr int32 ElementalType = 66, ElementalVariant = 2;

		/** The part groups of its body its spell's chant leaves undrawn (its hands' glow, by the spell). */
		uint16 HiddenParts() const override { return Hidden; }

	protected:
		int32 MapAnimation(int32 Request) override;
		int32 ChoosePart(int32 StageLevel) const override;
		void Request(uint16 Action) override;
		bool ChooseAttacking() override;
		void ClassAction(uint16 Action) override;
		int32 IdleChoiceFrames(uint16 Ended) const override;
		std::array<float, 4> Ranges() const override;
		float RunFrom() const override;
		FMoveSpeeds WalkSpeeds() const override;
		FMoveSpeeds RunSpeeds() const override;
		bool Floats() const override { return true; }
		bool Hovers() const override { return false; }
		const std::array<float, 4>* Zone(int32 Index) const override;
		void DressShot(int32 Kind, FShotLook& Look) override;
		bool CastSpell(uint32 Level, int32 Spell) override;

	private:
		/** Its choice by the measure (a draw or more of the generator), or -1. */
		int32 Choose(const FTargetMeasure& Of);
		/** The spell it casts, by its variant and part (a draw), the ice elementals' share given to the others while
		 * three are about. */
		ECasterSpell ChooseSpell();
		/** Its cast (100): the chant, the spell, the recovery, each spell's own poses and frames. */
		bool CastAction();
		/** Its blow (101): a swing of its staff, high or low. */
		bool BlowAction();
		std::optional<std::array<float, 2>> Hand() const;
		/** The spells, a frame each at a level of the cast, each true once its frames are out. */
		bool Firebolts(uint32 Level);
		bool IceElements(uint32 Level);
		bool SparkSpell(uint32 Level);
		bool WhirlwindSpell(uint32 Level);
		bool Healing(uint32 Level);

		ECasterSpell Spell = ECasterSpell::Firebolt;
		uint16 Hidden = 0;
		/** The ally the healing light being loosed homes on. */
		FRefinedObject* LightTarget = nullptr;
	};
}
