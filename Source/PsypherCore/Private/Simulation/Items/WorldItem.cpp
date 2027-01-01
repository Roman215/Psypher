#include "Simulation/Items/WorldItem.h"

#include "Presentation/Data/ItemIconAnimations.h"
#include "Presentation/StageItemPose.h"
#include "Simulation/ArrangementDrops.h"
#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Data/InventoryData.h"
#include "Simulation/Combat/AttachedEffects.h"
#include "Simulation/Items/ItemUse.h"
#include "../Data/EquipmentData.h"
#include "Simulation/Effects/StageEffects.h"
#include "Simulation/Enemies/Belial.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Props/HangingFruit.h"
#include "Simulation/Shots/RefinedShot.h"

#include "../Combat/DownKinds.h"

#include <algorithm>
#include <cmath>

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		namespace Parameter
		{
			/** A wall's rebound: its least and largest speed, its share of the speed it struck at, its spread; the
			 * largest speed across a knocked item keeps. */
			constexpr std::size_t WallLeast = 0x83, WallMost = 0x84, WallRate = 0x85, WallSpread = 0x86;
			constexpr std::size_t KnockLimit = 0x87;
			constexpr std::size_t ShadowDepth = 0xC4;
		}

		/** The actions of a drop beside the common ones: readied after its entrance, and knocked away; held in a hand,
		 * thrown, let go. */
		namespace ItemAction
		{
			constexpr uint16 Ready = 1, KnockedAway = 12, Held = 100, Thrown = 0x66, Dropped = 0x69, HeldUp = 0x6A,
				LetGo = 0x6B, Stowed = 0x6C;
		}
		/** The potions' kind. */
		constexpr int32 PotionKind = 6;
		/** A potion bursting as it lands (the stage's on-memory effect). */
		constexpr int32 PotionBurst = 0x2A6;
		/** A thrown potion's spin a frame. */
		constexpr float PotionSpin = 0.20943952f;
		/** An emptied bottle's pose, and the items whose emptied pose is their own third. */
		constexpr int32 EmptyBottle = 0x255;
		constexpr int32 OwnEmptied[] = {0x191, 0x192, 0xD9};
		/** The potion that shows another bottle in the hand of a body made small. */
		constexpr int32 SmallBottlePotion = 0x183;

		/** A potion's record by its item (none for another). */
		const EquipmentData::FPotion* FindPotion(int32 Item)
		{
			for (const EquipmentData::FPotion& Potion : EquipmentData::Potions)
			{
				if (Potion.Item == Item)
				{
					return &Potion;
				}
			}
			return nullptr;
		}

		/** The launch speeds of the size classes 4 to 7; the others take the item's own. */
		constexpr float ClassLaunches[] = {12.0f, 10.0f, 8.0f, 6.0f};
		/** The animation an item without a definition shows. */
		constexpr int32 NoDefinition = 0xDB;
		/** The surface's dust a landing raises. */
		constexpr int32 LandingDust = 3;
	}

	int32 ItemKind(int32 Item)
	{
		if (Item < 0 || Item > InventoryData::Ranges[std::size(InventoryData::Ranges) - 1].Last)
		{
			return -1;
		}
		return std::ranges::lower_bound(InventoryData::Ranges, Item, {}, &InventoryData::FRange::Last)->Kind;
	}

	namespace
	{
		constexpr FObjectLight ItemLight{true, {0.0f, 20.0f}, {0, 0, 0, 0}, 160.0f};
	}

	FWorldItem::FWorldItem(const FSpriteAnimationSet& OnMemory, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 Item, int8 Grade, bool bForUse)
		: FRefinedObject(OnMemory, InParameters, InRandom), Number(Item), ItemGrade(Grade)
	{
		ObjectType = bForUse ? HeldType : Type;
		Group = 2;
		BodyLight = ItemLight;
	}

	FWorldItem::FWorldItem(const FSpriteAnimationSet& Animations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 CharacterType)
		: FRefinedObject(Animations, InParameters, InRandom)
	{
		ObjectType = CharacterType;
		BodyLight = ItemLight;
	}

	void FWorldItem::Enter(std::array<float, 2> Place, std::array<float, 2> Speed)
	{
		EnterLevel(0, Settings().Difficulty);
		Body.Motion.Position = Place;
		Body.Motion.Previous = Place;
		Body.Ground.FallStartY = -100000.0f;
		SetVelocity(Speed);
		Sequence.SetStep(0, ObjectAction::Entrance);
	}

	void FWorldItem::ActionChanging(uint16 Next)
	{
		if (constexpr int32 Seed = 0; Next == Planted && Kind() == Seed)
		{
			Sign = ERadarSign::Shape;
			PlayAnimation(BodySprite.Animation, BodySprite.TimeUnlooped, false);
		}
	}

	float FWorldItem::ShadowDepth() const
	{
		constexpr uint16 Grown = 0x7D;
		return Action() == Planted || Action() == Grown ? 0.0f : Parameters.Float(Parameter::ShadowDepth);
	}

	bool FWorldItem::MayBeTaken() const
	{
		// At rest, or once it has bounced; a seed set in the ground is not to be taken, nor one an enemy took up.
		if (ObjectType == HeldType)
		{
			return false;
		}
		if (Action() != ObjectAction::Idle && BounceCount == 0)
		{
			return false;
		}
		return !(Kind() == 0 && Action() == Planted);
	}

	void FWorldItem::DrawPass()
	{
		constexpr int32 Unturned = 0xF4;
		const int32 Sort = Kind();
		const float Way = FacingX;
		if (Sort == 0 || Sort == 4 || Sort == 6 || Sort == 7 || Number == Unturned)
		{
			FacingX = 1.0f;
		}
		FRefinedObject::DrawPass();
		FacingX = Way;
	}

	bool FWorldItem::AdmitsStrike(FHitRecord& Hit)
	{
		// A shot whose class or kind says so is turned away, and a mandragora's strike while it marches.
		const FRefinedShot* Shot = Hit.Attacker != nullptr ? Hit.Attacker->AsShot() : nullptr;
		if (Shot != nullptr && Shot->ItemsTurnAway())
		{
			return false;
		}
		return Hit.Attacker == nullptr || !Hit.Attacker->IsMandragora() || !Hit.Attacker->HasEffect(EffectKind::March);
	}

	int32 FWorldItem::MapAnimation(int32 Request)
	{
		// Its idle, flinch and flight all show the item itself.
		if (Request != 10000 && Request != 10001 && Request != 10021)
		{
			return -1;
		}
		const std::size_t Index = static_cast<std::size_t>(Number);
		return Index < std::size(Presentation::ItemIconAnimations) ? Presentation::ItemIconAnimations[Index]
			: NoDefinition;
	}

	void FWorldItem::Request(uint16 Next)
	{
		// Leaving its planted action, it is no longer among the planted items.
		if (Next != Planted && Action() == Planted && Objects != nullptr)
		{
			Objects->RemovePlanted(*this);
		}
		// But for its entrance, readying and knocking away, a pending throw's or planting's action comes first; a held
		// item goes to its hand.
		if (12 < Next || ((0x1003u >> Next) & 1u) == 0)
		{
			if (bHeld)
			{
				Next = 100;
			}
			else if (NextAction < 4)
			{
				constexpr uint16 Pending[] = {0x6B, 0x66, 0x67, 0x6A};
				Next = Pending[NextAction];
			}
			else if (NextAction == 5)
			{
				Next = ItemAction::Stowed;
			}
			NextAction = 4;
		}
		ObjectRequest(Next);
	}

	void FWorldItem::EndAction(int32)
	{
		constexpr int32 RestFrames = 180;
		Request(ObjectAction::Idle);
		IdleFrames = RestFrames;
	}

	void FWorldItem::Forget(const FRefinedObject& Gone)
	{
		FRefinedObject::Forget(Gone);
		for (FHangingFruit*& Fruit : Fruits)
		{
			if (Fruit == &Gone)
			{
				Fruit = nullptr;
			}
		}
	}

	int32 FWorldItem::LaunchClass() const
	{
		return WeightClass();
	}

	void FWorldItem::RunActions()
	{
		Sequence.Update([this](ESequencePhase Phase)
		{
			if (Phase == ESequencePhase::Step)
			{
				Step();
			}
			return true;
		});
	}

	void FWorldItem::Step()
	{
		// Every frame of every action: kept off the push and out of the director's sight, a coin out of play.
		constexpr uint32 OutOfSight = 1u << 6, Pushless = 1u << 9, Twenty = 1u << 20, OutOfPlay = 1u << 16;
		constexpr uint32 Five = 1u << 5, Eleven = 1u << 11;
		const uint16 Current = Action();
		// Through the player's holding up of a find it moves on, all but a planted seed.
		constexpr int32 SeedKind = 0;
		if (Current < 2 || (Objects != nullptr && Objects->HoldsUpReward() && (Kind() != SeedKind || Current != Planted)))
		{
			ObjectFlags[1] |= OutOfSight;
		}
		ObjectFlags[0] |= Twenty | Pushless | OutOfSight;
		ObjectFlags[1] |= Five | Object1::Pinned | Eleven;
		if (Kind() == 7)
		{
			ObjectFlags[0] |= OutOfPlay;
		}
		RunDropAction();
	}

	void FWorldItem::RunDropAction()
	{
		constexpr uint32 OutOfSight = 1u << 6, OutOfPlay = 1u << 16;
		switch (Action())
		{
		case ObjectAction::Entrance:
			// Its resources are the stage's own: it appears at once and is readied.
			ObjectFlags[1] |= OutOfSight;
			if (Sequence.Steps()[1] == 0)
			{
				Sequence.SetStep(1, 1);
				return;
			}
			Appear();
			Request(ItemAction::Ready);
			return;
		case ItemAction::Ready:
			// Then the action asked of it once readied (a seed left in the ground, its planting), else its rest.
			ObjectFlags[0] |= OutOfPlay;
			ObjectFlags[1] |= Object1::Weightless;
			Request(0 <= ReadiedAction ? static_cast<uint16>(ReadiedAction) : ObjectAction::Idle);
			return;
		case ObjectAction::Idle:
			Rest();
			return;
		case ObjectAction::Fall:
			if (!Grounded())
			{
				ObjectFlags[0] |= OutOfPlay;
			}
			if (Flight(1.0f, 1))
			{
				EndAction(0);
			}
			return;
		case ObjectAction::Flinch:
			// Struck, it hops; taking the action's entry here leaves the flinch's own pose unset, as the original does.
			if (Sequence.OnEntry(0, true))
			{
				Body.Ground.VerticalVelocity = -10.0f;
			}
			FlinchAction();
			return;
		case ItemAction::KnockedAway:
			KnockAwayAction();
			return;
		case ItemAction::Held:
			HeldAction();
			return;
		case ItemAction::Thrown:
			ThrownAction();
			return;
		case ItemAction::LetGo:
			LetGoAction();
			return;
		case ItemAction::Stowed:
			LetGoAction();
			// Not drawn.
			ObjectFlags[2] |= (1u << 3) | (1u << 10);
			return;
		case ItemAction::HeldUp:
			HeldUpAction();
			return;
		case ItemAction::Dropped:
			DropAction();
			return;
		case Planted:
			PlantedAction();
			return;
		case ObjectAction::Vanishing:
			VanishAction();
			return;
		default:
			return;
		}
	}

	int32 FWorldItem::MostUses() const
	{
		const EquipmentData::FPotion* Potion = Kind() == PotionKind ? FindPotion(Number) : nullptr;
		return Potion != nullptr ? Potion->Uses : 1;
	}

	void FWorldItem::LetGo()
	{
		NextAction = 0;
		if (2 <= Action())
		{
			Request(ItemAction::LetGo);
		}
	}

	void FWorldItem::Stow()
	{
		NextAction = 5;
		if (2 <= Action())
		{
			Request(ItemAction::Stowed);
		}
	}

	void FWorldItem::HoldUp()
	{
		NextAction = 3;
		if (2 <= Action())
		{
			Request(ItemAction::HeldUp);
		}
		// Raised as it is taken up.
		HeldAsk = 4;
	}

	void FWorldItem::Throw(std::array<float, 2> From, std::array<float, 2> Speed, float Pull)
	{
		ThrownFrom = From;
		ThrownSpeed = Speed;
		ThrownPull = Pull;
		NextAction = 1;
		if (2 <= Action())
		{
			Request(ItemAction::Thrown);
		}
	}

	int32 FWorldItem::HeldPose() const
	{
		if (Kind() == PotionKind)
		{
			const EquipmentData::FPotion* Potion = FindPotion(Number);
			int32 Pose = Potion != nullptr ? Potion->HeldAnimation : -1;
			if (Number == SmallBottlePotion && User != nullptr && User->HasEffect(EffectKind::Small))
			{
				++Pose;
			}
			return Pose;
		}
		const std::size_t Index = static_cast<std::size_t>(Number);
		return Index < std::size(Presentation::ItemIconAnimations) ? Presentation::ItemIconAnimations[Index] + 1 : -1;
	}

	void FWorldItem::HeldAction()
	{
		// Still in the hand, out of play and out of reach; hidden once nothing holds it.
		constexpr uint32 OutOfPlay = 1u << 16, OutOfSight = 1u << 6, Eight = 1u << 8;
		ObjectFlags[0] |= Object::OwnMotion;
		VelocityX = 0.0f;
		Body.Ground.VerticalVelocity = 0.0f;
		ObjectFlags[1] |= OutOfSight;
		ObjectFlags[2] |= Eight;
		ObjectFlags[0] |= Object::Floating | Object::OwnMotion;
		if (HeldBy() == nullptr)
		{
			ObjectFlags[2] |= Object2::Hidden;
		}
		ObjectFlags[0] |= Object::Rising | OutOfPlay;
		if (!bHeld)
		{
			EndAction(0);
			return;
		}
		const int32 Pose = HeldPose();
		switch (Sequence.Steps()[1])
		{
		case 0:
			ChangeAnimation(10000);
			break;
		case 1:
			// Opened: its pose, then once it has played a while, open.
			if (Sequence.OnEntry(1, true))
			{
				ChangeAnimation(Pose);
			}
			if (Sequence.Ages()[1] < 27)
			{
				return;
			}
			bOpened = true;
			break;
		case 2:
		case 3:
			if (Sequence.OnEntry(1, true))
			{
				ChangeAnimation(Pose + 1);
			}
			break;
		case 4:
			if (Sequence.OnEntry(1, true))
			{
				// Emptied: its next pose while it has uses left; else its own emptied pose, or the empty bottle.
				int32 Emptied = Pose + 3;
				if (TimesUsed < MostUses())
				{
					Emptied = Pose + 2;
				}
				else if (std::ranges::find(OwnEmptied, Number) == std::end(OwnEmptied) && Kind() == PotionKind)
				{
					Emptied = EmptyBottle;
				}
				ChangeAnimation(Emptied);
			}
			break;
		default:
			return;
		}
		// The step its user asked, taken now.
		constexpr uint32 AskedSteps[] = {0, 1, 2, 3, 0, 4};
		if (HeldAsk < 1 || HeldAsk > 5 || HeldAsk == 4)
		{
			return;
		}
		Sequence.SetStep(1, static_cast<uint16>(AskedSteps[HeldAsk]));
		HeldAsk = 0;
	}

	void FWorldItem::HeldUpAction()
	{
		// Still, out of play and out of every reach; hidden once nothing holds it.
		constexpr uint32 OutOfPlay = 1u << 16, RunsThroughPause = 1u << 6, Eight = 1u << 8, FacesAlong = 1u << 31;
		ObjectFlags[0] |= Object::OwnMotion;
		VelocityX = 0.0f;
		Body.Ground.VerticalVelocity = 0.0f;
		ObjectFlags[1] |= RunsThroughPause;
		ObjectFlags[2] |= Eight;
		ObjectFlags[0] |= Object::Floating | Object::OwnMotion;
		if (HeldBy() == nullptr)
		{
			ObjectFlags[2] |= Object2::Hidden;
		}
		ObjectFlags[0] |= Object::Rising | OutOfPlay;
		ObjectFlags[1] |= FacesAlong;
		// A potion's bottle by its record (none for another item).
		const bool bPotion = Kind() == PotionKind;
		const EquipmentData::FPotion* Potion = bPotion ? FindPotion(Number) : nullptr;
		const int32 Bottle = Potion != nullptr ? Potion->HeldAnimation : -1;
		switch (Sequence.Steps()[1])
		{
		case 0:
			ChangeAnimation(10000);
			break;
		case 1:
			// Raised: its bottle, opened once it has played a while.
			if (Sequence.OnEntry(1, true))
			{
				ChangeAnimation(Bottle);
			}
			if (Sequence.Ages()[1] < 27)
			{
				return;
			}
			bOpened = true;
			break;
		case 2:
			// Emptied: its next pose while it has uses left, else the empty bottle.
			if (Sequence.OnEntry(1, true) && bPotion)
			{
				ChangeAnimation(TimesUsed < MostUses() ? Bottle + 2 : EmptyBottle);
			}
			break;
		default:
			return;
		}
		if (HeldAsk == 5)
		{
			Sequence.SetStep(1, 2);
		}
		else if (HeldAsk == 4)
		{
			Sequence.SetStep(1, 1);
		}
		else
		{
			return;
		}
		HeldAsk = 0;
	}

	void FWorldItem::LetGoAction()
	{
		// Standing still, weightless, out of play and out of every reach.
		ChangeAnimation(10000);
		VelocityX = 0.0f;
		Body.Ground.VerticalVelocity = 0.0f;
		Gravity = 0.0f;
		constexpr uint32 First = (1u << 0) | (1u << 1) | (1u << 2) | (1u << 7) | (1u << 9) | (1u << 10) | (1u << 16)
			| (1u << 20) | (1u << 21) | (1u << 23) | (1u << 24);
		constexpr uint32 Second = (1u << 0) | (1u << 1) | (1u << 6) | (1u << 10) | (1u << 14) | (1u << 19)
			| (1u << 20) | (1u << 31);
		ObjectFlags[0] |= First;
		ObjectFlags[1] |= Second;
		ObjectFlags[2] |= 1u << 8;
	}

	void FWorldItem::DropAction()
	{
		// Thrown away, it drops where it was left, out of play, and lies there as nobody's.
		constexpr uint32 OutOfPlay = 1u << 16, Unstruck = 1u << 23;
		constexpr float DropScale = 0.4f;
		constexpr int32 Nobody = 2;
		if (Sequence.OnEntry(0, true))
		{
			ChangeAnimation(10000);
		}
		ObjectFlags[0] |= OutOfPlay | Unstruck;
		FacingX = 1.0f;
		if (Flight(DropScale, 1))
		{
			Group = Nobody;
			EndAction(0);
		}
	}

	void FWorldItem::ThrownAction()
	{
		constexpr uint32 OutOfPlay = 1u << 16, RunsThroughPause = 1u << 6;
		ObjectFlags[0] |= Object::Floating | Object::OwnMotion | OutOfPlay;
		// Thrown by the player on the easier difficulties, the objects wait for it and it flies on through their pause.
		const EDifficulty Difficulty = Settings().Difficulty;
		if (User != nullptr && User->IsPlayer() && (Difficulty == EDifficulty::Easy || Difficulty == EDifficulty::Normal)
			&& Objects != nullptr)
		{
			Objects->Pause().Objects.Request(1);
			ObjectFlags[1] |= RunsThroughPause;
		}
		if (Sequence.OnEntry(0, true))
		{
			// Set off from where it was let go: its own animation (a potion's bottle itself, another its next).
			const std::size_t Index = static_cast<std::size_t>(Number);
			const int32 Own = Index < std::size(Presentation::ItemIconAnimations)
				? Presentation::ItemIconAnimations[Index] : -1;
			ChangeAnimation((Kind() != PotionKind ? 1 : 0) + Own);
			Body.Motion.Position = ThrownFrom;
			SetVelocity(ThrownSpeed);
		}
		Gravity = ThrownPull;
		ObjectFlags[0] &= ~Object::Floating;
		ObjectFlags[0] |= Object::OwnMotion;
		if (Kind() == PotionKind)
		{
			DrawTurn += PotionSpin;
		}
		if (Body.Ground.VerticalVelocity < 0.0f || !Grounded())
		{
			return;
		}
		// Landed: a potion bursts, and the item is used where it lies, by the body that took it up.
		if (Kind() == PotionKind)
		{
			RaiseOwnEffect(PotionBurst);
		}
		DrawTurn = 0.0f;
		if (User != nullptr)
		{
			User->UseItem(FUsedItem{Number, ItemGrade, Body.Motion.Position, FacingX, User, this});
		}
		bTaskEnded = true;
	}

	void FWorldItem::IdleAction()
	{
		// Drawn by a force zone this frame or the last.
		constexpr uint32 Forced = 1u << 13;
		const bool bDrawn = ((ObjectFlags[1] | ObjectHistory[1]) & Forced) != 0;
		if (Sequence.Steps()[1] == 1)
		{
			// Belial's vacuum has it up: spinning, kicked up again as it lands, until the pull ends.
			constexpr float LeastKick = 5.0f, Spin = 0.20943952f;
			if (!Sequence.OnEntry(1, true) && Grounded() && 0.0f <= Body.Ground.VerticalVelocity)
			{
				Body.Ground.VerticalVelocity = LeastKick < Body.Ground.LandingSpeed ? -Body.Ground.LandingSpeed : -LeastKick;
			}
			DrawTurn += Spin;
			if (!bDrawn)
			{
				Sequence.SetStep(1, 0);
			}
			return;
		}
		if (Sequence.Steps()[1] != 0)
		{
			return;
		}
		if (Sequence.OnEntry(0, true))
		{
			DrawTurn = 0.0f;
			ChangeAnimation(10000);
			if (UsesAuthoredDropGrade(Number))
			{
				Presentation::ApplyItemGrade(BodySprite, ItemGrade);
			}
		}
		if (!Grounded())
		{
			constexpr uint32 OutOfPlay = 1u << 16;
			ObjectFlags[0] |= OutOfPlay;
			Request(ObjectAction::Fall);
			return;
		}
		if (bDrawn && ZoneMover != nullptr && ZoneMover->ObjectType == FBelial::Type)
		{
			constexpr float ThrownUp = -10.0f;
			Body.Ground.VerticalVelocity = ThrownUp;
			Sequence.SetStep(1, 1);
		}
	}

	void FWorldItem::KnockAwayAction()
	{
		ObjectFlags[0] &= ~Object::Floating;
		ObjectFlags[0] |= Object::OwnMotion;
		const uint32 Contacts = Body.Motion.ContactFlags;
		if ((Contacts & (Contact::WallLeft | Contact::WallRight)) != 0)
		{
			// Off a wall it goes back the other way, faster for a faster strike, within the rebound's bounds.
			const float Impact = std::fabs(VelocityX);
			const float Rate = Parameters.Float(Parameter::WallRate);
			float Speed = Combat::RandomBetween(Random, 0.0f, Parameters.Float(Parameter::WallSpread)) + Rate * Impact;
			const float Most = Parameters.Float(Parameter::WallMost);
			if (Most <= Speed)
			{
				Speed = Most;
			}
			if (Speed <= Parameters.Float(Parameter::WallLeast))
			{
				Speed = Parameters.Float(Parameter::WallLeast);
			}
			if ((Contacts & Contact::WallLeft) != 0 && VelocityX < 0.0f)
			{
				VelocityX = Speed;
			}
			if ((Contacts & Contact::WallRight) != 0 && 0.0f < VelocityX)
			{
				VelocityX = -Speed;
			}
		}
		const float Limit = Parameters.Float(Parameter::KnockLimit);
		if (Limit < std::fabs(VelocityX))
		{
			VelocityX = VelocityX < 0.0f ? -Limit : Limit;
		}
		if (Flight(1.0f, 1))
		{
			EndAction(0);
		}
	}

	bool FWorldItem::Flight(float Scale, uint32 Level)
	{
		ObjectFlags[0] |= Object::Rising;
		if (Sequence.Steps()[Level] != 0)
		{
			return false;
		}
		if (Sequence.OnEntry(Level, true))
		{
			// Sent off: up past its launch speed by a draw, and a little faster across the way it moves by another.
			float Launch = LaunchBase;
			const int32 Class = LaunchClass();
			if (4 <= Class && Class < 8)
			{
				Launch = ClassLaunches[Class - 4];
			}
			Body.Ground.VerticalVelocity = -((Combat::RandomBetween(Random, 0.0f, 2.0f) + Launch) * Scale);
			const float Extra = Combat::RandomBetween(Random, 0.0f, 2.0f);
			VelocityX = 0.0f <= VelocityX ? Extra + VelocityX : -(Extra - VelocityX);
			BounceCount = 0;
			return false;
		}
		// No down sends a drop flying: the rising and falling pulls are the parameters' own, at least 0.7.
		constexpr int32 NoDownKind = -1;
		const float Pull = Body.Ground.VerticalVelocity <= 0.0f ? DownKinds::RisingGravity(Parameters, NoDownKind)
			: DownKinds::FallingGravity(Parameters, NoDownKind);
		Gravity = std::max(0.7f, Pull);
		if (!Grounded() || Body.Ground.VerticalVelocity < 0.0f)
		{
			return false;
		}
		// A landing: dust for the first two, a coin's ring, then up again at half the speed it came down at.
		if (BounceCount < 2)
		{
			if (FStageEffect* Dust = RaiseFloorEffect(LandingDust, 0.0f))
			{
				Dust->Speed[0] = VelocityX * 0.5f;
				if (BounceCount == 1)
				{
					const float Smaller = Dust->Scale[0] * 0.75f;
					Dust->Scale = {Smaller, Smaller};
				}
			}
		}
		if (Kind() == CoinKind)
		{
			PlaySound(CoinSound, BounceCount == 0 ? 76 : 38);
		}
		++BounceCount;
		const float Rebound = std::fabs(Body.Ground.LandingSpeed) * -0.5f;
		Body.Ground.VerticalVelocity = Rebound;
		if (std::fabs(Rebound) <= 1.0f)
		{
			Body.Ground.VerticalVelocity = 0.0f;
			return true;
		}
		// A potion let fall to break bursts on its bounce.
		if (!bBreaksOnBounce || Kind() != PotionKind)
		{
			return false;
		}
		RaiseOwnEffect(PotionBurst);
		bTaskEnded = true;
		return true;
	}
}
