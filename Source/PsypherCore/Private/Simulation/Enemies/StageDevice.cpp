#include "Simulation/Enemies/StageDevice.h"

#include "Simulation/Objects/ActorQuery.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/StageCamera.h"

#include <cmath>
#include <string_view>

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		/** SHSTAGE.LAVASHOT02_TIMIG and _03_: the frames between its lava's shots of each kind. */
		namespace Parameter
		{
			constexpr std::size_t LavaInterval = 0x614, LateLavaInterval = 0x615;
		}

		constexpr float Epsilon = 1.1920929e-07f;
		/** The flown Vulcan it sends, and the actions each of its words sends it into. */
		constexpr int32 FlownVulcanType = 96, FlownVulcanVariant = 1;
		struct FVulcanWord
		{
			std::string_view Word;
			uint16 Action;
		};
		constexpr FVulcanWord VulcanWords[] = {{"VULCAN_APPEAR01", 100}, {"VULCAN_APPEAR02", 101},
			{"VULCAN_APPEAR03", 108}};
		/** The steps of its change of the scroll's speed. */
		enum ESpeedStep : uint16 { Measure, Quicken, Slow, Done };
	}

	FStageDevice::FStageDevice(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom)
		: FRefinedEnemy(BodyAnimations, InParameters, InRandom)
	{
		ObjectType = Type;
	}

	void FStageDevice::DrawPass()
	{
		// Never drawn: its body is never placed or posed, nor measured against the view.
	}

	void FStageDevice::ClassSetUp()
	{
		FRefinedEnemy::ClassSetUp();
		const std::string_view Word = Arranged.Word;
		if (Word == "LAVA_SHOT")
		{
			Entrance.NextAction = StageDeviceAction::Lava;
			return;
		}
		if (Word == "SCROLLSPD")
		{
			TargetSpeed = Arranged.First;
			SpeedFrames = Arranged.Second;
			Entrance.NextAction = StageDeviceAction::ScrollSpeed;
			return;
		}
		for (const auto& [Named, Action] : VulcanWords)
		{
			if (Word != Named)
			{
				continue;
			}
			// The flown Vulcan, wherever it is, sent here into the word's action; then the device is gone.
			FActorQuery Query;
			Query.Side = EQuerySide::Friendly;
			Query.Type = FlownVulcanType;
			Query.Variant = FlownVulcanVariant;
			Query.Admits = FActorQuery::Hidden | FActorQuery::Airborne | FActorQuery::Down | FActorQuery::OffView
				| FActorQuery::Status5 | FActorQuery::Attached | FActorQuery::Status3;
			FRefinedObject* Found = Objects != nullptr ? Objects->Query(Query) : nullptr;
			if (FRefinedEnemy* Vulcan = Found != nullptr ? Found->AsEnemy() : nullptr)
			{
				Vulcan->SendInto(Action, Body.Motion.Position);
			}
			EndTask();
			return;
		}
	}

	void FStageDevice::ClassBeforeStep()
	{
		// Out of sight, unstruck and unpushed, moving only as it moves itself, and pinned where it stands.
		ObjectFlags[1] |= Object1::NeverFallenAway | Object1::Anchored | Object1::Pinned;
		ObjectFlags[0] |= Object::OutOfSight | Object::NoPush | Object::Sixteen | Object::OwnMotion;
		ObjectFlags[2] |= Object2::Hidden;
	}

	void FStageDevice::ClassAction(uint16 Number)
	{
		switch (Number)
		{
		case StageDeviceAction::Lava:
		{
			// Each kind as its interval comes round, from where it stands, straight up.
			const uint32 Age = Sequence.Ages()[0];
			const std::array<float, 2> Up{0.0f, -1.0f};
			if (Age % static_cast<uint32>(Parameters.Int(Parameter::LavaInterval)) == 0)
			{
				LaunchShot(StageDeviceShot::Lava, Body.Motion.Position, Up);
			}
			if (Age % static_cast<uint32>(Parameters.Int(Parameter::LateLavaInterval)) == 0)
			{
				LaunchShot(StageDeviceShot::LateLava, Body.Motion.Position, Up);
			}
			break;
		}
		case StageDeviceAction::ScrollSpeed:
			ChangeScrollSpeed();
			break;
		default:
			break;
		}
	}

	void FStageDevice::ChangeScrollSpeed()
	{
		if (Objects == nullptr)
		{
			return;
		}
		FStageCameraSequence& Scroll = Objects->Camera().Sequence;
		const float Speed = static_cast<float>(TargetSpeed);
		bool bThere = false;
		switch (Sequence.Steps()[1])
		{
		case Measure:
			SpeedStep = (Speed - Scroll.ScrollSpeed) / static_cast<float>(SpeedFrames);
			if (std::fabs(SpeedStep) < Epsilon)
			{
				EndTask();
			}
			else if (0.0f < SpeedStep)
			{
				Sequence.SetStep(1, Quicken);
			}
			else if (SpeedStep < 0.0f)
			{
				Sequence.SetStep(1, Slow);
			}
			return;
		case Quicken:
			bThere = Scroll.QuickenScrollTo(SpeedStep, Speed);
			break;
		case Slow:
			bThere = Scroll.SlowScrollTo(SpeedStep, Speed);
			break;
		case Done:
			EndTask();
			return;
		default:
			return;
		}
		if (bThere)
		{
			Sequence.SetStep(1, Done);
		}
	}

	void FStageDevice::DressShot(int32 Kind, FShotLook& Look)
	{
		if (Kind < StageDeviceShot::FirstLava || StageDeviceShot::LateLava < Kind)
		{
			return;
		}
		Look = FShotLook{};
		Look.Animations = Objects != nullptr ? Objects->EffectAnimations() : nullptr;
		Look.Poses[3] = 0xB;
	}

	void FStageLava::ClassStep()
	{
		ObjectFlags[1] |= Object1::Pinned;
	}
}
