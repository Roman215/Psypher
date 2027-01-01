#include "Simulation/Player/RefinedPlayer.h"

#include "Simulation/Combat/HitRecord.h"
#include "Simulation/Objects/RefinedObjects.h"

namespace Psypher
{
	namespace
	{
		/** The abilities that give her own strikes a status while she is badly hurt (below their first value's share of
		 * her hit points): Gwendolyn's freeze, Velvet's burn. */
		constexpr int32 GwendolynFreezing = 0x70, VelvetBurning = 0xB0;
		/** What such a status fills its gauge with, how long it lasts, and what it adds to one already running. */
		constexpr float SkillStatusAmount = 100.0f, SkillStatusTime = 9.0f, SkillStatusExtend = 2.0f;
		/** The upgrades that strengthen the statuses of an attack whose record allows it (its flags' bit 18):
		 * Gwendolyn's freeze, Cornelius's stun, Velvet's burn. */
		constexpr uint32 UpgradableStatus = 1u << 18;
		constexpr int32 FreezeUpgrade = 0x14, StunUpgrade = 0x2A, BurnUpgrade = 0x6C;
		/** Each character's ability against the statuses she takes: Gwendolyn's 113, and every character's sixteenth on. */
		int32 StatusResistance(int32 Character)
		{
			return static_cast<uint32>(Character) < 5u ? Character * 16 + 0x71 : -1;
		}
		/** Oswald's ability that holds every status off while he is powered up. */
		constexpr int32 OswaldStatusGuard = 0xA6;
	}

	int32 FRefinedPlayer::SkillStatus(float& Amount, float& Time, float& Extend) const
	{
		const auto BadlyHurt = [this](int32 Skill)
		{
			const FSkillRecord* Record = AbilityRecord(Skill);
			return Record != nullptr && HitPointShare() < static_cast<float>(Record->Values[0]) * 0.01f;
		};
		int32 Status = -1;
		if (Character == PlayerCharacter::Gwendolyn && BadlyHurt(GwendolynFreezing))
		{
			Status = StatusNumber::Freeze;
		}
		else if (Character == PlayerCharacter::Velvet && BadlyHurt(VelvetBurning))
		{
			Status = StatusNumber::Burn;
		}
		else
		{
			return -1;
		}
		Amount = SkillStatusAmount;
		Time = SkillStatusTime;
		Extend = SkillStatusExtend;
		return Status;
	}

	void FRefinedPlayer::StrengthenStatus(int32 Status, const FHitRecord& Hit, float& Amount, float& Time,
		float& Extend) const
	{
		// Gwendolyn's ice power makes her freeze last longer by its second value.
		if (Status == StatusNumber::Freeze && Character == PlayerCharacter::Gwendolyn && HasEffect(EffectKind::IcePower))
		{
			const float Rate = FindEffect(EffectKind::IcePower)->Values[1] * 0.01f + 1.0f;
			Extend = Extend * Rate;
			Time = Time * Rate;
		}
		if ((Hit.Record->Flags() & UpgradableStatus) == 0)
		{
			return;
		}
		const auto Upgrade = [&](int32 Given, int32 Skill)
		{
			const FSkillRecord* Record = Status == Given ? AbilityRecord(Skill) : nullptr;
			if (Record != nullptr)
			{
				const float Rate = static_cast<float>(Record->Values[0]) * 0.01f + 1.0f;
				Amount = Amount * Rate;
				Extend = Extend * Rate;
				Time = Time * Rate;
			}
		};
		Upgrade(StatusNumber::Freeze, FreezeUpgrade);
		Upgrade(StatusNumber::Stun, StunUpgrade);
		Upgrade(StatusNumber::Burn, BurnUpgrade);
	}

	void FRefinedPlayer::WeakenStatus(float& Amount, float& Extend) const
	{
		if (const FSkillRecord* Record = AbilityRecord(StatusResistance(Character)))
		{
			Amount = Amount - Amount * static_cast<float>(Record->Values[0]) * 0.01f;
			Extend = Extend - Extend * static_cast<float>(Record->Values[0]) * 0.01f;
		}
	}

	void FRefinedPlayer::EffectMade(FAttachedEffect& Effect)
	{
		if (Objects == nullptr)
		{
			return;
		}
		int32 Told = -1;
		switch (Effect.Kind())
		{
		case EffectKind::Burn: Told = Tip::Burn; break;
		case EffectKind::Freeze: Told = Tip::Freeze; break;
		case EffectKind::Stun: Told = Tip::Dizzy; break;
		case EffectKind::Poison: Told = Tip::Poison; break;
		case EffectKind::Curse: Told = Tip::Frog; break;
		case EffectKind::Small: Told = Tip::Dwarf; break;
		default: return;
		}
		Objects->Tips.Ask(*Objects, Told);
	}

	bool FRefinedPlayer::HoldsOffStatuses() const
	{
		return Character == PlayerCharacter::Oswald && HasSkill(OswaldStatusGuard) && StrikeJoltsCamera();
	}
}
