#include "Simulation/Items/RewardChest.h"

#include "Simulation/Effects/StageEffects.h"
#include "Simulation/Items/WorldItem.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/RefinedPlayer.h"

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		/** The actions of a chest beside the common ones: readied after its entrance; standing open from the start. */
		constexpr uint16 Ready = 1, Open = 100;
		/** What keeps the locked chest from every blow. */
		constexpr uint32 Spared = 1u << 20, OutOfPlay = 1u << 16;
		/** A chest's poses by variant: idle, struck, falling, landing, opening. */
		struct FChestPoses
		{
			int32 Idle, Struck, Falling, Landing, Opening;
		};
		constexpr FChestPoses VariantPoses[] = {
			{0x2DB, 0x2DC, 0x2DE, 0x2DF, 0x2DD},
			{0x32D, 0x330, 0x32F, 0x330, 0x331},
			{0x319, 0x31A, 0x31C, 0x31D, 0x31B},
			{0x323, 0x324, 0x326, 0x327, 0x325},
		};
		/** The graded chest's poses: its grade's ten from 0x2E7. */
		constexpr FChestPoses GradedPoses = {0x2E7, 0x2E8, 0x2EA, 0x2EB, 0x2E9};
		/** The drops' chest thrown into a down. */
		constexpr int32 DropBagThrown = 0x32E;
		/** The penitent's own poses: standing, struck, parting. */
		constexpr int32 PenitentIdle = 0, PenitentStruck = 8, PenitentParting = 9;
		/** Its glow as it parts, of its own animations. */
		constexpr int32 PenitentGlow = 10;
		/** The drops' chest and the penitent fade over their last frames. */
		constexpr uint32 FadeFrames = 60;
		/** Its opening pose plays at most this long before it scatters what it holds (the penitent's parting, longer). */
		constexpr uint32 OpeningFrames = 30, PartingFrames = 86;
	}

	FRewardChest::FRewardChest(const FSpriteAnimationSet& ChestAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 ChestVariant)
		: FRefinedObject(ChestAnimations, InParameters, InRandom)
	{
		ObjectType = Type;
		Variant = ChestVariant;
		BodyLight = {true, {0.0f, -40.0f}, {0x33, 0x33, 0, 0x10}, 250.0f};
		if (Variant == Penitent)
		{
			BodyLight = {true, {-14.0f, -200.0f}, {0x11, 0x88, 0, 0x10}, 600.0f};
		}
		bKeepsColoursFallen = true;
	}

	void FRewardChest::Enter(std::array<float, 2> Place, std::array<float, 2> Speed)
	{
		EnterLevel(0, Settings().Difficulty);
		Body.Motion.Position = Place;
		Body.Motion.Previous = Place;
		Body.Ground.FallStartY = -100000.0f;
		SetVelocity(Speed);
		Sequence.SetStep(0, ObjectAction::Entrance);
	}

	int32 FRewardChest::MapAnimation(int32 Request)
	{
		if (Variant == Penitent)
		{
			switch (Request)
			{
			case 10000:
				return PenitentIdle;
			case 10001:
				return PenitentStruck;
			case 10030:
				return PenitentParting;
			default:
				return -1;
			}
		}
		if (Variant < 0 || Locked < Variant)
		{
			return -1;
		}
		FChestPoses Poses = VariantPoses[Variant];
		if (Variant == 0 && ChestGrade != -1)
		{
			Poses = GradedPoses;
			for (int32* Pose : {&Poses.Idle, &Poses.Struck, &Poses.Falling, &Poses.Landing, &Poses.Opening})
			{
				*Pose += ChestGrade * 10;
			}
		}
		// A down's flight is its fall's pose, its getting up its landing's, its lying its idle's.
		switch (Request)
		{
		case 10000:
		case 10028:
			return Poses.Idle;
		case 10001:
			return Poses.Struck;
		case 10019:
		case 10022:
			return Poses.Falling;
		case 10021:
			return Variant == DropBag ? DropBagThrown : Poses.Falling;
		case 10020:
		case 10023:
			return Poses.Landing;
		case 10030:
			return Poses.Opening;
		default:
			return -1;
		}
	}

	void FRewardChest::EndAction(int32)
	{
		constexpr int32 RestFrames = 180;
		Request(ObjectAction::Idle);
		IdleFrames = RestFrames;
	}

	void FRewardChest::RunActions()
	{
		Sequence.Update([this](ESequencePhase Phase)
		{
			// The locked chest is out of play and spared, whatever it does.
			if (Phase == ESequencePhase::Before && Variant == Locked)
			{
				constexpr uint32 Ten = 1u << 10, Eleven = 1u << 11;
				ObjectFlags[0] |= Spared | OutOfPlay;
				ObjectFlags[1] |= Ten | Eleven;
			}
			if (Phase == ESequencePhase::Step)
			{
				Step();
			}
			return true;
		});
	}

	void FRewardChest::Step()
	{
		// Every frame of every action: kept off the push and out of the enemies' sight.
		constexpr uint32 Pushless = 1u << 9, Unseen = 1u << 21, OutOfSight = 1u << 6;
		ObjectFlags[1] |= Object1::Pinned;
		// Through the player's holding up of a find it moves on.
		if (Objects != nullptr && Objects->HoldsUpReward())
		{
			ObjectFlags[1] |= OutOfSight;
		}
		ObjectFlags[0] |= Pushless | Unseen;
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
			Request(Ready);
			return;
		case Ready:
		{
			ObjectFlags[0] |= OutOfPlay;
			ObjectFlags[1] |= Object1::Weightless;
			Request(bOpenedAtStart ? Open : ObjectAction::Idle);
			return;
		}
		case ObjectAction::Idle:
			IdleAction();
			return;
		case ObjectAction::Fall:
			if (FallToLanding(1))
			{
				EndAction(0);
			}
			return;
		case ObjectAction::Death:
			if (Variant == Penitent)
			{
				PenitentOpeningAction();
				return;
			}
			OpeningAction();
			return;
		case Open:
			OpenAction();
			return;
		default:
			return;
		}
	}

	void FRewardChest::IdleAction()
	{
		constexpr int32 Arranged = 2;
		if (Sequence.OnEntry(0, true) && (Variant == 0 || Variant == Arranged))
		{
			constexpr float HintAbove = -96.0f;
			HangHint(HintNumber::Chest, HintAbove);
		}
		ChangeAnimation(10000);
		constexpr uint32 Pushless = 1u << 9, Twelve = 1u << 12, Eleven = 1u << 11;
		ObjectFlags[0] |= Pushless;
		if (Variant != DropBag)
		{
			return;
		}
		// The drops' chest is out of play but for the blow it strikes itself with once it is on the ground, an end that
		// is no kill.
		bQuietEnd = true;
		ObjectFlags[0] |= OutOfPlay;
		ObjectFlags[1] |= Twelve | Eleven;
		if (Grounded())
		{
			ObjectFlags[0] &= ~OutOfPlay;
			TakeFinalBlow();
			ObjectFlags[0] |= OutOfPlay;
		}
	}

	void FRewardChest::OpeningAction()
	{
		constexpr uint32 Pushless = 1u << 9;
		ObjectFlags[0] |= Pushless | OutOfPlay;
		const uint32 Age = Sequence.Ages()[1];
		switch (Sequence.Steps()[1])
		{
		case 0:
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(10030);
			}
			if (AnimationEnded() || OpeningFrames - 1 < Age)
			{
				Sequence.SetStep(1, 1);
			}
			return;
		case 1:
			if (Sequence.OnEntry(1, true))
			{
				PrepareDropRelease();
			}
			if (Variant == DropBag)
			{
				FadeAway(Age);
			}
			return;
		default:
			return;
		}
	}

	void FRewardChest::PenitentOpeningAction()
	{
		constexpr uint32 Pushless = 1u << 9;
		ObjectFlags[0] |= Pushless | OutOfPlay;
		const uint32 Age = Sequence.Ages()[1];
		switch (Sequence.Steps()[1])
		{
		case 0:
			// It parts in its glow, then gives what it holds as it fades.
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(10030);
				if (FStageEffect* Glow = RaiseOwnEffect(PenitentGlow, true))
				{
					Glow->Attach(*this, true, -1);
				}
			}
			if (AnimationEnded() || PartingFrames - 1 < Age)
			{
				Sequence.SetStep(1, 1);
			}
			return;
		case 1:
			if (Sequence.OnEntry(1, true))
			{
				PrepareDropRelease();
			}
			FadeAway(Age);
			return;
		default:
			return;
		}
	}

	void FRewardChest::OpenAction()
	{
		constexpr uint32 Pushless = 1u << 9;
		ObjectFlags[0] |= Pushless | OutOfPlay;
		ObjectFlags[2] |= Object2::OffRadar;
		if (Sequence.OnEntry(0, true))
		{
			ChangeAnimationAtEnd(10030);
		}
		// The penitent's light is out.
		if (Variant == Penitent)
		{
			BodyLight.bOn = false;
		}
	}

	bool FRewardChest::FadeAway(uint32 Age)
	{
		if (FadeFrames - 1 < Age)
		{
			bTaskEnded = true;
			return true;
		}
		BodySprite.Colours[0].A = static_cast<uint8>(static_cast<int32>(
			(static_cast<float>(Age) * 255.0f) / -60.0f + 255.0f));
		return false;
	}

	bool FRewardChest::AdmitsStrike(FHitRecord&)
	{
		if (Action() == ObjectAction::Idle)
		{
			TakeFinalBlow();
		}
		return false;
	}

	void FRewardChest::Unlock()
	{
		ObjectFlags[0] &= ~(Spared | OutOfPlay);
		TakeFinalBlow();
	}

	void FRewardChest::ReleasePreparedDrops()
	{
		// The locked chest takes its key as it gives what it holds.
		if (FRefinedPlayer* Found = Variant == Locked && Objects != nullptr && Objects->Player() != nullptr
			? Objects->Player()->AsPlayer() : nullptr)
		{
			if (const int32 Place = Found->Inventory.PlaceOf(ItemNumber::ChestKey); 0 <= Place
				&& 0 < Found->Inventory.CountItem(ItemNumber::ChestKey))
			{
				Found->Inventory.TakeOneAt(Place);
				Found->Progress.KeepChestKeys(Settings().Round, Found->Inventory);
			}
		}
		// The treasure is found: its arrangement's (or, for the drops' chest, its felled body's) save flag raised.
		if (IArrangementLink* Source = Arrangement != nullptr ? Arrangement : TreasureSource)
		{
			Source->MarkTreasure();
		}
		FRefinedObject::ReleasePreparedDrops();
		bReleased = true;
	}
}
