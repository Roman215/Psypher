#include "Simulation/Player/Mercedes.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Effects/StageEffects.h"
#include "Simulation/Math/TableSine.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/MercedesParameters.h"
#include "Simulation/Player/PlayerFlags.h"
#include "Simulation/Player/PlayerMotion.h"
#include "Simulation/Shots/GwendolynShots.h"
#include "Text/GameTables.h"

#include <algorithm>

namespace Psypher
{
	using namespace PlayerFlags;
	using namespace PlayerMotion;
	namespace Parameter = MercedesParameter;

	namespace
	{
		/** Each bolt her slip slide and her lunarside shot loose. */
		constexpr int32 BoltSound = 130257;
		/** Her gathering poses before a skill: a strike's or a spell's on the ground, her crossbow skills' on the
		 * ground. */
		constexpr int32 GatherGround = 0xCF, GatherCrossbowGround = 0xCE;
		/** The strikes' attack the slip slide strikes with as she slides. */
		constexpr int32 SlipSlideAttack = 0x3CC;
	}

	bool FMercedes::RunCharacterSkill(int32 Skill, bool bEntered)
	{
		// Unless a skill moved her itself last frame, she hangs still, slowing.
		if ((FlightFlags & Flight::SkillMotion) == 0)
		{
			Gravity = 0.0f;
			DampSpeed(0.95f, 0.0f);
		}
		else
		{
			FlightFlags &= ~Flight::SkillMotion;
		}
		if (bEntered)
		{
			NextBolt = ReadBoltKind(true);
			StartSkillFlash();
		}
		switch (Skill)
		{
		case MercedesSkill::SlipSlide: SlipSlide(); return true;
		case MercedesSkill::LunarsideShot: LunarsideShot(); return true;
		case MercedesSkill::EnergyShot:
		case MercedesSkill::RoundShot:
		case MercedesSkill::HunterShot:
		case MercedesSkill::FlashShot:
			CrossbowSkill(Skill);
			return true;
		case MercedesSkill::PhozonBurst: PhozonBurst(); return true;
		case MercedesSkill::SpreadShot: SpreadShot(); return true;
		case MercedesSkill::EarthRoar: EarthRoar(); return true;
		case MercedesSkill::BurstRain: BurstRain(); return true;
		case MercedesSkill::UnlimitedAmmo: UnlimitedAmmo(); return true;
		case MercedesSkill::MandragoraMarch: MandragoraMarch(); return true;
		case MercedesSkill::BansheeCall:
		case MercedesSkill::PixieCall:
			if (CallPod(Skill == MercedesSkill::BansheeCall ? MercedesShot::BansheePod : MercedesShot::PixiePod))
			{
				EndAction(0);
			}
			return true;
		case MercedesSkill::SpiritCall: SpiritCall(); return true;
		case MercedesSkill::Brionac: Brionac(); return true;
		default:
			return false;
		}
	}

	void FMercedes::GatherPose(int32 OnGround)
	{
		SetAnimation(Grounded() ? OnGround : (Flying() ? 0xD1 : 0xD0));
	}

	void FMercedes::AimSkill(float Degrees)
	{
		SkillAim = {1.0f, 0.0f};
		Simulation::TurnPoint(GameQuarterSine(), Degrees * 0.017453292f, SkillAim[0], SkillAim[1]);
	}

	bool FMercedes::Cast(uint32 Level, int32 Frames)
	{
		const uint32 Least = static_cast<uint32>(std::max(1, Frames));
		const uint16 Step = Sequence.Steps()[Level];
		const uint32 Age = Sequence.Ages()[Level];
		if (Step == 2)
		{
			// Held a moment past its flash.
			return static_cast<uint32>(Parameters.Int(Parameter::CastHold)) < Age;
		}
		if (Step == 0)
		{
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(Grounded() ? 0x19 : 0x77);
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(Level, static_cast<uint16>(Step + 1));
			}
			return false;
		}
		if (Step != 1)
		{
			return false;
		}
		if (Sequence.OnEntry(Level, true))
		{
			// Its glow at her crossbow, a new one for the last.
			SetAnimation(Grounded() ? 0x1A : 0x78);
			if (const std::shared_ptr<FStageEffect> Old = CastGlow.lock())
			{
				Old->End();
			}
			CastGlow.reset();
			constexpr int32 GlowAnimation = 0x28B;
			if (FStageEffect* Glow = RaiseCommonEffect(GlowAnimation))
			{
				CastGlow = Glow->weak_from_this();
				if (const std::optional<std::array<float, 2>> Point = BoxCorner(CrossbowBox, CrossbowCorner))
				{
					Glow->Attach(*this, true, Action());
					Glow->Offset = {(*Point)[0] - Body.Motion.Position[0], (*Point)[1] - Body.Motion.Position[1]};
				}
			}
		}
		// It grows as she holds it.
		const float Share = static_cast<float>(Age) / static_cast<float>(static_cast<int32>(Least));
		const float Scale = (1.0f - Share) * Parameters.Float(Parameter::CastGlowFrom)
			+ Parameters.Float(Parameter::CastGlowTo) * Share;
		const std::shared_ptr<FStageEffect> Glow = CastGlow.lock();
		if (Glow != nullptr)
		{
			Glow->Scale = {Scale, Scale};
		}
		if (Least < Age)
		{
			// Charged: its flash, and the glow fades.
			constexpr int32 FlashAnimation = 0x28C;
			if (FStageEffect* Flash = RaiseCommonEffect(FlashAnimation))
			{
				CastFlash = Flash->weak_from_this();
				if (const std::optional<std::array<float, 2>> Point = BoxCorner(CrossbowBox, CrossbowCorner))
				{
					Flash->Place = *Point;
					Flash->Direction = {FacingX, 0.0f};
				}
				const float FlashScale = Parameters.Float(Parameter::CastFlashScale);
				Flash->Scale = {FlashScale, FlashScale};
			}
			if (Glow != nullptr)
			{
				Glow->Fade(10);
			}
			Sequence.SetStep(Level, static_cast<uint16>(Step + 1));
		}
		return false;
	}

	void FMercedes::SlipSlide()
	{
		ObjectFlags[0] |= Object::OwnMotion | Object::NoPush;
		SetAttack(SlipSlideAttack);
		const uint16 Step = Sequence.Steps()[1];
		if (Step == 0)
		{
			if (Sequence.OnEntry(1, true))
			{
				GatherPose(GatherGround);
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(1, static_cast<uint16>(Sequence.Steps()[1] + 1));
			}
			if (static_cast<uint32>(static_cast<int32>(Parameters.Float(Parameter::SlipSlideGather)))
				<= Sequence.Ages()[1])
			{
				Sequence.SetStep(1, static_cast<uint16>(Sequence.Steps()[1] + 1));
			}
			return;
		}
		if (Step == 1)
		{
			// She slides the way held, loosing bolts up ahead of her.
			if (Sequence.OnEntry(1, true))
			{
				FacingX = HeldDirection(FacingX);
				SetAnimation(0x37);
				VelocityX = Parameters.Float(Parameter::SlipSlideSpeed) * FacingX;
				AimSkill(-78.0f);
			}
			Drag = Parameters.Float(Parameter::SlipSlideDrag);
			const uint32 Interval = static_cast<uint32>(static_cast<int32>(Parameters.Float(Parameter::SlipSlideInterval)));
			if (Sequence.Ages()[2] % Interval == 0)
			{
				if (const std::optional<std::array<float, 2>> Point = BoxCorner(CrossbowBox, CrossbowCorner))
				{
					LaunchShot(MercedesShot::SlipSlideBolt, *Point, SkillWay());
					PlaySound(BoltSound);
				}
			}
			if (static_cast<uint32>(static_cast<int32>(Parameters.Float(Parameter::SlipSlideFrames)))
				<= Sequence.Ages()[2])
			{
				Sequence.SetStep(1, 2);
			}
			return;
		}
		if (Step == 2)
		{
			// She rises, or stays crouched when a crouch is asked.
			constexpr int32 Crouched = 0x39;
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(CommandReady(CommandSlot::Crouch, 0) ? Crouched : 0x3A);
			}
			FinishSkill();
			if (AnimationEnded())
			{
				EndAction(BodySprite.Animation == Crouched ? 1 : 0);
			}
		}
	}

	void FMercedes::LunarsideShot()
	{
		ObjectFlags[0] |= Object::OwnMotion;
		FlightFlags |= Flight::SkillMotion;
		ObjectFlags[0] &= ~Object::Floating;
		const float Facing = FacingX;
		// Her skill's own frames between bolts once learned, else the parameter's.
		uint32 Interval = static_cast<uint32>(static_cast<int32>(Parameters.Float(Parameter::LunarsideInterval)));
		if (const FSkillRecord* Record = AbilityRecord(MercedesSkill::LunarsideShot))
		{
			Interval = static_cast<uint32>(Record->Values[0]);
		}
		const uint16 Step = Sequence.Steps()[1];
		if (Step == 0)
		{
			if (Sequence.OnEntry(1, true))
			{
				GatherPose(GatherGround);
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(1, static_cast<uint16>(Sequence.Steps()[1] + 1));
			}
			if (static_cast<uint32>(static_cast<int32>(Parameters.Float(Parameter::LunarsideGather)))
				<= Sequence.Ages()[1])
			{
				Sequence.SetStep(1, static_cast<uint16>(Sequence.Steps()[1] + 1));
			}
			return;
		}
		if (Step != 1)
		{
			return;
		}
		// A leap back and up, her aim turning over as she somersaults.
		if (Sequence.OnEntry(1, true))
		{
			VelocityX = Parameters.Float(Parameter::LunarsideAcross) * Facing;
			Body.Ground.VerticalVelocity = Parameters.Float(Parameter::LunarsideUp);
			DrawTurn = 0.0f;
			LeapHeight = Body.Motion.Position[1];
		}
		const float Angle = static_cast<float>(Sequence.Ages()[1]) * Parameters.Float(Parameter::LunarsideTurn);
		const uint16 Turn = Sequence.Steps()[2];
		if (Turn == 1)
		{
			if (Sequence.OnEntry(2, true))
			{
				SetAnimation(0xA8);
				PoseBody();
			}
			AimSkill(std::max(0.0f, 180.0f - Angle));
		}
		else if (Turn == 0)
		{
			if (Sequence.OnEntry(2, true))
			{
				SetAnimation(0xA7);
				PoseBody();
			}
			AimSkill(Angle);
			// Over the top she turns about.
			if (90.0f <= Angle)
			{
				FacingX = -FacingX;
				Sequence.SetStep(2, static_cast<uint16>(Turn + 1));
			}
		}
		Gravity = Parameters.Float(Parameter::LunarsideGravity);
		if (Sequence.Ages()[1] % Interval == 0)
		{
			if (const std::optional<std::array<float, 2>> Point = BoxCorner(CrossbowBox, CrossbowCorner))
			{
				LaunchShot(MercedesShot::LunarsideBolt, *Point, SkillWay());
				PlaySound(BoltSound);
			}
		}
		// It ends as she falls back to where she leapt from, or lands.
		if ((Grounded() || LeapHeight <= Body.Motion.Position[1]) && 0.0f <= Body.Ground.VerticalVelocity)
		{
			DrawTurn = 0.0f;
			EndAction(0);
		}
	}

	void FMercedes::CrossbowSkill(int32 Skill)
	{
		CameraTracking.SnapHorizontal = true;
		VelocityX = Keep(VelocityX, 0.98f);
		Body.Ground.VerticalVelocity = Keep(Body.Ground.VerticalVelocity, 0.9f);
		Drag = 0.0f;
		Gravity = 0.0f;
		ObjectFlags[0] |= Object::OwnMotion;
		std::array<float, 2>& Offset = CameraTracking.Offset;
		const auto EaseCamera = [this, &Offset]
		{
			Offset[0] = (SkillCameraTarget - Offset[0]) * 0.11f + Offset[0];
			Offset[1] = (0.0f - Offset[1]) * 0.11f + Offset[1];
		};
		const uint16 Step = Sequence.Steps()[1];
		if (Step == 0)
		{
			// She gathers her aim, her camera led back behind her.
			if (Sequence.OnEntry(1, true))
			{
				GatherPose(GatherCrossbowGround);
				SkillCameraTarget = -(Parameters.Float(Parameter::SkillCameraGather) * FacingX);
			}
			if (static_cast<uint32>(static_cast<int64>(Parameters.Float(Parameter::SkillCameraFrame)))
				< Sequence.Ages()[1])
			{
				EaseCamera();
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(1, static_cast<uint16>(Step + 1));
			}
			return;
		}
		if (Step != 1)
		{
			return;
		}
		if (Sequence.OnEntry(1, true))
		{
			// Loosed: her pose by how she gathered, her shot from her crossbow, the camera led ahead.
			int32 Pose = 0xA6;
			switch (BodySprite.Animation)
			{
			case 0xD0: Pose = 0xA2; break;
			case GatherCrossbowGround: Pose = 0x9B; break;
			default: break;
			}
			SetAnimation(Pose);
			PoseBody();
			if (const std::optional<std::array<float, 2>> Point = BoxCorner(CrossbowBox, CrossbowCorner))
			{
				const std::array<float, 2> Ahead{FacingX, 0.0f};
				switch (Skill)
				{
				case MercedesSkill::EnergyShot:
					LaunchShot(MercedesShot::EnergyShot, {(*Point)[0] + FacingX * 30.0f, (*Point)[1] + 20.0f}, Ahead);
					break;
				case MercedesSkill::HunterShot:
					HunterVolley(*Point, Ahead);
					break;
				case MercedesSkill::FlashShot:
				{
					// Up from ahead.
					std::array<float, 2> Way = Ahead;
					int32 Degrees = Parameters.Int(Parameter::FlashShotDegrees);
					if (0.0f < FacingX)
					{
						Degrees = -Degrees;
					}
					Simulation::TurnPoint(GameQuarterSine(), static_cast<float>(Degrees) * 0.017453292f, Way[0], Way[1]);
					LaunchShot(MercedesShot::FlashShot, *Point, Way);
					break;
				}
				default:
					// The round shot: three bolts at once, the view jolted down.
					if (Objects != nullptr)
					{
						Objects->Camera().Sequence.Shake.QueuePreset(ECameraShakeAxis::Vertical, 2);
					}
					LaunchShot(MercedesShot::RoundShot, *Point, Ahead);
					LaunchShot(MercedesShot::RoundShotSmaller, *Point, Ahead);
					LaunchShot(MercedesShot::RoundShotSmallest, *Point, Ahead);
					break;
				}
			}
			if (Objects != nullptr)
			{
				Objects->Camera().Sequence.Shake.QueuePreset(ECameraShakeAxis::Horizontal, 0);
			}
			SkillCameraTarget = Parameters.Float(Parameter::SkillCameraLoose) * FacingX;
		}
		EaseCamera();
		FinishSkill();
		if (AnimationEnded())
		{
			EndAction(0);
		}
	}

	void FMercedes::HunterVolley(std::array<float, 2> Point, std::array<float, 2> Ahead)
	{
		// The enemies about her, each bolt given the next of them by her dressing.
		if (Objects != nullptr)
		{
			QuarryCount = 0;
			Quarry = HomingQuarry();
		}
		const int32 Count = Parameters.Int(Parameter::HunterCount);
		for (int32 Index = 0; Index < Count; ++Index)
		{
			std::array<float, 2> From = Point;
			From[0] = Combat::RandomBetween(Random, -5.0f, 5.0f) + From[0];
			From[1] = Combat::RandomBetween(Random, -5.0f, 5.0f) + From[1];
			// Fanned evenly across its reach (a little lower on the ground).
			const int32 Reach = static_cast<int32>(Parameters.Float(Parameter::HunterReach));
			float Highest = static_cast<float>(Reach);
			float Lowest = static_cast<float>(-Reach);
			if (Grounded())
			{
				Lowest += -10.0f;
				Highest += -10.0f;
			}
			std::array<float, 2> Way = Ahead;
			const float Degrees = Lowest + static_cast<float>(Index) * ((Highest - Lowest) / static_cast<float>(Count - 1));
			Simulation::TurnPoint(GameQuarterSine(), Degrees * 0.017453292f, Way[0], Way[1]);
			if (FRefinedShot* Shot = LaunchShot(MercedesShot::HunterShot, From, Way, Index * 2))
			{
				auto& Hunter = static_cast<FIceBlitzShot&>(*Shot);
				Hunter.SetStopFrames(Parameters.Int(Parameter::HunterWait) - Index * 2);
				Hunter.FlyThroughTarget();
			}
		}
		constexpr int32 HunterFlash = 0x256;
		RaiseCrossbowFlash(HunterFlash);
	}

	void FMercedes::PhozonBurst()
	{
		const uint16 Step = Sequence.Steps()[1];
		if (Step == 2)
		{
			FinishSkill();
			if (AnimationEnded())
			{
				EndAction(0);
			}
			return;
		}
		if (Step == 1)
		{
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(Grounded() ? 0xCC : 0xCD);
			}
			if (static_cast<uint32>(Parameters.Int(Parameter::PhozonBurstFrame)) < Sequence.Ages()[1])
			{
				if (const std::optional<std::array<float, 2>> Point = BoxCorner(CrossbowBox, CrossbowCorner))
				{
					LaunchShot(MercedesShot::PhozonBurst, *Point, {FacingX, 0.0f});
				}
				Sequence.SetStep(1, static_cast<uint16>(Step + 1));
			}
		}
		else if (Step == 0 && Cast(2, 10))
		{
			Sequence.SetStep(1, static_cast<uint16>(Step + 1));
		}
		// The stage held about her as she casts.
		if (!OnShootingStage())
		{
			if (Objects != nullptr)
			{
				Objects->Pause().Objects.Request(1);
			}
			constexpr uint32 RunsThroughPause = 1u << 6;
			ObjectFlags[1] |= RunsThroughPause;
		}
	}

	void FMercedes::SpreadShot()
	{
		const uint16 Step = Sequence.Steps()[1];
		if (Step == 1 || Step == 2)
		{
			// Swept down from above ahead of her, on the ground or in the air.
			const bool bGround = Step == 1;
			const float From = Parameters.Float(bGround ? Parameter::SpreadFromGround : Parameter::SpreadFromAir);
			const float To = Parameters.Float(bGround ? Parameter::SpreadToGround : Parameter::SpreadToAir);
			if (Sequence.OnEntry(1, true))
			{
				SpreadAngle = From;
				SpreadShots = 0;
			}
			SkillAim = Simulation::TableWay(GameQuarterSine(), SpreadAngle * 0.017453292f);
			const uint32 ShotEvery = static_cast<uint32>(SkillValue(0));
			const uint32 PoseEvery = static_cast<uint32>(SkillValue(1));
			const uint32 Age = Sequence.Ages()[1];
			if (Age % PoseEvery == 0)
			{
				// Her pose by where she aims: up, level or down.
				int32 Pose = 0;
				if (bGround)
				{
					Pose = SpreadAngle < -22.5f ? 0x99 : (22.5f < SpreadAngle ? 0x9A : 0x98);
				}
				else
				{
					Pose = SpreadAngle < -22.5f ? 0xA4 : (22.5f < SpreadAngle ? 0xA5 : 0xA3);
				}
				SetAnimation(Pose);
			}
			if (Age % ShotEvery == 0)
			{
				if (const std::optional<std::array<float, 2>> Point = BoxCorner(CrossbowBox, CrossbowCorner))
				{
					LaunchShot(MercedesShot::SpreadShot, *Point, SkillWay());
				}
				const float TurnBy = Parameters.Float(Parameter::SpreadTurn);
				const int32 Turns = Parameters.Int(Parameter::SpreadTurns);
				++SpreadShots;
				if (SpreadShots % Turns == Turns - 1)
				{
					// Each round of turns starts a step lower, until below its end.
					SpreadAngle = From - (Parameters.Float(Parameter::SpreadSweep) * static_cast<float>(SpreadShots))
						/ static_cast<float>(Turns);
					if (SpreadAngle < To)
					{
						Sequence.SetStep(1, 3);
					}
				}
				else
				{
					SpreadAngle = TurnBy + SpreadAngle;
				}
			}
			return;
		}
		if (Step == 3)
		{
			if (AnimationEnded())
			{
				EndAction(0);
			}
			return;
		}
		if (Step == 0)
		{
			if (Sequence.OnEntry(1, true))
			{
				GatherPose(GatherGround);
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(1, Grounded() ? 1 : 2);
			}
		}
	}

	void FMercedes::EarthRoar()
	{
		const uint16 Step = Sequence.Steps()[1];
		if (Step == 1)
		{
			// Its charge loosed down along the floor below her crossbow.
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(0xA5);
				PoseBody();
				AimSkill(45.0f);
				if (const std::optional<std::array<float, 2>> Point = BoxCorner(CrossbowBox, CrossbowCorner))
				{
					constexpr float FloorStep = 320.0f;
					LaunchGroundShot(MercedesShot::EarthRoar, *Point, SkillWay(), 0, 1.0f, 100000.0f, FloorStep);
				}
			}
			FinishSkill();
			if (AnimationEnded())
			{
				EndAction(0);
			}
			return;
		}
		if (Step == 0)
		{
			if (Sequence.OnEntry(1, true))
			{
				GatherPose(GatherGround);
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(1, static_cast<uint16>(Step + 1));
			}
		}
	}

	void FMercedes::BurstRain()
	{
		const uint16 Step = Sequence.Steps()[1];
		if (Step == 1)
		{
			// Its sprinkler loosed ahead and up.
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(0xA4);
				PoseBody();
				AimSkill(static_cast<float>(static_cast<int32>(Parameters.Float(Parameter::SprinklerDegrees))));
				if (const std::optional<std::array<float, 2>> Point = BoxCorner(CrossbowBox, CrossbowCorner))
				{
					LaunchShot(MercedesShot::Sprinkler, *Point, SkillWay());
				}
			}
			FinishSkill();
			if (AnimationEnded())
			{
				EndAction(0);
			}
			return;
		}
		if (Step == 0)
		{
			if (Sequence.OnEntry(1, true))
			{
				GatherPose(GatherGround);
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(1, static_cast<uint16>(Step + 1));
			}
		}
	}
}
