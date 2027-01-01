#include "Simulation/Props/Livestock.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Items/WorldItem.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"

#include <algorithm>
#include <cmath>

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		/** A hen's poses: standing, walking, hopping, turning, pecking, growing (a chick's) and laying. */
		constexpr int32 Standing = 0x53, Walking = 0x5A, Hopping = 0x58, Turning = 0x5B, Pecking = 0x55, Growing = 0x52,
			Laying = 0x56;
		/** A chick's pose in place of each of a hen's from her standing one (none: the hen's own). */
		constexpr int32 ChickPoses[] = {0x49, 0x4B, 0x4F, -1, -1, 0x50, 0x51, 0x4A, 0x4E};
		/** Its hop's least speed, height and pull. */
		constexpr float HopLeast = 3.0f;
		constexpr std::size_t HopUp = 0x8A, HopPull = 0x8B;
		/** Its meat, and the egg a hen lays (30 behind her and 22 up, at her laying's 80th frame). */
		constexpr int32 ChickenMeat = 0x23, Egg = 0xD4;
		constexpr uint32 LaidAt = 80;
		/** How near its seed it stops walking, and where it pecks from (a hen farther off). */
		constexpr float SeedNear = 32.0f, HenPeck = 35.0f, ChickPeck = 25.0f;
		/** How long it walks to its seed at most, and pecks. */
		constexpr uint32 WalkToSeedFrames = 300, HenPeckFrames = 32, ChickPeckFrames = 50;
		/** A walk's start, a hen's longer. */
		constexpr uint32 HenStart = 26, ChickStart = 16;
		/** The seeds eaten before it grows or lays. */
		constexpr int32 SeedsToGrow = 3;
	}

	FChicken::FChicken(const FSpriteAnimationSet& OnMemory, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, const FRefinedObject* InMaker, bool bIsChick)
		: FLivestock(OnMemory, InParameters, InRandom, InMaker, Type, ChickenMeat), bChick(bIsChick)
	{
	}

	int32 FChicken::MapAnimation(int32 Request)
	{
		switch (Request)
		{
		case 10000: return Standing;
		case 10004: return Walking;
		case 10019:
		case 10021: return Hopping;
		default: return -1;
		}
	}

	float FChicken::ShadowDepth() const
	{
		constexpr std::size_t Depth = 0xC8;
		return Parameters.Float(Depth);
	}

	int32 FChicken::RemapPose(int32 Index) const
	{
		const int32 From = Index - Standing;
		if (!bChick || From < 0 || From >= static_cast<int32>(std::size(ChickPoses)) || ChickPoses[From] < 0)
		{
			return Index;
		}
		return ChickPoses[From];
	}

	void FChicken::EndAction(int32)
	{
		constexpr int32 RestFrames = 180;
		Request(ObjectAction::Idle);
		IdleFrames = RestFrames;
	}

	void FChicken::ClassSetUp()
	{
		BodySprite.Flags |= Simulation::SpriteFlags::ReverseX;
	}

	void FChicken::BeforeFrame()
	{
		if (bChick)
		{
			constexpr uint32 Twenty = 1u << 20;
			ObjectFlags[0] |= Twenty;
		}
	}

	void FChicken::Forget(const FRefinedObject& Gone)
	{
		FLivestock::Forget(Gone);
		if (Seed == &Gone)
		{
			Seed = nullptr;
		}
	}

	void FChicken::Felled()
	{
		if (Seed != nullptr)
		{
			Seed->bPecked = false;
		}
	}

	void FChicken::LookForSeed()
	{
		if (Seed != nullptr || Action() == Peck || Objects == nullptr)
		{
			return;
		}
		// The nearest seed lying loose on its own floor (not planted, in no hand) that no other has in mind.
		FWorldItem* Nearest = nullptr;
		float Best = 100000.0f;
		const auto& Floor = Body.Ground.Contact.LinkedFloor;
		Objects->ForEach([&](FRefinedObject& Object)
		{
			if (!Object.IsWorldItem() || Object.ObjectType != FWorldItem::Type)
			{
				return;
			}
			FWorldItem& Item = static_cast<FWorldItem&>(Object);
			if (Item.Kind() != 0 || Item.Action() == FWorldItem::Planted || Item.HeldBy() != nullptr || Item.bPecked
				|| Item.Body.Ground.Contact.LinkedFloor != Floor)
			{
				return;
			}
			const float Distance = DistanceTo(Item);
			if (Distance < Best)
			{
				Best = Distance;
				Nearest = &Item;
			}
		});
		Seed = Nearest;
		if (Seed != nullptr)
		{
			Seed->bPecked = true;
		}
	}

	void FChicken::ClassActions()
	{
		switch (Action())
		{
		case ObjectAction::Idle:
			IdleAction();
			return;
		case ObjectAction::Walk:
			WalkAction();
			return;
		case ObjectAction::Jump:
			Hop(HopLeast, HopUp, HopPull, Hopping);
			return;
		case ObjectAction::Turn:
			TurnAction();
			return;
		case Peck:
			PeckAction();
			return;
		case Grow:
			GrowAction();
			return;
		case Lay:
			LayAction();
			return;
		default:
			CommonActions();
			return;
		}
	}

	void FChicken::IdleAction()
	{
		ChangeAnimation(10000);
		// Three seeds eaten on the ground, a chick grows and a hen lays; else it goes for its seed, or after a second
		// walks or turns by a draw.
		if (Grounded() && SeedsToGrow <= Eaten)
		{
			Request(bChick ? Grow : Lay);
			return;
		}
		if (Seed != nullptr)
		{
			Request(Peck);
			Sequence.StopRepeating = true;
			return;
		}
		if (59u < Sequence.Ages()[1])
		{
			static constexpr int32 Choices[] = {ObjectAction::Turn, ObjectAction::Walk};
			static constexpr int32 Weights[] = {0x4CCC, 0xB332};
			Request(static_cast<uint16>(Combat::WeightedPick(Random, Choices, Weights, 0xFFFE)));
		}
	}

	void FChicken::WalkAction()
	{
		constexpr uint32 Level = 1;
		if (Sequence.Steps()[Level] == 0)
		{
			// Setting off, then walking.
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(10004);
			}
			if ((bChick ? ChickStart : HenStart) < Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 1);
			}
			return;
		}
		if (Sequence.Steps()[Level] != 1)
		{
			return;
		}
		Amble();
		const uint32 Frames = Sequence.Ages()[Level];
		if (EarlyFrames <= Frames && Seed != nullptr)
		{
			Request(Peck);
			return;
		}
		const uint32 Ahead = FacingX < 0.0f ? Contact::WallLeft : Contact::WallRight;
		WanderChoice(Frames, (Body.Motion.ContactFlags & Ahead) != 0);
	}

	void FChicken::TurnAction()
	{
		constexpr uint32 Level = 1;
		if (Sequence.Steps()[Level] == 0)
		{
			// Slowed to a stop, then turned about.
			KeepSpeedAcross(0.98f, 0.0f);
			if (std::fabs(VelocityX) <= 0.5f)
			{
				Sequence.SetStep(Level, 1);
			}
			return;
		}
		if (Sequence.Steps()[Level] != 1)
		{
			return;
		}
		if (Sequence.OnEntry(Level, true))
		{
			FacingX = -FacingX;
			ChangeAnimation(Turning);
		}
		if (AnimationEnded())
		{
			Request(Seed != nullptr ? Peck : ObjectAction::Walk);
		}
	}

	void FChicken::PeckAction()
	{
		// Held still against the zones and weightless as it goes.
		ObjectFlags[1] |= Object1::Anchored | Object1::Weightless;
		constexpr uint32 Level = 1;
		const uint16 Step = Sequence.Steps()[Level];
		if (3 < Step)
		{
			return;
		}
		switch (Step)
		{
		case 0:
			// Turned to its seed (at once if it lies ahead).
			if (Seed == nullptr)
			{
				break;
			}
			if (Sequence.OnEntry(Level, true))
			{
				if (LiesAhead(Seed->Body.Motion.Position[0]))
				{
					Sequence.NextStep(Level);
					return;
				}
				FacingX = -FacingX;
				ChangeAnimation(Turning);
			}
			if (AnimationEnded())
			{
				Sequence.NextStep(Level);
			}
			return;
		case 1:
		{
			// Walking to it, until near, for a while at most, or turned from it.
			if (Seed == nullptr)
			{
				break;
			}
			ChangeAnimation(10004);
			const float Across = Seed->Body.Motion.Position[0] - Body.Motion.Position[0];
			if (std::fabs(Across) < SeedNear)
			{
				Sequence.NextStep(Level);
				return;
			}
			// Toward it at its top speed.
			VelocityX = std::clamp(Across, -TopSpeed(), TopSpeed());
			if (Sequence.Ages()[Level] < WalkToSeedFrames && 0.0f <= VelocityX * FacingX)
			{
				return;
			}
			break;
		}
		case 2:
		{
			// Pecking: brought toward its pecking place a step a frame; then the seed is eaten.
			if (Seed == nullptr)
			{
				break;
			}
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(Pecking);
			}
			if (Sequence.Ages()[Level] < (bChick ? ChickPeckFrames : HenPeckFrames))
			{
				const float Reach = bChick ? ChickPeck : HenPeck;
				float& X = Body.Motion.Position[0];
				X = std::clamp((Seed->Body.Motion.Position[0] - Reach * FacingX) - X, -1.0f, 1.0f) + X;
				return;
			}
			++Eaten;
			Seed->EndTask();
			Sequence.NextStep(Level);
			return;
		}
		case 3:
			if (!AnimationEnded())
			{
				return;
			}
			if (Grounded() && SeedsToGrow <= Eaten)
			{
				Request(bChick ? Grow : Lay);
				return;
			}
			break;
		default:
			return;
		}
		EndAction(0);
	}

	void FChicken::GrowAction()
	{
		constexpr uint32 OutOfPlay = 1u << 16;
		ObjectFlags[0] |= OutOfPlay;
		if (Sequence.OnEntry(1, true))
		{
			SetAnimation(Growing);
		}
		if (AnimationEnded())
		{
			bChick = false;
			Eaten = 0;
			EndAction(0);
		}
	}

	void FChicken::LayAction()
	{
		constexpr uint32 OutOfPlay = 1u << 16;
		ObjectFlags[0] |= OutOfPlay;
		if (Sequence.OnEntry(1, true))
		{
			SetAnimation(Laying);
		}
		if (Sequence.Ages()[1] == LaidAt)
		{
			if (Objects != nullptr)
			{
				const std::array<float, 2>& At = Body.Motion.Position;
				Objects->MakeWorldItem(Egg, 0, {FacingX * -30.0f + At[0], At[1] - 22.0f}, {0.0f, 0.0f});
			}
			Eaten = 0;
		}
		if (AnimationEnded())
		{
			EndAction(0);
		}
	}
}
