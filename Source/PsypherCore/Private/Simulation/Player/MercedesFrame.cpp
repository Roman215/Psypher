#include "Simulation/Player/Mercedes.h"

#include "Simulation/Effects/StageEffects.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/MercedesParameters.h"
#include "Simulation/Player/PlayerFlags.h"
#include "Simulation/Player/PlayerMotion.h"
#include "Simulation/Shots/RefinedShot.h"

#include <algorithm>
#include <cmath>

namespace Psypher
{
	using namespace PlayerFlags;
	using namespace PlayerMotion;
	namespace Parameter = MercedesParameter;

	namespace
	{
		/** Her shot's charge glows (an effect of her own body) once it is charged again. */
		constexpr int32 ShotGlow = 0xD2;
		/** The common effects' powder of her flight: four looks in turn. */
		constexpr int32 FirstPowder = 0x26E;
		/** The actions in which her shot's charge comes back. */
		bool ChargesShot(uint16 Number)
		{
			return (Number < 20 && ((0xF5B80u >> Number) & 1u) != 0) || Number == 107 || Number == 109;
		}
		/** 65,536ths of a turn of an angle in degrees, as her aim keeps it. */
		int16 AimUnits(float Degrees)
		{
			return static_cast<int16>(static_cast<int32>(Degrees * 182.04445f));
		}
	}

	void FMercedes::RaiseThrustGlow(int32 Level)
	{
		constexpr int32 FirstGlow = 0xD3, FullGlow = 0xD4;
		if (!CanAct() || Level < 0 || 1 < Level)
		{
			return;
		}
		if (const std::shared_ptr<FStageEffect> Old = ChargeGlow.lock())
		{
			Old->End();
		}
		ChargeGlow.reset();
		if (FStageEffect* Glow = RaiseOwnEffect(Level == 0 ? FirstGlow : FullGlow))
		{
			ChargeGlow = Glow->weak_from_this();
		}
	}

	bool FMercedes::CanShoot() const
	{
		// Flying a stage flown through, not facing back, nor while a screen of the stage's is up.
		if (OnShootingStage() && (FacingX < 0.0f || (Objects != nullptr && Objects->OpenScreen() != -1)))
		{
			return false;
		}
		// A bolt's POW, which the original asks even under Unlimited Ammo (the port's fix lets the blessing shoot at any).
		const bool bUnlimited = HasEffect(EffectKind::UnlimitedAmmo);
		const bool bAnyPower = bUnlimited && Settings().Balance.UnlimitedAmmo == EUnlimitedAmmo::AnyPower;
		if (!bAnyPower && Gauge.Power < Parameters.Float(Parameter::RapidCost))
		{
			return false;
		}
		return OnShootingStage() || bUnlimited || Parameters.Float(Parameter::EndlessBolts) != 0.0f || 0 < Bolts;
	}

	uint32 FMercedes::ReadBoltKind(bool bCharged) const
	{
		const FLogicalInputs& Inputs = *Current->Inputs;
		uint32 Kind = 0;
		if (Flying())
		{
			Kind |= BoltKind::Flying;
		}
		else if (!Grounded())
		{
			Kind |= BoltKind::Air;
		}
		else if (Action() == PlayerAction::Crouch)
		{
			Kind |= BoltKind::Crouched;
		}
		// Up or down held turns it (not on a stage flown through).
		if (!OnShootingStage())
		{
			if (Inputs.Held(ELogicalInput::Up))
			{
				Kind |= BoltKind::Up;
			}
			else if (Inputs.Held(ELogicalInput::Down))
			{
				Kind |= BoltKind::Down;
			}
		}
		// A charged bolt asked for.
		if (bCharged)
		{
			Kind = (Kind & ~(BoltKind::Up | BoltKind::Air)) | BoltKind::Charged;
		}
		return Kind;
	}

	void FMercedes::SpendPower(float Cost)
	{
		if (OnShootingStage() || HasEffect(0x30) || Gauge.Power < Cost)
		{
			return;
		}
		Gauge.Power = std::clamp(Gauge.Power - Cost, 0.0f, Gauge.MaxPower);
	}

	void FMercedes::Refill(bool bPowerBolt)
	{
		// Her magazine and her POW full, as her flash shows.
		Flash(60, {0x00, 0xFF, 0x60, 0x80});
		Bolts = Magazine;
		Gauge.Power = std::max(0.0f, Gauge.MaxPower);
		if (bPowerBolt)
		{
			FlightFlags |= Flight::PowerBolt;
		}
	}

	void FMercedes::ResetShotCharge()
	{
		ShotCharge = Parameters.Int(Parameter::ShotChargeTime);
		FlightFlags &= ~Flight::PowerBolt;
	}

	std::vector<FRefinedObject*> FMercedes::HomingQuarry() const
	{
		std::vector<FRefinedObject*> Found;
		if (Objects == nullptr)
		{
			return Found;
		}
		FActorQuery Query;
		Query.Source = this;
		Query.Facing = EQueryFacing::Either;
		Query.Admits = FActorQuery::Airborne | FActorQuery::Down | FActorQuery::OffView | FActorQuery::Status5
			| FActorQuery::Attached | FActorQuery::Status3;
		Objects->Query(Query, &Found);
		return Found;
	}

	void FMercedes::ClassFirstPass()
	{
		FlightFlags &= 0xFFFF0000u;
		const int32 Lock = FlightLock--;
		if (Lock < 1 || Grounded())
		{
			FlightLock = 0;
		}
		if (0 < RapidGrace)
		{
			--RapidGrace;
		}
		FrameAction = Action();
		// A frog, frozen solid, stunned or bound, she cannot fly.
		if (bFrogForm || 1 < FreezeLevel() || HasEffect(EffectKind::Stun) || HasEffect(EffectKind::Bound))
		{
			FlightFlags &= ~Flight::Flying;
		}
		// Her flight ends once she has stood on the ground long enough, as jump is pressed, or for a find to hold up
		// (never on a stage flown through).
		const uint16 Number = Action();
		if (Flying() && !OnShootingStage() && static_cast<uint16>(Number - 123) > 2 && Number != PlayerAction::Fall && HitPoints != 0
			&& ((Grounded() && LandingWait == 0) || Pending.Inputs->Pressed(ELogicalInput::Jump)
				|| HoldsUpReward()))
		{
			FlightFlags &= ~Flight::Flying;
			ObjectFlags[0] &= ~Object::OwnMotion;
			Commands[CommandSlot::Jump].State |= Command::Held;
			Pending.Inputs->Suppress(ELogicalInput::Jump);
			if (Number != PlayerAction::Guard)
			{
				Request(PlayerAction::Fall);
			}
		}
		// The dash's powder ends once she meets a wall, turns, or moves against its drift.
		if (const std::shared_ptr<FStageEffect> Powder = DashPowder.lock())
		{
			const uint32 Contacts = Body.Motion.ContactFlags;
			if ((Contacts & (Contact::WallLeft | Contact::WallRight)) != 0 || Powder->Direction[0] * FacingX < 0.0f
				|| Powder->Speed[0] * VelocityX < 0.0f || Powder->Speed[1] * Body.Ground.VerticalVelocity < 0.0f)
			{
				EndDashPowder(30);
			}
		}
	}

	void FMercedes::BeforeAction()
	{
		// On Easy, standing (walking, reloading) long enough fills her again.
		const uint16 Number = Action();
		if (Settings().Difficulty == EDifficulty::Easy
			&& (static_cast<uint16>(Number - PlayerAction::Idle) < 2 || Number == MercedesAction::Reload)
			&& 0 < ReloadWait && --ReloadWait == 0)
		{
			Refill(true);
		}
		// Her shot charges again; charged, its glow rises at her crossbow and her next bolt is a power bolt.
		if (ChargesShot(Number))
		{
			if (0 < ShotCharge)
			{
				--ShotCharge;
			}
			if (ShotCharge == 0 && !ShotCharged())
			{
				if (CanAct() && Objects != nullptr)
				{
					if (const std::shared_ptr<FStageEffect> Old = ChargeGlow.lock())
					{
						Old->End();
					}
					ChargeGlow = RaiseOwnEffect(ShotGlow)->weak_from_this();
				}
				FlightFlags |= Flight::PowerBolt;
			}
		}
		if (Grounded() && 0 < LandingWait)
		{
			--LandingWait;
		}
		if (Flying())
		{
			ObjectFlags[0] |= Object::Floating | Object::Rising;
			Commands[CommandSlot::Dash].State |= Command::Unlimited;
			// Each second of flight spends its share of her POW (none in her data; nothing on a stage flown through).
			if (Objects != nullptr && !OnShootingStage() && Objects->FrameCount() % 60 == 0)
			{
				const float Left = Parameters.Float(Parameter::FlightCost) * -0.01f * Gauge.MaxPower + Gauge.Power;
				Gauge.Power = 0.0f <= Left ? std::min(Gauge.MaxPower, Left) : 0.0f;
			}
			if (!Grounded())
			{
				LandingWait = Parameters.Int(Parameter::LandingWait);
			}
		}
		else
		{
			Commands[CommandSlot::Dash].State &= ~Command::Unlimited;
		}
		// A shot holds the POW gauge's recovery a moment.
		if (0 < RecoveryHold)
		{
			bGaugeRecoveryHeld = true;
			--RecoveryHold;
		}
		if (const std::shared_ptr<FStageEffect> Glow = ChargeGlow.lock())
		{
			if (const std::optional<std::array<float, 2>> Point = BoxCorner(CrossbowBox, CrossbowCorner))
			{
				Glow->Place = *Point;
			}
		}
	}

	bool FMercedes::StepAction()
	{
		const FLogicalInputs& Inputs = *Current->Inputs;
		using enum ELogicalInput;
		// Her aim turns toward the stick's way, a step a frame, within its reach.
		const bool bAir = !Grounded();
		const int16 UpMost = AimUnits(Parameters.Float(bAir ? Parameter::AirAimUp : Parameter::AimUp));
		const int16 DownMost = AimUnits(Parameters.Float(bAir ? Parameter::AirAimDown : Parameter::AimDown));
		if (bAir)
		{
			AimTarget = AimUnits(Parameters.Float(Parameter::AirAimAhead));
			if (Inputs.Held(Up))
			{
				AimTarget = UpMost;
			}
			if (Inputs.Held(Down))
			{
				AimTarget = DownMost;
			}
		}
		else
		{
			AimTarget = AimUnits(Parameters.Float(Parameter::AimAhead));
			const bool bAcross = Inputs.Held(Left) || Inputs.Held(Right);
			if (Inputs.Held(Up))
			{
				AimTarget = bAcross ? static_cast<int16>(UpMost / 2) : UpMost;
			}
			else if (Inputs.Held(Down))
			{
				AimTarget = bAcross ? static_cast<int16>(DownMost / 2) : DownMost;
			}
		}
		if (Aim != AimTarget)
		{
			const int32 Way = AimTarget < Aim ? -1 : 1;
			int16 Next = static_cast<int16>(AimUnits(Parameters.Float(Parameter::AimStep)) * Way + Aim);
			Next = std::max(Next, UpMost);
			Aim = std::min(Next, DownMost);
		}
		// Flying a stage flown through, she aims straight ahead.
		if (OnShootingStage())
		{
			Aim = AimTarget = 0;
		}
		// In the air, R1 held frees her flight's speeds.
		if (bAir)
		{
			FlightFlags = Inputs.HeldTicks(Dash) == 0 ? FlightFlags & ~Flight::Free : FlightFlags | Flight::Free;
		}
		// Rapid fire (square's tap held ten frames into her ground shot) holds her aim and facing.
		if (CanShoot() && Action() == PlayerAction::GroundAttack && 9 < Inputs.HeldTicks(Tap))
		{
			FlightFlags |= Flight::RapidAim;
			HeldFacing = FacingX;
		}
		else
		{
			FlightFlags &= ~Flight::RapidAim;
		}
		// Her idle and her walk are her own (a hover and a flight while she flies).
		bool bRan = true;
		switch (Action())
		{
		case PlayerAction::Idle:
			IdleAction();
			break;
		case PlayerAction::Walk:
			if (WalkStep())
			{
				EndAction(0);
			}
			break;
		default:
			bRan = RunAction(Action());
			break;
		}
		// In flight her powder drifts off her, more often as she flies faster.
		const int32 Wait = PowderWait--;
		if (Wait < 1 && Flying())
		{
			PowderWait = 0;
			if (10000u < static_cast<uint32>(PowderFrames))
			{
				PowderFrames = 0;
			}
			++PowderFrames;
			const int32 Timing = Parameters.Int(Parameter::PowderTiming);
			// The scroll of a stage flown through counts as her speed too.
			float Speed = std::sqrt(VelocityX * VelocityX + Body.Ground.VerticalVelocity * Body.Ground.VerticalVelocity);
			if (Objects != nullptr && Objects->Flown())
			{
				Speed = Speed + Objects->Camera().Sequence.ScrollSpeed;
			}
			const float Share = 0.0f <= Speed * 0.125f ? std::min(1.0f, Speed * 0.125f) : 0.0f;
			const int32 Every = Timing - static_cast<int32>(Parameters.Float(Parameter::PowderQuickening) * Share);
			if (Every != 0 && PowderFrames % Every == 0 && Objects != nullptr && Objects->EffectAnimations() != nullptr)
			{
				int32 Look = PowderLook;
				if (3u < static_cast<uint32>(Look))
				{
					Look = 0;
				}
				PowderLook = Look + 1;
				FStageEffect& Powder = Objects->HitEffects().Make(StageEffectKind::Plain);
				Powder.SetAnimation(*Objects->EffectAnimations(), FirstPowder + Look % 4);
				Powder.Place = DamageCentre();
				Powder.Direction = {FacingX, 0.0f};
				Powder.Layer = 2;
			}
		}
		// Her boost pushes her and slows.
		Body.Motion.Position[0] += Boost[0];
		Body.Motion.Position[1] += Boost[1];
		const float Kept = Parameters.Float(Parameter::BoostKept);
		Boost[0] *= Kept;
		Boost[1] *= Kept;
		if (Flying())
		{
			ObjectFlags[0] |= Object::OwnMotion | Object::NoPush;
		}
		// On a stage flown through she neither falls nor rides through its floors; felled, the camera's walls let her
		// go and no surface rises under her, nor sounds while she lies.
		if (OnShootingStage())
		{
			ObjectFlags[0] |= Object::Rising | Object::NearFallStart;
			if (HitPoints == 0)
			{
				ObjectFlags[1] |= Object1::PassesViewWalls | Object1::AirAttacking;
				if (Grounded())
				{
					ObjectFlags[1] |= Object1::BodySilent;
				}
			}
		}
		return bRan;
	}

	void FMercedes::IdleAction()
	{
		// Flying a stage flown through, she flies on at once.
		if (OnShootingStage())
		{
			Request(PlayerAction::Walk);
			return;
		}
		if (!Flying())
		{
			PlayerIdleAction();
			// Standing a moment, with her POW (or her magazine) short, she reloads.
			if (bFrogForm || Action() != PlayerAction::Idle || Sequence.Ages()[1] < 2 || Current->Inputs->Held(ELogicalInput::Up))
			{
				return;
			}
			if (Gauge.MaxPower <= Gauge.Power && Bolts == Magazine)
			{
				return;
			}
			ReloadWait = 84;
			Request(MercedesAction::Reload);
			return;
		}
		// Her hover: slowing, held within its top speed, sinking by its gravity.
		VelocityX = Keep(VelocityX, Parameters.Float(Parameter::HoverSlowingAcross));
		Body.Ground.VerticalVelocity = Keep(Body.Ground.VerticalVelocity, Parameters.Float(Parameter::HoverSlowingDown));
		LimitSpeed(Parameters.Float(Parameter::HoverTop));
		ObjectFlags[0] |= Object::OwnMotion;
		Gravity = Parameters.Float(Parameter::HoverGravity);
		ChangeAnimation(10000);
		AskCommands(true, 0xFFFFFFFFu, 0);
	}
}
