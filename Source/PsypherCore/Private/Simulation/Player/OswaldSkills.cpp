#include "Simulation/Player/Oswald.h"

#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/OswaldParameters.h"
#include "Simulation/Player/PlayerFlags.h"
#include "Simulation/Player/PlayerMotion.h"
#include "Simulation/Shots/RefinedShot.h"

#include <algorithm>
#include <cmath>

namespace Psypher
{
	using namespace PlayerFlags;
	using namespace PlayerMotion;
	namespace Parameter = OswaldParameter;

	namespace
	{
		/** His strikes run through the stage's pause; his sprites hold still a frame. */
		constexpr uint32 ThroughPause = 1u << 6;
		constexpr uint32 SpritesHeld = 1u << 5;
		/** The images of him the phantom killer leaves. */
		constexpr int32 PhantomImageFrames = 10, PhantomImageFade = 30;
		constexpr uint32 PhantomImageColour = 0xFF0000FFu;
		/** The flags a strike of his sets on his frame: off the ground walk; in the air; its dash's turn. */
		constexpr uint32 GroundWalkOff = 1u << 2, AirAttacking = 1u << 20, Rushing = 1u << 14;
		/** The keyframe's launch event, read without being taken. */
		constexpr uint32 Launched = 1u << 0;
	}

	uint32 FOswald::PickFrames(std::size_t Plain, std::size_t Berserk) const
	{
		return static_cast<uint32>(Parameters.Int(PoweredUp() ? Berserk : Plain));
	}

	void FOswald::VerticalDive()
	{
		ObjectFlags[0] |= Object::OwnMotion | Object::NoPush;
		ObjectFlags[1] |= AirAttacking;
		const uint16 Step = Sequence.Steps()[1];
		const uint16 Step2 = Sequence.Steps()[2];
		const auto NextSub = [this, Step2] { Sequence.SetStep(2, static_cast<uint16>(Step2 + 1)); };
		float& Rise = Body.Ground.VerticalVelocity;
		switch (Step)
		{
		case 0:
			// From the ground he leaps first; in the air he dives back at once.
			ActionFlags |= Action::Quiet;
			Sequence.SetStep(1, Grounded() ? 1 : 2);
			return;
		case 1:
			ActionFlags |= Action::Quiet;
			FacingX = HeldDirection(FacingX);
			PauseObjects();
			Gravity = Parameters.Float(Parameter::DiveLeapGravity);
			if (Step2 == 1)
			{
				if (Sequence.OnEntry(2, true))
				{
					SetAnimation(10017);
				}
				if (Rise < 0.0f && !Grounded())
				{
					return;
				}
				Sequence.SetStep(1, 2);
				return;
			}
			if (Step2 != 0)
			{
				return;
			}
			if (Sequence.OnEntry(2, true))
			{
				Rise = Parameters.Float(Parameter::DiveLeap);
				SetAnimation(10016);
			}
			if (AnimationEnded())
			{
				NextSub();
			}
			return;
		case 2:
			// Thrown back up and away, gathering.
			ActionFlags |= Action::Quiet;
			FacingX = HeldDirection(FacingX);
			PauseObjects();
			Gravity = 0.0f;
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(0xB9);
				const float Back = Parameters.Float(Parameter::DiveBack);
				VelocityX = -(Back * Parameters.Float(Parameter::DiveAcross) * FacingX);
				Rise = -(Parameters.Float(Parameter::DiveBack) * Parameters.Float(Parameter::DiveDown));
			}
			DampSpeed(0.87f, 0.0f);
			if ((Body.Motion.ContactFlags & Contact::CancelWindow) != 0
				&& PickFrames(Parameter::DiveCharge, Parameter::BDiveCharge) <= Sequence.Ages()[1])
			{
				Sequence.SetStep(1, 3);
			}
			return;
		case 3:
			ActionFlags |= Action::Quiet;
			if (Step2 == 1)
			{
				// The plunge, until the floor.
				SetAttack(PoweredUp() ? 0x4B2 : 0x4AD);
				Gravity = 0.0f;
				if (Sequence.OnEntry(2, true))
				{
					VelocityX = Parameters.Float(Parameter::DiveAcross) * FacingX;
					Rise = Parameters.Float(Parameter::DiveDown);
				}
				if (Grounded())
				{
					Sequence.SetStep(1, 4);
				}
				return;
			}
			if (Step2 != 0)
			{
				return;
			}
			Gravity = 0.0f;
			if (Sequence.OnEntry(2, true))
			{
				SetAnimation(0xBA);
			}
			DampSpeed(0.78f, 0.0f);
			if ((BodyEvents.Flags & Launched) != 0)
			{
				NextSub();
			}
			return;
		case 4:
			SetAttack(PoweredUp() ? 0x4B2 : 0x4AD);
			if (Sequence.OnEntry(1, true))
			{
				if (Objects != nullptr)
				{
					Objects->Camera().Sequence.Shake.QueuePreset(ECameraShakeAxis::Vertical, 1);
				}
				SetAnimation(0xBB);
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

	bool FOswald::AdmitsStrike(FHitRecord& Hit)
	{
		if (!bPhantomStance || Hit.Attacker == nullptr)
		{
			return true;
		}
		// A shot's strike is its owner's; one with no owner is let through.
		const FRefinedObject* Striker = Hit.Attacker;
		if (const FRefinedShot* Shot = Striker->AsShot())
		{
			Striker = Shot->Owner();
			if (Striker == nullptr)
			{
				return true;
			}
		}
		// Its back edge, the way it faces, must lie ahead of him.
		float Edge = Striker->Body.Motion.Position[0];
		const FStrikeBox Box = Striker->PushBox();
		if (!Box.Empty())
		{
			Edge = Box.X0;
			if (Striker->Facing() <= 0.0f)
			{
				Edge = Box.X1;
			}
		}
		if (!LiesAhead(Edge))
		{
			return true;
		}
		PhantomStriker = Hit.Attacker;
		bPhantomCaught = true;
		return false;
	}

	void FOswald::LogicPass()
	{
		bPhantomStance = false;
		FRefinedPlayer::LogicPass();
	}

	void FOswald::AfterLogic()
	{
		// Powered up, his sprite is posed anew after his logic, so a pose he has just taken stands in its boxes already
		// when the strikes are tried; and his blade trails light while it has its box.
		if (!PoweredUp())
		{
			return;
		}
		BodySprite.Update(false, &BodyEvents);
		constexpr uint32 BladeBox = 0xD;
		const std::optional<std::array<float, 2>> Blade = LocalBoxCorner(BladeBox, 0);
		if (!Blade)
		{
			BladeTrail.End();
		}
		else if (Objects != nullptr)
		{
			const std::array<float, 2> Place{
				Objects->NearerTheView(Body.Motion.Position[0]) + FacingX * (*Blade)[0] * DrawScale[0],
				Body.Motion.Position[1] + DrawScale[1] * (*Blade)[1]};
			Objects->LeadTrail(BladeTrail.In(Objects->Trails()), Place, (Sequence.Ages()[0] & 2u) == 0);
		}
	}

	void FOswald::PhantomKiller()
	{
		const uint16 Step = Sequence.Steps()[1];
		switch (Step)
		{
		case 0:
			// He waits, ready to turn a strike away; once it has had time to set, a strike caught moves him behind its
			// striker, and none in time ends it.
			bPhantomStance = true;
			if (Sequence.OnEntry(1, true))
			{
				bPhantomCaught = false;
				SetAnimation(PoweredUp() ? 0x160 : 0xAB);
			}
			if (static_cast<uint32>(Parameters.Int(Parameter::PhantomInvoke)) <= Sequence.Ages()[1])
			{
				if (static_cast<uint32>(Parameters.Int(Parameter::PhantomWait)) <= Sequence.Ages()[1])
				{
					Sequence.SetStep(1, 1);
				}
				else if (bPhantomCaught)
				{
					Sequence.SetStep(1, 2);
					RaiseAfterImage(0, 0, PhantomImageFrames, PhantomImageFade, PhantomImageColour, true);
				}
			}
			return;
		case 1:
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(PoweredUp() ? 0xFD : 0xD4);
			}
			if (AnimationEnded())
			{
				EndAction(0);
			}
			return;
		case 2:
			PhantomStrike();
			return;
		default:
			return;
		}
	}

	void FOswald::PhantomStrike()
	{
		ObjectFlags[0] |= Object::NoPush | Object::Sixteen | GroundWalkOff | Object::OwnMotion;
		Gravity = 0.0f;
		const uint16 Step2 = Sequence.Steps()[2];
		if (Step2 == 1)
		{
			SetAttack(0x51B);
			if (AnimationEnded())
			{
				EndAction(0);
			}
			return;
		}
		if (Step2 != 0)
		{
			return;
		}
		if (Sequence.OnEntry(2, true))
		{
			if (Objects != nullptr)
			{
				Objects->RequestHitStop(15);
			}
			if (Grounded())
			{
				SetAnimation(PoweredUp() ? 0x14A : 0xAD);
			}
			else
			{
				SetAnimation(PoweredUp() ? 0x14F : 0xB2);
			}
			// Behind the striker (a shot's owner): just inside the far edge of its body, at its middle's height.
			const FRefinedObject* Target = PhantomStriker;
			if (const FRefinedShot* Shot = Target != nullptr ? Target->AsShot() : nullptr)
			{
				Target = Shot->Owner() != nullptr ? Shot->Owner() : Target;
			}
			if (Target != nullptr)
			{
				std::array<float, 2> To = Target->Body.Motion.Position;
				const FStrikeBox Box = Target->PushBox();
				if (!Box.Empty())
				{
					To[1] = (Box.Y0 + Box.Y1) * 0.5f;
					To[0] = (Box.X0 + Box.X1) * 0.5f <= Body.Motion.Position[0] ? Box.X0 + 10.0f : Box.X1 + -10.0f;
				}
				LeavePhantoms(To);
				Body.Motion.Position = To;
			}
			FacingX = -FacingX;
			if (Objects != nullptr)
			{
				Objects->RequestPointFocus(Body.Motion.Position, 1.0f, 10, 15, false);
			}
		}
		if (Objects != nullptr)
		{
			Objects->Pause().Objects.Request(1);
		}
		ObjectFlags[1] |= ThroughPause;
		ObjectFlags[2] |= SpritesHeld;
		if (14 < Sequence.Ages()[2])
		{
			Sequence.SetStep(2, 1);
		}
	}

	void FOswald::LeavePhantoms(std::array<float, 2> To)
	{
		const std::array<float, 2> From = Body.Motion.Position;
		const float X = To[0] - From[0], Y = To[1] - From[1];
		const float Length = std::sqrt(X * X + Y * Y);
		const int32 Count = static_cast<int32>(Parameters.Float(Parameter::PhantomImages));
		// They stand one over another, a step on the way, and drift after him.
		constexpr float Nowhere = 1.1920929e-07f, MostStep = 32.0f, Drift = 0.1f;
		const float Step = std::min(Length / static_cast<float>(Count), MostStep);
		const std::array<float, 2> Way = Length < Nowhere ? std::array<float, 2>{}
			: std::array<float, 2>{X * (1.0f / Length), Y * (1.0f / Length)};
		for (int32 Left = Count; 0 < Left; --Left)
		{
			if (FStageEffect* Image = RaiseAfterImage(0, 0, PhantomImageFrames, PhantomImageFade, PhantomImageColour, true))
			{
				Image->Attach(*this, true, Action());
				Image->FollowShare = Drift;
				Image->Place = {Way[0] * Step + From[0], Way[1] * Step + From[1]};
			}
		}
	}

	void FOswald::FatalSlash()
	{
		ObjectFlags[0] |= Object::OwnMotion;
		ActionFlags |= Action::Quiet;
		const uint16 Step = Sequence.Steps()[1];
		if (Step == 1)
		{
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(BodySprite.Animation == 0xB5 ? 0xB6 : 0xB8);
			}
			SetAttack(PoweredUp() ? 0x4A8 : 0x4A3);
			float& Rise = Body.Ground.VerticalVelocity;
			switch (Sequence.Steps()[2])
			{
			case 0:
				// Launched up and ahead at the keyframe's event.
				PauseObjects();
				if ((BodyEvents.Flags & Launched) == 0)
				{
					return;
				}
				VelocityX = Parameters.Float(Parameter::FatalAcross) * FacingX;
				Rise = Parameters.Float(Parameter::FatalUp);
				break;
			case 1:
				DampSpeed(Parameters.Float(Parameter::FatalKeep), 0.0f);
				if (Rise < 0.0f)
				{
					return;
				}
				break;
			case 2:
				FinishSkill();
				if (Rise < 0.0f)
				{
					return;
				}
				if (AnimationEnded() || Grounded())
				{
					EndAction(4);
				}
				return;
			default:
				return;
			}
			Sequence.SetStep(2, static_cast<uint16>(Sequence.Steps()[2] + 1));
			return;
		}
		if (Step != 0)
		{
			return;
		}
		// It gathers, held still under the stage's pause.
		if (Sequence.OnEntry(1, true))
		{
			SetAnimation(Grounded() ? 0xB5 : 0xB7);
		}
		FacingX = HeldDirection(FacingX);
		PauseObjects();
		ObjectFlags[0] |= Object::TwentyFour | Object::NoPush;
		if ((Body.Motion.ContactFlags & Contact::CancelWindow) != 0 && 0x1D < Sequence.Ages()[1])
		{
			Sequence.SetStep(1, 1);
		}
	}

	void FOswald::EvilRush()
	{
		ObjectFlags[0] |= Object::OwnMotion;
		ObjectFlags[1] |= Rushing;
		Gravity = 0.0f;
		Drag = 0.0f;
		const uint16 Step = Sequence.Steps()[1];
		const auto Gather = [this](int32 Grounded, int32 Airborne)
		{
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(this->Grounded() ? Grounded : Airborne);
			}
			FacingX = HeldDirection(FacingX);
			PauseObjects();
			ObjectFlags[0] |= Object::TwentyFour;
			DampSpeed(0.95f, 0.0f);
		};
		switch (Step)
		{
		case 0:
			Gather(0xAB, 0xB0);
			if ((Body.Motion.ContactFlags & Contact::CancelWindow) != 0
				&& PickFrames(Parameter::RushCharge, Parameter::BRushCharge) <= Sequence.Ages()[1])
			{
				Sequence.SetStep(1, 1);
			}
			return;
		case 1:
		{
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(0xB1);
			}
			// It quickens toward its most over its first frames, by the square of its share.
			const float Start = Parameters.Float(Parameter::RushPaceStart);
			const float Most = Parameters.Float(Parameter::RushPaceMost);
			const float Share = std::min(1.0f,
				static_cast<float>(Sequence.Ages()[1]) / Parameters.Float(Parameter::RushPaceTime));
			const float Pace = Share * Share;
			AnimationRate = Start + (Most - Start) * Pace;
			SetAttack(PoweredUp() ? 0x494 : 0x48F);
			VelocityX = FacingX * Parameters.Float(PoweredUp() ? Parameter::BRushSpeed : Parameter::RushSpeed);
			Body.Ground.VerticalVelocity = Keep(Body.Ground.VerticalVelocity, 0.9f);
			const uint32 RushFrames = PickFrames(Parameter::RushTime, Parameter::BRushTime);
			if ((BodyEvents.Flags & Launched) != 0 && RushFrames <= Sequence.Ages()[1])
			{
				Sequence.SetStep(1, 2);
			}
			if (Pace == 1.0f)
			{
				RaiseAfterImage(Sequence.Ages()[0], 5, 20, 4, 0xC02020FFu);
			}
			// Each strike stops the play a moment (shorter as it quickens) and jolts the camera across.
			if ((Body.Motion.ContactFlags & Contact::Struck) != 0 && (ContactHistory & Contact::Struck) == 0)
			{
				const float StopStart = Parameters.Float(Parameter::RushStopStart);
				const float Stop = StopStart + (Parameters.Float(Parameter::RushStopMost) - StopStart) * Pace;
				if (Objects != nullptr)
				{
					Objects->RequestHitStop(static_cast<int32>(Stop));
					const float Jolt = Parameters.Float(Parameter::RushJolt);
					Objects->Camera().Sequence.Shake.Queue(ECameraShakeAxis::Horizontal, {Jolt, Jolt, Jolt,
						Parameters.Float(Parameter::RushJoltKeep), Parameters.Int(Parameter::RushJoltTime)});
				}
				Body.Motion.ContactFlags &= ~Contact::Struck;
			}
			// A tap of square, unless a dash is taken, moves on to the finish.
			if (!AskCommands(true, 1u << CommandSlot::Dash, 0) && Current->Inputs->Pressed(ELogicalInput::Tap))
			{
				Sequence.SetStep(1, static_cast<uint16>(Sequence.Steps()[1] + 1));
			}
			return;
		}
		case 2:
			Gather(0xAE, 0xB3);
			if (PickFrames(Parameter::RushCharge2, Parameter::BRushCharge2) <= Sequence.Ages()[1])
			{
				Sequence.SetStep(1, 3);
			}
			return;
		case 3:
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(Grounded() ? 0xAF : 0xB4);
			}
			SetAttack(PoweredUp() ? 0x49E : 0x499);
			if (Sequence.Steps()[2] == 1)
			{
				VelocityX = Keep(VelocityX, 1.0f - Parameters.Float(Parameter::RushFinishLoss));
			}
			else if (Sequence.Steps()[2] == 0 && (BodyEvents.Flags & Launched) != 0)
			{
				VelocityX = Parameters.Float(Parameter::RushFinish) * FacingX;
				Sequence.SetStep(2, static_cast<uint16>(Sequence.Steps()[2] + 1));
			}
			if ((Body.Motion.ContactFlags & Contact::Struck) != 0 && (ContactHistory & Contact::Struck) == 0)
			{
				if (Objects != nullptr)
				{
					Objects->Camera().Sequence.Shake.QueuePreset(ECameraShakeAxis::Horizontal, 1);
				}
				Body.Motion.ContactFlags &= ~Contact::Struck;
			}
			ChainFromSkill();
			if (AnimationEnded())
			{
				EndAction(0);
			}
			return;
		default:
			return;
		}
	}

	void FOswald::CrazyGrip()
	{
		ObjectFlags[0] |= Object::OwnMotion | Object::NoPush;
		ObjectFlags[1] |= Rushing;
		const uint16 Step = Sequence.Steps()[1];
		const auto Throw = [this]
		{
			Release({Parameters.Float(Parameter::GripThrowX), Parameters.Float(Parameter::GripThrowY)});
		};
		switch (Step)
		{
		case 0:
			// It gathers, but in berserk.
			if (PoweredUp())
			{
				Sequence.SetStep(1, 1);
				return;
			}
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(0xBD);
			}
			if (static_cast<uint32>(static_cast<int32>(Parameters.Float(Parameter::GripCharge))) <= Sequence.Ages()[1])
			{
				Sequence.SetStep(1, 1);
			}
			return;
		case 1:
			SetAttack(PoweredUp() ? 0x4C1 : 0x4B7);
			Drag = 0.0f;
			if (Sequence.OnEntry(1, true))
			{
				Body.Motion.ContactFlags &= ~Contact::Struck;
				SetAnimation(0xBE);
			}
			if (Sequence.Steps()[2] == 1)
			{
				// The lunge draws the bodies in a box ahead of him toward him, until it seizes one or runs out.
				if (Objects != nullptr)
				{
					const std::array<float, 2> Centre = DamageCentre();
					// Its box: 100 across and 240 high, 120 ahead of his centre.
					const float X = FacingX * 120.0f + Centre[0];
					const float Y = Centre[1];
					FForceZone Zone;
					Zone.Point = Body.Motion.Position;
					Zone.Power = 50.0f;
					Zone.Area = FStrikeBox::Centred(X, Y, 100.0f, 240.0f);
					Zone.Owner = this;
					Objects->AddForceZone(Zone);
				}
				if (Sequence.OnEntry(2, true))
				{
					// Its speed is the skill's own (the berserk's its second value).
					float Speed = Parameters.Float(PoweredUp() ? Parameter::BGripLunge : Parameter::GripLunge);
					if (const FSkillRecord* Record = AbilityRecord(OswaldSkill::CrazyGrip))
					{
						Speed = static_cast<float>(Record->Values[PoweredUp() ? 1 : 0]);
					}
					VelocityX = Speed * FacingX;
				}
				if (Sequence.Ages()[2] < PickFrames(Parameter::GripTime, Parameter::BGripTime))
				{
					if ((Body.Motion.ContactFlags & Contact::Struck) != 0)
					{
						Sequence.SetStep(1, 2);
					}
				}
				else
				{
					Sequence.SetStep(1, 3);
				}
			}
			else if (Sequence.Steps()[2] == 0 && TakeLaunchEvent())
			{
				Sequence.SetStep(2, static_cast<uint16>(Sequence.Steps()[2] + 1));
			}
			return;
		case 2:
			// Seized: the slam, then the throw.
			if (Sequence.OnEntry(1, true))
			{
				if (Objects != nullptr)
				{
					Objects->RequestHitStop(20);
					Objects->Camera().Sequence.Shake.QueuePreset(ECameraShakeAxis::Vertical, 1);
				}
				SetAnimation(0xBF);
				constexpr int32 SlamEffect = 0x15D;
				if (FStageEffect* Effect = PoweredUp() ? RaiseOwnEffect(SlamEffect) : nullptr)
				{
					Effect->Layer = 2;
					Effect->Attach(*this, true, -1);
				}
			}
			else
			{
				SetAttack(PoweredUp() ? 0x4C6 : 0x4BC);
			}
			if (Sequence.Steps()[2] == 1)
			{
				VelocityX = Keep(VelocityX, 0.98f);
				if (Sequence.OnEntry(2, true))
				{
					Throw();
					VelocityX = Parameters.Float(Parameter::GripLunge2) * FacingX;
				}
			}
			else if (Sequence.Steps()[2] == 0)
			{
				VelocityX = Keep(VelocityX, Parameters.Float(PoweredUp() ? Parameter::BGripSlowing : Parameter::GripSlowing));
				if (TakeLaunchEvent())
				{
					Sequence.SetStep(2, static_cast<uint16>(Sequence.Steps()[2] + 1));
				}
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(1, 4);
				return;
			}
			FinishSkill();
			return;
		case 3:
			// Nothing seized.
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(0xC0);
			}
			if (FinishSkill())
			{
				Throw();
			}
			else if (AnimationEnded())
			{
				Throw();
				Sequence.SetStep(1, 4);
			}
			return;
		case 4:
			EndAction(0);
			return;
		default:
			return;
		}
	}
}
