#include "Simulation/Enemies/MercedesEnemy.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Effects/StageEffects.h"
#include "Simulation/Enemies/MercedesEnemyParameters.h"
#include "Simulation/Math/TableSine.h"
#include "Simulation/Math/TableArctangent.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Shots/RefinedShot.h"
#include "Text/GameTables.h"

#include <cmath>

namespace Psypher
{
	using namespace ObjectFlags;
	namespace Parameter = MercedesEnemyParameter;

	namespace
	{
		constexpr float Precision = 1.1920929e-07f;
		/** The common effects' puff of her kick back and the dust of her take-off and landing. */
		constexpr int32 KickPuff = 0x274, FlightDust = 0x275;
		/** The common effects' glow of her power bolt's draw. */
		constexpr int32 PowerGlow = 0x1A2;
		/** Her own effects of her skills' draws, by skill (105-114). */
		constexpr int32 DrawEffects[] = {0xD5, 0xD6, 0xD7, 0xD8, 0xD3, 0xD4, 0xDB, 0xDC, 0xD9, 0xDA};
		/** Her hand's box, where her drawn effects stand; her crossbow's box and its two ends. */
		constexpr uint32 HandBox = 0x10, CrossbowBox = 3, CrossbowFrom = 0, CrossbowTo = 3;

		std::array<float, 2> Turned(std::array<float, 2> Way, float Degrees)
		{
			Simulation::TurnPoint(GameQuarterSine(), Degrees * 0.017453292f, Way[0], Way[1]);
			return Way;
		}

		std::array<float, 2> Lengthened(std::array<float, 2> Way, float Length)
		{
			const float Of = std::sqrt(Way[0] * Way[0] + Way[1] * Way[1]);
			if (Of < Precision)
			{
				return {0.0f, 0.0f};
			}
			const float Rate = Length / Of;
			return {Rate * Way[0], Rate * Way[1]};
		}

	}

	void FMercedesEnemy::ClassAction(uint16 Number)
	{
		using namespace MercedesEnemyAction;
		bool bDone = false;
		const auto TimeUp = [this](std::size_t Frames)
		{
			return static_cast<uint32>(Parameters.Float(Frames)) < Sequence.Ages()[0];
		};
		switch (Number)
		{
		case Flight:
			switch (Sequence.Steps()[1])
			{
			case 0:
				Sequence.SetStep(1, bFlying ? 1 : 2);
				return;
			case 1:
				bDone = Land(2);
				break;
			case 2:
				bDone = TakeOff(2);
				break;
			default:
				return;
			}
			break;
		case Reload:
			ReloadAction();
			return;
		case Slide:
			AttackId = 0x3D8;
			bDone = SlideSteps(1);
			break;
		case Bolts:
			bDone = BoltSteps(1, TimeUp(Parameter::BoltFrames));
			break;
		case PowerBolt:
			bDone = PowerBoltSteps(1);
			break;
		case Spread:
			bDone = SpreadSteps(1);
			break;
		case Burst:
			bDone = BurstSteps(1);
			break;
		case Hunters:
			bDone = HunterSteps(1);
			break;
		case BigHunter:
			bDone = BigHunterSteps(1);
			break;
		case FlameStream:
			bDone = StreamSteps(1);
			break;
		case Blaze:
			bDone = BlazeSteps(1, TimeUp(Parameter::BlazeFrames));
			break;
		case Laser:
		case BigLaser:
			bDone = LaserSteps(1, Number == BigLaser);
			break;
		case Grenade:
		case BigGrenade:
			bDone = GrenadeSteps(1, Number == BigGrenade);
			break;
		default:
			return;
		}
		if (bDone)
		{
			EndAction(0);
		}
	}

	bool FMercedesEnemy::TakeOff(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(10016);
			}
			if (AnimationEnded())
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
			// Up off the ground, a dust where she stood, until she stops rising.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(10017);
				VelocityX = 0.0f;
				Body.Ground.VerticalVelocity = -16.0f;
				if (FStageEffect* Dust = RaiseCommonEffect(FlightDust))
				{
					Dust->Place = {Body.Motion.Position[0], Body.Ground.Contact.Position[1]};
					Dust->Direction = {FacingX, 0.0f};
					Dust->Layer = 2;
				}
			}
			ObjectFlags[0] |= Object::OwnMotion;
			if (0.0f <= Body.Ground.VerticalVelocity)
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				bFlying = true;
			}
			return FloatToHeight(Height, Level + 1, 0x5B);
		default:
			return false;
		}
	}

	bool FMercedesEnemy::Land(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (FloatToHeight(0.0f, Level + 1, 10000))
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
			// Down on the floor under her, a dust there; stopped, she walks again.
			if (Sequence.OnEntry(Level, true))
			{
				if (FStageEffect* Dust = RaiseCommonEffect(FlightDust))
				{
					Dust->Place = {Body.Motion.Position[0], Body.Ground.Contact.Position[1]};
					Dust->Direction = {FacingX, 0.0f};
					Dust->Layer = 2;
				}
			}
			if (!PlayToEnd(Level + 1, 10020))
			{
				return false;
			}
			VelocityX = 0.0f;
			Body.Ground.VerticalVelocity = 0.0f;
			Body.Motion.Position[1] = Body.Ground.Contact.Position[1];
			bFlying = false;
			return true;
		default:
			return false;
		}
	}

	void FMercedesEnemy::ReloadAction()
	{
		// Landed first when aloft; then her crossbow filled again as her reload plays.
		switch (Sequence.Steps()[1])
		{
		case 0:
		{
			const bool bEntered = Sequence.OnEntry(1, true);
			if ((!bEntered || bFlying) && !Land(2))
			{
				return;
			}
			Sequence.SetStep(1, 1);
			return;
		}
		case 1:
			if (Sequence.OnEntry(1, true))
			{
				Energy = 100.0f;
			}
			ObjectFlags[0] |= Object::OwnMotion;
			ObjectFlags[1] |= Object1::RefusesStagger;
			if (PlayToEnd(2, 0xC))
			{
				EndAction(0);
			}
			return;
		default:
			return;
		}
	}

	bool FMercedesEnemy::SlideSteps(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x21);
			}
			if (CommandWindowOpen())
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
			ObjectFlags[0] |= Object::NoPush;
			return AttackSequence(1.0f, Parameters.Float(Parameter::SlideSpeed),
				Parameters.Float(Parameter::SlideSlowing), Level + 1, -1, 0x32, 0x35, -1, -1, false);
		default:
			return false;
		}
	}

	bool FMercedesEnemy::Draw(uint32 Level, float Pace, int32 Effect)
	{
		using namespace MercedesEnemyAction;
		if (Sequence.OnEntry(Level, true))
		{
			if (0 <= Effect)
			{
				if (FStageEffect* Glow = RaiseOwnEffect(Effect))
				{
					Glow->AttachAtCorner(*this, HandBox, 0, true, Action());
				}
			}
			SetAnimation(20012);
		}
		if (0.0f < Pace)
		{
			AnimationRate = Pace;
		}
		if (!AnimationEnded())
		{
			return false;
		}
		// A small skill's wait and cost after it, or a large one's; nothing for her bolts.
		const uint16 Skill = Action();
		const bool bSkill = static_cast<uint32>(Skill - Spread) < 10u;
		const bool bLarge = bSkill && ((Skill - Spread) & 1) != 0;
		SkillWait = bSkill ? static_cast<int32>(Parameters.Float(bLarge ? Parameter::SkillIntervalLarge
			: Parameter::SkillIntervalSmall)) : 0;
		SpendPhozons(bSkill ? static_cast<int32>(Parameters.Float(bLarge ? Parameter::SkillCostLarge
			: Parameter::SkillCostSmall)) : -1);
		return true;
	}

	bool FMercedesEnemy::Aim(uint32 Level, float Pace, std::array<float, 2> Toward, bool bCuts)
	{
		if (Sequence.OnEntry(Level, true))
		{
			// Level at a point behind her or level with her; up at one her far height above or more; down at one below.
			int32 Pose = 20013;
			if (LiesAhead(Toward[0]))
			{
				const std::array<float, 2> Way = UnitWayTo(Toward);
				const float Down = std::fabs(Body.Motion.Position[1] - Toward[1]);
				if (Way[1] < 0.0f && Parameters.Float(Parameter::FarHeight) <= Down)
				{
					Pose = 20014;
				}
				else if (0.0f < Way[1])
				{
					Pose = 20015;
				}
			}
			SetAnimation(Pose);
		}
		if (0.0f < Pace)
		{
			AnimationRate = Pace;
		}
		ObjectFlags[1] |= Object1::Weightless;
		if (bCuts && CommandWindowOpen())
		{
			return true;
		}
		return AnimationEnded();
	}

	bool FMercedesEnemy::ShotPoint(float Along, std::array<float, 2>& Place, std::array<float, 2>& Way) const
	{
		if (!ShotPointPosed())
		{
			return false;
		}
		std::array<float, 2> Start = Body.Motion.Position;
		Way = {FacingX, 0.0f};
		if (!AimAlongBox(CrossbowBox, CrossbowFrom, CrossbowTo, Way, Start))
		{
			return false;
		}
		const std::array<float, 2> Ahead = Lengthened(Way, Along);
		Place = {Ahead[0] + Start[0], Ahead[1] + Start[1]};
		return true;
	}

	void FMercedesEnemy::LaunchFan(int32 Kind, std::array<float, 2> Start, std::array<float, 2> Way, int32 Pairs,
		float Angle, int32 Every)
	{
		int32 Delay = Every;
		for (int32 Index = 1; Index <= Pairs; ++Index)
		{
			const float Degrees = static_cast<float>(Index) * Angle;
			for (const float Angled : {Degrees, -Degrees})
			{
				const std::array<float, 2> Fanned = Turned(Way, Angled);
				const std::array<float, 2> Ahead = Lengthened(Fanned, 80.0f);
				LaunchShot(Kind, {Ahead[0] + Start[0], Ahead[1] + Start[1]}, Fanned, Delay);
			}
			Delay += Every;
		}
	}

	void FMercedesEnemy::KickBack(std::array<float, 2> Way, float Speed, bool bFaced)
	{
		// Sent back against her shot (across only on the ground), and a puff turned that way.
		if (!bFlying)
		{
			Way[1] = 0.0f;
		}
		const std::array<float, 2> Back = Lengthened(Way, -Speed);
		VelocityX = Back[0];
		Body.Ground.VerticalVelocity = Back[1];
		if (FStageEffect* Puff = RaiseCommonEffect(KickPuff))
		{
			Puff->Place = DamageCentre();
			if (bFaced)
			{
				Puff->Direction = {-FacingX, 0.0f};
			}
			Puff->Turn = Simulation::VectorAngle(Back, FacingX, 0.0f);
			Puff->Layer = 2;
		}
	}

	std::array<float, 2> FMercedesEnemy::HunterPoint() const
	{
		const float Short = Ranges()[1];
		const float Up = bFlying ? 0.0f : Parameters.Float(Parameter::FarHeight);
		return {Body.Motion.Position[0] + Short * FacingX, Body.Motion.Position[1] - Up};
	}

	std::array<float, 2> FMercedesEnemy::GrenadePoint() const
	{
		const float Short = Ranges()[1];
		return {Body.Motion.Position[0] + Short * FacingX, Body.Motion.Position[1] + Short};
	}

	bool FMercedesEnemy::BoltSteps(uint32 Level, bool bTimeUp)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Draw(Level + 1, -1.0f, -1))
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
		{
			// Aimed again and again (its window cuts it) until her time is up; each loose a bolt scattered a little.
			if (Aim(Level + 1, Parameters.Float(Parameter::BoltPace), Point, true))
			{
				Sequence.SetStep(Level, bTimeUp ? 2 : 1);
				return false;
			}
			if (!ShotPointPosed())
			{
				return false;
			}
			std::array<float, 2> Start = Body.Motion.Position;
			std::array<float, 2> Way = {FacingX, 0.0f};
			if (AimAlongBox(CrossbowBox, CrossbowFrom, CrossbowTo, Way, Start))
			{
				const float Scatter = Parameters.Float(Parameter::BoltScatter);
				Way = Turned(Way, Combat::RandomBetween(Random, -Scatter, Scatter));
				const std::array<float, 2> Ahead = Lengthened(Way, 40.0f);
				LaunchShot(MercedesEnemyShot::Bolt, {Ahead[0] + Start[0], Ahead[1] + Start[1]}, Way);
			}
			return false;
		}
		case 2:
			return AnimationEnded();
		default:
			return false;
		}
	}

	bool FMercedesEnemy::PowerBoltSteps(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				if (FStageEffect* Glow = RaiseCommonEffect(PowerGlow))
				{
					Glow->AttachAtCorner(*this, HandBox, 0, true, Action());
				}
			}
			if (Draw(Level + 1, Parameters.Float(Parameter::PowerDrawPace), -1))
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
		{
			if (Aim(Level + 1, -1.0f, Point, false))
			{
				VelocityX = 0.0f;
				Body.Ground.VerticalVelocity = 0.0f;
				return true;
			}
			std::array<float, 2> Place{}, Way{};
			if (ShotPoint(40.0f, Place, Way))
			{
				LaunchShot(MercedesEnemyShot::PowerBolt, Place, Way);
				KickBack(Way, Parameters.Float(Parameter::PowerKick), false);
			}
			Drag = 0.0f;
			EaseSpeeds(Parameters.Float(Parameter::PowerKickSlowing));
			return false;
		}
		default:
			return false;
		}
	}

	bool FMercedesEnemy::SpreadSteps(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Draw(Level + 1, Parameters.Float(Parameter::SpreadDrawPace), DrawEffects[0]))
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
		{
			if (Aim(Level + 1, -1.0f, Point, false))
			{
				VelocityX = 0.0f;
				Body.Ground.VerticalVelocity = 0.0f;
				return true;
			}
			if (!ShotPointPosed())
			{
				return false;
			}
			std::array<float, 2> Start = Body.Motion.Position;
			std::array<float, 2> Way = {FacingX, 0.0f};
			if (AimAlongBox(CrossbowBox, CrossbowFrom, CrossbowTo, Way, Start))
			{
				const std::array<float, 2> Ahead = Lengthened(Way, 40.0f);
				LaunchShot(MercedesEnemyShot::SpreadBolt, {Ahead[0] + Start[0], Ahead[1] + Start[1]}, Way);
				LaunchFan(MercedesEnemyShot::SpreadBolt, Start, Way,
					static_cast<int32>(Parameters.Float(Parameter::SpreadPairs)), Parameters.Float(Parameter::SpreadAngle),
					static_cast<int32>(Parameters.Float(Parameter::SpreadEvery)));
			}
			return false;
		}
		default:
			return false;
		}
	}

	bool FMercedesEnemy::BurstSteps(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Draw(Level + 1, Parameters.Float(Parameter::BurstDrawPace), DrawEffects[1]))
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
		{
			if (Aim(Level + 1, -1.0f, Point, false))
			{
				VelocityX = 0.0f;
				Body.Ground.VerticalVelocity = 0.0f;
				return true;
			}
			std::array<float, 2> Place{}, Way{};
			if (ShotPoint(80.0f, Place, Way))
			{
				LaunchShot(MercedesEnemyShot::Burst, Place, Way);
				KickBack(Way, Parameters.Float(Parameter::BurstKick), true);
			}
			Drag = 0.0f;
			EaseSpeeds(Parameters.Float(Parameter::BurstKickSlowing));
			return false;
		}
		default:
			return false;
		}
	}

	bool FMercedesEnemy::HunterSteps(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Draw(Level + 1, Parameters.Float(Parameter::HunterDrawPace), DrawEffects[2]))
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
		{
			if (Aim(Level + 1, -1.0f, HunterPoint(), false))
			{
				VelocityX = 0.0f;
				Body.Ground.VerticalVelocity = 0.0f;
				return true;
			}
			if (!ShotPointPosed())
			{
				return false;
			}
			std::array<float, 2> Start = Body.Motion.Position;
			std::array<float, 2> Way = {FacingX, 0.0f};
			if (AimAlongBox(CrossbowBox, CrossbowFrom, CrossbowTo, Way, Start))
			{
				const std::array<float, 2> Ahead = Lengthened(Way, 40.0f);
				LaunchShot(MercedesEnemyShot::Hunter, {Ahead[0] + Start[0], Ahead[1] + Start[1]}, Way);
				LaunchFan(MercedesEnemyShot::Hunter, Start, Way,
					static_cast<int32>(Parameters.Float(Parameter::HunterPairs)), Parameters.Float(Parameter::HunterAngle),
					static_cast<int32>(Parameters.Float(Parameter::HunterEvery)));
			}
			return false;
		}
		default:
			return false;
		}
	}

	bool FMercedesEnemy::BigHunterSteps(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Draw(Level + 1, Parameters.Float(Parameter::BigHunterDrawPace), DrawEffects[3]))
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
		{
			if (Aim(Level + 1, -1.0f, HunterPoint(), false))
			{
				VelocityX = 0.0f;
				Body.Ground.VerticalVelocity = 0.0f;
				return true;
			}
			std::array<float, 2> Place{}, Way{};
			if (ShotPoint(80.0f, Place, Way))
			{
				LaunchShot(MercedesEnemyShot::BigHunter, Place, Way);
				KickBack(Way, Parameters.Float(Parameter::BigHunterKick), true);
			}
			Drag = 0.0f;
			EaseSpeeds(Parameters.Float(Parameter::BigHunterKickSlowing));
			return false;
		}
		default:
			return false;
		}
	}

	bool FMercedesEnemy::StreamSteps(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Draw(Level + 1, Parameters.Float(Parameter::StreamDrawPace), DrawEffects[4]))
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
		{
			if (Aim(Level + 1, -1.0f, Point, false))
			{
				VelocityX = 0.0f;
				Body.Ground.VerticalVelocity = 0.0f;
				return true;
			}
			std::array<float, 2> Place{}, Way{};
			if (ShotPoint(40.0f, Place, Way))
			{
				if (FRefinedShot* Flame = LaunchShot(MercedesEnemyShot::StreamFlame, Place, Way))
				{
					const float Scale = Parameters.Float(Parameter::StreamScale);
					Flame->SetScale({Scale, Scale});
				}
			}
			return false;
		}
		default:
			return false;
		}
	}

	bool FMercedesEnemy::BlazeSteps(uint32 Level, bool bTimeUp)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Draw(Level + 1, Parameters.Float(Parameter::BlazeDrawPace), DrawEffects[5]))
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
		{
			// Aimed again and again until her time is up; each loose a row of flames along her aim, each later and
			// larger. Their delays step by their count (her blaze's own frames between them are read by nothing), and
			// the row runs only across.
			if (Aim(Level + 1, Parameters.Float(Parameter::BlazePace), Point, true))
			{
				Sequence.SetStep(Level, bTimeUp ? 2 : 1);
				return false;
			}
			std::array<float, 2> Place{}, Way{};
			if (!ShotPoint(40.0f, Place, Way))
			{
				return false;
			}
			const int32 Count = static_cast<int32>(Parameters.Float(Parameter::BlazeFlames));
			const float Scale = Parameters.Float(Parameter::BlazeScale), Growth = Parameters.Float(Parameter::BlazeGrowth);
			const float Apart = Parameters.Float(Parameter::BlazeApart);
			int32 Delay = 0;
			for (int32 Index = 0; Index < Count; ++Index)
			{
				if (FRefinedShot* Flame = LaunchShot(MercedesEnemyShot::BlazeFlame, Place, Way, Delay))
				{
					const float Grown = static_cast<float>(Index) * Growth + Scale;
					Flame->SetScale({Grown, Grown});
				}
				Delay += Count;
				Place[0] = Apart * Way[0] + Place[0];
			}
			return false;
		}
		case 2:
			return AnimationEnded();
		default:
			return false;
		}
	}

	bool FMercedesEnemy::LaserSteps(uint32 Level, bool bLarge)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
		{
			const float Pace = Parameters.Float(bLarge ? Parameter::BigLaserDrawPace : Parameter::LaserDrawPace);
			if (Draw(Level + 1, Pace, DrawEffects[bLarge ? 7 : 6]))
			{
				Sequence.NextStep(Level);
			}
			return false;
		}
		case 1:
		{
			if (Aim(Level + 1, -1.0f, Point, false))
			{
				VelocityX = 0.0f;
				Body.Ground.VerticalVelocity = 0.0f;
				return true;
			}
			std::array<float, 2> Place{}, Way{};
			if (ShotPoint(40.0f, Place, Way))
			{
				LaunchShot(bLarge ? MercedesEnemyShot::BigLaser : MercedesEnemyShot::Laser, Place, Way);
			}
			return false;
		}
		default:
			return false;
		}
	}

	bool FMercedesEnemy::GrenadeSteps(uint32 Level, bool bLarge)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// Thrown from the air: up first from the ground.
			if (Sequence.OnEntry(Level, true) && bFlying)
			{
				Sequence.SetStep(Level, 1);
				return false;
			}
			if (TakeOff(Level + 1))
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
			// Drawn at the small grenade's pace, the large one's too.
			if (Draw(Level + 1, Parameters.Float(Parameter::GrenadeDrawPace), DrawEffects[bLarge ? 9 : 8]))
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 2:
		{
			const float Pace = bLarge ? Parameters.Float(Parameter::BigGrenadePace) : -1.0f;
			if (Aim(Level + 1, Pace, GrenadePoint(), false))
			{
				VelocityX = 0.0f;
				Body.Ground.VerticalVelocity = 0.0f;
				return true;
			}
			std::array<float, 2> Place{}, Way{};
			if (ShotPoint(40.0f, Place, Way))
			{
				const int32 Kind = bLarge ? MercedesEnemyShot::BigGrenade : MercedesEnemyShot::Grenade;
				if (FRefinedShot* Thrown = LaunchShot(Kind, Place, Way))
				{
					const float Scale = Parameters.Float(bLarge ? Parameter::BigGrenadeScale : Parameter::GrenadeScale);
					Thrown->SetScale({Scale, Scale});
				}
				KickBack(Way, Parameters.Float(bLarge ? Parameter::BigGrenadeKick : Parameter::GrenadeKick), true);
			}
			Drag = 0.0f;
			EaseSpeeds(Parameters.Float(bLarge ? Parameter::BigGrenadeKickSlowing : Parameter::GrenadeKickSlowing));
			return false;
		}
		default:
			return false;
		}
	}

	bool FMercedesEnemy::CounterStep(uint32 Level)
	{
		Point = Body.Motion.Position;
		if (Engaged != nullptr && Engaged->CanBeTargeted())
		{
			Point = Engaged->DamageCentre();
		}
		switch (Sequence.Steps()[Level])
		{
		case 0:
		{
			constexpr int32 Choices[] = {1, 2};
			constexpr int32 Weights[] = {0x9999, 0x6666};
			Sequence.SetStep(Level, static_cast<uint16>(Combat::WeightedPick(Random, Choices, Weights, 0xFFFF)));
			return false;
		}
		case 1:
			return BoltSteps(Level + 1,
				static_cast<uint32>(Parameters.Float(Parameter::BoltFrames)) < Sequence.Ages()[Level]);
		case 2:
			return PowerBoltSteps(Level + 1);
		default:
			return false;
		}
	}
}
