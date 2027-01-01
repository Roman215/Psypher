#include "Simulation/Player/RefinedPlayer.h"

#include "Simulation/Combat/AttachedEffects.h"
#include "Simulation/Items/ItemUse.h"
#include "Simulation/Items/WorldItem.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/PlayerFlags.h"

#include "../Data/EquipmentData.h"
#include "../Data/ItemUseData.h"

#include <algorithm>

namespace Psypher
{
	using namespace ObjectFlags;
	using namespace PlayerFlags;

	namespace
	{
		namespace Parameter
		{
			/** The camera brought to her as she uses an item: its offset ahead and up, the zoom it adds and its frames. */
			constexpr std::size_t FocusAhead = 0x19F, FocusUp = 0x1A0, FocusZoom = 0x1A1, FocusFrames = 0x1A2;
			/** The POW an eaten item gives back. */
			constexpr std::size_t EatenPower = 0x14A;
		}

		/** The kinds of an item's use, as its definition gives them. */
		namespace ItemUse
		{
			constexpr int32 Eaten = 0, Drunk = 1, HeldUp = 2, Thrown = 3, ThrownApart = 4, Planted = 5;
		}

		/** Her flags while she uses an item: the item turned along her hand, she runs through the objects' pause; her
		 * facing left alone, the same as her hand's. */
		constexpr uint32 TurnsHeld = 1u << 28, ThroughPause = 1u << 6, LeavesFacing = 1u << 30;
		constexpr uint32 FacesAlong = 1u << 31;
		/** Her hand's box, and Mercedes's own (but in her frog form). */
		constexpr uint32 Hand = 0x10, OwnHand = 0xF;
		/** The kinds of item: food, potions, the thrown seeds. */
		constexpr int32 FoodKind = 1, PotionKind = 6, ThrownSeedKind = 15;
		/** The item a bite leaves on the ground (a seed). */
		constexpr int32 DroppedSeed = 2;
		/** The item whose throw keeps its own facing as a potion's does. */
		constexpr int32 StraightThrown = 0xF4;
		/** An item's pull as she throws it. */
		constexpr float ThrownPull = 0.7f;
		/** The frames her hand waits for its second box in her frog form's throw. */
		constexpr uint32 FrogThrowWait = 60;
		/** Cornelius's ability that blesses his strikes as he eats, and the blessing's frames. */
		constexpr int32 MealBlessingSkill = 0x82;
		constexpr int32 MealBlessingFrames = 600;
		/** The frames she stays in the action with an item still in her hand. */
		constexpr uint32 HeldEndFrames = 20;
		/** The frames before her first bite. */
		constexpr uint32 FirstBiteFrames = 31;
		/** Her poses between two things eaten in turn, and as she plants. */
		constexpr int32 InTurnPose = 20055, PlantPose = 10079;
		/** The bite's event: the frame her pose's event of this kind comes, she has eaten it. */
		constexpr uint32 BiteEvent = 9;

		/** An item's use, by its definition (none past the items). */
		ItemUseData::FItemUse UseOf(int32 Item)
		{
			return 0 <= Item && Item < static_cast<int32>(std::size(ItemUseData::Uses))
				? ItemUseData::Uses[static_cast<std::size_t>(Item)] : ItemUseData::FItemUse{0, -1, 0};
		}

		/** The times an item may be used: a potion's own, else once. */
		int32 MostUsesOf(int32 Item)
		{
			for (const EquipmentData::FPotion& Potion : EquipmentData::Potions)
			{
				if (Potion.Item == Item)
				{
					return Potion.Uses;
				}
			}
			return 1;
		}
	}

	void FRefinedPlayer::ChooseItem(int32 Place)
	{
		EndItemInHand();
		Inventory.Chosen = Place;
		const FInventoryItem* Record = Inventory.ChosenItem();
		ItemFrames = UseOf(Record != nullptr ? Record->Item : 0).Frames;
	}

	int32 FRefinedPlayer::StoreItem(int32 Item, int8 Grade)
	{
		if (!Inventory.Store({Item, Grade}))
		{
			return -1;
		}
		const auto Items = Inventory.Items();
		for (std::size_t Place = Items.size(); Place != 0; --Place)
		{
			if (Items[Place - 1].Item == Item)
			{
				return static_cast<int32>(Place - 1);
			}
		}
		return -1;
	}

	void FRefinedPlayer::HandItem(int32 Place)
	{
		ChooseItem(Place);
		Request(PlayerAction::ItemAction);
	}

	FWorldItem* FRefinedPlayer::TakeItemInHand()
	{
		const FInventoryItem* Record = Inventory.ChosenItem();
		if (Record == nullptr || Record->Item == 0 || Objects == nullptr)
		{
			return nullptr;
		}
		FWorldItem* Made = Objects->MakeHeldItem(Record->Item);
		if (Made == nullptr)
		{
			return nullptr;
		}
		Made->TakeRecord(Record->Item, Record->Grade, Record->Uses);
		Made->User = this;
		Made->SetHeld(true);
		InHand = Made;
		Seize(*Made);
		return Made;
	}

	void FRefinedPlayer::EndItemInHand()
	{
		if (InHand == nullptr)
		{
			return;
		}
		InHand->EndTask();
		InHand = nullptr;
	}

	void FRefinedPlayer::CopyChosenToHand(FWorldItem& Item)
	{
		if (const FInventoryItem* Record = Inventory.ChosenItem())
		{
			Item.TakeRecord(Record->Item, Record->Grade, Record->Uses);
		}
	}

	bool FRefinedPlayer::TurnChosenItem()
	{
		FInventoryItem* Record = Inventory.ChosenItem();
		const int32 Left = UseOf(Record != nullptr ? Record->Item : 0).Emptied;
		if (Left == 0 || InHand == nullptr || Record == nullptr)
		{
			return false;
		}
		// It alone changes, out of those it lies with.
		Inventory.PartChosen()->Item = Left;
		CopyChosenToHand(*InHand);
		return true;
	}

	void FRefinedPlayer::PauseForItem()
	{
		// On the easier difficulties the objects wait while she drinks, holds up, throws or plants an item.
		const EDifficulty Difficulty = Settings().Difficulty;
		if ((Difficulty == EDifficulty::Easy || Difficulty == EDifficulty::Normal) && Objects != nullptr)
		{
			Objects->Pause().Objects.Request(1);
		}
	}

	std::optional<std::array<float, 2>> FRefinedPlayer::ItemHand() const
	{
		return BoxCorner(Character == PlayerCharacter::Mercedes && !bFrogForm ? OwnHand : Hand, 0);
	}

	void FRefinedPlayer::FrameForItem()
	{
		if (Objects == nullptr)
		{
			return;
		}
		// The camera brought to her, a little nearer.
		const std::array<float, 2> Offset = {Parameters.Float(Parameter::FocusAhead) * FacingX,
			Parameters.Float(Parameter::FocusUp)};
		const FStageCameraSequence& Camera = Objects->Camera().Sequence;
		float Zoom = Camera.Pose.Zoom;
		if (Zoom <= 1.0f)
		{
			const float Nearer = Parameters.Float(Parameter::FocusZoom) + Camera.BaseZoom;
			if (Zoom <= Nearer)
			{
				Zoom = std::min(1.0f, Nearer);
			}
		}
		ItemFocus = Objects->RequestActionFocus(*this, Offset, Zoom, Action(), Parameters.Int(Parameter::FocusFrames),
			false);
	}

	FFoodPallet* FRefinedPlayer::FoodInTurn() const
	{
		return Objects != nullptr && Objects->Screens.Food.Count() != 0 ? &Objects->Screens.Food : nullptr;
	}

	bool FRefinedPlayer::EatNextInTurn()
	{
		const FFoodPallet* Queue = FoodInTurn();
		const int32 Next = Queue != nullptr ? Queue->NextPlace(Inventory) : -1;
		if (Next == -1)
		{
			return false;
		}
		LetHeldGo();
		HandItem(Next);
		return true;
	}

	void FRefinedPlayer::EndFoodInTurn()
	{
		if (FAttachedEffect* Effect = FindEffect(EffectKind::FoodInTurn))
		{
			Effect->End();
		}
	}

	void FRefinedPlayer::EndItemFocus()
	{
		if (ItemFocus && Objects != nullptr)
		{
			Objects->EndFocusTask(*ItemFocus);
		}
		ItemFocus.reset();
	}

	void FRefinedPlayer::RecoverPowerOnEat()
	{
		RecoverPower(static_cast<float>(Parameters.Int(Parameter::EatenPower)));
		// Cornelius's ability blesses his strikes as he eats, unless the blessing still holds.
		if (Character != PlayerCharacter::Cornelius)
		{
			return;
		}
		const FSkillRecord* Record = AbilityRecord(MealBlessingSkill);
		if (Record != nullptr && !HasEffect(EffectKind::MealStrike))
		{
			MakeEffect(EffectKind::MealStrike, MealBlessingFrames, {static_cast<float>(Record->Values[0]), 0.0f, 0.0f});
		}
	}

	void FRefinedPlayer::UseItemInHand(FWorldItem& Item)
	{
		UseItem(FUsedItem{Item.Item(), Item.Grade(), Item.Body.Motion.Position, Item.Facing(), this, &Item});
	}

	void FRefinedPlayer::ItemAction()
	{
		constexpr uint32 Level = 1;
		bSkillButtonsHeld = true;
		ObjectFlags[1] |= TurnsHeld | ThroughPause;
		ObjectFlags[0] |= Object::OwnMotion;
		if (Sequence.OnEntry(0, true))
		{
			FrameForItem();
		}
		bool bDone = false;
		switch (Sequence.Steps()[Level])
		{
		case 0:
		{
			// The chosen item in her hand, then its use by its kind.
			FWorldItem* Item = TakeItemInHand();
			if (Item == nullptr)
			{
				return;
			}
			const FInventoryItem* Record = Inventory.ChosenItem();
			CopyChosenToHand(*Item);
			// Thrown away from the menu, it is not used.
			if (Objects != nullptr && Objects->ItemMenu().State == FItemMenu::EState::Discarded)
			{
				Sequence.SetStep(Level, 7);
				return;
			}
			if (Objects != nullptr && Objects->ItemMenu().State == FItemMenu::EState::SeedsTaken)
			{
				Sequence.SetStep(Level, 8);
				return;
			}
			switch (UseOf(Record != nullptr ? Record->Item : 0).Use)
			{
			case ItemUse::Eaten: Sequence.SetStep(Level, 1); return;
			case ItemUse::Drunk: Sequence.SetStep(Level, 2); return;
			case ItemUse::HeldUp: Sequence.SetStep(Level, 3); return;
			case ItemUse::Thrown: Sequence.SetStep(Level, 4); return;
			case ItemUse::ThrownApart: Sequence.SetStep(Level, 5); return;
			case ItemUse::Planted: Sequence.SetStep(Level, 6); return;
			default:
				bSkillButtonsHeld = true;
				EndAction(0);
				return;
			}
		}
		case 1:
			bDone = EatItem(Level + 1);
			break;
		case 2:
			bDone = DrinkItem(Level + 1);
			break;
		case 3:
			bDone = HoldUpItem(Level + 1);
			break;
		case 4:
			bDone = ThrowItem(Level + 1, {FacingX * 10.0f, -5.0f}, false);
			break;
		case 5:
			bDone = ThrowItem(Level + 1, {FacingX * 5.0f, 0.0f}, true);
			break;
		case 6:
			bDone = PlantItem(Level + 1);
			break;
		case 7:
			// Thrown away, she reaches for the ring again.
			if (DiscardItem(Level + 1))
			{
				Request(PlayerAction::ItemRing);
			}
			return;
		case 8:
			bDone = PlantRow(Level + 1);
			break;
		case 9:
			// Its end: a while longer with an item still in her hand; the inputs it read let go.
			if (InHand != nullptr && Sequence.Ages()[Level] < HeldEndFrames)
			{
				return;
			}
			ObjectFlags[1] &= ~ThroughPause;
			if (Current != nullptr && Current->Inputs != nullptr)
			{
				Current->Inputs->IgnoreButton(ELogicalInput::KeepEating);
				Current->Inputs->IgnoreButton(ELogicalInput::Talk);
			}
			bSkillButtonsHeld = true;
			EndAction(0);
			return;
		default:
			return;
		}
		if (bDone)
		{
			Sequence.SetStep(Level, 9);
		}
	}

	bool FRefinedPlayer::EatItem(uint32 Level)
	{
		ObjectFlags[1] |= FacesAlong;
		ActionFlags |= Action::Eating;
		const int32 Bite = MapAnimation(10070), Chew = MapAnimation(10071), Done = MapAnimation(10072);
		const FLogicalInputs* Inputs = Current != nullptr ? Current->Inputs : nullptr;
		const bool bConsumeHeld = Inputs != nullptr && Inputs->Held(ELogicalInput::KeepEating);
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true) && FoodInTurn() != nullptr)
			{
				ChangeAnimation(InTurnPose);
			}
			if (Sequence.Ages()[1] < FirstBiteFrames)
			{
				return false;
			}
			Sequence.SetStep(Level, 1);
			return false;
		case 1:
			SetAnimation(Bite);
			Sequence.SetStep(Level, 2);
			return false;
		case 2:
		{
			const uint32 Inner = Level + 1;
			if (Sequence.Steps()[Inner] == 0)
			{
				if (Sequence.OnEntry(Inner, true))
				{
					bKeepEating = false;
					bBitten = false;
				}
				// The bite comes at its pose's event; held, her button keeps her eating.
				const int32 Event = EventTime(BiteEvent);
				if (bConsumeHeld)
				{
					bKeepEating = true;
				}
				if (0 <= Event && Event <= static_cast<int32>(BodySprite.Time))
				{
					bBitten = true;
				}
				if (!bBitten)
				{
					return false;
				}
				if (FWorldItem* Item = InHand)
				{
					const int32 Eaten = Item->Item();
					UseItemInHand(*Item);
					if (Objects != nullptr)
					{
						Objects->Lessons.Ate(Eaten);
					}
					RecoverPowerOnEat();
					const FInventoryItem* Record = Inventory.ChosenItem();
					const int32 Left = UseOf(Record != nullptr ? Record->Item : 0).Emptied;
					if (FFoodPallet* Queue = FoodInTurn())
					{
						Queue->Eaten(Left);
					}
					if (Record != nullptr)
					{
						if (Left == 0)
						{
							Inventory.TakeOneChosen();
							EndItemInHand();
						}
						else
						{
							TurnChosenItem();
							if (Left == DroppedSeed)
							{
								// What it leaves is a seed, dropped where she stands.
								if (FInventoryItem* Kept = Inventory.ChosenItem())
								{
									*Kept = FInventoryItem{};
								}
								Inventory.TakeOneChosen();
								if (Objects != nullptr)
								{
									Objects->LeaveItem(*Item);
								}
								LetHeldGo();
								Item->EndTask();
								InHand = nullptr;
							}
						}
					}
				}
				Sequence.SetStep(Inner, 1);
				return false;
			}
			if (Sequence.Steps()[Inner] != 1)
			{
				return false;
			}
			// Chewing for the item's frames (fewer with the bonuses that hasten it).
			uint32 Wait = static_cast<uint32>(ItemFrames);
			for (const int32 Bonus : {EquipmentBonus::EatingSpeed, EquipmentBonus::FoodHeal})
			{
				if (Inventory.HasBonus(Bonus))
				{
					Wait = static_cast<uint32>(static_cast<float>(static_cast<int32>(Wait))
						/ ((EquipmentBonus(Bonus) + 100.0f) * 0.01f));
				}
			}
			if (static_cast<int32>(Wait) < 0)
			{
				Wait = 0;
			}
			if (bConsumeHeld)
			{
				bKeepEating = true;
			}
			if (Sequence.Ages()[Inner] < Wait)
			{
				return false;
			}
			// More of it left, she bites again while her button is held, or with food laid out to eat in turn.
			if (InHand != nullptr && InHand->Kind() == FoodKind
				&& (FoodInTurn() != nullptr || bKeepEating || bConsumeHeld))
			{
				SetAnimation(Chew);
				Sequence.SetStep(Level, 2);
				return false;
			}
			EndItemInHand();
			if (EatNextInTurn())
			{
				return false;
			}
			Sequence.SetStep(Level, 3);
			return false;
		}
		case 3:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(Done);
				EndItemFocus();
			}
			return AnimationEnded();
		default:
			return false;
		}
	}

	bool FRefinedPlayer::DrinkItem(uint32 Level)
	{
		PauseForItem();
		const int32 Raise = MapAnimation(10073), Tip = MapAnimation(10074), Done = MapAnimation(10075);
		ObjectFlags[1] |= FacesAlong;
		const FLogicalInputs* Inputs = Current != nullptr ? Current->Inputs : nullptr;
		switch (Sequence.Steps()[Level])
		{
		case 0:
		case 1:
		{
			// The bottle opened (or raised again), then once it is open, raised to her lips.
			const bool bFirst = Sequence.Steps()[Level] == 0;
			FWorldItem* Item = InHand;
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(20055);
				if (Item == nullptr)
				{
					Sequence.SetStep(Level, 2);
					return false;
				}
				Item->FaceWay(1.0f);
				if (bFirst)
				{
					Item->Open();
				}
				else
				{
					Item->AskHeld(2);
				}
				return false;
			}
			if (Item != nullptr && Item->Opened())
			{
				Sequence.SetStep(Level, 2);
			}
			return false;
		}
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(Raise);
				if (InHand != nullptr)
				{
					InHand->AskHeld(3);
				}
			}
			Sequence.SetStep(Level, 3);
			return false;
		case 3:
		{
			if (Sequence.Ages()[Level] < static_cast<uint32>(ItemFrames))
			{
				return false;
			}
			FWorldItem* Item = InHand;
			FInventoryItem* Record = Inventory.PartChosen();
			if (Item != nullptr)
			{
				UseItemInHand(*Item);
			}
			if (Record != nullptr)
			{
				Record->Uses = std::max(0, Record->Uses + 1);
			}
			if (Item != nullptr)
			{
				CopyChosenToHand(*Item);
			}
			if (FFoodPallet* Queue = FoodInTurn())
			{
				Queue->Eaten(UseOf(Record != nullptr ? Record->Item : 0).Emptied);
			}
			const int32 Left = std::max(0, MostUsesOf(Record != nullptr ? Record->Item : 0)
				- (Record != nullptr ? Record->Uses : 0));
			if (Left == 0)
			{
				TurnChosenItem();
			}
			// A drink of food with more left goes on while her button is held.
			if (InHand != nullptr && InHand->Kind() == FoodKind)
			{
				const bool bGoOn = FoodInTurn() != nullptr || bKeepEating
					|| (Inputs != nullptr && Inputs->Held(ELogicalInput::KeepEating));
				if (0 < Left && Item != nullptr && bGoOn)
				{
					SetAnimation(Tip);
					if (InHand != nullptr && InHand->Kind() == PotionKind)
					{
						CopyChosenToHand(*InHand);
						InHand->AskHeld(2);
					}
					Sequence.SetStep(Level, 3);
					Sequence.StopRepeating = true;
					return false;
				}
			}
			if (InHand != nullptr)
			{
				InHand->AskHeld(5);
			}
			if (FoodInTurn() != nullptr)
			{
				EndItemInHand();
				Inventory.TakeOneChosen();
				if (EatNextInTurn())
				{
					return false;
				}
			}
			Sequence.SetStep(Level, 4);
			return false;
		}
		case 4:
		{
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(Done);
			}
			const uint32 Inner = Level + 1;
			if (Sequence.Steps()[Inner] == 1)
			{
				return AnimationEnded();
			}
			if (Sequence.Steps()[Inner] != 0)
			{
				return false;
			}
			// As her hand lets the bottle go (or her pose ends), it is gone; a bottle used up is taken from her bag.
			const bool bEnded = AnimationEnded();
			if (!ItemHand() || bEnded)
			{
				EndItemInHand();
				EndItemFocus();
				const FInventoryItem* Record = Inventory.ChosenItem();
				if (Record != nullptr && MostUsesOf(Record->Item) <= Record->Uses)
				{
					Inventory.TakeOneChosen();
				}
				Sequence.NextStep(Inner);
			}
			return false;
		}
		default:
			return false;
		}
	}

	bool FRefinedPlayer::HoldUpItem(uint32 Level)
	{
		ObjectFlags[1] |= LeavesFacing;
		const int32 Show = MapAnimation(10076), Give = MapAnimation(10077), Done = MapAnimation(10078);
		PauseForItem();
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(Show);
			}
			if (AnimationEnded())
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
		{
			// Held up for the item's frames (a potion raised and opened in her hand), then used and out of her bag.
			FWorldItem* Item = InHand;
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(Give);
				if (Item != nullptr && Item->Kind() == PotionKind)
				{
					Item->SetHeld(false);
					Item->HoldUp();
				}
			}
			if (Sequence.Ages()[Level] < static_cast<uint32>(ItemFrames))
			{
				return false;
			}
			Sequence.NextStep(Level);
			if (Item != nullptr)
			{
				const int32 Held = Item->Item();
				UseItemInHand(*Item);
				for (int32 Left = RingAsked == KeyScreen ? GiveKey(Held) : 1; 0 < Left; --Left)
				{
					Inventory.TakeOneChosen();
				}
				if (HeldBody() == Item)
				{
					LetHeldGo();
				}
			}
			return false;
		}
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(Done);
				EndItemFocus();
			}
			return AnimationEnded();
		default:
			return false;
		}
	}

	bool FRefinedPlayer::ThrowItem(uint32 Level, std::array<float, 2> Speed, bool bApart)
	{
		ObjectFlags[1] |= LeavesFacing;
		switch (Sequence.Steps()[Level])
		{
		case 0:
		{
			PauseForItem();
			if (Sequence.OnEntry(Level, true))
			{
				// Out of her grip, to stand still in her hand until the throw.
				if (InHand != nullptr)
				{
					InHand->SetHeld(false);
					InHand->LetGo();
				}
				SetAnimation(bApart ? 10081 : 10080);
			}
			if (AnimationEnded())
			{
				return true;
			}
			if (const std::optional<std::array<float, 2>> At = ItemHand())
			{
				ThrowFrom = *At;
				Sequence.SetStep(Level, 1);
			}
			return false;
		}
		case 1:
			PauseForItem();
			if (const std::optional<std::array<float, 2>> At = ItemHand())
			{
				ThrowFrom = *At;
			}
			else
			{
				// Her hand's box gone, she throws; a frog's plain throw waits for its other hand.
				Sequence.SetStep(Level, !bApart && bFrogForm ? 2 : 3);
			}
			return false;
		case 2:
			PauseForItem();
			if (const std::optional<std::array<float, 2>> At = BoxCorner(3, 0))
			{
				ThrowFrom = *At;
			}
			else if (Sequence.Ages()[Level] < FrogThrowWait)
			{
				ObjectFlags[2] |= Object2::HoldsUnseen;
				return false;
			}
			Sequence.SetStep(Level, 3);
			return false;
		case 3:
		{
			PauseForItem();
			FWorldItem* Item = InHand;
			Inventory.TakeOneChosen();
			if (Item != nullptr && HeldBody() == Item)
			{
				LetHeldGo();
			}
			if (Item != nullptr && Item->Kind() != ThrownSeedKind)
			{
				// A bottle or the straight-thrown item faces right; another, her way.
				const bool bStraight = Item->Item() == StraightThrown || Item->Kind() == PotionKind;
				Item->FaceWay(bStraight ? 1.0f : FacingX);
				Item->Throw(ThrowFrom, Speed, ThrownPull);
			}
			else if (Item != nullptr && UsedItem::FirstSeed <= Item->Item() && Item->Item() <= UsedItem::LastSeed)
			{
				UseItemInHand(*Item);
			}
			Sequence.SetStep(Level, 4);
			return false;
		}
		case 4:
			if (Sequence.OnEntry(Level, true))
			{
				EndItemFocus();
			}
			return AnimationEnded();
		default:
			return false;
		}
	}

	bool FRefinedPlayer::PlantItem(uint32 Level)
	{
		PauseForItem();
		if (Sequence.Steps()[Level] != 0)
		{
			return false;
		}
		if (Sequence.OnEntry(Level, true))
		{
			SetAnimation(PlantPose);
		}
		if (AnimationEnded())
		{
			return true;
		}
		// As her hand's box goes, the seed is left where it is (held within the floor she stands on).
		if (ItemHand())
		{
			return false;
		}
		FWorldItem* Item = InHand;
		if (Item == nullptr)
		{
			return false;
		}
		Inventory.TakeOneChosen();
		if (HeldBody() == Item)
		{
			HoldWithinFloor(*Item);
			LetHeldGo();
		}
		InHand = nullptr;
		// Left lying where it is, to be planted as soon as it is readied.
		FWorldItem* Left = Objects != nullptr ? Objects->LeaveItem(*Item) : nullptr;
		if (Left != nullptr)
		{
			Left->ReadiedAction = FWorldItem::Planted;
		}
		Item->EndTask();
		EndItemFocus();
		return false;
	}

	bool FRefinedPlayer::PlantRow(uint32 Level)
	{
		PauseForItem();
		if (Objects == nullptr)
		{
			return true;
		}
		FSeedPallet& Pallet = Objects->Screens.Seeds;
		switch (Sequence.Steps()[Level])
		{
		case 0:
		{
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(PlantPose);
				// Every seed of the row in her hands, the first alone shown.
				Pallet.InHands.clear();
				for (const FPalletItem& Laid : Pallet.Items())
				{
					const FInventoryItem* Record = Inventory.RecordAt(Laid.Place);
					FWorldItem* Seed = Record != nullptr ? Objects->MakeHeldItem(Record->Item) : nullptr;
					if (Seed != nullptr)
					{
						Seed->Body.Motion.Position = Body.Motion.Position;
						if (Pallet.InHands.empty())
						{
							Seed->SetHeld(true);
						}
						else
						{
							Seed->Stow();
						}
					}
					Pallet.InHands.push_back(Seed);
				}
			}
			if (ItemHand() || InHand == nullptr)
			{
				return false;
			}
			// As her hand's box goes, the one she took up first goes with it.
			if (HeldBody() == InHand)
			{
				LetHeldGo();
			}
			EndItemInHand();
			Sequence.SetStep(Level, 1);
			return false;
		}
		case 1:
			for (std::size_t Index = 0; Index < Pallet.InHands.size() && Index < Pallet.Items().size(); ++Index)
			{
				FWorldItem* Seed = Pallet.InHands[Index];
				if (Seed == nullptr)
				{
					continue;
				}
				Inventory.TakeOneAt(Pallet.Items()[Index].Place);
				Seed->Body.Motion.Position = Body.Motion.Position;
				HoldWithinFloor(*Seed);
				FWorldItem* Left = Objects->LeaveItem(*Seed);
				Seed->EndTask();
				if (Left != nullptr)
				{
					Left->SetVelocity({0.0f, 0.0f});
					Left->ReadiedAction = FWorldItem::Planted;
				}
			}
			Pallet.Close();
			Sequence.SetStep(Level, 2);
			return false;
		default:
			return AnimationEnded();
		}
	}

	void FRefinedPlayer::HoldWithinFloor(FWorldItem& Item) const
	{
		constexpr float None = 100000.0f;
		const FStageFloorContact& Contact = Body.Ground.Contact;
		const float Left = Contact.LeftDistance != None ? Contact.Position[0] - Contact.LeftDistance + 1.0f : -None;
		const float Right = Contact.RightDistance != None ? Contact.RightDistance + Contact.Position[0] - 1.0f : None;
		float& X = Item.Body.Motion.Position[0];
		X = Left <= X ? std::min(Right, X) : Left;
	}

	bool FRefinedPlayer::QuickUseItem()
	{
		FWorldItem* Item = InHand;
		FInventoryItem* Record = Inventory.ChosenItem();
		if (Item == nullptr || Record == nullptr)
		{
			return false;
		}
		const int32 Use = UseOf(Record->Item).Use;
		if (Use == ItemUse::Thrown || Use == ItemUse::ThrownApart)
		{
			// Struck with a thrown kind in hand, it flies from her hand at once.
			Inventory.TakeOneChosen();
			if (HeldBody() == Item)
			{
				LetHeldGo();
			}
			const std::array<float, 2> Speed = Use == ItemUse::Thrown ? std::array<float, 2>{FacingX * 10.0f, -5.0f}
				: std::array<float, 2>{FacingX * 5.0f, 0.0f};
			const bool bStraight = Item->Item() == StraightThrown || Item->Kind() == PotionKind;
			Item->FaceWay(bStraight ? 1.0f : FacingX);
			Item->Throw(ThrowFrom, Speed, ThrownPull);
			InHand = nullptr;
			return true;
		}
		if (Use != ItemUse::Eaten && Use != ItemUse::Drunk)
		{
			return false;
		}
		// An eaten or drunk one is used at once.
		UseItemInHand(*Item);
		Record = Inventory.PartChosen();
		Record->Uses = std::max(0, Record->Uses + 1);
		CopyChosenToHand(*Item);
		if (HeldBody() == Item)
		{
			LetHeldGo();
		}
		if (MostUsesOf(Record->Item) <= Record->Uses)
		{
			if (!TurnChosenItem())
			{
				Inventory.TakeOneChosen();
			}
			else if (Record->Item == DroppedSeed)
			{
				*Record = FInventoryItem{};
				Inventory.TakeOneChosen();
				if (Objects != nullptr)
				{
					Objects->LeaveItem(*Item);
				}
				LetHeldGo();
				Item->EndTask();
				InHand = nullptr;
			}
		}
		return true;
	}
}
