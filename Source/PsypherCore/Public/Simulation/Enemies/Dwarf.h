#pragma once

#include "Simulation/Enemies/RefinedEnemy.h"

namespace Psypher
{
	/** The dwarf's actions above the common ones, by the game's own numbers. */
	namespace DwarfAction
	{
		/** A bomb lobbed onto its point; one thrown straight at it, its fuse timed to land; a mine laid ahead; a leap
		 * down from what it rides. */
		constexpr uint16 Lob = 100, Throw = 101, Mine = 102, LeapDown = 103;
	}

	/** The shots a dwarf looses, by the game's own numbers. */
	namespace DwarfShot
	{
		/** Its bomb, and the same bomb on the player's side; the mine it lays; the mine's blast. */
		constexpr int32 Bomb = 0x49, StruckBomb = 0x4C, Mine = 0x9F, MineBlast = 0xA0;
	}

	/**
	 * The dwarf (type 82, variants 0-2): it lobs bombs that burst once their fuse burns out (on the ground or in the air),
	 * throws one straight at its target, lays mines that burst when struck, trodden on or left too long, and keeps its
	 * distance by walks and leaps back; variant 1 only lobs, variant 2 lobs on a slower, longer arc. Felled, it scatters
	 * bombs (by the difficulty), but on a stage flown through. Now and then, while the battle has an item to spare, it takes up a potion and uses it.
	 */
	class FDwarf : public FRefinedEnemy
	{
	public:
		PSYPHERCORE_API FDwarf(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant = 0);

		/** The game's file of its body's animations. */
		static constexpr std::string_view BodyFile = "Character/REHD_Dwarf.mbs";
		static constexpr int32 Type = 82;

	protected:
		int32 MapAnimation(int32 Request) override;
		bool ChooseAttacking() override;
		void ClassAction(uint16 Action) override;
		void DressShot(int32 Kind, FShotLook& Look) override;
		std::array<float, 4> Ranges() const override;
		bool MayChooseAfter(uint16 Action) const override;
		void AfterStep() override;
		void Felled() override;
		void ChooseScriptedMode() override;

	private:
		/** The choice by the measure (after laying a mine: a walk or a leap back). */
		int32 Choose(const FTargetMeasure& Of);
		/** Its lob (100) or straight throw (101): wound up; as its hand rises, a bomb sent onto its point. */
		void ThrowBomb(bool bStraight);
		/** Its mine (102): wound up; as its hand rises, a mine laid on the ground ahead. */
		void LayMine();
		/** Its leap down (103): on the ground, sent ahead and its fall played. */
		void LeapDown();
	};
}
