#include "Simulation/Objects/RefinedObject.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/PlayerInventory.h"

#include <algorithm>

namespace Psypher
{
	namespace
	{
		namespace Parameter
		{
			/** A body already down takes this share of a hit (when the rule is on). */
			constexpr std::size_t DownRuleOn = 0xDD, DownShare = 0xD5;
			/** The critical strike's damage, in percent. */
			constexpr std::size_t CriticalDamage = 0x19E6;
		}

		/** The element's rule: the target's element against the attack's. */
		float ElementRate(int32 TargetElement, int32 AttackElement)
		{
			if (TargetElement == 3)
			{
				return AttackElement == 3 ? 2.0f : 1.0f;
			}
			if (TargetElement == 2)
			{
				return AttackElement == 1 ? 1.5f : (AttackElement == 2 ? 0.5f : 1.0f);
			}
			if (TargetElement == 1)
			{
				return AttackElement == 2 ? 1.5f : (AttackElement == 1 ? 0.5f : 1.0f);
			}
			return 1.0f;
		}
	}

	int32 FRefinedObject::Damage(const FHitRecord& Hit)
	{
		if (Hit.Attacker == nullptr)
		{
			return 0;
		}
		// A shot strikes for its owner: the owner's values and row are read.
		const FRefinedObject* Attacker = &Hit.Attacker->StrikesFor();
		const bool bByShot = Attacker != Hit.Attacker;
		const FCharacterCombat* AttackerRow = FindCharacterCombat(Attacker->ObjectType, Attacker->Variant);
		const FCharacterCombat* TargetRow = FindCharacterCombat(ObjectType, Variant);
		if (AttackerRow == nullptr || TargetRow == nullptr)
		{
			return 0;
		}
		const EDifficulty Difficulty = Settings().Difficulty;
		// The base: the attacker's two values against the target's, by the game mode's weights (the ordinary game's
		// are the full ones), the rows' rates and the hit's power, within a twentieth either way.
		const bool bFlagged = Settings().GameMode == 0;
		// One pair of weights takes the attacker's offence and the target's resistance, the other the attacker's attack
		// and the target's defence.
		const std::array<float, 2> OffenceWeights = CombatDifficulty::AttackBlend(bFlagged);
		const std::array<float, 2> AttackWeights = CombatDifficulty::DefenceBlend(bFlagged);
		const float Spread = Combat::RandomBetween(Random, 0.95f, 1.05f);
		float AttackTerm = Attacker->StrikeOffence() / 255.0f * OffenceWeights[0]
			+ Attacker->AttackPower() / 255.0f * AttackWeights[0];
		float DefenceTerm = (CurrentStatus.Resistance + WornResistance()) / 255.0f * OffenceWeights[1]
			+ DefencePower() / 255.0f * AttackWeights[1];
		if (IsPlayer() && Difficulty == EDifficulty::Easy)
		{
			AttackTerm *= 0.75f;
		}
		// A player made small defends with a quarter of her defence.
		if (IsPlayer() && HasEffect(EffectKind::Small))
		{
			DefenceTerm = DefenceTerm * 0.25f;
		}
		float Value = Spread * (((AttackTerm - DefenceTerm) * (static_cast<float>(AttackerRow->AttackRate()) * 0.01f))
			/ (static_cast<float>(TargetRow->DefenceRate()) * 0.01f)) * Hit.Power;
		if (IsPlayer())
		{
			Value *= 1.35f;
		}
		const float Power = Hit.Record->Power();
		if (0.0f < Power)
		{
			Value = std::max(1.0f, Value);
		}
		else if (Power < 0.0f)
		{
			Value = std::min(-1.0f, Value);
		}
		if (Parameters.Float(Parameter::DownRuleOn) != 0.0f && Action() == ObjectAction::Down
			&& (ObjectFlags[0] & ObjectFlags::Object::Lying) != 0)
		{
			Value *= Parameters.Float(Parameter::DownShare);
		}
		Value = BlessedDamage(Value, *Attacker, Hit, bByShot);
		if (BonusApplies(*Hit.Record))
		{
			Value = Value + Value * Hit.Record->BonusRate() * 0.01f;
		}
		Value = Attacker->StrikerBonuses(Value, *this, Hit, bByShot);
		Value = TakenBonuses(Value);
		if (IsPlayer())
		{
			Value *= PlayerDamageRate(Difficulty);
			RollLastStand(Value);
		}
		if ((Hit.Flags & HitFlag::Critical) != 0)
		{
			Value *= static_cast<float>(static_cast<int32>(Parameters.Float(Parameter::CriticalDamage))) / 100.0f;
		}
		if ((Hit.Flags & HitFlag::Guarded) != 0)
		{
			Value *= 0.1f;
		}
		// The element follows the attack's status: a burning attack is of fire (1), a freezing one of ice (2); any other
		// carries its record's own.
		const int32 Status = Hit.Record->Int(0x50);
		const int32 AttackElement = Status == StatusNumber::Burn ? 1
			: (Status == StatusNumber::Freeze ? 2 : Hit.Record->Int(0x60));
		Value *= ElementRate(TargetRow->Element(), AttackElement);
		if (0.0f < Power)
		{
			Value = std::max(Value, 1.0f);
		}
		// The class's own say over the damage (asked of every strike), none for an attack whose record forbids it.
		const float Classed = ClassDamage(Value, Hit);
		Value = (Hit.Record->Flags() & 0x2000000u) != 0 ? 0.0f : Classed;
		// A guarded strike never kills.
		if ((Hit.Flags & HitFlag::Guarded) != 0 && static_cast<float>(HitPoints) <= Value)
		{
			Value = static_cast<float>(HitPoints - 1);
		}
		// Her accessories may turn the strike aside by their chance (a draw), and halve it while she eats.
		if (HasWornBonus(EquipmentBonus::DamageVoid))
		{
			const float Chance = WornBonus(EquipmentBonus::DamageVoid);
			if (Random.Next() % 100u < static_cast<uint32>(static_cast<int64>(Chance)))
			{
				Value = 0.0f;
			}
		}
		if (MealGuarded())
		{
			Value *= 0.5f;
		}
		constexpr uint32 Untouchable = 1u << 15;
		return (ObjectFlags[0] & Untouchable) != 0 ? 0 : static_cast<int32>(Value);
	}

	float FRefinedObject::PlayerDamageRate(EDifficulty Difficulty) const
	{
		if (Settings().GameMode == 2)
		{
			return 0.3f;
		}
		switch (Difficulty)
		{
		case EDifficulty::Easy: return 0.4f;
		case EDifficulty::Normal: return 1.0f;
		default:
			// Twice as hard, or four times frozen or small.
			return HasEffect(EffectKind::Freeze) || HasEffect(EffectKind::Small) ? 4.0f : 2.0f;
		}
	}

	bool FRefinedObject::MealGuarded() const
	{
		return HasWornBonus(EquipmentBonus::MealGuard) && IsPlayer() && Eating();
	}

	bool FRefinedObject::RefusesStagger()
	{
		return (ObjectFlags[1] & ObjectFlags::Object1::RefusesStagger) != 0 || MapAnimation(10001) < 0 || StaggerThreshold < 0.0f
			|| MealGuarded();
	}

	bool FRefinedObject::RefusesDown()
	{
		return (ObjectFlags[1] & ObjectFlags::Object1::RefusesDown) != 0 || MapAnimation(10021) < 0
			|| DownThreshold < 0.0f || MealGuarded();
	}

	float FRefinedObject::BlessedDamage(float Value, const FRefinedObject& Attacker, const FHitRecord& Hit,
		bool bByShot) const
	{
		// A blessing's share of the damage, by its first value.
		const auto Share = [](const FRefinedObject& Body, int32 Kind)
		{
			const FAttachedEffect* Effect = Body.FindEffect(Kind);
			return Effect != nullptr ? Effect->Values[0] * 0.01f : 0.0f;
		};
		if (Attacker.HasEffect(EffectKind::StrikePower))
		{
			Value += Value * Share(Attacker, EffectKind::StrikePower);
		}
		if (HasEffect(EffectKind::Toughness))
		{
			Value = std::max(1.0f, Value - Value * Share(*this, EffectKind::Toughness));
		}
		// Accessories that raise damage raise both what she deals and what she takes.
		if (HasWornBonus(EquipmentBonus::Damage))
		{
			Value += Value * WornBonus(EquipmentBonus::Damage) * 0.01f;
		}
		if (Attacker.HasWornBonus(EquipmentBonus::Damage))
		{
			Value += Value * Attacker.WornBonus(EquipmentBonus::Damage) * 0.01f;
		}
		if (bByShot && Hit.Attacker->HasEffect(EffectKind::ShotPower))
		{
			Value += Value * Hit.Attacker->FindEffect(EffectKind::ShotPower)->Values[0] * 0.01f;
		}
		constexpr int32 Gwendolyn = 0;
		if (IsPlayer() && Variant == Gwendolyn && HasEffect(EffectKind::Shelter))
		{
			Value = std::max(1.0f, Value - Value * Share(*this, EffectKind::Shelter));
		}
		const bool bGwendolynStrikes = Attacker.IsPlayer() && Attacker.Variant == Gwendolyn;
		if (bGwendolynStrikes && !Attacker.Grounded() && Attacker.HasEffect(EffectKind::AirStrikePower))
		{
			Value += Value * Share(Attacker, EffectKind::AirStrikePower);
		}
		// A freezing attack, or a burning one: its record's status.
		const int32 Status = Hit.Record->Int(0x50);
		if (bGwendolynStrikes && Attacker.HasEffect(EffectKind::IcePower))
		{
			Value += Value * (Status == StatusNumber::Freeze ? Share(Attacker, EffectKind::IcePower) : 0.0f);
		}
		if (HasEffect(EffectKind::IceWard) && Status == StatusNumber::Freeze)
		{
			Value *= 0.5f;
		}
		if (HasEffect(EffectKind::FireWard) && Status == StatusNumber::Burn)
		{
			Value *= 0.5f;
		}
		return Value;
	}

	bool FRefinedObject::BonusApplies(const FAttackRecord& Record) const
	{
		// An attack hurts more by its bonus a body in the air, one down, or one suffering a state.
		switch (Record.Bonus())
		{
		case 1: return !Grounded();
		case 2: return Action() == ObjectAction::Down;
		case 3: return HasEffect(EffectKind::Burn);
		case 4: return HasEffect(EffectKind::Freeze);
		case 5: return HasEffect(EffectKind::Poison);
		case 6: return HasEffect(EffectKind::Stun);
		case 7: return HasEffect(EffectKind::Curse);
		default: return false;
		}
	}

	void FRefinedObject::RollLastStand(float Value)
	{
		// The roll draws a spread it never uses, then the chance the player's luck gives of surviving a lethal hit.
		const int32 Maximum = MostHitPoints();
		Combat::RandomBetween(Random, 0.5f, 3.0f);
		const int32 Tenth = std::max(1, static_cast<int32>(static_cast<float>(Maximum) * 0.1f));
		float Chance = CurrentLuck() * 50.0f * 0.0078125f + 50.0f;
		for (int32 Use = 0; Use < LastStands; ++Use)
		{
			Chance *= 0.9f;
		}
		const uint32 Percent = Chance < 1.0f ? 1u : static_cast<uint32>(static_cast<int32>(Chance));
		if (Random.Next() % 100u < Percent && Tenth < HitPoints && static_cast<float>(HitPoints) <= Value)
		{
			++LastStands;
		}
	}
}
