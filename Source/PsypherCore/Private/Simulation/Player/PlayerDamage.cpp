#include "Simulation/Player/RefinedPlayer.h"

#include "Simulation/Combat/Buffs.h"
#include "Simulation/Combat/HitRecord.h"
#include "Simulation/Shots/RefinedShot.h"
#include "PlayerFlags.h"

#include <array>
#include <cmath>

namespace Psypher
{
	using namespace PlayerFlags;

	namespace
	{
		/** Each character's upgrades of her strikes: by the skills she has used within her chain (Cornelius's count),
		 * by her chain's strikes, and against a body that is down (Mercedes has none). */
		constexpr std::array<int32, 5> CountUpgrades = {17, 38, 61, 82, 105};
		constexpr std::array<int32, 5> ChainUpgrades = {18, 40, 63, 84, 106};
		constexpr std::array<int32, 5> DownUpgrades = {19, 41, -1, 85, 107};

		int32 ByCharacter(const std::array<int32, 5>& Skills, int32 Character)
		{
			return static_cast<uint32>(Character) < 5u ? Skills[static_cast<std::size_t>(Character)] : -1;
		}

		/** The abilities that raise her strikes by their first value, against what. */
		namespace Ability
		{
			/** Mercedes's against a body on the ground. */
			constexpr int32 GroundedTarget = 0x93;
			/** Velvet's: her combos by their reach, her chained attacks, her burning targets, her action 105's. */
			constexpr int32 VelvetReach = 0xB3, VelvetChain = 0xB6, VelvetBurning = 0x6D, VelvetPull = 0xAE;
			/** Gwendolyn's against a frozen body and in the air; Cornelius's against a stunned one and on the ground. */
			constexpr int32 GwendolynFrozen = 0x15, GwendolynAir = 0x73, CorneliusStunned = 0x2B, CorneliusGround = 0x83;
			/** Oswald's: the more he is hurt. */
			constexpr int32 OswaldHurt = 0xA3;
			/** Each character's from behind. */
			constexpr int32 Behind[] = {0x74, 0x84, 0xB4, 0xA2};
			/** The abilities that keep a share of a strike on her: Cornelius's on the ground and in a skill, Mercedes's
			 * in the air and in her action 109, Oswald's powered up. */
			constexpr int32 CorneliusGrounded = 0x86, CorneliusSkill = 0x87, MercedesAir = 0x94, MercedesHover = 0x96,
				OswaldPowered = 0xA7;
			/** Mercedes's: her strikes and shots stagger more while her POW gauge is full. */
			constexpr int32 FullGaugeStagger = 0x95;
		}

		/** The attacks whose record marks them chained (its flags' bit 21), which Velvet's ability raises. */
		constexpr uint32 ChainedAttack = 1u << 21;
	}

	bool FRefinedPlayer::Eating() const
	{
		return (ActionFlags & Action::Eating) != 0;
	}

	float FRefinedPlayer::StrikerBonuses(float Value, const FRefinedObject& Target, const FHitRecord& Hit,
		bool bByShot) const
	{
		// A share of the damage by a record's first value.
		const auto Raise = [&Value](const FSkillRecord* Record, float Scale = 1.0f)
		{
			if (Record != nullptr)
			{
				Value += Value * static_cast<float>(Record->Values[0]) * Scale * 0.01f;
			}
		};
		// Her accessories: her stock spent for more (by her level), more the more she is hurt.
		if (Inventory.HasBonus(EquipmentBonus::StockDamage) && Stock != 0)
		{
			Value += Value * static_cast<float>(StatusLevel + 1) * 0.01f;
		}
		if (Inventory.HasBonus(EquipmentBonus::DamageWhenHurt))
		{
			Value += Value * EquipmentBonus(EquipmentBonus::DamageWhenHurt) * 0.01f * (1.0f - HitPointShare());
		}
		// The strike blessings of the guard and of a meal (Velvet's guard's is not read).
		for (const int32 Kind : {EffectKind::GuardStrike, EffectKind::MealStrike, EffectKind::ComboStrike})
		{
			if (const FAttachedEffect* Effect = HasEffect(Kind) ? FindEffect(Kind) : nullptr)
			{
				Value += Value * (Effect->Values[0] * 0.01f);
			}
		}
		if (Target.Grounded())
		{
			Raise(AbilityRecord(Ability::GroundedTarget));
		}
		// Velvet's combos (not her shots) by how far the target stands: none short of the ability's least reach, all
		// past its most, a share between.
		if (!bByShot && (Action() & 0xFFFEu) == PlayerAction::GroundAttack)
		{
			if (const FSkillRecord* Record = AbilityRecord(Ability::VelvetReach))
			{
				const float Dx = Target.Body.Motion.Position[0] - Body.Motion.Position[0];
				const float Dy = Target.Body.Motion.Position[1] - Body.Motion.Position[1];
				const float Distance = std::sqrt(Dx * Dx + Dy * Dy);
				const float Least = static_cast<float>(Record->Values[1]), Most = static_cast<float>(Record->Values[2]);
				if (Least <= Distance)
				{
					const float Rate = static_cast<float>(Record->Values[0]);
					const float Added = Distance <= Most
						? (Distance - Least) / static_cast<float>(Record->Values[2] - Record->Values[1]) * Value * Rate
						: Value * Rate;
					Value += Added * 0.01f;
				}
			}
		}
		// Her chain's upgrade, by its strikes (all of it from a hundred on).
		if (const FSkillRecord* Record = AbilityRecord(ByCharacter(ChainUpgrades, Character)))
		{
			Raise(Record, ChainCount < 100 ? static_cast<float>(ChainCount) * 0.01f : 1.0f);
		}
		if ((Hit.Record->Flags() & ChainedAttack) != 0)
		{
			Raise(AbilityRecord(Ability::VelvetChain));
		}
		if (const FSkillRecord* Record = AbilityRecord(ByCharacter(CountUpgrades, Character)))
		{
			Value = Value + static_cast<float>(ChainSkills) * Value * static_cast<float>(Record->Values[0]) * 0.01f;
		}
		if (Target.Action() == ObjectAction::Down)
		{
			Raise(AbilityRecord(ByCharacter(DownUpgrades, Character)));
		}
		if (Target.HasEffect(EffectKind::Freeze))
		{
			Raise(AbilityRecord(Ability::GwendolynFrozen));
		}
		if (!Grounded())
		{
			Raise(AbilityRecord(Ability::GwendolynAir));
		}
		if (Target.HasEffect(EffectKind::Stun))
		{
			Raise(AbilityRecord(Ability::CorneliusStunned));
		}
		if (Grounded())
		{
			Raise(AbilityRecord(Ability::CorneliusGround));
		}
		// Oswald's: all of it below a twentieth of his hit points, none at all of them.
		if (const FSkillRecord* Record = AbilityRecord(Ability::OswaldHurt))
		{
			const float Above = HitPointShare() - 0.05f;
			const float Scale = Above < 0.0f ? 1.0f : Above / -0.95f + 1.0f;
			Value += Value * static_cast<float>(Record->Values[0]) * 0.01f * Scale;
		}
		if (Target.HasEffect(EffectKind::Burn))
		{
			Raise(AbilityRecord(Ability::VelvetBurning));
		}
		if (!bByShot && Action() == 105)
		{
			Raise(AbilityRecord(Ability::VelvetPull));
		}
		// Struck from behind: both face the same way.
		if (0.0f < Target.Facing() * FacingX)
		{
			for (const int32 Skill : Ability::Behind)
			{
				Raise(AbilityRecord(Skill));
			}
		}
		return Value;
	}

	int32 FRefinedPlayer::ShotStagger(int32 Amount, const FAttackRecord& Record) const
	{
		// Her shots whose record marks them (its flags' bit 22).
		constexpr uint32 Staggering = 1u << 22;
		constexpr int32 MercedesStaggerSkill = 0x92;
		const FSkillRecord* Ability = Character == PlayerCharacter::Mercedes && (Record.Flags() & Staggering) != 0
			? AbilityRecord(MercedesStaggerSkill) : nullptr;
		return Ability != nullptr
			? Amount + static_cast<int32>(static_cast<float>(Amount) * static_cast<float>(Ability->Values[0]) * 0.01f)
			: Amount;
	}

	int32 FRefinedPlayer::BodyStagger(int32 Amount) const
	{
		const FSkillRecord* Record = (ActionFlags & Action::FullGauge) != 0 ? AbilityRecord(Ability::FullGaugeStagger)
			: nullptr;
		return Record != nullptr
			? Amount + static_cast<int32>(static_cast<float>(Amount) * static_cast<float>(Record->Values[0]) * 0.01f)
			: Amount;
	}

	void FRefinedPlayer::BlessShot(FRefinedShot& Shot)
	{
		constexpr int32 HeavierFrames = 600, Lasting = 100000;
		if (const FSkillRecord* Record = (ActionFlags & Action::FullGauge) != 0
			? AbilityRecord(Ability::FullGaugeStagger) : nullptr)
		{
			Shot.MakeEffect(EffectKind::ShotStagger, HeavierFrames, {static_cast<float>(Record->Values[0]), 0.0f, 0.0f});
		}
		// Her strike blessings: the guard's and the meal's make it hurt more, Velvet's guard's stagger more. Each is
		// spent with the action she looses it in.
		const auto Carry = [this, &Shot](int32 Kind, int32 Given)
		{
			if (HasEffect(Kind))
			{
				FStrikeBuff& Blessing = static_cast<FStrikeBuff&>(*FindEffect(Kind));
				Shot.MakeEffect(Given, Lasting, Blessing.Values);
				Blessing.Carried();
			}
		};
		Carry(EffectKind::GuardStrike, EffectKind::ShotPower);
		Carry(EffectKind::MealStrike, EffectKind::ShotPower);
		Carry(EffectKind::VelvetGuardStrike, EffectKind::ShotHeaviness);
	}

	float FRefinedPlayer::TakenBonuses(float Value) const
	{
		// A share kept, by a record's first value.
		const auto Keep = [&Value](const FSkillRecord* Record)
		{
			if (Record != nullptr)
			{
				Value = Value * static_cast<float>(Record->Values[0]) * 0.01f;
			}
		};
		switch (Character)
		{
		case PlayerCharacter::Cornelius:
			if (Grounded())
			{
				Keep(AbilityRecord(Ability::CorneliusGrounded));
			}
			if (Action() == PlayerAction::Skill)
			{
				Keep(AbilityRecord(Ability::CorneliusSkill));
			}
			break;
		case PlayerCharacter::Mercedes:
			if (!Grounded())
			{
				Keep(AbilityRecord(Ability::MercedesAir));
			}
			if (Action() == 109)
			{
				Keep(AbilityRecord(Ability::MercedesHover));
			}
			break;
		case PlayerCharacter::Oswald:
			if (StrikeJoltsCamera())
			{
				Keep(AbilityRecord(Ability::OswaldPowered));
			}
			break;
		default:
			break;
		}
		return Value;
	}
}
