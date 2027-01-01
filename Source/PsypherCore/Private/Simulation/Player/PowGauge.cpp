#include "Simulation/Player/RefinedPlayer.h"

#include "Simulation/Combat/Data/CombatTableData.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "PlayerFlags.h"

#include <algorithm>

namespace Psypher
{
	using namespace PlayerFlags;

	namespace
	{
		namespace Parameter
		{
			constexpr std::size_t DefaultPower = 315, RecoveryTiming = 317, RecoveryOnTime = 318, RecoveryOnDamage = 319,
				RecoveryOnGuard = 320, DamageShare = 324, DamagePower = 325, GuardPower = 326, PhozonFrames = 328,
				PhozonRate = 329, RecoveryOnPhozon = 322, RecoveryOnDodge = 321, DodgePower = 327;
		}

		/** Velvet's ability that gives her phozon points for a shot she guards, and Mercedes's that keeps her out of play a
		 * while after a blow leaves her few hit points (a bad state's own hurt aside). */
		constexpr int32 GuardedShotPoints = 0xB7, ShelteredWhenLow = 0x90, StatusHurt = 0xA8;

		/** Each character's ability that quickens the gauge's recovery: Gwendolyn's 120, and every character's sixteenth
		 * on from it. */
		int32 QuickRecoverySkill(int32 Character)
		{
			return static_cast<uint32>(Character) < 5u ? Character * 16 + 0x78 : -1;
		}
	}

	void FRefinedPlayer::ResetGauge()
	{
		const float Most = static_cast<float>(Parameters.Int(Parameter::DefaultPower));
		Gauge = FPowGauge{};
		Gauge.Power = Most;
		Gauge.MaxPower = Most;
		RefreshSkills();
	}

	void FRefinedPlayer::RefreshSkills()
	{
		Gauge.Bindings.clear();
		Gauge.Learned.clear();
		// Her primary skills learned, in their numbers' order, each at its learned level.
		if (static_cast<uint32>(Character) < 5u)
		{
			for (int32 Skill = Character * 22; Skill < Character * 22 + 22; ++Skill)
			{
				const int32 Level = Progress.Acquired.Indexed[static_cast<std::size_t>(Skill)];
				if (Level <= 0)
				{
					continue;
				}
				if (const FSkillRecord* Record = Skills::LevelRecord(Skill, Level))
				{
					Gauge.Learned.push_back({Skill, Record});
				}
			}
		}
		RefreshShortcuts();
		RefreshSkillBonuses();
	}

	void FRefinedPlayer::RefreshShortcuts()
	{
		if (Gauge.Learned.empty() || static_cast<uint32>(Character) >= 5u)
		{
			return;
		}
		Gauge.Bindings.clear();
		for (const FLearnedSkill& Learned : Gauge.Learned)
		{
			for (const FSkillShortcut& Shortcut : Progress.Shortcuts[static_cast<std::size_t>(Character)])
			{
				if (Shortcut.Input >= 0 && Shortcut.Skill == Learned.Skill)
				{
					Gauge.Bindings.push_back({Shortcut.Skill, Shortcut.Input, Shortcut.bAirOnly});
				}
			}
		}
		// By their inputs; on one input the air's after the rest.
		std::stable_sort(Gauge.Bindings.begin(), Gauge.Bindings.end(),
			[](const FPowGauge::FBinding& A, const FPowGauge::FBinding& B)
			{
				if (A.Input != B.Input)
				{
					return A.Input < B.Input;
				}
				return !A.bAirOnly && B.bAirOnly;
			});
	}

	void FRefinedPlayer::RefreshSkillBonuses()
	{
		Gauge.Bonuses[0] = Gauge.Bonuses[1] = 0;
		for (const FLearnedSkill& Learned : Gauge.Learned)
		{
			if (Learned.Record == nullptr || Learned.Record->Level <= 0)
			{
				continue;
			}
			for (int32 Level = 1; Level <= Learned.Record->Level; ++Level)
			{
				if (const FSkillRecord* Record = Skills::LevelRecord(Learned.Skill, Level))
				{
					Gauge.Bonuses[0] += Record->Bonuses[0];
					Gauge.Bonuses[1] += Record->Bonuses[1];
				}
			}
		}
	}

	int32 FRefinedPlayer::HeldShortcut(float& Facing) const
	{
		// The last of the shortcuts held wins, but of two motions the one further along; one of the air's only off the
		// ground.
		int32 Skill = -1;
		int32 Taken = 0, Best = -1;
		const FLogicalInputs& Inputs = *Current->Inputs;
		for (const FPowGauge::FBinding& Binding : Gauge.Bindings)
		{
			if (Binding.bAirOnly && Grounded())
			{
				continue;
			}
			const ELogicalInput Input = static_cast<ELogicalInput>(Binding.Input);
			const int32 Rank = Inputs[Input].Rank;
			if (Inputs.Held(Input) && (Rank == -1 || Best <= Rank))
			{
				Skill = Binding.Skill;
				Taken = static_cast<int32>(Inputs[Input].Facing);
				Best = Rank;
			}
		}
		Facing = static_cast<float>(Taken);
		return Skill;
	}

	const FSkillRecord* FRefinedPlayer::AbilityRecord(int32 Skill) const
	{
		if (!Skills::IsCharacterSkill(Character, Skill))
		{
			return nullptr;
		}
		const int32 Level = Progress.Acquired.Indexed[static_cast<std::size_t>(Skill)];
		return Level != 0 ? Skills::LevelRecord(Skill, Level) : nullptr;
	}

	void FRefinedPlayer::RegenerateGauge()
	{
		if (0 < Gauge.BoostFrames)
		{
			--Gauge.BoostFrames;
		}
		// A skill in use holds it back, its timing starting over; so does her character's hold, once.
		if (Action() == PlayerAction::Skill || bGaugeRecoveryHeld || InFlight())
		{
			Gauge.Wait = static_cast<float>(Parameters.Int(Parameter::RecoveryTiming));
			bGaugeRecoveryHeld = false;
			return;
		}
		if (bGaugeHalted || Action() == PlayerAction::ItemRing)
		{
			return;
		}
		Gauge.Wait -= 1.0f;
		if (0.0f <= Gauge.Wait)
		{
			return;
		}
		Gauge.Wait = 0.0f;
		if (Gauge.MaxPower <= Gauge.Power)
		{
			return;
		}
		const FCombatSettings& Rules = Settings();
		const std::size_t Difficulty = static_cast<std::size_t>(Rules.Difficulty);
		const float Base = Difficulty < CombatTableData::PowRecoveryRates.size()
			? CombatTableData::PowRecoveryRates[Difficulty] : 6.0f;
		float Rate = 0 < Parameters.Int(Parameter::RecoveryOnTime) ? Base : 0.0f;
		// Her blessing and her accessories quicken it, then her ability adds its share (Oswald's another while he is
		// powered up).
		const auto AddShare = [&Rate](float Percent)
		{
			Rate += static_cast<float>(static_cast<int32>(Rate * Percent * 0.01f));
		};
		if (const FAttachedEffect* Quicken = HasEffect(EffectKind::PowQuicken) ? FindEffect(EffectKind::PowQuicken) : nullptr)
		{
			AddShare(Quicken->Values[0]);
		}
		if (Inventory.HasBonus(EquipmentBonus::PowRecovery))
		{
			Rate = static_cast<float>(static_cast<int32>((EquipmentBonus(EquipmentBonus::PowRecovery) * 0.01f + 1.0f)
				* Rate));
		}
		if (const FSkillRecord* Record = AbilityRecord(QuickRecoverySkill(Character)))
		{
			AddShare(static_cast<float>(Record->Values[0]));
		}
		constexpr int32 OswaldPoweredRecovery = 0xA5;
		if (const FSkillRecord* Record = StrikeJoltsCamera() ? AbilityRecord(OswaldPoweredRecovery) : nullptr)
		{
			AddShare(static_cast<float>(Record->Values[0]));
		}
		// Her endurance quickens it: by a 118th of what it is above 10.
		float Recovered = ((Endurance() - 10.0f) / 118.0f + 1.0f) * Rate;
		if (0 < Gauge.BoostFrames)
		{
			const float Share = static_cast<float>(Parameters.Int(Parameter::PhozonRate));
			Recovered += static_cast<float>(static_cast<int32>(Recovered * Share * 0.01f));
		}
		Gauge.Power += Recovered;
		if (Gauge.MaxPower < Gauge.Power)
		{
			Gauge.Power = Gauge.MaxPower;
		}
	}

	void FRefinedPlayer::RecoverPower(float Amount)
	{
		// Her blessing and her accessories give back more.
		if (const FAttachedEffect* Quicken = HasEffect(EffectKind::PowQuicken) ? FindEffect(EffectKind::PowQuicken) : nullptr)
		{
			Amount = (Quicken->Values[0] * 0.01f + 1.0f) * Amount;
		}
		if (Inventory.HasBonus(EquipmentBonus::PowRecovery))
		{
			Amount = static_cast<float>(static_cast<int32>((EquipmentBonus(EquipmentBonus::PowRecovery) * 0.01f + 1.0f)
				* Amount));
		}
		const float Power = Amount + Gauge.Power;
		Gauge.Power = Power < 0.0f ? 0.0f : (Gauge.MaxPower < Power ? Gauge.MaxPower : Power);
	}

	void FRefinedPlayer::RecoverPowerOnDamage(int32 Damage)
	{
		if (Parameters.Float(Parameter::RecoveryOnDamage) <= 0.0f)
		{
			return;
		}
		// A share of her most hit points taken gives back a measure of power, each time it is.
		const int32 Most = MostHitPoints();
		const int32 Share = Parameters.Int(Parameter::DamageShare);
		Gauge.DamageTaken += Damage;
		const int32 Threshold = static_cast<int32>(static_cast<float>(Share) * static_cast<float>(Most) * 0.01f);
		// The original loops forever on a threshold of none (a character of fewer than 100 most hit points), which no
		// character's growth reaches.
		if (Threshold <= 0)
		{
			return;
		}
		while (Threshold < Gauge.DamageTaken)
		{
			Gauge.DamageTaken -= Threshold;
			RecoverPower(static_cast<float>(Parameters.Int(Parameter::DamagePower)));
		}
	}

	void FRefinedPlayer::RecoverPowerOnGuard()
	{
		if (0.0f < Parameters.Float(Parameter::RecoveryOnGuard))
		{
			RecoverPower(Parameters.Float(Parameter::GuardPower));
		}
		// Gwendolyn's and Velvet's guard abilities bless her next attack's strikes, unless the blessing still holds.
		constexpr int32 GuardSkills[] = {0x72, -1, -1, -1, 0xB2};
		constexpr int32 GuardBlessings[] = {EffectKind::GuardStrike, -1, -1, -1, EffectKind::VelvetGuardStrike};
		constexpr int32 GuardBlessingFrames = 600;
		if (static_cast<uint32>(Character) >= 5u || GuardSkills[Character] == -1)
		{
			return;
		}
		const FSkillRecord* Record = AbilityRecord(GuardSkills[Character]);
		if (Record != nullptr && !HasEffect(GuardBlessings[Character]))
		{
			MakeEffect(GuardBlessings[Character], GuardBlessingFrames, {static_cast<float>(Record->Values[0]), 0.0f, 0.0f});
		}
	}

	void FRefinedPlayer::BoostGauge()
	{
		if (0 < Parameters.Int(Parameter::RecoveryOnPhozon))
		{
			Gauge.BoostFrames = Parameters.Int(Parameter::PhozonFrames);
		}
	}

	void FRefinedPlayer::AfterDodge(FHitRecord&)
	{
		if (0.0f < Parameters.Float(Parameter::RecoveryOnDodge) && Gauge.bDodgeArmed)
		{
			Gauge.bDodgeArmed = false;
			RecoverPower(static_cast<float>(Parameters.Int(Parameter::DodgePower)));
		}
	}

	void FRefinedPlayer::AfterHit(FHitRecord& Hit)
	{
		// What she has left to eat in turn goes back to her bag.
		if (0 <= Hit.Damage)
		{
			if (FFoodPallet* Queue = FoodInTurn())
			{
				Queue->PutBack();
				EndFoodInTurn();
			}
		}
		// A guarded strike (that did not crush the guard) gives back the guard's measure; any other her damage's.
		if ((Hit.Flags & HitFlag::GuardCrushed) == 0 && (Hit.Flags & HitFlag::Guarded) != 0)
		{
			RecoverPowerOnGuard();
			if (Hit.Attacker != nullptr && Hit.Attacker->AsShot() != nullptr)
			{
				if (const FSkillRecord* Record = AbilityRecord(GuardedShotPoints))
				{
					AddPhozonPoints(static_cast<float>(Record->Values[0]));
				}
			}
		}
		else
		{
			RecoverPowerOnDamage(Hit.Damage);
		}
		CountBlow(Hit);
		// Nearly felled, Mercedes is out of play a while.
		if (const FSkillRecord* Record = Hit.Attack != StatusHurt ? AbilityRecord(ShelteredWhenLow) : nullptr)
		{
			const int32 Frames = static_cast<int32>(static_cast<float>(Record->Values[1]) * 60.0f);
			if (HitPointShare() < static_cast<float>(Record->Values[0]) * 0.01f && InvincibleFrames < Frames)
			{
				InvincibleFrames = Frames;
			}
		}
		// Every boss gauge's clock may run again.
		if (Objects != nullptr)
		{
			Objects->Gauges().PlayerStruck();
			// What a shot does is its owner's.
			constexpr int32 MandragoraType = 18;
			const FRefinedObject* Striker = Hit.Attacker != nullptr && Hit.Attacker->AsShot() != nullptr ? Hit.Attacker->OwnedBy()
				: Hit.Attacker;
			if (Striker != nullptr && Striker->ObjectType == MandragoraType)
			{
				Objects->Trophies.StruckByMandragora(Progress);
			}
		}
	}
}
