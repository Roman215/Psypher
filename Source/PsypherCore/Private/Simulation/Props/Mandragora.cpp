#include "Simulation/Props/Mandragora.h"

#include "Simulation/Combat/AttachedEffects.h"
#include "Simulation/Combat/HitRecord.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/RefinedPlayer.h"
#include "Simulation/Player/Skills.h"
#include "Simulation/Shots/RefinedShot.h"

#include "../Combat/CombatRandom.h"
#include "../Objects/ObjectFlags.h"
#include "../Player/Mercedes.h"

#include <algorithm>

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		/** The variants' items, the one whose strikes heal her while it marches, and the one of two moods. */
		constexpr int32 Items[FMandragora::Variants] = {249, 245, 246, 247, 248};
		constexpr int32 Healer = 245, Moody = 248;
		/** A variant's poses, twelve each from its first: in the ground and looking out of it, springing out, digging
		 * itself in, asleep and looking out, waking, standing, walking and turning back. */
		constexpr int32 PosesEach = 12, BuriedPose = 5, LooksOutPose = 6, SpringPose = 7, DigPose = 8, AsleepPose = 9,
			SleeperLooksPose = 10, WalkPose = 11, TurnPose = 12, StandPose = 13, WakePose = 14;
		/** The moody one's: standing, standing roused, walking (roused, five after), roused as it walks. */
		constexpr int32 MoodyStand = 0x3D, RousedStand = 0x42, MoodyWalk = 0x3B, RousedWalk = 5, Rouses = 0x40;

		/** How long it stays out of the ground, and the march's hold on it. */
		constexpr int32 FramesOut = 600;
		/** The march's shots' first attack, of five. */
		constexpr uint32 MarchAttack = 0x3D3, MarchAttacks = 5;
		/** What it strikes with: roused, turning back unroused; marching, walking and turning back, by its item. */
		constexpr int32 RousedAttack = 0xC3, TurnAttack = 0xC2;
		constexpr int32 FirstOfItems = 245;
		constexpr int32 WalkAttacks[FMandragora::Variants] = {206, 208, 210, 212, 204};
		constexpr int32 TurnAttacks[FMandragora::Variants] = {207, 209, 211, 213, 205};
		constexpr int32 HealShare = 15;
		/** How fast she lands to shake it out. */
		constexpr std::size_t ShakingFall = 0x99;

		/** Something she lacks and how likely it leaves it. */
		struct FGift
		{
			int32 Item;
			float Weight;
		};
	}

	FMandragora::FMandragora(const FSpriteAnimationSet& MandragoraAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 Kind, bool bStartsInGround)
		: FWorldItem(MandragoraAnimations, InParameters, InRandom, Type), bInGround(bStartsInGround)
	{
		Variant = Kind;
		Sign = ERadarSign::Shape;
		BecomeItem(0 <= Kind && Kind < Variants ? Items[Kind] : Items[0]);
	}

	int32 FMandragora::VariantOf(int32 Item)
	{
		const auto Found = std::ranges::find(Items, Item);
		return Found == std::end(Items) ? 0 : static_cast<int32>(Found - Items);
	}

	bool FMandragora::IsBuried() const
	{
		const uint16 Step = Sequence.Steps()[1];
		return Action() == Life && (Step == EStep::Buried || Step == EStep::Asleep);
	}

	bool FMandragora::MayBeTaken() const
	{
		return Action() != Life && FWorldItem::MayBeTaken();
	}

	void FMandragora::Forget(const FRefinedObject& Gone)
	{
		FWorldItem::Forget(Gone);
		if (Leader == &Gone)
		{
			Leader = nullptr;
		}
	}

	void FMandragora::ShakeCamera()
	{
		if (Objects != nullptr)
		{
			Objects->Camera().Sequence.Shake.QueuePreset(ECameraShakeAxis::Vertical, 0);
		}
	}

	void FMandragora::PlayerNear(const FRefinedPlayer& Player)
	{
		if (!IsBuried())
		{
			return;
		}
		if (Player.Grounded() && !Player.Body.Ground.PreviouslyGrounded)
		{
			const float Hard = Parameters.Float(ShakingFall);
			if (Hard <= Player.Body.Ground.VerticalVelocity || Hard <= Player.Body.Ground.LandingSpeed)
			{
				ShakeCamera();
				bDugUp = true;
			}
		}
		if (Player.Grounded())
		{
			bPlayerNear = true;
			if (!bPlayerWasNear)
			{
				bLookOut = true;
			}
		}
	}

	void FMandragora::RunActions()
	{
		bool bFirstPass = true;
		Sequence.Update([this, &bFirstPass](ESequencePhase Phase)
		{
			if (Phase != ESequencePhase::Step)
			{
				return true;
			}
			constexpr uint32 Pushless = 1u << 9, Twenty = 1u << 20, Unstruck = 1u << 23, First = 1u << 0, Five = 1u << 5;
			ObjectFlags[0] |= Pushless | Twenty | Unstruck;
			ObjectFlags[1] |= First | Five;
			if (bFirstPass)
			{
				bFirstPass = false;
				bPlayerWasNear = bPlayerNear;
				bPlayerNear = false;
			}
			if (Action() == Life)
			{
				Live();
			}
			else
			{
				RunDropAction();
			}
			return true;
		});
	}

	void FMandragora::DrawPass()
	{
		if (Action() == Life)
		{
			const uint16 Step = Sequence.Steps()[1];
			const bool bBehind = Step == EStep::Buried || Step == EStep::DigsIn || Step == EStep::Asleep
				|| Step == EStep::Returns;
			constexpr int32 BehindLayer = 2;
			DrawLayer = bBehind ? BehindLayer : LaneLayer;
		}
		FWorldItem::DrawPass();
	}

	void FMandragora::ActionChanging(uint16 Next)
	{
		FWorldItem::ActionChanging(Next);
		// Coming to rest, its sign on the radar is another, its animation played on from where it is.
		if (Next == ObjectAction::Idle)
		{
			Sign = ERadarSign::Mark;
			PlayAnimation(BodySprite.Animation, BodySprite.TimeUnlooped, false);
		}
	}

	void FMandragora::Rest()
	{
		constexpr int32 Nobody = 2;
		Group = Nobody;
		FWorldItem::Rest();
		if (bInGround)
		{
			bInGround = false;
			Group = 0;
			Request(Life);
		}
		if (Marches())
		{
			Request(Life);
		}
	}

	void FMandragora::Live()
	{
		constexpr uint32 StrikesAny = 1u << 21, Buried = 1u << 14, AsleepMark = 1u << 10;
		const int32 Poses = Variant * PosesEach;
		ObjectFlags[0] |= StrikesAny;
		if (!Marches())
		{
			Group = 0;
		}
		else if (Leader != nullptr)
		{
			Group = Leader->Group;
		}
		if (0 < OutFrames)
		{
			--OutFrames;
		}
		const uint16 Step = Sequence.Steps()[1];
		if (Objects != nullptr && std::exchange(HintStep, Step) != Step)
		{
			constexpr float HintAbove = -32.0f;
			if (!IsBuried())
			{
				Objects->Hints.LetGo(*this);
			}
			else if (!Objects->InLesson())
			{
				HangHint(HintNumber::Mandragora, HintAbove);
			}
		}
		switch (Step)
		{
		case EStep::Start:
			Sign = ERadarSign::Shape;
			if (Marches())
			{
				OutFrames = FramesOut;
				Sequence.SetStep(1, EStep::Stands);
				return;
			}
			bDugUp = false;
			Sequence.SetStep(1, bStartsAsleep || Random.Next() % 100 < 10 ? EStep::Asleep : EStep::Buried);
			return;
		case EStep::Buried:
			ObjectFlags[1] |= Buried;
			ObjectFlags[2] |= Object2::OffRadar;
			LieBuried(Poses + BuriedPose, Poses + LooksOutPose, EStep::Springs);
			return;
		case EStep::Springs:
		case EStep::Wakes:
			if (Sequence.OnEntry(1, true) && Step == EStep::Springs)
			{
				LeaveGift();
			}
			OutFrames = FramesOut;
			ObjectFlags[1] |= Buried;
			if (Step == EStep::Wakes)
			{
				Sign = ERadarSign::Shape;
			}
			ChangeAnimation(Poses + (Step == EStep::Springs ? SpringPose : WakePose));
			if (AnimationEnded())
			{
				Sequence.SetStep(1, EStep::Stands);
			}
			return;
		case EStep::DigsIn:
			ObjectFlags[1] |= Buried;
			Sign = ERadarSign::Mark;
			if (Sequence.OnEntry(1, true))
			{
				bDugUp = false;
				SetAnimation(Poses + DigPose);
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(1, EStep::Asleep);
			}
			return;
		case EStep::Asleep:
			ObjectFlags[1] |= Buried;
			Sign = ERadarSign::Mark;
			ObjectFlags[2] |= AsleepMark;
			LieBuried(Poses + AsleepPose, Poses + SleeperLooksPose, EStep::Wakes);
			return;
		case EStep::Stands:
			Stand(Poses + StandPose);
			return;
		case EStep::Walks:
			Walk(Poses + WalkPose);
			return;
		case EStep::TurnsBack:
			TurnBack(Poses + TurnPose);
			return;
		case EStep::Returns:
			ObjectFlags[1] |= Buried;
			ObjectFlags[2] |= AsleepMark;
			if (Sequence.OnEntry(1, true))
			{
				bDugUp = false;
				Random.Next();
				Sequence.SetStep(1, EStep::DigsIn);
				return;
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(1, EStep::Buried);
			}
			return;
		default:
			return;
		}
	}

	void FMandragora::LieBuried(int32 Pose, int32 LooksOut, uint16 Out)
	{
		if (Sequence.OnEntry(1, true))
		{
			SetAnimation(Pose);
		}
		if (Marches() || bDugUp)
		{
			Sequence.SetStep(1, Out);
		}
		switch (Sequence.Steps()[2])
		{
		case 0:
			ChangeAnimation(Pose);
			if (bLookOut)
			{
				bLookOut = false;
				Sequence.SetStep(2, 1);
			}
			return;
		case 1:
			if (Sequence.OnEntry(2, true))
			{
				SetAnimation(LooksOut);
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(2, 0);
			}
			return;
		default:
			return;
		}
	}

	void FMandragora::Stand(int32 Pose)
	{
		const bool bMarches = Marches();
		if (Sequence.OnEntry(1, true))
		{
			if (Item() == Moody)
			{
				Pose = bRoused ? RousedStand : MoodyStand;
				bRoused = false;
			}
			ChangeAnimation(Pose);
			StepFrames = bMarches ? 10 : 30;
		}
		if (!bMarches && OutFrames == 0)
		{
			Sequence.SetStep(1, EStep::DigsIn);
			return;
		}
		if (0 < StepFrames)
		{
			--StepFrames;
		}
		if (StepFrames == 0)
		{
			Sequence.SetStep(1, static_cast<uint16>(Combat::WeightedPick(Random, {EStep::Walks, EStep::TurnsBack},
				{0x7FFF, 0x7FFF}, 0xFFFE)));
		}
	}

	void FMandragora::Walk(int32 Pose)
	{
		constexpr float Pace = 4.0f;
		const bool bMarches = Marches();
		const bool bMoody = Item() == Moody;
		if (Sequence.OnEntry(1, true))
		{
			if (bMoody)
			{
				bRoused = Random.Next() % 100 < 50;
				Pose = MoodyWalk + (bRoused ? RousedWalk : 0);
			}
			ChangeAnimation(Pose);
			StepFrames = static_cast<int32>(Random.Next() & (bMarches ? 0x3Fu : 0xFFu)) + 30;
		}
		VelocityX = FacingX * Pace;
		if (bMoody && !bRoused && (StepFrames & 0x3F) == 0)
		{
			bRoused = Random.Next() % 100 < 20;
			if (bRoused)
			{
				ChangeAnimation(Rouses);
			}
		}
		if (0 < StepFrames)
		{
			--StepFrames;
		}
		if (StepFrames == 0)
		{
			if (!bMarches)
			{
				Sequence.SetStep(1, static_cast<uint16>(Combat::WeightedPick(Random, {EStep::Stands, EStep::TurnsBack},
					{0x7FFF, 0x7FFF}, 0xFFFE)));
			}
			else
			{
				// Marching, toward the nearest enemy.
				FActorQuery Query;
				Query.Source = this;
				Query.Admits = FActorQuery::Airborne | FActorQuery::Down | FActorQuery::OffView | FActorQuery::Status5
					| FActorQuery::Attached | FActorQuery::Status3;
				const FRefinedObject* Enemy = Objects != nullptr ? Objects->Query(Query) : nullptr;
				Sequence.SetStep(1, Enemy != nullptr && NotFacing(Enemy) ? EStep::TurnsBack : EStep::Walks);
			}
		}
		else if ((Body.Motion.ContactFlags & (Contact::WallLeft | Contact::WallRight)) != 0)
		{
			Sequence.SetStep(1, EStep::TurnsBack);
		}
		if (bRoused)
		{
			AttackId = RousedAttack;
		}
		else if (bMarches)
		{
			AttackId = WalkAttacks[Item() - FirstOfItems];
		}
	}

	void FMandragora::TurnBack(int32 Pose)
	{
		constexpr float Leap = 12.0f;
		AttackId = bRoused ? RousedAttack : Marches() ? TurnAttacks[Item() - FirstOfItems] : TurnAttack;
		if (Sequence.OnEntry(1, true))
		{
			FacingX = -FacingX;
			VelocityX = FacingX * Leap;
			ChangeAnimation(Pose);
		}
		if (AnimationEnded())
		{
			Sequence.SetStep(1, EStep::Walks);
		}
	}

	void FMandragora::LeaveGift()
	{
		FRefinedPlayer* Player = Objects != nullptr && Objects->Player() != nullptr ? Objects->Player()->AsPlayer()
			: nullptr;
		if (bGiftLeft || Player == nullptr)
		{
			return;
		}
		bGiftLeft = true;
		const auto Lacks = [Player](int32 Item)
		{
			const auto Held = Player->Inventory.Items();
			const auto Found = std::ranges::find(Held, Item, &FInventoryItem::Item);
			return Found == Held.end() || !FPlayerInventory::Present(*Found);
		};
		// What she lacks first: a material, something for her hurts, something for her poison; then the common things.
		constexpr int32 Material = 244, Healing = 382, Antidote = 375;
		constexpr float HurtShare = 0.3f;
		constexpr FGift Common[] = {{232, 5.0f}, {414, 50.0f}, {416, 1.0f}, {7, 0.0f}, {235, 1.0f}};
		std::vector<FGift> Gifts;
		if (Lacks(Material))
		{
			Gifts.push_back({Material, 20.0f});
		}
		if (static_cast<float>(Player->HitPoints) <= static_cast<float>(Player->MostHitPoints()) * HurtShare
			&& Lacks(Healing))
		{
			Gifts.push_back({Healing, 50.0f});
		}
		if (Player->HasEffect(EffectKind::Poison) && Lacks(Antidote))
		{
			Gifts.push_back({Antidote, 50.0f});
		}
		Gifts.insert(Gifts.end(), std::begin(Common), std::end(Common));
		float Total = 0.0f;
		for (const FGift& Gift : Gifts)
		{
			Total += Gift.Weight;
		}
		float Drawn = Combat::RandomBetween(Random, 0.0f, Total);
		for (const FGift& Gift : Gifts)
		{
			if (Drawn <= Gift.Weight)
			{
				IssueDrops({{Gift.Item, 0, 1}}, true);
				return;
			}
			Drawn -= Gift.Weight;
		}
	}

	void FMandragora::Enlist(FRefinedObject& By)
	{
		SetLevel(By.Level());
		int32 Frames = FramesOut;
		if (const FRefinedShot* Shot = By.AsShot(); Shot != nullptr && CombatSettings().MarchTime == EMarchTime::ByLevel)
		{
			const FRefinedPlayer* Player = Shot->Owner() != nullptr ? Shot->Owner()->AsPlayer() : nullptr;
			if (const FSkillRecord* Record = Player != nullptr ? Player->AbilityRecord(MercedesSkill::MandragoraMarch) : nullptr)
			{
				Frames = Record->Values[0] * 60;
			}
		}
		MakeEffect(EffectKind::March, Frames);
		Leader = &By;
		ShakeCamera();
	}

	bool FMandragora::AdmitsStrike(FHitRecord& Hit)
	{
		constexpr uint32 Five = 1u << 5;
		if (MayBeTaken() && !FWorldItem::AdmitsStrike(Hit))
		{
			return false;
		}
		FRefinedObject* Striker = Hit.Attacker;
		if (Striker != nullptr && Striker->IsMandragora() && Striker->HasEffect(EffectKind::March))
		{
			return false;
		}
		if (Striker != nullptr && static_cast<uint32>(Striker->Attack()) - MarchAttack < MarchAttacks)
		{
			Enlist(*Striker);
			ObjectFlags[1] &= ~Five;
			return true;
		}
		// In the ground, or on its way out of it or back, a blow only digs it up.
		const uint16 Step = Sequence.Steps()[1];
		const bool bInside = Action() == Life && (IsBuried() || Step == EStep::Springs || Step == EStep::DigsIn
			|| Step == EStep::Wakes || Step == EStep::Returns);
		if (!bInside)
		{
			return true;
		}
		if (!bDugUp)
		{
			ShakeCamera();
		}
		bDugUp = true;
		return false;
	}

	void FMandragora::AfterStrike(FHitRecord& Hit)
	{
		// The healer's strikes give her back a share of what they take, at least one.
		FRefinedObject* Player = Objects != nullptr ? Objects->Player() : nullptr;
		if (!Marches() || Item() != Healer || Player == nullptr)
		{
			return;
		}
		const float Healed = static_cast<float>(HealShare) * static_cast<float>(Hit.Damage) * 0.01f;
		Player->Heal(Healed < 1.0f ? 1 : static_cast<int32>(Healed));
	}
}
