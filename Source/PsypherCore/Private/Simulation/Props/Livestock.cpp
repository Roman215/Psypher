#include "Simulation/Props/Livestock.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Objects/StagePlaces.h"
#include "Simulation/Player/RefinedPlayer.h"

#include <algorithm>
#include <cmath>

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		/** The force zones' flag raised on a body they moved this frame (or last). */
		constexpr uint32 Forced = 1u << 13;
		/** Belial, whose vacuum lifts the animals toward its mouth: within this of its point, a twentieth of the height
		 * between a frame. */
		constexpr int32 Belial = 30;
		constexpr float LiftReach = 200.0f, LiftRate = 0.05f;
		/** How far from the player in a scene an animal stands off. */
		constexpr float StandOff = 500.0f;
		/** The sheep's poses, and its hop's least speed, height and pull. */
		constexpr int32 SheepIdle = 0x96, SheepWalk = 0x97, SheepTurn = 0x98, SheepHop = 0x99;
		constexpr float SheepHopLeast = 10.0f;
		constexpr std::size_t SheepHopUp = 0x88, SheepHopPull = 0x89;
		/** The sheep's meat. */
		constexpr int32 Mutton = 0x25;
	}

	FLivestock::FLivestock(const FSpriteAnimationSet& OnMemory, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, const FRefinedObject* InMaker, int32 InType, int32 InMeat)
		: FRefinedObject(OnMemory, InParameters, InRandom), Maker(InMaker), Meat(InMeat)
	{
		ObjectType = InType;
	}

	void FLivestock::Enter(std::array<float, 2> Place, float Facing)
	{
		bAlternateGrowth = !Settings().bRoundFlag0;
		EnterLevel(Maker != nullptr ? Maker->Level() : 0, Settings().Difficulty);
		Body.Motion.Position = Place;
		Body.Motion.Previous = Place;
		FacingX = Facing;
		Group = 0;
		Sequence.SetStep(0, ObjectAction::Entrance);
	}

	void FLivestock::Forget(const FRefinedObject& Gone)
	{
		FRefinedObject::Forget(Gone);
		if (Maker == &Gone)
		{
			Maker = nullptr;
		}
	}

	void FLivestock::RunActions()
	{
		Sequence.Update([this](ESequencePhase Phase)
		{
			if (Phase != ESequencePhase::Step)
			{
				return true;
			}
			BeforeFrame();
			// Unpushed; idling, walking or turning while the player is in a scene, it stands off from her.
			ObjectFlags[0] |= Object::NoPush;
			const uint16 Now = Action();
			if (Now == ObjectAction::Idle || Now == ObjectAction::Walk || Now == ObjectAction::Turn)
			{
				FRefinedObject* Player = Objects != nullptr ? Objects->Player() : nullptr;
				const FRefinedPlayer* AsPlayer = Player != nullptr ? Player->AsPlayer() : nullptr;
				if (AsPlayer != nullptr && AsPlayer->InSceneAction())
				{
					Request(SceneAction);
				}
			}
			// Drawn by Belial's vacuum (this frame or the last), within its reach of the point it is lifted toward it.
			if (((ObjectFlags[1] | ObjectHistory[1]) & Forced) != 0 && bZoneDrewToPoint && ZoneMover != nullptr
				&& ZoneMover->ObjectType == Belial)
			{
				const std::array<float, 2>& At = Body.Motion.Position;
				const std::array<float, 2> Near{StagePlaces::NearerX(StageLayout(), At[0], ZonePoint[0]), ZonePoint[1]};
				if (StagePlaces::Distance(At, Near, StagePlaces::EMeasure::Straight) < LiftReach)
				{
					Body.Ground.VerticalVelocity = (ZonePoint[1] - At[1]) * LiftRate;
				}
			}
			ClassActions();
			AfterFrame();
			return true;
		});
	}

	bool FLivestock::CommonActions()
	{
		switch (Action())
		{
		case ObjectAction::Entrance:
			// Its files are the stage's own: it appears at once and is readied.
			if (Sequence.Steps()[1] == 0)
			{
				Sequence.SetStep(1, 1);
				return true;
			}
			Appear();
			Request(ObjectAction::Readied);
			return true;
		case ObjectAction::Readied:
			ObjectFlags[0] |= Object::Sixteen;
			ObjectFlags[1] |= Object1::Weightless;
			Request(ObjectAction::Idle);
			return true;
		case ObjectAction::Fall:
			FallAction();
			return true;
		case ObjectAction::Flinch:
			FlinchAction();
			return true;
		case ObjectAction::Down:
			DownAction();
			return true;
		case ObjectAction::GroundSlide:
			GroundSlideAction();
			return true;
		case ObjectAction::GetUp:
			GetUpAction();
			return true;
		case ObjectAction::Death:
			FelledAction();
			return true;
		case ObjectAction::Held:
			HeldAction();
			return true;
		case ObjectAction::HeldFlinch:
			HeldFlinchAction();
			return true;
		case ObjectAction::Stunned:
			StunnedAction();
			return true;
		case ObjectAction::Frozen:
			FrozenAction();
			return true;
		case SceneAction:
			SceneStandOff();
			return true;
		default:
			return false;
		}
	}

	void FLivestock::FallAction()
	{
		ChangeAnimation(10019);
		if (Grounded() && 0.0f <= Body.Ground.VerticalVelocity)
		{
			EndAction(0);
		}
	}

	void FLivestock::FelledAction()
	{
		Felled();
		constexpr uint32 OutOfPlay = 1u << 16;
		ObjectFlags[0] |= Object::NoPush | OutOfPlay | Object::OwnMotion;
		if (Objects != nullptr)
		{
			constexpr float Thrown = -20.0f;
			Objects->MakeWorldItem(Meat, 0, Body.Motion.Position, {0.0f, Thrown});
		}
		EndTask();
	}

	void FLivestock::SceneStandOff()
	{
		FRefinedObject* Player = Objects != nullptr ? Objects->Player() : nullptr;
		const FRefinedPlayer* AsPlayer = Player != nullptr ? Player->AsPlayer() : nullptr;
		if (AsPlayer == nullptr)
		{
			return;
		}
		// Its scene over, it ends this action; the frame's step still runs on as the new action's first.
		if (!AsPlayer->InSceneAction())
		{
			EndAction(0);
		}
		constexpr uint32 Level = 1;
		if (Sequence.Steps()[Level] == 1)
		{
			if (DistanceTo(*Player) <= StandOff)
			{
				Sequence.SetStep(Level, 0);
				Sequence.StopRepeating = true;
			}
			ChangeAnimation(10000);
			VelocityX = 0.0f;
			return;
		}
		if (Sequence.Steps()[Level] != 0)
		{
			return;
		}
		ChangeAnimation(10004);
		if (StandOff < DistanceTo(*Player))
		{
			Sequence.SetStep(Level, 1);
			Sequence.StopRepeating = true;
			return;
		}
		Amble();
	}

	void FLivestock::Amble()
	{
		const float Top = TopSpeed();
		VelocityX = std::clamp(FacingX + VelocityX, -Top, Top);
	}

	void FLivestock::WanderChoice(uint32 Frames, bool bBlocked)
	{
		// Early on, blocked it turns or hops; later, every 64 frames, it turns, hops or stands.
		if (Frames < EarlyFrames)
		{
			if (bBlocked)
			{
				static constexpr int32 Choices[] = {ObjectAction::Turn, ObjectAction::Jump};
				static constexpr int32 Weights[] = {0xB332, 0x4CCC};
				Request(static_cast<uint16>(Combat::WeightedPick(Random, Choices, Weights, 0xFFFE)));
			}
			return;
		}
		if ((Frames & 0x3Fu) == 0)
		{
			static constexpr int32 Choices[] = {ObjectAction::Turn, ObjectAction::Jump, ObjectAction::Idle};
			static constexpr int32 Weights[] = {0x7FFF, 0x6666, 0x1999};
			Request(static_cast<uint16>(Combat::WeightedPick(Random, Choices, Weights, 0xFFFE)));
		}
	}

	void FLivestock::Hop(float Least, std::size_t Up, std::size_t Pull, int32 Pose)
	{
		if (Sequence.OnEntry(1, true))
		{
			// Off along its way at its speed, or the least should it be slower.
			ChangeAnimation(Pose);
			const float Speed = std::fabs(VelocityX);
			VelocityX = (Speed <= Least ? Least : Speed) * FacingX;
			Body.Ground.VerticalVelocity = Parameters.Float(Up);
		}
		ObjectFlags[0] |= Object::OwnMotion;
		Gravity = Parameters.Float(Pull);
		if (Grounded() && 0.0f <= Body.Ground.VerticalVelocity)
		{
			Request(ObjectAction::Walk);
		}
	}

	FSheep::FSheep(const FSpriteAnimationSet& OnMemory, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, const FRefinedObject* InMaker)
		: FLivestock(OnMemory, InParameters, InRandom, InMaker, Type, Mutton)
	{
	}

	int32 FSheep::MapAnimation(int32 Request)
	{
		switch (Request)
		{
		case 10000: return SheepIdle;
		case 10004: return SheepWalk;
		case 10019:
		case 10021: return SheepHop;
		default: return -1;
		}
	}

	void FSheep::EndAction(int32)
	{
		Request(Grounded() ? ObjectAction::Idle : ObjectAction::Fall);
	}

	void FSheep::ClassActions()
	{
		switch (Action())
		{
		case ObjectAction::Idle:
			// Off the ground it falls; a second on its feet, it walks.
			if (!Grounded())
			{
				EndAction(0);
				return;
			}
			ChangeAnimation(SheepIdle);
			if (59u < Sequence.Ages()[1] && Grounded())
			{
				Request(ObjectAction::Walk);
			}
			return;
		case ObjectAction::Walk:
		{
			ChangeAnimation(SheepWalk);
			Amble();
			const uint32 Walls = Contact::WallLeft | Contact::WallRight;
			WanderChoice(Sequence.Ages()[1], (Body.Motion.ContactFlags & Walls) != 0);
			return;
		}
		case ObjectAction::Jump:
			Hop(SheepHopLeast, SheepHopUp, SheepHopPull, SheepHop);
			return;
		case ObjectAction::Turn:
			if (Sequence.OnEntry(1, true))
			{
				FacingX = -FacingX;
				ChangeAnimation(SheepTurn);
			}
			KeepSpeedAcross(0.98f, 0.0f);
			if (AnimationEnded())
			{
				Request(ObjectAction::Walk);
			}
			return;
		default:
			CommonActions();
			return;
		}
	}
}
