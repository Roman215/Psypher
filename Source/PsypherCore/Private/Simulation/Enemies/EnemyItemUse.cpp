#include "Simulation/Enemies/RefinedEnemy.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Combat/CombatTables.h"
#include "Simulation/Items/ItemUse.h"
#include "Simulation/Items/WorldItem.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"

#include "../Data/ItemUseData.h"

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		/** ENEMY.USEITEM_*: the wait before its use, the speeds it throws and drops an item at. */
		namespace Parameter
		{
			constexpr std::size_t ItemInterval = 0x9CA, UseWait = 0x9CB, ThrowSpeedX = 0x9CC, ThrowSpeedY = 0x9CD;
			constexpr std::size_t DropSpeedX = 0x9CE, DropSpeedY = 0x9CF;
		}

		/** The heal it takes up instead below this share of its hit points. */
		constexpr int32 HealPotion = 0x17E;
		constexpr float HealBelow = 0.3f;
		/** The items it drops near rather than throws: the mist, the stones. */
		constexpr int32 Mist = 0x179, Stones = 0x18C;
		/** The hand box it makes and holds an item at (one type's own, every other's the holding box). */
		constexpr int32 OwnHandType = 0x21;
		constexpr uint32 OwnHand = 0xF, Hand = 0x10;
		/** Its flags while it uses an item: the held item turned along its hand, its facing left alone, the same as its
		 * holder's. */
		constexpr uint32 TurnsHeld = 1u << 28, LeavesFacing = 1u << 30, FacesAlong = 1u << 31;
		/** An item's use, by its definition: the step of the action that runs it (eaten 5, drunk 6, 2 4, thrown 2, thrown
		 * apart 3), else none (7). */
		constexpr uint16 UseSteps[] = {5, 6, 4, 2, 3};
		constexpr uint16 Done = 7;
		/** An item's pull as it is thrown. */
		constexpr float ThrownPull = 0.7f;
		/** The items that never break as they fall from a hand: the kinds 8-15, 233 and 234, and 2. */
		bool NeverBreaks(int32 Item)
		{
			return static_cast<uint32>(Item - 8) < 8u || static_cast<uint32>(Item - 0xE9) < 2u || Item == 2;
		}
		/** The item that always breaks as it falls from a hand. */
		constexpr int32 AlwaysBreaks = 0x194;
		/** An item's use as a hand takes it up (none past the items). */
		ItemUseData::FItemUse UseOf(int32 Item)
		{
			return 0 <= Item && Item < static_cast<int32>(std::size(ItemUseData::Uses))
				? ItemUseData::Uses[static_cast<std::size_t>(Item)] : ItemUseData::FItemUse{0, -1, 0};
		}
	}

	FWorldItem* FRefinedEnemy::HeldItem() const
	{
		FRefinedObject* Held = HeldBody();
		return Held != nullptr && Held->IsWorldItem() ? static_cast<FWorldItem*>(Held) : nullptr;
	}

	std::array<float, 2> FRefinedEnemy::ItemThrowSpeed(int32 Item) const
	{
		if (Item == Mist || Item == Stones)
		{
			return {Parameters.Float(Parameter::DropSpeedX) * FacingX, -Parameters.Float(Parameter::DropSpeedY)};
		}
		return {Parameters.Float(Parameter::ThrowSpeedX) * FacingX, -Parameters.Float(Parameter::ThrowSpeedY)};
	}

	bool FRefinedEnemy::DrawItem(std::initializer_list<std::array<int32, 2>> Choices)
	{
		if (ScriptSequence.OnEntry(0, true))
		{
			ItemToUse = 0;
			// Its share of its hit points as shown (its boss gauge's bar when it has one), as whole numbers.
			const FBossGauge* Gauge = Objects != nullptr ? Objects->Gauges().Of(*this) : nullptr;
			const int32 Most = static_cast<int32>(static_cast<float>(Gauge != nullptr ? Gauge->BarMost : MostHitPoints()));
			const int32 Shown = Gauge != nullptr ? Gauge->Bar : HitPoints;
			const float Share = Most != 0
				? static_cast<float>(static_cast<int32>(static_cast<float>(Shown))) / static_cast<float>(Most) : 0.0f;
			if (HealBelow <= Share)
			{
				int32 Item = -1;
				uint32 Total = 0;
				int32 Count = 0;
				for (const auto& [Number, Weight] : Choices)
				{
					if (Weight == -1)
					{
						break;
					}
					Total += static_cast<uint32>(Weight);
					++Count;
				}
				if (Count != 0 && Total != 0)
				{
					int32 Remainder = static_cast<int32>(Random.Next() % Total);
					for (const auto& [Number, Weight] : Choices)
					{
						if (Weight == -1)
						{
							break;
						}
						if (Remainder < Weight)
						{
							Item = Number;
							break;
						}
						Remainder -= Weight;
					}
				}
				ItemToUse = Item;
			}
			else
			{
				// Low, it takes up the heal (a draw spent all the same).
				Random.Next();
				ItemToUse = HealPotion;
			}
		}
		if (ScriptSequence.OnEntry(1, true))
		{
			Request(EnemyAction::UseItem);
		}
		return Action() != EnemyAction::UseItem;
	}

	int32 FRefinedEnemy::ItemInterval(int32) const
	{
		return static_cast<int32>(Parameters.Float(Parameter::ItemInterval));
	}

	void FRefinedEnemy::UseItemAction()
	{
		constexpr uint32 Level = 1;
		FWorldItem* Item = HeldItem();
		ObjectFlags[1] |= Object1::Weightless | TurnsHeld | LeavesFacing | FacesAlong;
		const uint16 Step = Sequence.Steps()[Level];
		bool bDone = false;
		switch (Step)
		{
		case 0:
			// Its pose; as its hand is posed, the item made there and taken up.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(MapAnimation(20000));
			}
			if (Item == nullptr && BoxCorner(ObjectType == OwnHandType ? OwnHand : Hand, 0))
			{
				if (ItemToUse == 0)
				{
					EndAction(0);
					return;
				}
				FWorldItem* Made = Objects != nullptr ? Objects->MakeHeldItem(ItemToUse) : nullptr;
				if (Made == nullptr)
				{
					ItemToUse = 0;
					EndAction(0);
					return;
				}
				Made->User = this;
				Made->SetHeld(true);
				Seize(*Made);
				ItemWait = ItemInterval(ItemToUse);
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(Level, 1);
			}
			return;
		case 1:
		{
			// Shown a while; then used by its kind of use.
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(20001);
			}
			if (Sequence.Ages()[Level] <= static_cast<uint32>(Parameters.Float(Parameter::UseWait)))
			{
				return;
			}
			const int32 Use = UseOf(ItemToUse).Use;
			Sequence.SetStep(Level, 0 <= Use && Use < static_cast<int32>(std::size(UseSteps))
				? UseSteps[Use] : Done);
			return;
		}
		case 2:
			bDone = ThrowItemSteps(Level + 1, Item, MapAnimation(10080));
			break;
		case 3:
		{
			int32 Pose = MapAnimation(10082);
			if (Pose == -1)
			{
				Pose = MapAnimation(10081);
				if (Pose == -1)
				{
					Pose = MapAnimation(10080);
				}
			}
			bDone = ThrowItemSteps(Level + 1, Item, Pose);
			break;
		}
		case 4:
			bDone = RaiseItemSteps(Level + 1, Item);
			break;
		case 5:
			bDone = EatItemSteps(Level + 1, Item);
			break;
		case 6:
			bDone = DrinkItemSteps(Level + 1, Item);
			break;
		case Done:
			// Over: the item gone from its hand.
			ItemToUse = 0;
			if (Item != nullptr)
			{
				Item->EndTask();
				if (HeldBody() == Item)
				{
					LetHeldGo();
				}
			}
			EndAction(0);
			return;
		default:
			bDone = true;
			break;
		}
		if (bDone)
		{
			Sequence.SetStep(Level, Done);
		}
	}

	bool FRefinedEnemy::ThrowItemSteps(uint32 Level, FWorldItem* Item, int32 Pose)
	{
		ObjectFlags[1] |= FacesAlong;
		if (Sequence.Steps()[Level] != 0)
		{
			return false;
		}
		if (Sequence.OnEntry(Level, true))
		{
			// Out of the hand's grip, to stand still until the throw.
			if (Item != nullptr)
			{
				Item->SetHeld(false);
				Item->LetGo();
			}
			SetAnimation(Pose);
		}
		if (Item != nullptr && !BoxCorner(ObjectType == OwnHandType ? OwnHand : Hand, 0))
		{
			// As its hand box goes, thrown from where it stands, facing the way it goes.
			const std::array<float, 2> Speed = ItemThrowSpeed(ItemToUse);
			Item->FaceWay(0.0f <= Speed[0] ? 1.0f : -1.0f);
			Item->Throw(Item->Body.Motion.Position, Speed, ThrownPull);
			if (HeldBody() == Item)
			{
				LetHeldGo();
			}
		}
		return AnimationEnded();
	}

	bool FRefinedEnemy::RaiseItemSteps(uint32 Level, FWorldItem* Item)
	{
		ObjectFlags[1] |= FacesAlong;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// Its pose taking it up.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(MapAnimation(10076));
			}
			if (!AnimationEnded())
			{
				return false;
			}
			break;
		case 1:
			// Held up for the item's frames; then used, and out of its hand.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(MapAnimation(10077));
			}
			if (Sequence.Ages()[Level] < static_cast<uint32>(UseOf(ItemToUse).Frames))
			{
				return false;
			}
			if (Item != nullptr)
			{
				UseItem(FUsedItem{Item->Item(), Item->Grade(), Item->Body.Motion.Position, Item->Facing(), Item->User,
					Item});
				if (HeldBody() == Item)
				{
					LetHeldGo();
				}
			}
			break;
		case 2:
			// Its last pose.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(MapAnimation(10078));
			}
			return AnimationEnded();
		default:
			return false;
		}
		Sequence.SetStep(Level, static_cast<uint16>(Sequence.Steps()[Level] + 1));
		return false;
	}

	bool FRefinedEnemy::EatItemSteps(uint32 Level, FWorldItem* Item)
	{
		ObjectFlags[1] &= ~LeavesFacing;
		const uint16 Step = Sequence.Steps()[Level];
		const bool bEntered = Sequence.OnEntry(Level, true);
		if (Step == 1)
		{
			// Eaten up: what is left of it gone, and its last pose.
			if (bEntered)
			{
				if (Item != nullptr)
				{
					Item->EndTask();
					if (HeldBody() == Item)
					{
						LetHeldGo();
					}
				}
				SetAnimation(MapAnimation(10072));
			}
			return AnimationEnded();
		}
		// A bite (0 first, then 2 and 3 by turns, each entered anew): its pose; at the pose's bite the item used, and what
		// is left of it (its emptied item) in its place, or nothing; then the item's frames.
		if (bEntered)
		{
			SetAnimation(MapAnimation(Step != 0 ? 10071 : 10070));
		}
		const uint32 Bite = Level + 1;
		const uint16 BiteStep = Sequence.Steps()[Bite];
		if (BiteStep == 1)
		{
			if (static_cast<uint32>(DrinkFrames) <= Sequence.Ages()[Bite])
			{
				DrinkFrames = 0;
				if (Item == nullptr)
				{
					Sequence.SetStep(Level, 1);
				}
				else
				{
					Sequence.SetStep(Level, Step == 2 ? 3 : 2);
				}
			}
		}
		else if (BiteStep == 0)
		{
			const int32 At = EventTime(9);
			if (At < 0 || static_cast<int32>(BodySprite.Time) == At)
			{
				DrinkFrames = UseOf(ItemToUse).Frames;
				if (Item != nullptr)
				{
					UseItem(FUsedItem{Item->Item(), Item->Grade(), Item->Body.Motion.Position, Item->Facing(), Item->User,
						Item});
					const int32 Left = UseOf(ItemToUse).Emptied;
					if (Left == 0)
					{
						Item->EndTask();
						if (HeldBody() == Item)
						{
							LetHeldGo();
						}
					}
					else
					{
						Item->BecomeItem(Left);
						ItemToUse = Left;
					}
				}
				Sequence.SetStep(Bite, 1);
			}
		}
		return false;
	}

	bool FRefinedEnemy::DrinkItemSteps(uint32 Level, FWorldItem* Item)
	{
		ObjectFlags[1] |= FacesAlong;
		const uint16 Step = Sequence.Steps()[Level];
		if (Step == 2)
		{
			// Emptied: its last pose; the bottle gone as its hand box goes.
			ObjectFlags[1] &= ~LeavesFacing;
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(MapAnimation(10075));
				if (Item != nullptr)
				{
					Item->AskHeld(5);
				}
			}
			if (Item != nullptr && !BoxCorner(ObjectType == OwnHandType ? OwnHand : Hand, 0))
			{
				Item->EndTask();
				if (HeldBody() == Item)
				{
					LetHeldGo();
				}
			}
			return AnimationEnded();
		}
		if (Step != 0)
		{
			// Drunk (1, and 3 again while it has uses left): its pose for the item's frames, then the item used.
			ObjectFlags[1] &= ~LeavesFacing;
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(MapAnimation(Step != 1 ? 10074 : 10073));
				DrinkFrames = UseOf(ItemToUse).Frames;
				if (Item != nullptr && Item->Kind() == 6)
				{
					Item->AskHeld(Step == 1 ? 3 : 2);
				}
			}
			if (Sequence.Ages()[Level] < static_cast<uint32>(DrinkFrames))
			{
				return false;
			}
			int32 Left = 0;
			if (Item != nullptr)
			{
				UseItem(FUsedItem{Item->Item(), Item->Grade(), Item->Body.Motion.Position, Item->Facing(), Item->User,
					Item});
				Item->bUsed = true;
				Item->TimesUsed = std::max(0, Item->TimesUsed + 1);
				Left = std::max(0, Item->MostUses() - Item->TimesUsed);
				if (Left == 0)
				{
					// Used up: its emptied item in its place.
					const int32 Emptied = UseOf(ItemToUse).Emptied;
					if (Emptied != 0)
					{
						Item->BecomeItem(Emptied);
						ItemToUse = Emptied;
					}
				}
				Item->User = nullptr;
				if (0 < Left)
				{
					if (Step != 3)
					{
						Sequence.SetStep(Level, 3);
					}
					else
					{
						Sequence.SetStep(Level, Step + 1);
					}
					return false;
				}
			}
			Sequence.SetStep(Level, 2);
			return false;
		}
		// Opened first.
		if (Sequence.OnEntry(Level, true))
		{
			if (Item == nullptr || Item->Kind() != 6)
			{
				Sequence.SetStep(Level, 1);
				return false;
			}
			Item->FaceWay(1.0f);
			Item->Open();
		}
		if (Item == nullptr)
		{
			return false;
		}
		if (Item->Opened())
		{
			Sequence.SetStep(Level, 1);
		}
		return false;
	}

	void FRefinedEnemy::DropHeldItem()
	{
		FWorldItem* Item = HeldItem();
		if (Item == nullptr)
		{
			return;
		}
		// It breaks as it falls when used, or by the difficulty's chance (a draw all the same); else it is left behind
		// for the taking, as often as the difficulty allows the body.
		const bool bChance = CombatDifficulty::HeldItemBreaks(Settings().Difficulty, Random);
		bool bBreaks = Item->bUsed ? true : bChance;
		if (CombatDifficulty::HeldItemDrops(Settings().Difficulty, BossRank() != EBossRank::None) <= DroppedItems)
		{
			bBreaks = true;
		}
		if (!bBreaks)
		{
			++DroppedItems;
		}
		if (Item->Item() == AlwaysBreaks)
		{
			bBreaks = true;
		}
		if (NeverBreaks(Item->Item()))
		{
			bBreaks = false;
		}
		ReleaseHeld(1.0f, {0.0f, -10.0f});
		if (!bBreaks)
		{
			if (Objects != nullptr)
			{
				Objects->LeaveItem(*Item);
			}
			Item->EndTask();
			return;
		}
		Item->bBreaksOnBounce = true;
		Item->Fall();
	}

	void FRefinedEnemy::ShotEnded(FRefinedShot& Shot, bool bLanded)
	{
		LeaveCurse(Shot, bLanded);
	}
}
