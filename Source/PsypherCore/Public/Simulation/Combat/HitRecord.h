#pragma once

#include "Simulation/Combat/CombatTables.h"
#include "Simulation/Combat/StrikeBoxes.h"

namespace Psypher
{
	class FRefinedObject;

	/** What a hit has become, as the struck object's handling of it marks it. */
	namespace HitFlag
	{
		constexpr uint32 Killed = 1u << 0, Died = 1u << 1;
		/** A seizing strike (a grab of a body that can be held), which puts the target in action 25. */
		constexpr uint32 Seized = 1u << 2;
		/** Guarded; the target was guarding (whether or not facing); the guard gave way. */
		constexpr uint32 Guarded = 1u << 3, Guarding = 1u << 4, GuardCrushed = 1u << 5;
		constexpr uint32 Reacted = 1u << 6;
		/** The attack record's own flags 0x10, 0x1000 and 0x20000, carried into the hit; and its 0x2000, a strike that
		 * breaks a raised shield. */
		constexpr uint32 Seven = 1u << 7, Eight = 1u << 8, Nine = 1u << 9, BreaksShield = 1u << 10;
		/** A critical strike; one that killed with more than three times what it had left; one that broke a bar of its
		 * boss gauge. */
		constexpr uint32 Critical = 1u << 12, Overkill = 1u << 13, GaugeBroken = 1u << 14;
	}

	/**
	 * A strike that has met a body: the attack it carries, who struck and who was struck, the damage and guard damage
	 * as the struck object works them out, the flags of what the hit became, and the overlap of the two boxes where it
	 * landed.
	 */
	struct FHitRecord
	{
		int32 Attack = -1;
		const FAttackRecord* Record = nullptr;
		/** The striker (the owner, for a summon's strike), or none for a strike of the stage. */
		FRefinedObject* Attacker = nullptr;
		FRefinedObject* Target = nullptr;
		/** The striker's two posture words, which an attack without a reaction reads. */
		int32 AttackerPosture = -1, AttackerPosture2 = -1;
		/** The damage (0 until worked out; negative for a heal) and the guard's damage. */
		int32 Damage = 0;
		float GuardDamage = 0.0f;
		/** The attack's power as the striker's class adjusts it. */
		float Power = 0.0f;
		uint32 Flags = 0;
		int32 Kind = 0;
		/** Where the hit landed: the overlap of the strike's box with the body's. */
		FStrikeBox Box;
		/** The way the reaction sends the struck body back: its facing, or as its striker gives it. */
		float KnockbackDirection = 0.0f;
		/** No damage number is raised for it. */
		bool bQuiet = false;
		/** The reaction the struck object chose (its action), or -1. */
		int32 Reaction = -1;
	};
}
