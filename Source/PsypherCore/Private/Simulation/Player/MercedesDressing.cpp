#include "Simulation/Player/Mercedes.h"

#include "Simulation/Effects/StageEffects.h"
#include "Simulation/Math/TableArctangent.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/MercedesParameters.h"

namespace Psypher
{
	namespace Parameter = MercedesParameter;

	namespace
	{
		/** Her crossbow's flashes: a bolt's, a power bolt's (and the round shots'), the flash shot's. */
		constexpr int32 BoltFlash = 0x248, PowerFlash = 0x249, FlashShotFlash = 0x27E;
		/** The common effects' bolt in flight and as it strikes or comes to rest. */
		constexpr int32 BoltFlight = 0x243, BoltEnd = 0x24A;

		/** A pose for its flight, and one for its strike's end and its landings. */
		void Poses(FShotLook& Look, int32 Flight, int32 End)
		{
			Look.Poses[3] = Flight;
			Look.Poses[4] = Look.Poses[6] = Look.Poses[7] = End;
		}
	}

	void FMercedes::DressShot(int32 Kind, FShotLook& Look)
	{
		// Every shot of hers starts her camera's look ahead (quicker) and holds her POW's recovery a moment.
		CameraTracking.LeadSpeed += 0.29999998f;
		CameraTracking.StartLead = true;
		RecoveryHold = Parameters.Int(Parameter::ShotRecoveryHold);
		// A skill's value grows a shot when it is learned: by a share, or as its frames.
		const auto Grown = [this, &Look](int32 Skill)
		{
			if (const FSkillRecord* Record = AbilityRecord(Skill))
			{
				const float Share = static_cast<float>(Record->Values[0]) * 0.01f + 1.0f;
				Look.Scale = std::array<float, 2>{Share * DrawScale[0], Share * DrawScale[1]};
			}
		};
		const auto Lasting = [this, &Look](int32 Skill)
		{
			if (const FSkillRecord* Record = AbilityRecord(Skill))
			{
				Look.Frames = Record->Values[0];
			}
		};
		switch (Kind)
		{
		case MercedesShot::Bolt:
		case MercedesShot::Crawler:
		case MercedesShot::SprinklerBolt:
		case MercedesShot::LunarsideBolt:
		case MercedesShot::SlipSlideBolt:
			Poses(Look, Kind == MercedesShot::Crawler ? 0x245 : BoltFlight, BoltEnd);
			return;
		case MercedesShot::Brionac:
			Look.Animations = &Animations;
			Look.Poses[3] = 0xE2;
			return;
		case MercedesShot::PowerBolt:
			Poses(Look, 0x246, 0x24B);
			return;
		case MercedesShot::ChargedBurst:
			Look.Poses[3] = 0x223;
			return;
		case MercedesShot::ChargedBolt:
			Poses(Look, 0x26C, 0x26D);
			Look.Homing.Turn = 5.0f;
			// Given an enemy, it homes on it: after its wait, steering for its frames, by its own turn.
			if (NextQuarry != nullptr)
			{
				Look.Homing.Target = NextQuarry;
				Look.Homing.Point = {};
				Look.Homing.Wait = Parameters.Int(Parameter::ChargedWait);
				Look.Homing.Steer = 120;
				Look.Homing.Turn = Parameters.Float(Parameter::ChargedTurn);
			}
			return;
		case MercedesShot::RoundShot:
		case MercedesShot::RoundShotSmaller:
		case MercedesShot::RoundShotSmallest:
		{
			Poses(Look, 0x247, 0x24B);
			const std::size_t Scale = Parameter::RoundScales[Kind - MercedesShot::RoundShot];
			Look.Scale = std::array<float, 2>{Parameters.Float(Scale), Parameters.Float(Scale + 1)};
			return;
		}
		case MercedesShot::EnergyShot:
		{
			// A larger blast once her skill has grown.
			const FSkillRecord* Record = AbilityRecord(MercedesSkill::EnergyShot);
			Look.Poses[3] = Record != nullptr && 0 < Record->Values[0] ? 0x26A : 0x268;
			Look.Scale = std::array<float, 2>{1.0f, 0.8f};
			return;
		}
		case MercedesShot::HunterShot:
		{
			Poses(Look, 0x253, 0x257);
			const FSkillRecord* Record = AbilityRecord(MercedesSkill::HunterShot);
			Look.Homing.Turn = Record != nullptr ? static_cast<float>(Record->Values[0]) : 5.0f;
			// Each bolt the next of the enemies about her (the first given the second).
			if (!Quarry.empty())
			{
				++QuarryCount;
				Look.Homing.Target = Quarry[static_cast<std::size_t>(QuarryCount) % Quarry.size()];
				Look.Homing.Point = {};
			}
			return;
		}
		case MercedesShot::SpreadShot:
			Poses(Look, 0x24C, 0x250);
			Look.Scale = std::array<float, 2>{0.7f, 0.7f};
			return;
		case MercedesShot::PhozonBurst:
			Look.Poses[3] = 0x208;
			Grown(MercedesSkill::PhozonBurst);
			return;
		case MercedesShot::FlashShot:
			Look.Poses[3] = 0x27F;
			Look.Poses[4] = 0x280;
			Look.Gravity = Parameters.Float(Parameter::FlashShotGravity);
			Look.Frames = Parameters.Int(Parameter::FlashShotFrames);
			Grown(MercedesSkill::FlashShot);
			return;
		case MercedesShot::Sprinkler:
			Poses(Look, BoltFlight, BoltEnd);
			Lasting(MercedesSkill::BurstRain);
			return;
		case MercedesShot::Mortar:
			Look.Poses[3] = BoltFlight;
			Look.Poses[4] = BoltEnd;
			return;
		case MercedesShot::MortarBurst:
			Look.Poses[3] = 1;
			return;
		case MercedesShot::Spirit:
			Look.Poses[3] = 0x28D;
			Lasting(MercedesSkill::SpiritCall);
			return;
		case MercedesShot::SpiritBolt:
			Poses(Look, BoltFlight, BoltEnd);
			Look.Scale = std::array<float, 2>{DrawScale[0] * 0.5f, DrawScale[1] * 0.5f};
			return;
		case MercedesShot::EarthRoar:
			Look.Poses[3] = 0x246;
			Look.Poses[4] = Look.Poses[7] = 0x24B;
			return;
		case MercedesShot::Shockwave:
			Look.Poses[3] = 0x2A;
			Look.bUndamped = true;
			return;
		case MercedesShot::BansheePod:
			Look.Poses[3] = 0x28E;
			return;
		case MercedesShot::PixiePod:
			Look.Poses[3] = 0x293;
			return;
		case MercedesShot::BounceShot:
			Look.Poses[3] = BoltFlight;
			Look.Bounce.Bounces = static_cast<int32>(Parameters.Float(Parameter::BounceShotBounces));
			Look.Gravity = 0.7f;
			return;
		case MercedesShot::MarchShot:
			Look.Homing.Turn = 5.0f;
			Look.Poses[3] = 0x26C;
			Look.Poses[4] = Look.Poses[7] = 0x26D;
			Look.bUndamped = true;
			return;
		default:
			return;
		}
	}

	void FMercedes::ShotLoosed(FRefinedShot& Shot)
	{
		switch (Shot.Kind())
		{
		case MercedesShot::Bolt:
		case MercedesShot::Crawler:
		case MercedesShot::Mortar:
		case MercedesShot::LunarsideBolt:
		case MercedesShot::SlipSlideBolt:
			RaiseMuzzleFlash(BoltFlash, Shot);
			return;
		case MercedesShot::PowerBolt:
			RaiseMuzzleFlash(PowerFlash, Shot);
			return;
		case MercedesShot::RoundShot:
		case MercedesShot::RoundShotSmaller:
		case MercedesShot::RoundShotSmallest:
		{
			// Each round shot flies at its own speed, its last body struck by the heavier attack.
			RaiseMuzzleFlash(PowerFlash, Shot);
			auto& Bolt = static_cast<FMercedesPowerBolt&>(Shot);
			constexpr int32 RoundShotLast = 0x349;
			Bolt.SetLastAttack(RoundShotLast);
			const float Speed = Parameters.Float(Parameter::RoundSpeeds[Shot.Kind() - MercedesShot::RoundShot]);
			Bolt.SetSpeeds(Speed, 0.0f, Speed);
			return;
		}
		case MercedesShot::FlashShot:
			RaiseMuzzleFlash(FlashShotFlash, Shot, true);
			return;
		default:
			return;
		}
	}

	FStageEffect* FMercedes::RaiseCrossbowFlash(int32 Animation)
	{
		if (Objects == nullptr || Objects->EffectAnimations() == nullptr)
		{
			return nullptr;
		}
		// Her crossbow's flash, attached to her at its point.
		FStageEffect& Flash = Objects->Effects().Make(StageEffectKind::Plain);
		Flash.SetAnimation(*Objects->EffectAnimations(), Animation);
		Flash.Layer = 4;
		Flash.Attach(*this, true, -1);
		if (const std::optional<std::array<float, 2>> Point = BoxCorner(CrossbowBox, CrossbowCorner))
		{
			Flash.Offset = {(*Point)[0] - Body.Motion.Position[0], (*Point)[1] - Body.Motion.Position[1]};
		}
		return &Flash;
	}

	void FMercedes::RaiseMuzzleFlash(int32 Animation, const FRefinedShot& Shot, bool bTurned)
	{
		FStageEffect* Flash = RaiseCrossbowFlash(Animation);
		// Turned along a shot that turns along its flight.
		if (Flash != nullptr && (Shot.TurnsAlongFlight() || bTurned))
		{
			const std::array<float, 2>& Way = Shot.Way();
			Flash->Turn = Simulation::VectorAngle({FacingX * Way[0], FacingX * Way[1]}, Shot.Facing(), 0.0f);
		}
	}

	FStageEffect* FMercedes::MakeSkillFlash()
	{
		if (Objects == nullptr || Objects->EffectAnimations() == nullptr)
		{
			return nullptr;
		}
		// Her crossbow skills flash in a pose of her own, the rest in the common effects' second flash.
		int32 Own = -1;
		switch (UsedSkill)
		{
		case MercedesSkill::EnergyShot: Own = 0xDB; break;
		case MercedesSkill::PhozonBurst:
		case MercedesSkill::SpreadShot: Own = 0xD5; break;
		case MercedesSkill::RoundShot:
		case MercedesSkill::FlashShot: Own = 0xD3; break;
		case MercedesSkill::HunterShot: Own = 0xD7; break;
		default: break;
		}
		constexpr int32 CommonFlash = 0x1A1;
		FStageEffect& Flash = Objects->HitEffects().Make(StageEffectKind::Plain);
		if (Own < 0)
		{
			Flash.SetAnimation(*Objects->EffectAnimations(), CommonFlash);
		}
		else
		{
			Flash.SetAnimation(Animations, Own);
		}
		Flash.Direction = {FacingX, 0.0f};
		constexpr uint32 FlashBox = 5;
		const std::array<float, 2> Point = BoxCorner(FlashBox, 0).value_or(std::array<float, 2>{});
		Flash.Place = {Point[0], Point[1] - 10.0f};
		return &Flash;
	}
}
