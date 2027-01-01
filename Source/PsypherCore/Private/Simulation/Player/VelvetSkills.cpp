#include "Simulation/Player/Velvet.h"

#include "Simulation/Combat/AttachedEffects.h"
#include "Simulation/Player/PlayerFlags.h"
#include "Simulation/Player/PlayerMotion.h"
#include "Simulation/Player/VelvetParameters.h"

#include <algorithm>
#include <cmath>

namespace Psypher
{
	using namespace PlayerFlags;
	using namespace PlayerMotion;
	namespace Parameter = VelvetParameter;

	namespace
	{
		constexpr float Epsilon = 1.1920929e-07f;
		/** The drill chain's attack by the strikes it has landed: none, one, two, three, four or more. */
		constexpr int32 DrillAttacks[] = {0x678, 0x673, 0x66E, 0x669, 0x664};
		/** The circle chain's strike. */
		constexpr int32 CircleAttack = 0x6A5;
	}

	bool FVelvet::RunCharacterSkill(int32 Skill, bool bEntered)
	{
		if (bEntered)
		{
			StartSkillFlash();
			bSkillInAir = !Grounded();
		}
		switch (Skill)
		{
		case VelvetSkill::ChainRaid: ChainRaid(); return true;
		case VelvetSkill::DrillChain: DrillChain(); return true;
		case VelvetSkill::CircleChain: CircleChain(); return true;
		case VelvetSkill::SwingWhip:
		case VelvetSkill::SwingSlam:
			// Her camera's sample snaps across through it.
			CameraTracking.SnapHorizontal = true;
			if (SwingWhip(Skill == VelvetSkill::SwingSlam))
			{
				ObjectFlags[0] &= ~(Object::Floating | Object::OwnMotion);
				EndAction(0);
			}
			return true;
		case VelvetSkill::DecoyTrap: ChargeDecoyTrap(); return true;
		case VelvetSkill::LassoChain: LassoChain(); return true;
		case VelvetSkill::HomingChain: HomingChains(); return true;
		case VelvetSkill::Fire: Fire(); return true;
		case VelvetSkill::Tornado: Tornado(); return true;
		case VelvetSkill::FirePillar: FirePillar(); return true;
		case VelvetSkill::FlameRoad: FlameRoad(); return true;
		case VelvetSkill::ChainShot: ChainShot(); return true;
		case VelvetSkill::Decoy: DecoyLeap(); return true;
		case VelvetSkill::Mark:
			if (Bless(2))
			{
				ObjectFlags[0] &= ~(Object::Floating | Object::OwnMotion);
				EndAction(0);
			}
			return true;
		case VelvetSkill::FinishingArt: FinishingArt(); return true;
		default:
			return false;
		}
	}

	void FVelvet::ChainRaid()
	{
		ObjectFlags[0] |= Object::OwnMotion | Object::NoPush;
		ObjectFlags[1] |= Object1::AirAttacking;
		const uint16 Step = Sequence.Steps()[1];
		if (Step == 0)
		{
			// In the air her chain's pull comes at once, in its struck form; from the ground a leap first.
			if (Sequence.OnEntry(1, true) && !Grounded())
			{
				++StruckPulls;
				Request(VelvetAction::ChainPull);
				return;
			}
			Sequence.SetStep(1, 1);
			return;
		}
		if (Step != 1)
		{
			return;
		}
		PauseObjects();
		// Steered across within the air finish's speed.
		const EInputSector Way = Sector();
		if (Way == EInputSector::Left)
		{
			VelocityX -= Parameters.Float(Parameter::AirSteerFinish);
		}
		else if (Way == EInputSector::Right)
		{
			VelocityX += Parameters.Float(Parameter::AirSteerFinish);
		}
		VelocityX = ClampMagnitude(VelocityX, Parameters.Float(Parameter::AirSpeedFinish));
		Gravity = Parameters.Float(Parameter::RaidGravity);
		float& Rise = Body.Ground.VerticalVelocity;
		const uint16 Step2 = Sequence.Steps()[2];
		if (Step2 == 1)
		{
			if (Sequence.OnEntry(2, true))
			{
				SetAnimation(10017);
			}
			// Falling (or landed), the pull's struck form.
			if (0.0f <= Rise || Grounded())
			{
				++StruckPulls;
				Request(VelvetAction::ChainPull);
			}
			return;
		}
		if (Step2 != 0)
		{
			return;
		}
		if (Sequence.OnEntry(2, true))
		{
			Rise = Parameters.Float(Parameter::RaidRise);
			SetAnimation(10016);
		}
		if (AnimationEnded())
		{
			Sequence.SetStep(2, 1);
		}
	}

	void FVelvet::DrillChain()
	{
		Drag = 0.0f;
		Gravity = 0.0f;
		ObjectFlags[0] |= Object::OwnMotion;
		const uint16 Step = Sequence.Steps()[1];
		switch (Step)
		{
		case 0:
			// Drawn back a moment, the way held.
			if (Sequence.OnEntry(1, true))
			{
				FacingX = HeldDirection(FacingX);
				WhirlStrikes = 0;
				VelocityX = Parameters.Float(Parameter::DrillBack) * FacingX;
			}
			Sequence.SetStep(1, Grounded() ? 1 : 3);
			break;
		case 2:
		case 4:
			// Its end, on the ground or in the air.
			if (Sequence.OnEntry(1, true))
			{
				if (Step == 4)
				{
					ChangeAnimation(Grounded() ? 0x14A : 0x14B);
				}
				else
				{
					ChangeAnimation(Grounded() ? 0x147 : 0x148);
				}
			}
			DampSpeed(0.94f, 0.0f);
			FinishSkill();
			if (AnimationEnded())
			{
				ObjectFlags[0] &= ~(Object::Floating | Object::OwnMotion);
				EndAction(0);
			}
			break;
		case 1:
		case 3:
		{
			// The lunge: it slows, then at its pose's moment it drives ahead, its speed kept less each frame.
			if (Sequence.OnEntry(1, true))
			{
				ChangeAnimation(Step == 3 ? 0x149 : 0x146);
			}
			const uint16 Step2 = Sequence.Steps()[2];
			if (Step2 == 1)
			{
				if (Sequence.OnEntry(2, true))
				{
					PullStart = {VelocityX, Body.Ground.VerticalVelocity};
				}
				if (Sequence.Steps()[3] == 0 && BodySprite.Time == 20.0f)
				{
					VelocityX = Parameters.Float(Parameter::DrillLunge) * FacingX;
					Sequence.SetStep(3, 1);
				}
				VelocityX = Keep(VelocityX, Parameters.Float(Parameter::DrillKeepAcross));
				Body.Ground.VerticalVelocity = Keep(Body.Ground.VerticalVelocity,
					Parameters.Float(Parameter::DrillKeepDown));
			}
			else if (Step2 == 0)
			{
				if (Parameters.Float(Parameter::DrillSlowFrames) <= static_cast<float>(Sequence.Ages()[1]))
				{
					Sequence.SetStep(2, 1);
				}
				else
				{
					DampSpeed(0.92f, 0.0f);
				}
			}
			if (AnimationEnded()
				|| static_cast<uint32>(static_cast<int64>(Parameters.Float(Parameter::DrillFrames))) < Sequence.Ages()[1])
			{
				ObjectFlags[0] &= ~Object::OwnMotion;
				Sequence.SetStep(1, static_cast<uint16>(Step + 1));
			}
			// In the air, early in its pose, up or down steers it.
			if (Parameters.Int(Parameter::DrillSteers) < 1 || 30.0f <= BodySprite.Time || Grounded())
			{
				break;
			}
			float& Rise = Body.Ground.VerticalVelocity;
			const EInputSector Way = Sector();
			if (Way == EInputSector::Up)
			{
				Rise -= Parameters.Float(Parameter::DrillSteerUpDown);
			}
			else if (Way == EInputSector::Down)
			{
				Rise += Parameters.Float(Parameter::DrillSteerUpDown);
			}
			Rise = ClampMagnitude(Rise, Parameters.Float(Parameter::DrillMostUpDown));
			break;
		}
		default:
			break;
		}
		// Each strike it lands strengthens the next.
		if ((Body.Motion.ContactFlags & Contact::Struck) != 0)
		{
			++WhirlStrikes;
			Body.Motion.ContactFlags &= ~Contact::Struck;
		}
		SetAttack(DrillAttacks[std::clamp(WhirlStrikes, 0, 4)]);
	}

	void FVelvet::CircleChain()
	{
		ObjectFlags[0] |= Object::OwnMotion | Object::Rising;
		float& Rise = Body.Ground.VerticalVelocity;
		if (Sequence.OnEntry(1, true))
		{
			// In the air her speed is cut to at most one.
			if (!Grounded())
			{
				const float Length = std::sqrt(VelocityX * VelocityX + Rise * Rise);
				const float Kept = std::min(1.0f, Length);
				float UnitX = 0.0f, UnitY = 0.0f;
				if (Epsilon <= Length)
				{
					const float Inverse = 1.0f / Length;
					UnitX = Inverse * VelocityX;
					UnitY = Inverse * Rise;
				}
				VelocityX = Kept * UnitX;
				Rise = Kept * UnitY;
			}
			SetAnimation(Grounded() ? 0x140 : 0x143);
		}
		const bool bOnGround = BodySprite.Animation == 0x140;
		if (!bOnGround)
		{
			Gravity = Parameters.Float(Parameter::CircleGravity);
			ObjectFlags[0] |= Object::Rising;
			if (static_cast<int32>(Sequence.Ages()[1]) == Parameters.Int(Parameter::CircleLeapFrame))
			{
				Rise = Parameters.Float(Parameter::CircleLeap);
			}
		}
		// Steered across until its window opens, by the skill's own measures when learned.
		const EInputSector Way = Sector();
		if (!CommandWindowOpen() && (Way == EInputSector::Left || Way == EInputSector::Right))
		{
			float Steer = Parameters.Float(Parameter::CircleSteer);
			float Most = Parameters.Float(Parameter::CircleMostAcross);
			if (const FSkillRecord* Record = AbilityRecord(VelvetSkill::CircleChain))
			{
				Steer = static_cast<float>(Record->Values[0]) * 0.01f;
				Most = static_cast<float>(Record->Values[1]) * 0.01f;
			}
			VelocityX += Way == EInputSector::Left ? -Steer : Steer;
			VelocityX = ClampMagnitude(VelocityX, Most);
		}
		SetAttack(CircleAttack);
		if (bOnGround && !BoxCorner(1, 0))
		{
			DampSpeed(0.66f, 0.0f);
		}
		if (AnimationEnded())
		{
			EndAction(0);
			return;
		}
		AskCommands(true, 0xFFFFFFFFu, 2);
	}

	void FVelvet::ChargeDecoyTrap()
	{
		if (Sequence.OnEntry(1, true))
		{
			SetAnimation(Grounded() ? 0xCE : 0xCF);
		}
		ObjectFlags[0] |= Object::OwnMotion;
		if (AnimationEnded())
		{
			// Five traps to set, one with each evade with down held.
			DecoyTraps = 5;
			ObjectFlags[0] &= ~(Object::Floating | Object::OwnMotion);
			EndAction(0);
		}
	}

	void FVelvet::SeizedBody()
	{
		constexpr int32 SeizedEffect = 0xFF;
		FRefinedObject* Held = HeldBody();
		if (FStageEffect* Effect = Held != nullptr ? RaiseOwnEffect(SeizedEffect) : nullptr)
		{
			Effect->Layer = 6;
			Effect->Scale = {1.0f, 1.0f};
			Effect->AttachAtCentre(*Held, true, -1);
		}
	}

	void FVelvet::EvadeBegun()
	{
		constexpr int32 TrapShot = 0x202;
		if (bFrogForm || Sector() != EInputSector::Down || !PayForSkill(VelvetSkill::DecoyTrap, false))
		{
			return;
		}
		if (0 < DecoyTraps)
		{
			--DecoyTraps;
		}
		constexpr int32 EvadeLook = 0x152;
		if (FStageEffect* Effect = RaiseOwnEffect(EvadeLook))
		{
			Effect->Layer = 6;
			Effect->Scale = {1.0f, 1.0f};
			Effect->Attach(*this, true, -1);
		}
		// The trap set where she stood.
		bGaugeHalted = true;
		constexpr int32 EndedEffect = 0x16;
		if (FAttachedEffect* Effect = FindEffect(EndedEffect))
		{
			Effect->End();
		}
		LaunchShot(TrapShot, DamageCentre(), {FacingX, 0.0f});
	}
}
