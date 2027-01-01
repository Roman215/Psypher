#include "Simulation/Objects/RefinedObjects.h"

#include "Simulation/ArrangementDrops.h"
#include "Simulation/Enemies/StageEncounter.h"
#include "Simulation/Items/RewardChest.h"
#include "Simulation/Objects/StageExits.h"
#include "Simulation/Player/RefinedPlayer.h"

#include "StageSteps.h"

#include <algorithm>

// A battle won: its boss's fall, the camera beside her while its results stand, what it gives her, and the round left.
namespace Psypher
{
	namespace
	{
		/** The flash over the picture as a boss falls, in a view of its own, and how the stage slows with it. */
		constexpr int32 BossFalls = 0x221, BossFallView = 0x28;
		namespace Parameter
		{
			constexpr std::size_t FlashScale = 237, FlashFrames = 238, SlowFrames = 239, StopFrames = 240;
		}

		/** The chest comes so far ahead of her, on the floor found from over her head; in flight, so far before the way on. */
		constexpr float ChestAhead = 350.0f, ChestBeforeEnd = -360.0f, FloorSoughtFrom = -300.0f;
		constexpr float NoFloor = 100000.0f;
		/** What it rises in, about its middle. */
		constexpr int32 ChestRise = 0x21F, ChestGlow = 0x1E0;
		constexpr float ChestHeight = 80.0f, GlowDown = 110.0f;
	}

	int32 FRefinedObjects::StageType() const { return Exits != nullptr ? Exits->MapStage().Fields->StageType : 0; }

	bool FRefinedObjects::ClosesBattle() const { return Encounter != nullptr && Encounter->State().ClearInProgress; }

	bool FRefinedObjects::LetsNoSkills() const
	{
		return !Screens.Results.Closed()
			|| (ClosesBattle() && Encounter->State().HasRoundBoss(Settings.Round));
	}

	void FRefinedObjects::FrameStageClear()
	{
		const FRefinedObject* Found = Player();
		if (Found == nullptr || Found->Body.Collider.Owner < 0)
		{
			return;
		}
		FocusedBody = static_cast<uint32>(Found->Body.Collider.Owner);
		CameraTask.Sequence.FrameStageClear(*FocusedBody);
	}

	void FRefinedObjects::ShowBossFall()
	{
		FStageEffect& Flash = StageEffects.MakeCommon(StageEffectKind::Plain, BossFalls, {});
		Flash.PlayFrames = Flash.FadeFrames = static_cast<int32>(Registry.Float(Parameter::FlashFrames));
		const float Scale = Registry.Float(Parameter::FlashScale);
		Flash.Scale = {Scale, Scale};
		Flash.View = BossFallView;
		StagePause.SlowTicks = static_cast<int32>(Registry.Float(Parameter::SlowFrames));
		RequestHitStop(static_cast<int32>(Registry.Float(Parameter::StopFrames)));
	}

	FRewardChest* FRefinedObjects::MakeClearChest(std::array<float, 2> From, int32 Grade)
	{
		std::array<float, 2> Place = {From[0] + ChestAhead, From[1]};
		if (StageType() == MapStageType::Shooting)
		{
			const FStageExit* End = Exits->FlightsEnd();
			Place = End != nullptr ? std::array{End->Portal->Pos[0] + ChestBeforeEnd, End->Portal->Pos[1]} : From;
		}
		Place[1] = Layout.Floors ? Layout.Floors->HeightAt(Place[0], Place[1] + FloorSoughtFrom) : NoFloor;
		FRewardChest* Chest = MakeChest(0, Place, {});
		if (Chest == nullptr)
		{
			return nullptr;
		}
		for (const int32 Look : {ChestRise, ChestGlow})
		{
			if (FStageEffect* Effect = Chest->RaiseCommonEffect(Look, true))
			{
				Effect->Place = {Place[0], Place[1] - ChestHeight + GlowDown};
			}
		}
		Chest->SetGrade(Grade);
		// It holds what the battle was scored for, neither rolled nor upgraded.
		Chest->Body.Drops.SkipTableRoll = true;
		Chest->Body.Drops.SkipUpgrade = true;
		return Chest;
	}

	void FRefinedObjects::DeliverClearRewards(const FEncounterScore& Battle, bool bRoundBoss, bool bBossDropAllowed)
	{
		FRefinedObject* Found = Player();
		if (Found == nullptr || Found->HitPoints == 0 || Battle.Rewards.empty() || (bRoundBoss && !bBossDropAllowed))
		{
			return;
		}
		FRefinedPlayer& StagePlayer = *Found->AsPlayer();
		std::array<float, 2> From = {StagePlayer.Body.Motion.Position[0], StagePlayer.Body.Motion.Position[1]};
		// A round's boss leaves what it held itself: only what goes straight to her is given.
		FRewardChest* Chest = bRoundBoss ? nullptr : MakeClearChest(From, static_cast<int32>(Battle.Grade));
		if (Chest != nullptr)
		{
			From = {Chest->Body.Motion.Position[0], Chest->Body.Motion.Position[1]};
		}
		for (const FActorDropItem& Reward : Battle.Rewards)
		{
			StagePlayer.Progress.FindEquipment(Settings.bSecondGame
				? UpgradedEncounterItem(Reward.Item, Settings.SecondGameItems) : Reward.Item);
			if (!IsDirectStageReward(Reward.Item))
			{
				if (Chest != nullptr)
				{
					Chest->Body.Drops.Items.push_back(Reward);
				}
				continue;
			}
			const int8 Grade = static_cast<int8>(std::clamp<int32>(static_cast<int8>(Reward.Grade), 0, 8));
			for (int32 Unit = 0; Unit < Reward.Count; ++Unit)
			{
				StagePlayer.ReceiveItem(Reward.Item, Grade, From);
			}
		}
	}

	void FRefinedObjects::LeaveRound()
	{
		// Her round is over with its boss.
		const uint16 Step = StageMenu.Sequence.Steps()[0];
		if (Step != StageStep::RoundChange && Step != StageStep::StageChange)
		{
			Leaving = {};
			Leaving.Way = FStageLeaving::EWay::Won;
			StageMenu.Sequence.SetStep(0, StageStep::RoundChange);
		}
	}
}
