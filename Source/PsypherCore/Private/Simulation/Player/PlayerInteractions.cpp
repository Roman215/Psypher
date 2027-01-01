#include "Simulation/Player/RefinedPlayer.h"

#include "Presentation/StageConversations.h"
#include "Simulation/Enemies/StageEncounter.h"
#include "Simulation/Items/RewardChest.h"
#include "Simulation/Items/WorldItem.h"
#include "Simulation/Npcs/RefinedNpc.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Objects/StageFixtures.h"

#include <cmath>

namespace Psypher
{
	namespace
	{
		/** The messages that a key is not the one asked for, and that she has too few of it. */
		constexpr int32 WrongKey = 0x2EC, TooFewKeys = 0x2ED;
	}

	void FRefinedPlayer::RefreshInteractions()
	{
		ReachedDoor = ReachedSwitch = 0;
		ReachedExit = nullptr;
		// No way out is looked for while a battle holds them, nor while the camera scrolls through a stage flown through.
		const bool bShut = (Objects->Encounter != nullptr && Objects->Encounter->State().HoldsDoors())
			|| (Objects->Flown() && Objects->Camera().Sequence.Mode() == EStageCameraMode::Scroll);
		if (FStageExits* Exits = Objects->Exits; Exits != nullptr && !bShut && !Objects->AsksAtExit()
			&& !Objects->Lessons.ShutsExits())
		{
			ReachedExit = Exits->Reached(*this);
			if (ReachedExit != nullptr && Exits->Register(*ReachedExit))
			{
				// A check point come to for the first time.
				constexpr int32 Light = 0xD5, LightFrames = 60;
				FStageEffect& Effect = Objects->Effects().MakeCommon(StageEffectKind::Plain, Light, ReachedExit->Portal->CheckPos);
				Effect.Scale = {2.0f, 2.0f};
				Effect.PlayFrames = Effect.FadeFrames = LightFrames;
			}
		}
		const FStageFixtures* Fixtures = Objects->Fixtures;
		if (Fixtures != nullptr && !bShut)
		{
			ReachedDoor = Fixtures->DoorInReach(Body.Motion.Position);
			if (ReachedDoor == 0)
			{
				ReachedSwitch = Fixtures->SwitchInReach(Body.Motion.Position);
			}
		}
		ReachedBody = Objects->NearestToTurnTo(*this);
	}

	bool FRefinedPlayer::ButtonTaken(std::size_t AcrossParameter, std::size_t DownParameter, bool bInSceneOnly) const
	{
		if (ReachedExit != nullptr && ReachedExit->Portal->PortalType == PortalKind::Door)
		{
			return true;
		}
		const Presentation::FStageConversations* Conversations = Objects != nullptr ? Objects->Conversations : nullptr;
		if (Conversations == nullptr || !Conversations->bSpeakersAnswer)
		{
			return false;
		}
		const auto [X, Y] = Body.Motion.Position;
		const float Across = Parameters.Float(AcrossParameter), Down = Parameters.Float(DownParameter);
		for (FRefinedObject* Object : Objects->Objects())
		{
			const FRefinedNpc* Speaker = Object->AsNpc();
			if (Speaker == nullptr || (bInSceneOnly && !Conversations->PlaysInScene(*Speaker)))
			{
				continue;
			}
			const std::array<float, 2> Place = Speaker->Body.Motion.Position;
			const float Between = -0.5f * ScaledWidth() - 0.5f * Speaker->ScaledWidth();
			if (std::abs(X - NearerX(X, Place[0])) + Between < Across && std::abs(Y - Place[1]) + Between < Down)
			{
				return true;
			}
		}
		return false;
	}

	bool FRefinedPlayer::PressSwitch(const FLogicalInputs& Inputs)
	{
		if (ReachedSwitch == 0 || (Action() != PlayerAction::Idle && Action() != PlayerAction::Walk)
			|| !Inputs.Held(ELogicalInput::Up) || !Inputs.Pressed(ELogicalInput::Interact))
		{
			return false;
		}
		Objects->Fixtures->Request(ReachedSwitch);
		bSwitchPressed = bSkillButtonsHeld = bJumpHeldBack = true;
		return true;
	}

	bool FRefinedPlayer::KeyFits(const FInventoryItem& Record)
	{
		const FStageFixtures::FDoorWish Wish = ReachedDoor != 0 ? Objects->Fixtures->Wish(ReachedDoor)
			: FStageFixtures::FDoorWish{};
		if (Record.Item == ItemNumber::ChestKey ? Wish.Item != 0 : Wish.Item != Record.Item)
		{
			Objects->Screens.Message.Show(WrongKey);
			return false;
		}
		if (Record.Item != ItemNumber::ChestKey && Record.Count < Wish.Count)
		{
			Objects->Screens.Message.Show(TooFewKeys, Record.Item);
			return false;
		}
		return true;
	}

	int32 FRefinedPlayer::GiveKey(int32 Item)
	{
		int32 Taken = 0;
		if (Item == ItemNumber::ChestKey)
		{
			if (ReachedBody != nullptr && ReachedBody->ObjectType == FRewardChest::Type
				&& ReachedBody->Variant == FRewardChest::Locked)
			{
				static_cast<FRewardChest*>(ReachedBody)->Unlock();
			}
		}
		else if (const int32 Door = KeptDoor != 0 ? KeptDoor : ReachedDoor; Door != 0)
		{
			if (KeptDoor != 0)
			{
				Objects->Fixtures->Request(KeptDoor);
			}
			Taken = Objects->Fixtures->Wish(Door).Count;
		}
		// The keys' ring is made anew for the next door.
		Objects->Screens.Keys.reset();
		return Taken;
	}
}
