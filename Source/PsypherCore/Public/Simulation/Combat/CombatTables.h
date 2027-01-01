#pragma once

#include "Simulation/Random/MersenneTwister.h"

#include "Foundation/Types.h"

#include <array>
#include <bit>

namespace Psypher
{
	/** The game's difficulties, which several of combat's tables are columns of. */
	enum class EDifficulty : uint8 { Easy, Normal, Hard, Hardest };

	/**
	 * An attack's record of the attack table the program builds at start-up: what a strike carrying it does (its
	 * power, guard and stagger damage, hit stop, the knockback and the down it puts its target in, its flags, the
	 * camera's shake and the effects it raises), by its number.
	 */
	struct FAttackRecord
	{
		std::array<uint32, 27> Words;

		int32 Int(std::size_t Offset) const { return static_cast<int32>(Words[Offset / 4]); }
		float Float(std::size_t Offset) const { return std::bit_cast<float>(Words[Offset / 4]); }

		int32 Number() const { return Int(0x00); }
		/** 1: a strike only a body still standing takes. */
		int32 Kind() const { return Int(0x08); }
		/** Who may be struck: 0 the other side, 1 the same side, 3 the striker's own summon, 4 its owner, -1 anyone. */
		int32 Targets() const { return Int(0x0C); }
		float Power() const { return Float(0x10); }
		/** Stagger and second gauge damage. */
		int32 Stagger() const { return Int(0x14); }
		int32 SecondStagger() const { return Int(0x18); }
		int32 HitStop() const { return Int(0x1C); }
		int32 Blow() const { return Int(0x20); }
		/** Frames before the same target can be struck again. */
		int32 Interval() const { return Int(0x24); }
		/** The knockback kind (its speeds) and the down kind. */
		int32 Knockback() const { return Int(0x28); }
		int32 DownKind() const { return Int(0x2C); }
		int32 DownTime() const { return Int(0x30); }
		uint32 Flags() const { return Words[0x34 / 4]; }
		int32 Shake() const { return Int(0x38); }
		int32 Spark() const { return Int(0x3C); }
		int32 Voice() const { return Int(0x40); }
		int32 Element() const { return Int(0x50); }
		int32 ElementKind() const { return Int(0x60); }
		int32 Bonus() const { return Int(0x64); }
		float BonusRate() const { return Float(0x68); }
	};

	/** The attack of a number, or none for -1 or past the table. */
	PSYPHERCORE_API const FAttackRecord* FindAttack(int32 Number);
	/**
	 * The skill whose learned level a player's attack takes as its variant (from level 2, the attack's number plus the
	 * level less one), or -1 for an attack that has none.
	 */
	PSYPHERCORE_API int32 AttackSkill(int32 Attack);

	/**
	 * A character row's combat block: its growth table, its status as percentages of the table's, its attack and
	 * defence rates in the damage, its width, size class, role, the battle director's class and cost, its element.
	 */
	struct FCharacterCombat
	{
		std::array<uint32, 28> Words;

		int32 Int(std::size_t Offset) const { return static_cast<int32>(Words[Offset / 4]); }
		float Float(std::size_t Offset) const { return std::bit_cast<float>(Words[Offset / 4]); }

		int32 GrowthTable() const { return Int(0x00); }
		int32 HitPointRate() const { return Int(0x04); }
		int32 AttackRate() const { return Int(0x08); }
		int32 DefenceRate() const { return Int(0x0C); }
		float Width() const { return Float(0x2C); }
		/** Its rank: an ordinary enemy (0), a leader, a boss, a round's boss. */
		int32 Rank() const { return Int(0x34); }
		int32 BattleClass() const { return Int(0x3C); }
		float BattleCost() const { return Float(0x40); }
		int32 Element() const { return Int(0x64); }
	};

	/**
	 * A shot kind's record of the shot table the program builds at start-up: the attack its strikes carry, the frames
	 * it flies, the speed it sets off at, gains and tops out at, its flags (how it falls, strikes, ends) and how many
	 * of its kind the stage keeps, by its kind.
	 */
	struct FShotRecord
	{
		std::array<uint32, 10> Words;

		int32 Int(std::size_t Offset) const { return static_cast<int32>(Words[Offset / 4]); }
		float Float(std::size_t Offset) const { return std::bit_cast<float>(Words[Offset / 4]); }

		int32 Attack() const { return Int(0x04); }
		/** What a strike against it takes before it is spent (a whole number). */
		int32 Durability() const { return Int(0x0C); }
		/** Frames it flies, or -1 without a limit. */
		int32 Frames() const { return Int(0x10); }
		float Speed() const { return Float(0x14); }
		float Acceleration() const { return Float(0x18); }
		float TopSpeed() const { return Float(0x1C); }
		uint32 Flags() const { return Words[0x20 / 4]; }
		/** The newest of its kind the stage keeps (64 when 0): an older one ends. */
		int32 Kept() const { return Int(0x24) != 0 ? Int(0x24) : 64; }
	};

	/** The shot kind's record, or none for -1 or past the table. */
	PSYPHERCORE_API const FShotRecord* FindShot(int32 Kind);

	/** The elf hunter's zones: a box each (left, top, right, bottom) relative to its body facing right. */
	PSYPHERCORE_API const std::array<float, 4>& HunterZone(int32 Index);
	/** The elf caster's zone, the same form. */
	PSYPHERCORE_API const std::array<float, 4>& CasterZone();

	/** A character row's combat block, or none (a row without one, or past the catalog). */
	PSYPHERCORE_API const FCharacterCombat* FindCharacterCombat(int32 Type, int32 Variant);

	/** A growth table's level: hit points and ten status values. */
	struct FGrowth
	{
		uint32 HitPoints;
		std::array<uint16, 10> Values;
	};

	/**
	 * A character's growth at a level (clamped to 0-98) by its row's table; tables 5-9 have an alternate a few
	 * characters take when flagged. None for a row without a block.
	 */
	PSYPHERCORE_API const FGrowth* FindGrowth(int32 Type, int32 Variant, int32 Level, bool bAlternate);

	/** The difficulty tables combat reads. */
	namespace CombatDifficulty
	{
		PSYPHERCORE_API float EnemyHitPointRate(EDifficulty Difficulty, bool bBoss);
		PSYPHERCORE_API float MeleeBudget(EDifficulty Difficulty, int32 Mode);
		PSYPHERCORE_API float RangedBudget(EDifficulty Difficulty, int32 Mode);
		PSYPHERCORE_API int32 RetargetTime(EDifficulty Difficulty);
		/** The frames an enemy spends flinching or down before it may guard by its stance (-1 never), by the game's mode
		 * (in mode 2 never). */
		PSYPHERCORE_API int32 StanceGuardWait(EDifficulty Difficulty, int32 Mode);
		/** Whether an enemy whose wait is out guards a strike by its stance: the difficulty's chance in a hundred (none
		 * in the game's mode 2), a draw whatever the chance. */
		PSYPHERCORE_API bool StanceGuards(EDifficulty Difficulty, int32 Mode, Simulation::FMersenneTwister& Random);
		/** The frames an enemy waits from its first frame, and again after each counter, before it may counter (-1
		 * never: the game's mode 2). */
		PSYPHERCORE_API int32 CounterWait(EDifficulty Difficulty, int32 Mode);
		/** The strikes an enemy (a boss its own count) guards in a row before it may counter: none at 0 or less (the game's
		 * mode 2 never). */
		PSYPHERCORE_API int32 CounterGuardCount(EDifficulty Difficulty, int32 Mode, bool bBoss);
		/** Whether the difficulty is one of the two hard ones, on which enemies loose the expert's cut shot. */
		PSYPHERCORE_API bool Expert(EDifficulty Difficulty);
		/** How many enemies may take up an item at once. */
		PSYPHERCORE_API int32 ItemSlots(EDifficulty Difficulty);
		/** The bombs a dwarf scatters as it is felled. */
		PSYPHERCORE_API int32 FelledBombs(EDifficulty Difficulty);
		/** Whether an item an enemy lets fall from its hand breaks: the difficulty's chance in a hundred (a draw). */
		PSYPHERCORE_API bool HeldItemBreaks(EDifficulty Difficulty, Simulation::FMersenneTwister& Random);
		/** How many items an enemy may leave behind for the taking (a boss nine). */
		PSYPHERCORE_API int32 HeldItemDrops(EDifficulty Difficulty, bool bBoss);
		/** The rate an enemy's weightless shots' speeds take. */
		PSYPHERCORE_API float ShotSpeedRate(EDifficulty Difficulty);
		/** The share of a burn's or poison's hurt the player takes, by the game's mode. */
		PSYPHERCORE_API float StatusDamageRate(EDifficulty Difficulty, int32 Mode, bool bBurn);
		/** The frames between a burn's hurts at its level (15 outside 1 to 3). */
		PSYPHERCORE_API int32 BurnInterval(int32 Level);
		/** The damage formula's weights (on a stage with its flag or not): the attacker's two values, the target's. */
		PSYPHERCORE_API std::array<float, 2> AttackBlend(bool bFlagged);
		PSYPHERCORE_API std::array<float, 2> DefenceBlend(bool bFlagged);
	}
}
