#include "Simulation/Player/Oswald.h"

#include "Simulation/Combat/AttachedEffects.h"
#include "Simulation/Math/TableSine.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/OswaldParameters.h"
#include "Simulation/Player/PlayerFlags.h"
#include "Simulation/Shots/OswaldSpellShots.h"
#include "Text/GameTables.h"

namespace Psypher
{
	using namespace PlayerFlags;
	namespace Parameter = OswaldParameter;

	namespace
	{
		/** The blessing's pose. */
		constexpr int32 BlessingPose = 20048;
		/** The blessing's pose has played and asked its end. */
		constexpr int32 BlessingEnded = 3;
		/** The cast's poses: the wind-up and the release. */
		constexpr int32 WindUpPose = 20049, ReleasePose = 20050;
		/** The cast's step the frame the spell is loosed, and the frame it ends. */
		constexpr int32 Loosed = 3, CastEnded = 6;
		/** The box whose corner his spells leave from. */
		constexpr uint32 SpellBox = 0x10;
		/** The bound grief's bounds after the first. */
		constexpr int32 GriefBounds = 3;
		/** The gouache bane's first fire, ahead of him, and how far below the floor each stands. */
		constexpr float BaneAhead = 230.0f, BaneDepth = 64.0f;
		/** The ground launchers' least step between floors. */
		constexpr float GroundStep = 320.0f;
	}

	int32 FOswald::CastOwnSpell(int32 HoldFrames)
	{
		const int32 Step = CastSpell(1, HoldFrames, WindUpPose, ReleasePose, -1, -1);
		if (Step == CastEnded)
		{
			EndAction(0);
			return -1;
		}
		return Step == Loosed ? Loosed : -1;
	}

	void FOswald::GroundWave()
	{
		// A wave along the floor below his hand, which erupts under the first hostile body it meets.
		if (CastOwnSpell(20) != Loosed)
		{
			return;
		}
		if (const std::optional<std::array<float, 2>> Point = BoxCorner(SpellBox, 0))
		{
			LaunchGroundShot(OswaldShot::GroundWave, *Point, {FacingX, 0.0f}, 0, 1.0f, 100000.0f, GroundStep);
		}
	}

	void FOswald::BoundGrief()
	{
		// A bound where he stands, which bounds on ahead three times more.
		if (CastOwnSpell(30) != Loosed)
		{
			return;
		}
		if (FRefinedShot* Shot = LaunchShot(OswaldShot::Grief, Body.Motion.Position, {FacingX, 0.0f}))
		{
			static_cast<FGrief*>(Shot)->SetBounds(GriefBounds);
		}
	}

	void FOswald::Eclipse()
	{
		// A shot from his hand, up at the skill's angle the way he faces; where it goes it bursts.
		if (CastOwnSpell(30) != Loosed)
		{
			return;
		}
		const std::optional<std::array<float, 2>> Point = BoxCorner(SpellBox, 0);
		if (!Point)
		{
			return;
		}
		const float Radians = Parameters.Float(Parameter::EclipseAngle) * 0.017453292f;
		const std::array<float, 2> Way = Simulation::TableWay(GameQuarterSine(), Radians);
		LaunchShot(OswaldShot::EclipseShot, *Point, {FacingX * Way[0], Way[1]});
	}

	void FOswald::Shade()
	{
		// A shade from his hand that flies ahead, turns and comes back to him, its trail behind it.
		if (CastOwnSpell(30) != Loosed)
		{
			return;
		}
		const std::optional<std::array<float, 2>> Point = BoxCorner(SpellBox, 0);
		if (!Point)
		{
			return;
		}
		FRefinedShot* Shot = LaunchShot(OswaldShot::Shade, *Point, {FacingX, 0.0f});
		const FSkillRecord* Record = AbilityRecord(OswaldSkill::Shade);
		if (Shot != nullptr && Record != nullptr)
		{
			Shot->ExpireIn(Record->Values[0]);
		}
	}

	void FOswald::PulserShade()
	{
		// Two shades from about his hand: one behind, a moment later, circling far ahead; one ahead, turned up, circling
		// over the highest enemy ahead.
		if (CastOwnSpell(30) != Loosed)
		{
			return;
		}
		const std::optional<std::array<float, 2>> Point = BoxCorner(SpellBox, 0);
		if (!Point)
		{
			return;
		}
		const auto& [X, Y] = *Point;
		std::array<float, 2> Turned{FacingX, 0.0f};
		Simulation::TurnPoint(GameQuarterSine(), FacingX * -95.0f * 0.017453292f, Turned[0], Turned[1]);
		FRefinedShot* Behind = LaunchShot(OswaldShot::PulserShade, {X - FacingX * 15.0f, Y - 15.0f}, {FacingX, 0.0f}, 3);
		FRefinedShot* Ahead = LaunchShot(OswaldShot::PulserShade, {X + FacingX * 55.0f, Y + 15.0f}, Turned);
		if (Behind != nullptr)
		{
			static_cast<FPulserShade*>(Behind)->Circle(*this, CameraTargets(), true);
		}
		if (Ahead != nullptr)
		{
			static_cast<FPulserShade*>(Ahead)->Circle(*this, CameraTargets(), false);
		}
	}

	void FOswald::GouacheBane()
	{
		// A row of fires along the floor ahead, each the bane's distance on and its interval later.
		if (CastOwnSpell(30) != Loosed)
		{
			return;
		}
		const int32 Count = Parameters.Int(Parameter::BaneCount) + (PoweredUp() ? 2 : 0) + 1;
		std::array<float, 2> Place{Body.Motion.Position[0] + FacingX * BaneAhead, Body.Motion.Position[1]};
		int32 Delay = 0;
		for (int32 Index = 0; Index < Count; ++Index)
		{
			Place[1] = FloorHeightAt(Place) - BaneDepth;
			if (FRefinedShot* Fire = LaunchGroundShot(OswaldShot::Bane, Place, {0.0f, -1.0f}, Delay, 1.0f, 100000.0f,
				GroundStep))
			{
				Place = Fire->Body.Motion.Position;
			}
			// The next is sought from as far above as it lies on.
			const float Apart = Parameters.Float(Parameter::BaneApart);
			Place = {Apart * FacingX + Place[0], Place[1] - Apart};
			Delay += Parameters.Int(Parameter::BaneInterval);
		}
	}

	void FOswald::RisingVoid()
	{
		// Weightless and held up, he calls the void.
		constexpr uint32 Weightless = 1u << 1, Unflinching = (1u << 2) | (1u << 3), Turning = 1u << 14;
		constexpr uint32 Flag10 = 1u << 10;
		ObjectFlags[1] |= Weightless | Turning | Unflinching;
		ObjectFlags[0] |= Flag10;
		switch (Sequence.Steps()[1])
		{
		case 0:
		{
			// Gathering, he draws the hostile bodies about him toward himself, over a box the skill's value widens.
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(0xC2);
			}
			const float Scale = static_cast<float>(SkillValue(PoweredUp() ? 1 : 0)) * 0.01f + 1.0f;
			if (Objects != nullptr)
			{
				const std::array<float, 2> Centre = DamageCentre();
				FForceZone Zone;
				Zone.Point = Body.Motion.Position;
				Zone.Power = Pick(Parameter::VoidPower, Parameter::BVoidPower);
				Zone.Area = FStrikeBox::Centred(Centre[0], Centre[1],
					Pick(Parameter::VoidAreaX, Parameter::BVoidAreaX) * Scale,
					Pick(Parameter::VoidAreaY, Parameter::BVoidAreaY) * Scale);
				Zone.Owner = this;
				Objects->AddForceZone(Zone);
			}
			if (PickFrames(Parameter::VoidCharge, Parameter::BVoidCharge) <= Sequence.Ages()[1])
			{
				Sequence.SetStep(1, 1);
			}
			return;
		}
		case 1:
			// The pillars rise where he stands, front and back; he holds a while.
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(0xC3);
			}
			if (Sequence.Steps()[2] == 1)
			{
				if (static_cast<uint32>(static_cast<int32>(Pick(Parameter::VoidStay, Parameter::BVoidStay)))
					<= Sequence.Ages()[2])
				{
					Sequence.SetStep(1, 2);
				}
			}
			else if (Sequence.Steps()[2] == 0
				&& static_cast<uint32>(static_cast<int32>(Pick(Parameter::VoidShot, Parameter::BVoidShot)))
					< Sequence.Ages()[2])
			{
				const std::array<float, 2> Ahead{FacingX, 0.0f};
				LaunchShot(PoweredUp() ? OswaldShot::BVoidPillar : OswaldShot::VoidPillar, Body.Motion.Position, Ahead);
				LaunchShot(PoweredUp() ? OswaldShot::BVoidPillarBack : OswaldShot::VoidPillarBack, Body.Motion.Position,
					Ahead);
				Sequence.SetStep(2, static_cast<uint16>(Sequence.Steps()[2] + 1));
			}
			return;
		case 2:
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(0xC4);
			}
			FinishSkill();
			if (AnimationEnded())
			{
				EndAction(0);
			}
			return;
		default:
			return;
		}
	}

	void FOswald::MarkBlessing()
	{
		// As the pose shows it, the mark for the skill's first value's frames.
		const int32 Step = PoseBlessing(1, BlessingPose, true);
		if (Step == BlessingEnded)
		{
			EndAction(0);
			return;
		}
		if (Step == 1)
		{
			const FSkillRecord* Record = AbilityRecord(OswaldSkill::Mark);
			MakeEffect(EffectKind::Mark, Record != nullptr ? Record->Values[0] : 0);
		}
	}
}
