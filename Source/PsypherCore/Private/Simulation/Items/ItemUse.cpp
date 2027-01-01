#include "Simulation/Items/ItemUse.h"

#include "Simulation/Combat/CombatTables.h"
#include "Simulation/Data/EquipmentData.h"
#include "Simulation/Data/ItemUseData.h"
#include "Simulation/EncounterScore.h"
#include "Simulation/Enemies/Ooze.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Presentation/Data/ItemIconAnimations.h"
#include "Simulation/Player/RefinedPlayer.h"
#include "Simulation/Items/WorldItem.h"
#include "Simulation/Props/Mandragora.h"
#include "Simulation/Shots/ItemShots.h"

#include <algorithm>

namespace Psypher
{
	namespace
	{
		/** The potions by item, each named by what it does. */
		namespace Potion
		{
			/** Hit points by the second value (twice and the poison cured when she is poisoned), and the antidote. */
			constexpr int32 Antidote = 375;
			/** A fire on the ground before the item; a freezing mist; a bottle's drain. */
			constexpr int32 Fire = 376, Mist = 377, Drain = 378;
			/** Hit points by the first value, and blessing 0x18 for the second value's seconds. */
			constexpr int32 HealAndBlessing18 = 379;
			/** A circle of three sparks for a while. */
			constexpr int32 SparkCircle = 380;
			/** Hit points by the first value. */
			constexpr int32 Healing = 382;
			/** A circle of sparks that lasts while they do. */
			constexpr int32 SparkStore = 383;
			/** A killing cloud above the item. */
			constexpr int32 KillerCloud = 385;
			/** A cursing cloud. */
			constexpr int32 CurseCloud = 387;
			/** Phozon points. */
			constexpr int32 PhozonPoints = 392;
			/** Every other item lying about turned into drops, or into phozons. */
			constexpr int32 IntoDrops = 384, IntoPhozons = 388;
			/** A burst (with its glow for a player); two rows of smoke; a row of stones; a whirlwind; phozons. */
			constexpr int32 Burst = 393, Smoke = 394, Stones = 396, Whirlwind = 397, Phozons = 398;
			/** The experience blessing, and hit points by the third value. */
			constexpr int32 ExperienceAndHeal = 399;
			/** An ooze that fights for whoever used it. */
			constexpr int32 Ooze = 403;
			/** Three killing clouds high above the item. */
			constexpr int32 KillerClouds = 404;
			/** A blessing each, of the kind named, for the seconds of the value its own set-up reads. */
			constexpr int32 Blessing12 = 381, Fortune = 386, StrikePower = 389, Toughness = 390, PowQuicken = 391,
				Blessing16 = 395, Blessing1C = 400, IceWard = 401, FireWard = 402;
		}

		/** The last of the drop tables: a reroll past them (none for its item) leaves the item as it is. */
		constexpr int32 LastDropTable = 0xAE;

		/** DROPITEM's parameters: the killing cloud's scale and height; the smoke's count, spacing, interval and
		 * scales. */
		namespace Parameter
		{
			constexpr std::size_t CloudScaleX = 0x95, CloudScaleY = 0x96, CloudHeight = 0x97;
			constexpr std::size_t SmokeCount = 0x90, SmokeSpacing = 0x91, SmokeInterval = 0x92, SmokeScaleStart = 0x93,
				SmokeScaleEnd = 0x94;
		}

		/** The step between floors a row or a cloud on the ground may climb. */
		constexpr float GroundStep = 320.0f;
		/** A potion's fire stands this far above the item. */
		constexpr float FireRise = -64.0f;
		/** The three killing clouds: their height above the item, and their spacing and delay. */
		constexpr float CloudsRise = -350.0f, CloudsSpacing = 400.0f;
		constexpr int32 CloudsDelay = 0x50;
		/** The stones' row: its least count, its spacing and its interval. */
		constexpr int32 StonesLeast = 10, StonesInterval = 6;
		constexpr float StonesSpacing = 50.0f;
		/** The kinds of item eaten as a meal. */
		constexpr int32 Meal = 1, Snack = 2, PotionKind = 6;
		/** The share of its most hit points an enemy heals by: a growth class 5 or 6 body, a boss by the difficulty,
		 * another. */
		constexpr float WholeHeal = 1.0f, OtherHeal = 0.2f;
		constexpr float BossHeal[] = {0.1f, 0.2f, 0.15f, 0.15f};

		template <typename FRow, std::size_t Count>
		const FRow* FindRow(const FRow (&Rows)[Count], int32 Item)
		{
			const auto Found = std::find_if(std::begin(Rows), std::end(Rows), [Item](const FRow& Row) { return Row.Item == Item; });
			return Found != std::end(Rows) ? &*Found : nullptr;
		}

		/** A potion's three values at a grade (none past the ninth). */
		std::array<float, 3> PotionValues(int32 Item, int32 Grade)
		{
			const EquipmentData::FPotion* Found = FindRow(EquipmentData::Potions, Item);
			if (Found == nullptr || static_cast<uint32>(Grade) >= 9u)
			{
				return {};
			}
			return {Found->Grades[Grade][0], Found->Grades[Grade][1], Found->Grades[Grade][2]};
		}

		/** The share of its most hit points an enemy's potion heals it by. */
		float EnemyHealShare(const FRefinedObject& User)
		{
			const FCharacterCombat* Row = FindCharacterCombat(User.ObjectType, User.Variant);
			const int32 Growth = Row != nullptr ? Row->GrowthTable() : -1;
			if (Growth == 5 || Growth == 6)
			{
				return WholeHeal;
			}
			if (User.BossRank() != EBossRank::None)
			{
				return BossHeal[static_cast<std::size_t>(User.CombatSettings().Difficulty)];
			}
			return OtherHeal;
		}
	}

	void FRefinedObject::UseItem(const FUsedItem& Used)
	{
		FRefinedObject& Holder = Used.Holder != nullptr ? *Used.Holder : *this;
		FRefinedPlayer* Player = AsPlayer();
		const int32 Item = Used.Item;
		const std::array<float, 3> Values = PotionValues(Item, Used.Grade);
		const auto [V0, V1, V2] = Values;
		// The item's place before it (the user's facing adds none), and the ways it and its user face.
		const std::array<float, 2> Before{Used.Place[0] + FacingX * 0.0f, Used.Place[1]};
		const std::array<float, 2> ItemWay{Used.Facing, 0.0f};
		// The shots strike for the user, a player's at their item's power.
		const auto Powered = [](FRefinedShot* Shot, float Power)
		{
			if (Shot != nullptr)
			{
				Shot->GivenPower = Power * 0.01f;
			}
		};
		const auto Lasting = [](FRefinedShot* Shot, float Seconds)
		{
			if (Shot != nullptr)
			{
				Shot->ExpireIn(static_cast<int32>(Seconds * 60.0f));
			}
		};
		const auto Bless = [this, &Values, &Used](int32 Kind, float Seconds)
		{
			MakeEffect(Kind, static_cast<int32>(Seconds * 60.0f), Values).Grade = Used.Grade;
		};
		const int32 Side = IsPlayer() ? 0 : 1;
		int32 Healed = 0;
		bool bMeal = false;

		const int32 Kind = ItemKind(Item);
		if (FEncounterScore* Score = Player != nullptr && Kind == PotionKind && Objects != nullptr ? Objects->Score() : nullptr)
		{
			Score->Count(EScoreTally::Potions);
		}
		if (Kind == Meal || Kind == Snack)
		{
			const ItemUseData::FMeal* Eaten = FindRow(ItemUseData::Meals, Item);
			if (Eaten == nullptr)
			{
				return;
			}
			Healed = Player != nullptr ? Player->EatMeal(*Eaten) : Eaten->Heal;
			bMeal = true;
		}
		else if (UsedItem::FirstSeed <= Item && Item <= UsedItem::LastSeed)
		{
			// A seed is planted where it is used, from its holder, and the item is gone.
			const int32 SeedKind = Item == UsedItem::LastSeed ? ItemShot::LastSeed : ItemShot::Seed;
			if (FRefinedShot* Seed = Holder.LaunchShot(SeedKind, {Used.Place[0] + Holder.FacingX * 0.0f, Used.Place[1]},
				{Holder.FacingX, 0.0f}))
			{
				// It flies as the item's icon's next animation.
				const int32 Icon = static_cast<std::size_t>(Item) < std::size(Presentation::ItemIconAnimations)
					? Presentation::ItemIconAnimations[Item] : -1;
				Seed->SetLookPose(10003, Icon + 1);
			}
			if (Used.Lying != nullptr)
			{
				Used.Lying->EndTask();
			}
			return;
		}
		else if (UsedItem::FirstFruit <= Item && Item <= UsedItem::LastFruit)
		{
			if (Player == nullptr)
			{
				return;
			}
			Healed = Player->EatFruit();
		}
		else
		{
			// A drink's look about its drinker.
			const auto Show = [this](int32 Look)
			{
				if (FStageEffect* Effect = RaiseCommonEffect(Look, true))
				{
					Effect->AttachAtCentre(*this, false, -1);
				}
			};
			constexpr int32 HealingLook = 0x1E3, PointsLook = 0x1E5, UnseenLook = 0x1E7;
			switch (Item)
			{
			case Potion::Antidote:
				Show(HealingLook);
				Healed = static_cast<int32>(V1);
				if (FAttachedEffect* Poison = FindEffect(EffectKind::Poison))
				{
					Healed *= 2;
					Poison->End();
				}
				Bless(EffectKind::Antidote, V0);
				break;
			case Potion::Fire:
			{
				FRefinedShot* Fire = LaunchGroundShot(ItemShot::Fire + Side, {Before[0], Used.Place[1] + FireRise}, ItemWay,
					0, 1.0f);
				Powered(Fire, V0);
				Lasting(Fire, static_cast<float>(static_cast<int32>(V1)));
				return;
			}
			case Potion::Mist:
			{
				FRefinedShot* Mist = LaunchGroundShot(ItemShot::Mist + Side, Before, {FacingX, 0.0f}, 0, 1.0f);
				Powered(Mist, V0);
				Lasting(Mist, static_cast<float>(static_cast<int32>(V1)));
				return;
			}
			case Potion::Drain:
				if (auto* Drain = static_cast<FDrainShot*>(LaunchGroundShot(ItemShot::Drain, Before, ItemWay, 0, 1.0f)))
				{
					Drain->SetDrain(static_cast<int32>(V0), static_cast<int32>(V1));
					Drain->GivenPower = V0 * 0.01f;
				}
				return;
			case Potion::HealAndBlessing18:
				Show(HealingLook);
				Healed = static_cast<int32>(V0);
				Bless(0x18, V1);
				break;
			case Potion::SparkCircle:
				SupersedeCircles();
				MakeEffect(EffectKind::SparkCircle, static_cast<int32>(V1 * 60.0f), Values).Grade = Used.Grade;
				return;
			case Potion::Blessing12: Bless(0x12, V1); return;
			case Potion::Healing:
				Show(HealingLook);
				Healed = static_cast<int32>(V0);
				break;
			case Potion::SparkStore:
				SupersedeCircles();
				MakeEffect(EffectKind::SparkStore, -1, Values).Grade = Used.Grade;
				return;
			case Potion::KillerCloud:
				if (FRefinedShot* Cloud = LaunchShot(ItemShot::KillerCloud + Side,
					{Before[0], Parameters.Float(Parameter::CloudHeight) + Used.Place[1]}, ItemWay))
				{
					Cloud->GivenPower = V0 * 0.01f;
					Lasting(Cloud, static_cast<float>(static_cast<int32>(V1)));
					Cloud->SetScale({Parameters.Float(Parameter::CloudScaleX), Parameters.Float(Parameter::CloudScaleY)});
				}
				return;
			case Potion::Fortune: Bless(EffectKind::Fortune, V2); return;
			case Potion::CurseCloud:
				if (auto* Cloud = static_cast<FCurseShot*>(LaunchGroundShot(ItemShot::CurseCloud + Side,
					{Used.Place[0] + Used.Facing * 0.0f, Used.Place[1]}, ItemWay, 0, 1.0f, 100000.0f, GroundStep)))
				{
					Cloud->SetAmount(static_cast<int32>(V0));
				}
				return;
			case Potion::StrikePower: Bless(EffectKind::StrikePower, V1); return;
			case Potion::Toughness: Bless(EffectKind::Toughness, V1); return;
			case Potion::PowQuicken:
				MakeEffect(EffectKind::PowQuicken, static_cast<int32>(static_cast<float>(static_cast<int32>(V2 * 60.0f))),
					Values).Grade = Used.Grade;
				return;
			case Potion::PhozonPoints:
				Show(PointsLook);
				AddPhozonPoints(static_cast<float>(static_cast<int32>(V0)));
				return;
			case Potion::Burst:
				if (FRefinedShot* Burst = LaunchGroundShot(ItemShot::Burst + Side, Before, ItemWay, 0, 1.0f, 100000.0f,
					GroundStep))
				{
					Burst->GivenPower = V1 * 0.01f;
				}
				if (Player != nullptr)
				{
					Lasting(LaunchGroundShot(ItemShot::BurstGlow, Before, ItemWay, 0, 1.0f), V0);
				}
				return;
			case Potion::Smoke:
			{
				// Two rows of smoke along the ground from the item, each way, growing as they go.
				const int32 Least = static_cast<int32>(Parameters.Float(Parameter::SmokeCount));
				const int32 Count = static_cast<int32>(static_cast<float>(Least) * V1 * 0.01f) + Least;
				const float First = Parameters.Float(Parameter::SmokeScaleStart);
				const float Growth = (Parameters.Float(Parameter::SmokeScaleEnd) - First) / static_cast<float>(Count);
				const int32 Interval = static_cast<int32>(Parameters.Float(Parameter::SmokeInterval));
				const float Across = static_cast<float>(static_cast<int32>(Parameters.Float(Parameter::SmokeSpacing)))
					* Holder.FacingX;
				for (const float Way : {Across, -Across})
				{
					std::vector<FRefinedShot*> Made;
					LaunchGroundRow(ItemShot::Smoke + Side, Used.Place, Way, GroundStep, First, Growth, Count, 0,
						Interval, Way == Across ? 0 : 1, &Made);
					if (Player != nullptr)
					{
						for (FRefinedShot* Smoke : Made)
						{
							Powered(Smoke, V0);
						}
					}
				}
				return;
			}
			case Potion::Blessing16:
				Show(UnseenLook);
				Bless(0x16, V0);
				return;
			case Potion::Stones:
			{
				const int32 Count = static_cast<int32>(V1 * 10.0f * 0.01f) + StonesLeast;
				std::vector<FRefinedShot*> Made;
				LaunchGroundRow(ItemShot::StoneRow + Side, Used.Place, Holder.FacingX * StonesSpacing, GroundStep, 1.0f, 0.0f,
					Count, 0, StonesInterval, 1, &Made);
				if (Player != nullptr)
				{
					for (FRefinedShot* Stone : Made)
					{
						Powered(Stone, V0);
					}
				}
				return;
			}
			case Potion::Whirlwind:
				if (FRefinedShot* Wind = LaunchGroundShot(ItemShot::Whirlwind,
					{Body.Motion.Position[0] + FacingX * 0.0f, Body.Motion.Position[1]}, ItemWay, 0, 1.0f))
				{
					Wind->GivenPower = V0 * 0.01f;
					Lasting(Wind, V1);
				}
				return;
			case Potion::Phozons:
				if (Used.Lying != nullptr)
				{
					Used.Lying->ReleasePhozons(1.0f, static_cast<int32>(V0), static_cast<int32>(V0), nullptr, true);
				}
				else
				{
					ReleasePhozons(1.0f, static_cast<int32>(V0), static_cast<int32>(V0), &Used.Place, true);
				}
				return;
			case Potion::ExperienceAndHeal:
				Show(HealingLook);
				Bless(EffectKind::Experience, V2);
				Healed = static_cast<int32>(V2);
				break;
			case Potion::Blessing1C: Bless(0x1C, V0); return;
			case Potion::IceWard: Bless(EffectKind::IceWard, V0); return;
			case Potion::FireWard: Bless(EffectKind::FireWard, V0); return;
			case Potion::IntoDrops:
			case Potion::IntoPhozons:
				TurnLyingItems(Used.Lying, static_cast<int32>(V0) - 1, Item == Potion::IntoPhozons);
				return;
			case Potion::Ooze:
				if (FRefinedEnemy* Poured = Objects != nullptr
					? Objects->MakeActor(FOoze::Type, FOoze::Poured, *this, Used.Place, Holder.FacingX) : nullptr)
				{
					constexpr int32 Entry = 1;
					Poured->SetEntranceMode(Entry);
					static_cast<FOoze*>(Poured)->MarkPoured();
					Poured->Group = Holder.Group;
					Objects->Battle().FightBeside(*Poured);
				}
				return;
			case Potion::KillerClouds:
			{
				const float Height = Used.Place[1] + CloudsRise;
				const float X = FacingX * 0.0f + Used.Place[0];
				int32 Delay = 0;
				for (const float Offset : {0.0f, CloudsSpacing, -CloudsSpacing})
				{
					FRefinedShot* Cloud = LaunchShot(ItemShot::KillerCloud + Side, {X + Offset, Height}, ItemWay, Delay);
					// An enemy's clouds strike at the potion's power; a player's at their own.
					if (Cloud != nullptr && Player == nullptr)
					{
						Cloud->GivenPower = V0 * 0.01f;
					}
					Delay = CloudsDelay;
				}
				return;
			}
			default:
				return;
			}
		}

		if (Healed < 1)
		{
			return;
		}
		if (IsEnemy())
		{
			// An enemy heals a share of its most hit points instead (of its boss gauge's bar while it keeps a reserve).
			const float Share = EnemyHealShare(*this);
			Healed = static_cast<int32>(static_cast<float>(MostHitPoints()) * Share);
			const FBossGauge* Gauge = Objects != nullptr ? Objects->Gauges().Of(*this) : nullptr;
			if (Gauge != nullptr && 0 < Gauge->ReserveMost && 0 < Gauge->BarMost)
			{
				Healed = static_cast<int32>(static_cast<float>(Gauge->BarMost) * Share);
			}
		}
		if (bMeal && Player != nullptr)
		{
			Player->KeepHeal(Healed);
		}
		Heal(Healed);
	}

	int32 PortionsLeft(int32 Item)
	{
		constexpr int32 FoodKind = 1;
		int32 Portions = 0;
		for (; ItemKind(Item) == FoodKind; Item = ItemUseData::Uses[Item].Emptied)
		{
			++Portions;
		}
		return Portions;
	}

	void FRefinedObject::LeaveCurse(const FRefinedShot& Cloud, bool bLanded)
	{
		const int32 Side = IsPlayer() ? 0 : 1;
		if (bLanded || Cloud.Kind() != ItemShot::CurseCloud + Side)
		{
			return;
		}
		FRefinedShot* Left = LaunchShot(ItemShot::CurseLeft + Side, Cloud.Body.Motion.Position, {Cloud.Facing(), 0.0f});
		if (Left == nullptr)
		{
			return;
		}
		if (Objects != nullptr)
		{
			Objects->Camera().Sequence.Shake.QueuePreset(ECameraShakeAxis::Vertical, 0);
		}
		static_cast<FCurseShot*>(Left)->SetAmount(static_cast<const FCurseShot&>(Cloud).Amount());
	}

	void FRefinedObject::TurnLyingItems(const FRefinedObject* Used, int32 Grade, bool bIntoPhozons)
	{
		if (Objects == nullptr)
		{
			return;
		}
		constexpr int32 Flash = 0x1E0;
		const std::size_t Column = static_cast<std::size_t>(std::clamp(Grade, 0, 8));
		const auto Table = [Column](int32 Item)
		{
			const auto* Row = std::ranges::find(ItemUseData::Rerolls, Item, &ItemUseData::FReroll::Item);
			return Row != std::end(ItemUseData::Rerolls) ? Row->Tables[Column] : -1;
		};
		const auto Worth = [Column](int32 Item)
		{
			const auto* Row = std::ranges::find(ItemUseData::Phozons, Item, &ItemUseData::FPhozonWorth::Item);
			return Row != std::end(ItemUseData::Phozons) ? static_cast<int32>(Row->Phozons[Column]) : -1;
		};
		// Those about as it is drunk: what they turn into is not turned again. Only one lying still, falling or
		// settling, a mandragora not marching, and none held.
		const std::vector<FRefinedObject*> About = Objects->Objects();
		for (FRefinedObject* Object : About)
		{
			if (Object == Used || Object->Ended()
				|| (Object->ObjectType != FWorldItem::Type && Object->ObjectType != FMandragora::Type))
			{
				continue;
			}
			const uint16 Now = Object->Action();
			if ((Now != ObjectAction::Idle && Now != ObjectAction::Fall && Now != ObjectAction::Down)
				|| (Object->ObjectType == FMandragora::Type && Object->HasEffect(EffectKind::March)))
			{
				continue;
			}
			const int32 Item = static_cast<const FWorldItem*>(Object)->Item();
			const auto Flashes = [Object]
			{
				if (FStageEffect* Raised = Object->RaiseCommonEffect(Flash, true))
				{
					Raised->Place = Object->Body.Motion.Position;
				}
			};
			if (bIntoPhozons)
			{
				Flashes();
				if (const int32 Phozons = Worth(Item); 0 < Phozons)
				{
					Object->ReleasePhozons(1.0f, Phozons, Phozons, nullptr, true);
					Object->EndTask();
				}
				continue;
			}
			// Its table rolled at the player's rate, as a fallen enemy's is, and its drops let fall where it lay.
			FActorDrops Rolled;
			Rolled.Table = Table(Item);
			if (0 <= Rolled.Table && Rolled.Table <= LastDropTable)
			{
				Object->EndTask();
				const FRefinedObject* Player = Objects->Player();
				Rolled.PrepareRelease(Random, Player != nullptr ? Player->DropRate() : 1.0f, 1.0f, false, Parameters, {}, {},
					Settings().GuaranteedDrops, Settings().Balance.DropBonuses);
				Object->IssueDrops(Rolled.Items, false);
			}
			Flashes();
		}
	}
}
