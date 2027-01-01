#include "Simulation/Player/Mercedes.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Math/TableSine.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/MercedesParameters.h"
#include "Simulation/Player/PlayerFlags.h"
#include "Simulation/Player/PlayerMotion.h"
#include "Text/GameTables.h"

#include <algorithm>
#include <cmath>

namespace Psypher
{
	using namespace PlayerFlags;
	using namespace PlayerMotion;
	namespace Parameter = MercedesParameter;

	namespace
	{
		/** The auras that slow her rapid fire, make every bolt a power bolt, and quicken her steps as she shoots. */
		constexpr int32 RapidAura = 0x2C, PowerAura = 0x2B, FasterAura = 0x2D;
		/** The ability that quickens her steps as she shoots. */
		constexpr int32 FlightSkill = 0x8E;
		/** Her recoil: a bolt's, a power bolt's. */
		constexpr std::size_t Recoil = 926, PowerRecoil = 927;
		/** Her shot's pose for each kind of bolt (BoltKind's bits), -1 for none. */
		int32 ShotPose(uint32 Kind)
		{
			switch (Kind)
			{
			case 0x00: return 0x98;
			case 0x01: return 0x99;
			case 0x02: return 0x9A;
			case 0x04: return 0x9F;
			case 0x05: return 0xA0;
			case 0x06: return 0xA1;
			case 0x08: return 0xA3;
			case 0x09: return 0xA4;
			case 0x0A: return 0xA5;
			case 0x10: return 0x9C;
			case 0x11: return 0x9D;
			case 0x12: return 0x9C;
			case 0x20: return 0x9B;
			case 0x24: return 0xA2;
			case 0x28: return 0xA6;
			case 0x30: return 0x9E;
			default: return -1;
			}
		}
		/** The crawler's way: 45 degrees down from ahead. */
		constexpr float CrawlerDegrees = 45.0f;
	}

	void FMercedes::GroundShot()
	{
		const FLogicalInputs& Inputs = *Current->Inputs;
		// Shooting, she steps along the held way (her aura's recoil with it), within her shot's reach of it, or her
		// walk's top speed against it.
		const float Way = HeldDirection(0.0f);
		const bool bAura = HasEffect(FasterAura);
		const float AuraRecoil = bAura ? Parameters.Float(Parameter::AuraRecoil) : 0.0f;
		const auto Quickening = [&]
		{
			float Share = 0.0f;
			if (bAura)
			{
				Share = Parameters.Float(Parameter::AuraQuickening) + 0.0f;
			}
			if (const FSkillRecord* Record = AbilityRecord(FlightSkill))
			{
				Share = Share + static_cast<float>(Record->Values[0]) * 0.01f;
			}
			return Share;
		};
		const float Acceleration = Parameters.Float(Parameter::WalkAcceleration);
		VelocityX = Way * AuraRecoil + Acceleration * Way * (Quickening() + SpeedScale) + VelocityX;
		float Limit = 0.0f;
		if (0.0f <= Way * VelocityX)
		{
			Limit = Parameters.Float(Parameter::RecoilTop) * (Quickening() + SpeedScale) + AuraRecoil;
		}
		else
		{
			Limit = Parameters.Float(Parameter::WalkTop) * (Quickening() + SpeedScale);
		}
		if (Limit < std::fabs(VelocityX))
		{
			VelocityX = VelocityX < 0.0f ? -Limit : Limit;
		}
		if (!Sequence.OnEntry(0, true))
		{
			// Another tap within the rapid fire's reach chains the next bolt (its window shut until that has passed).
			uint32 Frames = static_cast<uint32>(Parameters.Float(Parameter::RapidFrames));
			if (HasEffect(RapidAura))
			{
				Frames -= static_cast<uint32>(Parameters.Float(Parameter::RapidAuraFrames));
			}
			if (HasEffect(PowerAura))
			{
				Frames += static_cast<uint32>(Parameters.Float(Parameter::PowerAuraFrames));
			}
			if (AskCommands(true, 1u, Frames < Sequence.Ages()[0] ? 0 : 2))
			{
				return;
			}
		}
		else
		{
			// As it begins: her facing the held way, unless square's tap came too soon after the last (or she flies a
			// stage flown through).
			Commands[CommandSlot::GroundAttack].State &= ~Command::Triggered;
			Sequence.StopRepeating = true;
			const float Facing = HeldDirection(FacingX);
			const FLogicalInput& Tapped = Inputs[ELogicalInput::Tap];
			const int32 Released = FrameAction == Action() ? Tapped.LastReleasedTicks : Tapped.ReleasedTicks;
			if (5 < Released && !OnShootingStage())
			{
				HeldFacing = Facing;
				FacingX = Facing;
			}
		}
		if (ShotStep())
		{
			EndAction(0);
		}
	}

	void FMercedes::AirShot()
	{
		const FLogicalInputs& Inputs = *Current->Inputs;
		ObjectFlags[0] |= Object::OwnMotion;
		if (Flying())
		{
			Gravity = 0.02f;
		}
		// She drifts as she shoots: slowing more while she is steered (on a stage flown through, as she flies it).
		const bool bPushed = FlightPush(0);
		float SlowAcross = bPushed ? Parameters.Float(Parameter::ShotSlowingAcross) : 0.97f;
		float SlowDown = bPushed ? Parameters.Float(Parameter::ShotSlowingDown) : 0.97f;
		if (OnShootingStage())
		{
			SlowAcross = SlowDown = 0.8f;
		}
		VelocityX = Keep(VelocityX, SlowAcross);
		Body.Ground.VerticalVelocity = Keep(Body.Ground.VerticalVelocity, SlowDown);
		if (!Sequence.OnEntry(0, true))
		{
			uint32 Frames = static_cast<uint32>(Parameters.Float(Parameter::RapidFrames));
			if (HasEffect(RapidAura))
			{
				Frames -= static_cast<uint32>(Parameters.Float(Parameter::RapidAuraFrames));
			}
			if (HasEffect(PowerAura))
			{
				Frames += static_cast<uint32>(Parameters.Float(Parameter::PowerAuraFrames));
			}
			// Past the rapid fire's frames a tap is taken at once (and its step goes on); within them only in its
			// window.
			if (Frames < Sequence.Ages()[0])
			{
				AskCommands(true, 2u, 0);
			}
			else if (AskCommands(true, 2u, 2))
			{
				return;
			}
		}
		else
		{
			Commands[CommandSlot::AirAttack].State &= ~Command::Triggered;
			Sequence.StopRepeating = true;
			const float Facing = HeldDirection(FacingX);
			const FLogicalInput& Tapped = Inputs[ELogicalInput::Tap];
			const int32 Released = FrameAction == Action() ? Tapped.LastReleasedTicks : Tapped.ReleasedTicks;
			if (5 < Released && !OnShootingStage())
			{
				HeldFacing = Facing;
				FacingX = Facing;
			}
		}
		if (ShotStep())
		{
			EndAction(0);
		}
	}

	bool FMercedes::ShotStep()
	{
		switch (Sequence.Steps()[1])
		{
		case 1:
			// Its follow-through: a jump or a dash at once; the guard, the dash and the walk in its window. Flying a stage
			// flown through, the dash at once, and the dash and the walk in its window.
			if (OnShootingStage())
			{
				if (!AskCommands(true, 0x08000000u, 0))
				{
					AskCommands(true, 0x48000000u, 2);
				}
			}
			else if (!AskCommands(true, 0x0C000000u, 0))
			{
				AskCommands(true, 0x58000000u, 2);
			}
			if (AnimationEnded())
			{
				return true;
			}
			break;
		case 0:
			// A frame in, the bolt is loosed from where her pose holds her crossbow.
			if (Sequence.Ages()[1] != 0)
			{
				PoseBody();
				LooseBolt();
				Sequence.SetStep(1, 1);
			}
			break;
		default:
			break;
		}
		return false;
	}

	void FMercedes::LooseBolt()
	{
		if (!CanShoot())
		{
			Refuse(PowerMark, LacksPower);
			return;
		}
		// A stage flown through makes her bolts endless, her rapid fire unlimited.
		const bool bEndless = OnShootingStage() || HasEffect(EffectKind::UnlimitedAmmo)
			|| Parameters.Float(Parameter::EndlessBolts) != 0.0f;
		const bool bUnlimited = OnShootingStage() || Parameters.Float(Parameter::NoMagazineLimit) != 0.0f;
		const bool bCharged = (NextBolt & BoltKind::Charged) != 0;
		if (!bEndless)
		{
			Bolts -= bCharged ? 5 : 1;
		}
		if (!(bEndless && bUnlimited))
		{
			RapidCount = bCharged ? Magazine : RapidCount + 1;
		}
		Bolts = std::max(0, Bolts);
		SetAnimation(ShotPose(NextBolt));
		std::optional<std::array<float, 2>> Point = BoxCorner(CrossbowBox, CrossbowCorner);
		if (!Point)
		{
			return;
		}
		// A power bolt under the power aura, a charged bolt, or the first after a refill.
		bool bPower = HasEffect(PowerAura) || bCharged;
		if ((FlightFlags & Flight::PowerBolt) != 0)
		{
			bPower = true;
			FlightFlags &= ~Flight::PowerBolt;
		}
		ShotCharge = Parameters.Int(Parameter::ShotChargeTime);
		const float SpreadDegrees = Parameters.Float(Parameter::SpreadDegrees);
		int32 Spreading = 0;
		if (!bPower)
		{
			// Spread at random: dropped a little, and turned to one side and the other in turn.
			(*Point)[1] += 10.0f;
			(*Point)[1] += Combat::RandomBetween(Random, Parameters.Float(Parameter::SpreadLeast),
				Parameters.Float(Parameter::SpreadMost));
			Spreading = Combat::RandomInt(Random, 0, static_cast<int32>((SpreadDegrees + 0.0f) * 0.5f));
			if (0.0f <= Spread)
			{
				Spreading = -Spreading;
			}
		}
		SpendPower(Parameters.Float(Parameter::RapidCost));
		Spread = static_cast<float>(Spreading);
		const uint16 Angle = static_cast<uint16>(static_cast<int16>(static_cast<int32>(Spread * 182.04445f)) + Aim);
		const std::span<const float> Quarter = GameQuarterSine();
		const std::array<float, 2> Way{
			Simulation::TableSine(Quarter, static_cast<uint16>(Angle + 0x4000)) * FacingX,
			Simulation::TableSine(Quarter, Angle)};
		if (!bPower)
		{
			if (FRefinedShot* Shot = LaunchShot(MercedesShot::Bolt, *Point, Way))
			{
				if (HasEffect(EffectKind::Small))
				{
					Shot->KeepAloft();
				}
			}
		}
		else
		{
			// A power bolt jolts the view across, from a little lower unless she is small.
			if (Objects != nullptr)
			{
				Objects->Camera().Sequence.Shake.QueuePreset(ECameraShakeAxis::Horizontal, 1);
			}
			std::array<float, 2> From = *Point;
			if (!HasEffect(EffectKind::Small))
			{
				From[1] += DrawScale[1] * 20.0f;
			}
			LaunchShot(MercedesShot::PowerBolt, From, Way);
		}
		// Her spirits and pods answer it.
		HelpersLoose(Way);
		// Her recoil pushes her back along the bolt.
		const float Length = std::sqrt(Way[1] * Way[1] + Way[0] * Way[0]);
		std::array<float, 2> Back{};
		if (1.1920929e-07f <= Length)
		{
			const float Inverse = 1.0f / Length;
			Back = {Inverse * -Way[0], Inverse * -Way[1]};
		}
		const float Push = Parameters.Float(bPower ? PowerRecoil : Recoil);
		VelocityX = VelocityX + Push * Back[0];
		Body.Ground.VerticalVelocity = Body.Ground.VerticalVelocity + Push * Back[1];
		if (bPower || bCharged)
		{
			if (Objects != nullptr)
			{
				Objects->Camera().Sequence.Shake.QueuePreset(ECameraShakeAxis::Horizontal, 0);
			}
		}
	}

	void FMercedes::ChargedShot()
	{
		switch (Sequence.Steps()[1])
		{
		case 0:
			Sequence.SetStep(1, ThrustLevel == 1 ? 2 : 1);
			return;
		case 1:
			// Its first level: a crawler loosed down along the floor.
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(0x9C);
				PoseBody();
				CrawlerWay = {1.0f, 0.0f};
				Simulation::TurnPoint(GameQuarterSine(), CrawlerDegrees * 0.017453292f, CrawlerWay[0], CrawlerWay[1]);
				if (const std::optional<std::array<float, 2>> Point = BoxCorner(CrossbowBox, CrossbowCorner))
				{
					SpendPower(Parameters.Float(Parameter::CrawlerCost));
					const std::array<float, 2> Way{CrawlerWay[0] * FacingX, CrawlerWay[1]};
					if (FRefinedShot* Shot = LaunchShot(MercedesShot::Crawler, *Point, Way))
					{
						const float Scale = Parameters.Float(Parameter::CrawlerScale);
						Shot->Rescale({Scale * DrawScale[0], Scale * DrawScale[1]});
					}
				}
			}
			else if (AskCommands(true, 0x0A00000Cu, 2))
			{
				Sequence.StopRepeating = true;
				return;
			}
			break;
		case 2:
		{
			// Its second level: four homing bolts fanned up from her crossbow, each at one of the enemies about her.
			ChargeTicks = 0;
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(0x9E);
			}
			if (Sequence.Ages()[1] != 5)
			{
				if (AskCommands(true, 0x0A00000Cu, 2))
				{
					Sequence.StopRepeating = true;
					return;
				}
				break;
			}
			SpendPower(Parameters.Float(Parameter::CrawlerCost));
			// The enemies about her, kept in the same list as her hunter shot's.
			QuarryCount = 0;
			Quarry = HomingQuarry();
			float Degrees = Parameters.Float(Parameter::ChargedAngle);
			const float Step = Parameters.Float(Parameter::ChargedStep);
			const int32 Count = static_cast<int32>(Parameters.Float(Parameter::ChargedCount));
			for (int32 Index = 0; Index < Count; ++Index, Degrees += Step)
			{
				const std::optional<std::array<float, 2>> Point = BoxCorner(CrossbowBox, CrossbowCorner);
				if (!Point)
				{
					continue;
				}
				const uint16 Angle = Simulation::TableAngle(Degrees * 0.017453292f);
				const std::span<const float> Quarter = GameQuarterSine();
				const std::array<float, 2> Way{
					Simulation::TableSine(Quarter, static_cast<uint16>(Angle + 0x4000)) * FacingX,
					Simulation::TableSine(Quarter, Angle)};
				NextQuarry = Quarry.empty() ? nullptr : Quarry[static_cast<std::size_t>(Index) % Quarry.size()];
				if (FRefinedShot* Shot = LaunchShot(MercedesShot::ChargedBolt, *Point, Way))
				{
					const float Scale = Parameters.Float(Parameter::ChargedScale);
					Shot->Rescale({Scale * DrawScale[0], Scale * DrawScale[1]});
				}
				NextQuarry = nullptr;
			}
			break;
		}
		default:
			return;
		}
		if (AnimationEnded())
		{
			EndAction(1);
		}
	}

	void FMercedes::ShotEnded(FRefinedShot& Shot, bool bLanded)
	{
		if (!bLanded)
		{
			FRefinedPlayer::ShotEnded(Shot, bLanded);
			return;
		}
		const auto Jolt = [this]
		{
			if (Objects != nullptr)
			{
				Objects->Camera().Sequence.Shake.QueuePreset(ECameraShakeAxis::Vertical, 1);
			}
		};
		const std::array<float, 2> Ahead{FacingX, 0.0f};
		const float Scale = Parameters.Float(Parameter::BurstScale);
		switch (Shot.Kind())
		{
		case MercedesShot::ChargedBolt:
			// A charged bolt bursts where it lands, at her scale; a mortar at its own.
			if (FRefinedShot* Burst = LaunchShot(MercedesShot::ChargedBurst, Shot.Body.Motion.Position, Ahead))
			{
				Jolt();
				Burst->Rescale({Scale * DrawScale[0], Scale * DrawScale[1]});
			}
			return;
		case MercedesShot::Mortar:
			if (FRefinedShot* Burst = LaunchShot(MercedesShot::MortarBurst, Shot.Body.Motion.Position, Ahead))
			{
				Jolt();
				Burst->Rescale({Scale, Scale});
			}
			return;
		case MercedesShot::EarthRoar:
		{
			// Its shockwaves along the ground from where she stands, each way, each a step further and later.
			Jolt();
			const int32 Count = static_cast<int32>(Parameters.Float(Parameter::ShockwaveCount));
			const int32 Delay = Parameters.Int(Parameter::ShockwaveDelay);
			const int32 Interval = Parameters.Int(Parameter::ShockwaveInterval);
			const float Step = Parameters.Float(Parameter::ShockwaveStep);
			constexpr float FloorStep = 320.0f, Scale0 = 0.75f, Growth = 0.1f;
			const std::array<float, 2> From = Body.Motion.Position;
			LaunchGroundRow(MercedesShot::Shockwave, From, Step, FloorStep, Scale0, Growth, Count, Delay, Interval, 1);
			LaunchGroundRow(MercedesShot::Shockwave, From, -Step, FloorStep, Scale0, Growth, Count, Delay, Interval, 1);
			return;
		}
		case MercedesShot::Shockwave:
			Jolt();
			return;
		default:
			return;
		}
	}

	void FMercedes::TakePhozon(FPhozon& Phozon)
	{
		constexpr int32 PhozonReload = 0x41;
		if (const FSkillRecord* Record = AbilityRecord(PhozonReload))
		{
			const int32 Share = 0 < Record->Values[0] ? Record->Values[0] : 1;
			Bolts = std::clamp(Bolts + Share, 0, Magazine);
		}
		FRefinedPlayer::TakePhozon(Phozon);
	}

	void FMercedes::ReloadAction()
	{
		// Her reload: its pose, quickened by her ability; once played, her magazine and her POW are full.
		if (Sequence.OnEntry(0, true))
		{
			SetAnimation(0x0C);
		}
		if (Sequence.Steps()[1] == 0)
		{
			uint32 Frames = 0x3D;
			AnimationRate = 1.3770492f;
			if (const FSkillRecord* Record = AbilityRecord(0x97))
			{
				const float Rate = (static_cast<float>(Record->Values[0]) * 0.01f + 1.0f) * 1.3770492f;
				Frames = 0x54;
				if (1.1920929e-07f <= std::fabs(Rate))
				{
					AnimationRate = Rate;
					Frames = static_cast<uint32>(84.0f / Rate);
				}
			}
			if (Frames <= Sequence.Ages()[1])
			{
				Refill(false);
				Sequence.SetStep(1, 1);
			}
		}
		// It ends as its pose does; any command cuts it short, and up held ends it.
		if (!AnimationEnded())
		{
			if (AskCommands(true, 0xFFFFFFFFu, 0) || Sector() != EInputSector::Up)
			{
				return;
			}
		}
		EndAction(0);
	}

	void FMercedes::AfterStrike(FHitRecord& Hit)
	{
		FRefinedPlayer::AfterStrike(Hit);
		// An attack so marked, striking critically anything but the stage's own things (chests and the like).
		constexpr uint32 GivesPoints = 0x400000;
		constexpr std::size_t CriticalPoints = 0x1BD;
		constexpr int32 StageThing = 5;
		if (Hit.Target == nullptr || Hit.Record == nullptr || (Hit.Flags & HitFlag::Critical) == 0
			|| (Hit.Record->Flags() & GivesPoints) == 0)
		{
			return;
		}
		const FCharacterCombat* Row = FindCharacterCombat(Hit.Target->ObjectType, Hit.Target->Variant);
		if (Row == nullptr || Row->Rank() != StageThing)
		{
			AddPhozonPoints(Parameters.Float(CriticalPoints));
		}
	}
}
