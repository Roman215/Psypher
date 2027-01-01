#include "Simulation/Player/RefinedPlayer.h"

#include "Simulation/Combat/AttachedEffects.h"
#include "Simulation/Items/WorldItem.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/PlayerFlags.h"

#include <algorithm>

namespace Psypher
{
	using namespace ObjectFlags;
	using namespace PlayerFlags;

	namespace
	{
		/** Each character's ability that raises what she mixes: Gwendolyn's, then every sixteenth. */
		constexpr int32 MixingAbility = 0x7D, AbilityStride = 16;

		/** Her flags while the ring is up: she runs through the objects' pause. */
		constexpr uint32 RingFlags = (1u << 23) | (1u << 24), ThroughPause = 1u << 6, OutOfPlay = 1u << 16;
		/** Her flag as she throws an item away. */
		constexpr uint32 LeavesFacing = 1u << 30;
		/** Her poses: reaching for the ring, holding it, letting it go; throwing an item away. */
		constexpr int32 ReachPose = 20051, HoldPose = 20052, LetGoPose = 20053, DiscardPose = 10082;
		/** The action the item she throws away takes up as it is readied: its drop. */
		constexpr int32 DropAction = 0x69;
		/** The question whether to grow back while she is shrunk, and the effect as she does. */
		constexpr int32 GrowBackQuestion = 0x2FA, GrowBackEffect = 0x1E0;
	}

	int32 FRefinedPlayer::AskedScreen() const
	{
		return Action() == PlayerAction::ItemRing && Sequence.Steps()[1] == 1 ? RingAsked : -1;
	}

	bool FRefinedPlayer::PoseReached(uint32 Event) const
	{
		return static_cast<float>(EventTime(Event)) <= BodySprite.Time;
	}

	void FRefinedPlayer::RecountEquipment()
	{
		Inventory.CountWorn();
		SetPhozonPoints(PhozonPoints);
		KeptHeal = KeptHeal < 0 ? 0 : std::min(KeptHeal, MostHitPoints());
	}

	float FRefinedPlayer::MixingShare() const
	{
		const FSkillRecord* Record = AbilityRecord(MixingAbility + Character * AbilityStride);
		return Record != nullptr ? static_cast<float>(Record->Values[0]) * 0.01f + 1.0f : 1.0f;
	}

	void FRefinedPlayer::ItemRingAction()
	{
		constexpr uint32 Level = 1;
		bSkillButtonsHeld = true;
		ObjectFlags[0] |= RingFlags;
		ObjectFlags[1] |= ThroughPause;
		FItemMenu* Menu = Objects != nullptr ? Objects->AskedMenu(RingAsked) : nullptr;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// Shrunk, she is asked whether to grow back instead: the ring does not open.
			Sequence.SetStep(Level, HasEffect(EffectKind::Small) ? 5 : 1);
			return;
		case 1:
			if (!Sequence.OnEntry(Level, true))
			{
				// The stage opens the menu she asks for; she waits until it runs.
				if (Menu != nullptr && Menu->Running())
				{
					Sequence.NextStep(Level);
				}
				return;
			}
			FrameForItem();
			if (Menu != nullptr && Objects->OpenScreen() == RingScreen)
			{
				// The menu is still up (an item was thrown away): the ring shown again.
				Menu->ShowAgain(*this);
				Sequence.NextStep(Level);
				return;
			}
			VelocityX = 0.0f;
			SetAnimation(ReachPose);
			return;
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(HoldPose);
			}
			if (Menu == nullptr)
			{
				return;
			}
			if (Menu->Step() == ScreenStep::Closed)
			{
				Menu->Close();
				Sequence.NextStep(Level);
				return;
			}
			switch (Menu->State)
			{
			case FItemMenu::EState::Taken:
			case FItemMenu::EState::Discarded:
			{
				const int32 Place = Menu->ChosenPlace();
				const FInventoryItem* Record = Inventory.RecordAt(Place);
				if (Record == nullptr || Record->Item == 0)
				{
					return;
				}
				if (Menu->State != FItemMenu::EState::Discarded)
				{
					Menu->Close();
				}
				if (RingAsked == KeyScreen && !KeyFits(*Record))
				{
					Sequence.SetStep(Level, 4);
					return;
				}
				HandItem(Place);
				KeptDoor = ReachedDoor;
				return;
			}
			case FItemMenu::EState::SeedsTaken:
			{
				// The row is planted from its first seed.
				const std::vector<FPalletItem>& Row = Objects->Screens.Seeds.Items();
				const FInventoryItem* Record = !Row.empty() ? Inventory.RecordAt(Row.front().Place) : nullptr;
				if (Record != nullptr && Record->Item != 0)
				{
					Menu->Close();
					HandItem(Row.front().Place);
				}
				return;
			}
			case FItemMenu::EState::FoodTaken:
				if (Objects->Screens.Food.Count() != 0)
				{
					HandItem(Objects->Screens.Food.NextPlace(Inventory));
					Menu->Close();
				}
				return;
			case FItemMenu::EState::Cancelled:
				Menu->Close();
				Sequence.NextStep(Level);
				return;
			default:
				return;
			}
		case 3:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(LetGoPose);
				EndItemFocus();
				if (Objects != nullptr)
				{
					Objects->DropScreenPresses();
				}
			}
			if (AnimationEnded() && (Objects == nullptr || Objects->ItemMenu().Step() == ScreenStep::Closed))
			{
				EndAction(0);
			}
			return;
		case 4:
			// Told that the key does not fit, the camera still on her.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(LetGoPose);
			}
			if (AnimationEnded() && (Objects == nullptr || Objects->ItemMenu().Step() == ScreenStep::Closed))
			{
				bSkillButtonsHeld = true;
				EndAction(0);
			}
			return;
		case 5:
			ObjectFlags[0] |= OutOfPlay;
			if (Sequence.OnEntry(Level, true))
			{
				// Asked over the stage, which stands until it is answered.
				if (Objects == nullptr || !Objects->AskQuestion(GrowBackQuestion))
				{
					EndAction(0);
				}
				return;
			}
			if (!Objects->Screens.Question.Closed())
			{
				return;
			}
			if (Objects->Screens.Question.Answer() == FQuestionDialog::EAnswer::Yes)
			{
				if (FStageEffect* Effect = RaiseCommonEffect(GrowBackEffect))
				{
					Effect->Place = Body.Motion.Position;
				}
				if (FAttachedEffect* Shrinking = FindEffect(EffectKind::Small))
				{
					Shrinking->End();
				}
			}
			EndAction(0);
			return;
		default:
			return;
		}
	}

	bool FRefinedPlayer::DiscardItem(uint32 Level)
	{
		ObjectFlags[1] |= LeavesFacing;
		switch (Sequence.Steps()[Level])
		{
		case 0:
		{
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(DiscardPose);
				if (InHand != nullptr)
				{
					InHand->SetHeld(false);
				}
			}
			// The item at her hand (at her place while her hand is not posed), until it has taken up its held action.
			FWorldItem* Item = InHand;
			if (Item == nullptr)
			{
				return false;
			}
			Item->Body.Motion.Position = ItemHand().value_or(Body.Motion.Position);
			if (1 < Item->Action())
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		}
		case 1:
			if (FWorldItem* Item = InHand)
			{
				// One taken from her bag and left to drop where it is, sent off the way she faces.
				Inventory.TakeOneChosen();
				if (HeldBody() == Item)
				{
					LetHeldGo();
				}
				InHand = nullptr;
				FWorldItem* Left = Objects != nullptr ? Objects->LeaveItem(*Item) : nullptr;
				Item->EndTask();
				if (Left != nullptr)
				{
					Left->ReadiedAction = DropAction;
					Left->SetVelocity({FacingX, Left->Velocity()[1]});
				}
				if (Objects != nullptr)
				{
					Objects->ItemMenu().View().Reset(*this);
				}
			}
			return AnimationEnded();
		default:
			return false;
		}
	}
}
