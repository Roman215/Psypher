#include "Simulation/Player/RefinedPlayer.h"

#include "Simulation/Combat/Buffs.h"
#include "Simulation/Data/EquipmentData.h"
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
			/** The invincibility after getting up, which a rise from a fall gives too. */
			constexpr std::size_t WakeUpInvincible = 372;
		}

		/** Each character's ability that raises what her accessories give: Gwendolyn's 122, and every character's
		 * sixteenth on from it. */
		int32 EquipmentSkill(int32 Character)
		{
			return static_cast<uint32>(Character) < 5u ? Character * 16 + 0x7A : -1;
		}

		constexpr int32 HitPointsAtMost = 9999;

		/** The bonuses of the accessory an item is (its kinds and values), or none. */
		const EquipmentData::FAccessory* AccessoryOf(const FInventoryItem* Item)
		{
			const int32 Index = Item != nullptr ? Item->Item - EquipmentData::FirstItem : -1;
			return static_cast<uint32>(Index) < std::size(EquipmentData::Accessories)
				? &EquipmentData::Accessories[static_cast<std::size_t>(Index)] : nullptr;
		}
	}

	float FRefinedPlayer::EquipmentBonus(int32 Kind) const
	{
		float Value = Inventory.BonusValue(Kind);
		if (const FSkillRecord* Record = AbilityRecord(EquipmentSkill(Character)))
		{
			Value *= static_cast<float>(Record->Values[0]) * 0.01f + 1.0f;
		}
		return Value;
	}

	bool FRefinedPlayer::WearAccessory(uint16 Serial, int32 Place)
	{
		const FInventoryItem* Item = Inventory.FindSerial(Serial);
		if (Item == nullptr)
		{
			return false;
		}
		const float Share = HitPointShare();
		if (!Inventory.Wear(*Item, Place))
		{
			return false;
		}
		// Each of its bonuses that rises her from a fall counts one more.
		if (const EquipmentData::FAccessory* Accessory = AccessoryOf(Item))
		{
			for (int32 Bonus = 0; Bonus < 2; ++Bonus)
			{
				if (Accessory->Kinds[Bonus] == EquipmentBonus::Revive)
				{
					FAttachedEffect& Effect = MakeEffect(EffectKind::Revive, -1, {Accessory->Values[Bonus], 0.0f, 0.0f});
					++static_cast<FReviveEffect&>(Effect).Count;
				}
			}
		}
		KeepHitPointShare(Share);
		return true;
	}

	bool FRefinedPlayer::PutOn(int32 Item, int32 Place)
	{
		if (!Inventory.Receive({Item}, Progress, {}, Parameters))
		{
			return false;
		}
		const auto Items = Inventory.Items();
		const auto Stored = std::find_if(Items.rbegin(), Items.rend(),
			[Item](const FInventoryItem& Record) { return Record.Item == Item; });
		return Stored != Items.rend() && WearAccessory(Stored->Serial, Place);
	}

	bool FRefinedPlayer::TakeOffAccessory(uint16 Serial)
	{
		const FInventoryItem* Item = Inventory.FindSerial(Serial);
		if (Item == nullptr)
		{
			return false;
		}
		const float Share = HitPointShare();
		if (!Inventory.TakeOff(*Item))
		{
			return false;
		}
		if (const EquipmentData::FAccessory* Accessory = AccessoryOf(Item))
		{
			for (int32 Bonus = 0; Bonus < 2; ++Bonus)
			{
				FAttachedEffect* Effect = Accessory->Kinds[Bonus] == EquipmentBonus::Revive
					? FindEffect(EffectKind::Revive) : nullptr;
				if (Effect != nullptr && --static_cast<FReviveEffect*>(Effect)->Count == 0)
				{
					Effect->End();
				}
			}
		}
		KeepHitPointShare(Share);
		return true;
	}

	void FRefinedPlayer::CountRevives()
	{
		const int32 Count = Inventory.Revives();
		if (Count == 0)
		{
			if (FAttachedEffect* Effect = FindEffect(EffectKind::Revive))
			{
				Effect->End();
			}
			return;
		}
		static_cast<FReviveEffect&>(MakeEffect(EffectKind::Revive, -1)).Count = Count;
	}

	float FRefinedPlayer::AttackPower() const
	{
		float Value = CurrentStatus.Attack;
		if (Inventory.HasBonus(EquipmentBonus::AttackWhenHurt))
		{
			Value += Value * EquipmentBonus(EquipmentBonus::AttackWhenHurt) * 0.01f * (1.0f - HitPointShare());
		}
		if (Inventory.HasBonus(EquipmentBonus::Attack))
		{
			Value += EquipmentBonus(EquipmentBonus::Attack);
		}
		return Value;
	}

	float FRefinedPlayer::DefencePower() const
	{
		float Value = CurrentStatus.Defence;
		if (Inventory.HasBonus(EquipmentBonus::Defence))
		{
			Value += EquipmentBonus(EquipmentBonus::Defence);
		}
		return Value;
	}

	float FRefinedPlayer::Endurance() const
	{
		float Value = CurrentStatus.Endurance + static_cast<float>(EnduranceBonus);
		if (Inventory.HasBonus(EquipmentBonus::Endurance))
		{
			Value += EquipmentBonus(EquipmentBonus::Endurance);
		}
		return Value;
	}

	float FRefinedPlayer::GuardDamageCut() const
	{
		return ((Endurance() + -10.0f) * 0.3f) / 118.0f;
	}

	float FRefinedPlayer::CurrentLuck() const
	{
		float Value = Luck + static_cast<float>(LuckBonus);
		if (const FAttachedEffect* Fortune = FindEffect(EffectKind::Fortune))
		{
			Value += Fortune->Values[0];
		}
		if (Inventory.HasBonus(EquipmentBonus::Luck))
		{
			Value += EquipmentBonus(EquipmentBonus::Luck);
		}
		return Value;
	}

	int32 FRefinedPlayer::MostHitPoints() const
	{
		int32 Most = CurrentStatus.MaxHitPoints;
		// The hardest difficulty takes none of her bonuses.
		if (Settings().Difficulty != EDifficulty::Hardest)
		{
			Most += EatenHitPoints + HitPointsBonus;
			if (Inventory.HasBonus(EquipmentBonus::MostHitPoints))
			{
				const float Raise = EquipmentBonus(EquipmentBonus::MostHitPoints);
				Most = static_cast<int32>(static_cast<float>(Most) + static_cast<float>(Most) * Raise * 0.01f);
			}
		}
		return std::min(Most, HitPointsAtMost);
	}

	void FRefinedPlayer::PullAbout()
	{
		constexpr std::size_t RangeX = 0x19C, RangeY = 0x19D, Power = 0x19E;
		// No zone is made while the objects are paused.
		if (Objects == nullptr || Objects->Paused())
		{
			return;
		}
		const float Across = Parameters.Float(RangeX), Up = Parameters.Float(RangeY);
		const float Box[4] = {std::min(-Across, Across), std::min(-Up, Up), std::max(-Across, Across), std::max(-Up, Up)};
		// The box placed by her body's matrix: its four corners' extent (within the stage's bounds).
		const auto& M = BodySprite.Matrix.Rows;
		const auto X = [&M](float Left, float Top) { return M[3][0] + Left * M[0][0] + Top * M[1][0]; };
		const auto Y = [&M](float Left, float Top) { return M[3][1] + Left * M[0][1] + Top * M[1][1]; };
		const std::array<float, 4> Xs = {X(Box[0], Box[1]), X(Box[2], Box[1]), X(Box[2], Box[3]), X(Box[0], Box[3])};
		const std::array<float, 4> Ys = {Y(Box[0], Box[1]), Y(Box[2], Box[1]), Y(Box[2], Box[3]), Y(Box[0], Box[3])};
		FStrikeBox Area{100000.0f, 100000.0f, -100000.0f, -100000.0f, 0.0f};
		for (std::size_t Corner = 0; Corner < 4; ++Corner)
		{
			Area.X0 = std::min(Xs[Corner], Area.X0);
			Area.Y0 = std::min(Ys[Corner], Area.Y0);
			Area.X1 = std::max(Xs[Corner], Area.X1);
			Area.Y1 = std::max(Ys[Corner], Area.Y1);
		}
		FForceZone Zone;
		Zone.Point = Body.Motion.Position;
		Zone.Power = Parameters.Float(Power);
		Zone.Area = Area;
		Zone.Owner = this;
		Objects->AddForceZone(Zone);
	}

	void FRefinedPlayer::UpdatePosition()
	{
		// A heavy accessory adds its weight to her fall and keeps her low (not on a stage flown through, nor in her finishing art).
		if (Inventory.HasBonus(EquipmentBonus::Heavy) && !InFinishingArt() && (Objects == nullptr || !Objects->Flown()))
		{
			constexpr std::size_t AddedGravity = 0x177;
			Gravity = Parameters.Float(AddedGravity) + Gravity;
			ObjectFlags[1] |= Object1::RefusesDown;
		}
		Integrate();
	}

	float FRefinedPlayer::DropRate() const
	{
		float Rate = 1.0f;
		if (const FAttachedEffect* Fortune = HasEffect(EffectKind::Fortune) ? FindEffect(EffectKind::Fortune) : nullptr)
		{
			Rate = Fortune->Values[1] - 1.0f;
			Rate = Rate + 1.0f;
		}
		if (Inventory.HasBonus(EquipmentBonus::DropRate))
		{
			Rate = Rate + EquipmentBonus(EquipmentBonus::DropRate) + -1.0f;
		}
		return Rate;
	}

	void FRefinedPlayer::GiveLearnedRise()
	{
		constexpr int32 RiseSkill = 0xA0;
		if (const FSkillRecord* Record = AbilityRecord(RiseSkill))
		{
			MakeEffect(EffectKind::Rescue, -1, {static_cast<float>(Record->Values[0]) * 0.01f, 0.0f, 0.0f});
		}
	}

	void FRefinedPlayer::RiseFromFall()
	{
		const int32 Invincible = Parameters.Int(Parameter::WakeUpInvincible);
		// A rescue first: its share of her most hit points, then it ends.
		if (FAttachedEffect* Rescue = FindEffect(EffectKind::Rescue))
		{
			Heal(static_cast<int32>(static_cast<float>(MostHitPoints()) * Rescue->Values[0]), true, true);
			InvincibleFrames = Invincible;
			Rescue->End();
			return;
		}
		FReviveEffect* Revive = static_cast<FReviveEffect*>(FindEffect(EffectKind::Revive));
		if (Revive == nullptr || Revive->Count <= 0)
		{
			return;
		}
		InvincibleFrames = Invincible;
		// The worn bonus of the least rise is used up with its accessory, while the worn ones still count as many.
		int32 Count = 0, Place = -1;
		float Least = 100000.0f;
		for (int32 Worn = 0; Worn < 3; ++Worn)
		{
			const EquipmentData::FAccessory* Accessory = AccessoryOf(Inventory.WornIn(Worn));
			if (Accessory == nullptr)
			{
				continue;
			}
			for (int32 Bonus = 0; Bonus < 2; ++Bonus)
			{
				if (Accessory->Kinds[Bonus] != EquipmentBonus::Revive)
				{
					continue;
				}
				++Count;
				if (Place == -1 || Accessory->Values[Bonus] < Least)
				{
					Place = Worn;
					Least = Accessory->Values[Bonus];
				}
			}
		}
		if (Place != -1 && Revive->Count <= Count)
		{
			Inventory.Remove(Inventory.WornIn(Place)->Serial);
			if (Settings().AccessoryRise == EAccessoryRise::Recount)
			{
				Inventory.CountWorn();
			}
			Heal(static_cast<int32>(Least), true, true);
		}
		--Revive->Count;
	}
}
