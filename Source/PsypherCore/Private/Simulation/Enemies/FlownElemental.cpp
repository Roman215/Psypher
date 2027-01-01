#include "Simulation/Enemies/Elemental.h"

#include "Simulation/Math/TableSine.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/StageCameraTask.h"
#include "Text/GameTables.h"

#include <algorithm>
#include <cmath>
#include <string_view>

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		/** SHSTAGE.ELEM_RUSH_* and ELEMENTAL.SH_WAFTMOVE_*: its rush and its waft. */
		namespace Parameter
		{
			constexpr std::size_t RushNear = 0x616, RushFirst = 0x617, RushGain = 0x618, RushTop = 0x619;
			constexpr std::size_t RushFrames = 0x61A, RushLeastDown = 0x61B, RushMostDown = 0x61C;
			constexpr std::size_t WaftSpeed = 0xCCC, WaftStep = 0xCCD, WaftReach = 0xCCE;
		}

		/** The ice variant. */
		constexpr int32 IceVariant = 1;
		/** How it backs off as it waits to rush; with no one to rush at, how far it aims above or below itself; the
		 * speed ahead past which it keeps its first pose. */
		constexpr float BackOff = -0.5f, AimAside = 300.0f, RushingPast = -3.3f;
	}

	FFlownElemental::FFlownElemental(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FElemental(BodyAnimations, InParameters, InRandom, InVariant)
	{
		ObjectType = Type;
	}

	int32 FFlownElemental::Element() const
	{
		return Variant == IceVariant ? 1 : 0;
	}

	void FFlownElemental::ClassSetUp()
	{
		FElemental::ClassSetUp();
		const std::string_view Word = Arranged.Word;
		if (Word == "SINMOVE")
		{
			Mode = FlownElementalAction::Waft;
		}
		else if (Word.empty() || Word == "BULLET")
		{
			Mode = FlownElementalAction::Rush;
		}
		else if (Word == "CIRCLE")
		{
			Mode = FlownElementalAction::Circle;
		}
		else
		{
			return;
		}
		Entrance.NextAction = Mode;
	}

	bool FFlownElemental::ChooseAttacking()
	{
		Request(Mode);
		return true;
	}

	bool FFlownElemental::Hovers() const
	{
		// Never while it keeps to its mode.
		const uint16 Number = Action();
		return (Number < FlownElementalAction::Waft || FlownElementalAction::Circle < Number) && FElemental::Hovers();
	}

	void FFlownElemental::ClassAction(uint16 Number)
	{
		switch (Number)
		{
		case FlownElementalAction::Waft:
			Waft();
			break;
		case FlownElementalAction::Rush:
			Rush();
			break;
		default:
			break;
		}
	}

	void FFlownElemental::Waft()
	{
		ObjectFlags[1] |= Object1::Pinned;
		if (Sequence.OnEntry(0, true))
		{
			ChangeAnimation(10000);
			VelocityX = Parameters.Float(Parameter::WaftSpeed) * FacingX;
		}
		// Up and down on a wave, by its frames in the action.
		const float Phase = static_cast<float>(Sequence.Ages()[0]) * Parameters.Float(Parameter::WaftStep);
		Body.Ground.VerticalVelocity = Simulation::TableSine(GameQuarterSine(),
			Simulation::TableAngle((Phase + Phase) * 0.017453292f)) * Parameters.Float(Parameter::WaftReach);
		if ((Body.Motion.ContactFlags & Contact::LeftOfView) != 0)
		{
			EndTask();
		}
	}

	void FFlownElemental::Rush()
	{
		constexpr uint32 Level = 1;
		const FStageCameraTask& Camera = Objects->Camera();
		if (Sequence.OnEntry(0, true))
		{
			Engaged = Objects->Player();
		}
		const uint16 Step = Sequence.Steps()[Level];
		if (Step == 0)
		{
			// It backs off slowly until it is near enough the view's middle across.
			ObjectFlags[1] |= Object1::Pinned;
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(10000);
				VelocityX = FacingX * BackOff;
				Body.Ground.VerticalVelocity = 0.0f;
			}
			const float Middle = Camera.Pose().X;
			if (Parameters.Float(Parameter::RushNear) <= std::fabs(Middle - Objects->NearerTheView(Body.Motion.Position[0])))
			{
				return;
			}
			Sequence.SetStep(Level, 1);
			return;
		}
		if (Step != 1)
		{
			return;
		}
		if (Sequence.OnEntry(Level, true))
		{
			// Toward the height she stands at (with none, away from the view's middle), within its least and most.
			const auto& Own = Body.Motion.Position;
			const float Aim = Engaged != nullptr ? Engaged->Body.Motion.Position[1]
				: (Camera.Pose().Y <= Own[1] ? Own[1] + AimAside : Own[1] - AimAside);
			const float Rate = (Aim - Own[1]) / static_cast<float>(Parameters.Int(Parameter::RushFrames));
			const float Least = Parameters.Float(Parameter::RushLeastDown);
			const float Down = Least <= std::fabs(Rate)
				? std::min(Parameters.Float(Parameter::RushMostDown), std::fabs(Rate)) : Least;
			Body.Ground.VerticalVelocity = Rate <= 0.0f ? -Down : Down;
			VelocityX = -(Parameters.Float(Parameter::RushFirst) * FacingX);
		}
		// Ever faster to the left, to its top.
		const float Top = Parameters.Float(Parameter::RushTop);
		VelocityX -= Parameters.Float(Parameter::RushGain);
		if (Top < std::fabs(VelocityX))
		{
			VelocityX = (VelocityX <= 0.0f ? -1.0f : 1.0f) * Top;
		}
		// Unless already rushing ahead as it sets off, its setting-off pose played, then its moving pose.
		switch (Sequence.Steps()[2])
		{
		case 0:
			if (RushingPast < VelocityX)
			{
				Sequence.SetStep(2, 1);
			}
			break;
		case 1:
			if (Sequence.OnEntry(2, true))
			{
				ChangeAnimation(10013);
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(2, 2);
			}
			break;
		case 2:
			ChangeAnimation(10014);
			break;
		default:
			break;
		}
		if ((Body.Motion.ContactFlags & (Contact::WallLeft | Contact::WallRight)) != 0)
		{
			Request(ObjectAction::Death);
		}
	}
}
