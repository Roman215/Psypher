#include "Simulation/Player/Gwendolyn.h"

#include "Simulation/Objects/RefinedObjects.h"
#include "PlayerFlags.h"
#include "Simulation/Player/PlayerMotion.h"

#include <cmath>

namespace Psypher
{
	using namespace PlayerFlags;
	using namespace PlayerMotion;

	namespace
	{
		namespace Parameter
		{
			constexpr std::size_t NeedleKeepY = 538, NeedleSpeedLimit = 539, NeedleFinishSpeed = 540, NeedleFinishKeep = 541,
				FrangeSpeed = 542, FrangeFrames = 543, TitanSpeedX = 564, TitanSpeedY = 565, TitanRiseGravity = 566,
				TitanFallGravity = 567, TitanFallX = 569, TitanFallY = 570, TitanTopSpeed = 571, TitanTopKeep = 572,
				TitanFirstFall = 573, CrescentSpeedX = 582, CrescentSpeedY = 583, CrescentRiseGravity = 584,
				CrescentFallGravity = 585, CrescentFirstLimit = 636;
		}

		/** Gwendolyn's skills by number: the strikes that spend POW, the spells that spend phozon points and the
		 * blessings. */
		namespace GwendolynSkill
		{
			constexpr int32 Frange = 1, HighThrust = 2, NeedleStrike = 3, TitanFall = 4, CrescentRising = 5,
				IceBlitz = 6, IceWave = 7, NeedleBarrage = 8, Burst = 9, Smash = 10, CometSpear = 11, FrozenSpear = 12,
				ViewFrost = 13, PainFeather = 14, Ward = 15, FinishingArt = 16;
		}

		/** The body's keyframe event that moves a strike on from its gathering. */
		constexpr uint32 LaunchEvent = 1u << 5;
		/** While a strike gathers, the stage's objects are paused and she runs through the pause. */
		constexpr uint32 RunsThroughPauseFlag = 1u << 6;
		constexpr uint32 InSkill = 1u << 14;
	}

	bool FGwendolyn::RunCharacterSkill(int32 Skill, bool bEntered)
	{
		// Every skill of hers but the pain feather begins with its flash.
		if (Skill != GwendolynSkill::PainFeather && bEntered)
		{
			StartSkillFlash();
		}
		switch (Skill)
		{
		case GwendolynSkill::Frange: Frange(); return true;
		case GwendolynSkill::HighThrust: HighThrust(); return true;
		case GwendolynSkill::NeedleStrike: NeedleStrike(); return true;
		case GwendolynSkill::TitanFall: TitanFall(); return true;
		case GwendolynSkill::CrescentRising: CrescentRising(); return true;
		case GwendolynSkill::IceBlitz: IceBlitz(); return true;
		case GwendolynSkill::IceWave: IceWave(); return true;
		case GwendolynSkill::NeedleBarrage:
			// The needle strike, its hold a barrage of needles.
			ActionFlags |= Action::Quiet;
			NeedleStrike();
			return true;
		case GwendolynSkill::Burst: Burst(); return true;
		case GwendolynSkill::Smash: Smash(); return true;
		case GwendolynSkill::CometSpear: CometSpear(); return true;
		case GwendolynSkill::FrozenSpear: FrozenSpear(); return true;
		case GwendolynSkill::ViewFrost: ViewFrost(); return true;
		case GwendolynSkill::PainFeather: PainFeather(); return true;
		case GwendolynSkill::Ward: Ward(); return true;
		case GwendolynSkill::FinishingArt: FinishingArt(); return true;
		default:
			// A number not of her skills.
			if (static_cast<uint32>(Skill - 1) >= 16u)
			{
				EndAction(0);
			}
			return false;
		}
	}

	void FGwendolyn::Frange()
	{
		ObjectFlags[0] |= Object::OwnMotion | Object::Rising;
		ObjectFlags[1] |= InSkill;
		Gravity = 0.0f;
		const uint16 Step = Sequence.Steps()[1];
		switch (Step)
		{
		case 0:
			// It gathers, the stage paused about her, until its launch.
			ActionFlags |= Action::Quiet;
			SetAttack(0x26A);
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(0xB6);
			}
			if ((BodyEvents.Flags & LaunchEvent) != 0)
			{
				Sequence.SetStep(1, static_cast<uint16>(Step + 1));
				return;
			}
			if (Objects != nullptr)
			{
				Objects->Pause().Objects.Request(1);
			}
			ObjectFlags[1] |= RunsThroughPauseFlag;
			ObjectFlags[0] |= Object::TwentyFour;
			return;
		case 1:
			// The lunge, held level, through the bodies it passes.
			ActionFlags |= Action::Quiet;
			SetAttack(0x26A);
			Body.Ground.VerticalVelocity = 0.0f;
			if (3 < Sequence.Ages()[1])
			{
				VelocityX = Parameters.Float(Parameter::FrangeSpeed) * FacingX;
				ObjectFlags[0] |= Object::NoPush;
			}
			if (static_cast<uint32>(static_cast<int32>(Parameters.Float(Parameter::FrangeFrames))) <= Sequence.Ages()[1])
			{
				Sequence.SetStep(1, static_cast<uint16>(Step + 1));
			}
			return;
		case 2:
			SetAttack(0x26F);
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(0xB7);
			}
			DampSpeed(0.94f, 0.0f);
			if (10 < Sequence.Ages()[1])
			{
				ChainFromSkill();
			}
			if (AnimationEnded())
			{
				EndAction(0);
			}
			return;
		default:
			return;
		}
	}

	void FGwendolyn::NeedleStrike()
	{
		ActionFlags |= Action::Quiet;
		ObjectFlags[0] |= Object::OwnMotion;
		ObjectFlags[1] |= InSkill;
		Gravity = 0.0f;
		const uint16 Step = Sequence.Steps()[1];
		const auto Hover = [this]
		{
			Body.Ground.VerticalVelocity = Keep(Body.Ground.VerticalVelocity, Parameters.Float(Parameter::NeedleKeepY));
			LimitSpeed(Parameters.Float(Parameter::NeedleSpeedLimit));
		};
		// Her animations on the ground, or the air's three further on.
		const int32 Air = Grounded() ? 0 : 3;
		switch (Step)
		{
		case 0:
			Hover();
			if (Sequence.OnEntry(1, true))
			{
				NeedlesLoosed = 0;
				SetAnimation(0xAA + Air);
			}
			if ((BodyEvents.Flags & LaunchEvent) != 0)
			{
				Sequence.SetStep(1, static_cast<uint16>(Step + 1));
				return;
			}
			if (Objects != nullptr)
			{
				Objects->Pause().Objects.Request(1);
			}
			ObjectFlags[1] |= RunsThroughPauseFlag;
			ObjectFlags[0] |= Object::TwentyFour;
			return;
		case 1:
		{
			Hover();
			if (UsedSkill == GwendolynSkill::NeedleBarrage && Gauge.Find(UsedSkill) != nullptr)
			{
				NeedleBarrage();
				return;
			}
			if (UsedSkill != GwendolynSkill::NeedleStrike)
			{
				return;
			}
			// Held still, striking, a second.
			SetAttack(0x260);
			VelocityX = FacingX;
			Body.Ground.VerticalVelocity = 0.0f;
			if (0x3B < Sequence.Ages()[1])
			{
				Sequence.SetStep(1, static_cast<uint16>(Step + 1));
			}
			return;
		}
		case 2:
		{
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(0xAC + Air);
			}
			const uint32 Age = Sequence.Ages()[1];
			SetAttack(Age < 0xD ? 0x260 : 0x265);
			if (Age == 0xD)
			{
				VelocityX = Parameters.Float(Parameter::NeedleFinishSpeed) * FacingX + VelocityX;
			}
			if (0xD < Age)
			{
				Drag = 0.0f;
				VelocityX = Keep(VelocityX, Parameters.Float(Parameter::NeedleFinishKeep));
				if (0x14 < Age)
				{
					ChainFromSkill();
				}
			}
			if (AnimationEnded())
			{
				EndAction(0);
			}
			return;
		}
		case 3:
			Hover();
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(0xAB + Air);
			}
			if (AnimationEnded())
			{
				EndAction(0);
			}
			ChainFromSkill();
			return;
		default:
			return;
		}
	}

	void FGwendolyn::TitanFall()
	{
		ObjectFlags[0] |= Object::OwnMotion | Object::Rising | Object::NoPush;
		ObjectFlags[1] |= InSkill;
		const uint16 Step = Sequence.Steps()[1];
		switch (Step)
		{
		case 0:
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(0xD4);
			}
			if ((BodyEvents.Flags & LaunchEvent) != 0)
			{
				VelocityX = Parameters.Float(Parameter::TitanSpeedX) * FacingX;
				Body.Ground.VerticalVelocity = Parameters.Float(Parameter::TitanSpeedY);
				Sequence.SetStep(1, static_cast<uint16>(Step + 1));
				return;
			}
			ObjectFlags[0] |= Object::TwentyFour;
			return;
		case 1:
			// The leap up, its strike changing once it has struck.
			if (Sequence.Steps()[2] == 1)
			{
				SetAttack(0x2B0);
			}
			else if (Sequence.Steps()[2] == 0)
			{
				SetAttack(0x2AB);
				if ((Body.Motion.ContactFlags & Contact::Struck) != 0)
				{
					Body.Motion.ContactFlags &= ~Contact::Struck;
					Sequence.SetStep(2, static_cast<uint16>(Sequence.Steps()[2] + 1));
				}
			}
			Gravity = Parameters.Float(Parameter::TitanRiseGravity);
			if (0.0f < Body.Ground.VerticalVelocity)
			{
				Sequence.SetStep(1, static_cast<uint16>(Step + 1));
				return;
			}
			if (0.0f <= Body.Ground.VerticalVelocity && Grounded())
			{
				Sequence.SetStep(1, 3);
			}
			return;
		case 2:
			// At the top it hangs, drifting on, until it plunges.
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(0xD5);
				Body.Ground.VerticalVelocity = -5.0f;
			}
			SetAttack(0x2B0);
			RaiseAfterImage(Sequence.Ages()[1], 1, 10, 10, 0xC0FF2020u);
			DampSpeed(Parameters.Float(Parameter::TitanTopKeep), 0.0f);
			Gravity = 0.0f < Body.Ground.VerticalVelocity ? 0.0f : -0.3f;
			VelocityX = Parameters.Float(Parameter::TitanTopSpeed) * FacingX;
			if ((BodyEvents.Flags & LaunchEvent) != 0)
			{
				Sequence.SetStep(1, 3);
			}
			return;
		case 3:
			SetAttack(0x2B5);
			VelocityX = Parameters.Float(Parameter::TitanFallX) * FacingX;
			Body.Ground.VerticalVelocity = Parameters.Float(Parameter::TitanFallY);
			Gravity = Parameters.Float(Parameter::TitanFallGravity);
			if (Sequence.OnEntry(1, true))
			{
				Body.Ground.VerticalVelocity = Parameters.Float(Parameter::TitanFirstFall);
				// The sprite's own change: the hang's animation, already playing, plays on.
				ChangeAnimation(0xD5);
			}
			if (Grounded())
			{
				Sequence.SetStep(1, static_cast<uint16>(Step + 1));
			}
			return;
		case 4:
			// It lands, shaking the stage.
			SetAttack(0x2BA);
			if (Sequence.OnEntry(1, true))
			{
				if (Objects != nullptr)
				{
					Objects->Camera().Sequence.Shake.Queue(ECameraShakeAxis::Vertical, {16.0f, 16.0f, 16.0f, 0.95f, 180});
				}
				VelocityX = 0.0f;
				SetAnimation(0xD6);
			}
			if (0xD < Sequence.Ages()[1])
			{
				ChainFromSkill();
			}
			if (AnimationEnded())
			{
				EndAction(0);
			}
			return;
		default:
			return;
		}
	}

	void FGwendolyn::CrescentRising()
	{
		ActionFlags |= Action::Quiet;
		ObjectFlags[0] |= Object::OwnMotion | Object::Rising;
		ObjectFlags[1] |= InSkill;
		CrescentStep(Sequence.Steps()[1]);
		// Falling (the step it ends the frame in), it may chain.
		if (Sequence.Steps()[1] == 2)
		{
			ChainFromSkill();
		}
	}

	void FGwendolyn::CrescentStep(uint16 Step)
	{
		switch (Step)
		{
		case 0:
			SetAttack(0x2E2);
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(0xDB);
			}
			if (Sequence.Steps()[2] == 1)
			{
				Drag = 0.0f;
			}
			else if (Sequence.Steps()[2] == 0)
			{
				if ((BodyEvents.Flags & LaunchEvent) == 0)
				{
					// Gathering, her speed across is held to a limit.
					Drag = 0.0f;
					VelocityX = ClampMagnitude(VelocityX, Parameters.Float(Parameter::CrescentFirstLimit));
				}
				else
				{
					VelocityX = Parameters.Float(Parameter::CrescentSpeedX) * FacingX;
					Drag = 0.0f;
					Sequence.SetStep(2, static_cast<uint16>(Sequence.Steps()[2] + 1));
				}
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(1, static_cast<uint16>(Step + 1));
			}
			return;
		case 1:
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(0xDC);
				Body.Ground.VerticalVelocity = Parameters.Float(Parameter::CrescentSpeedY);
			}
			SetAttack(0x2E7);
			Gravity = Parameters.Float(Parameter::CrescentRiseGravity);
			if (0.0f < Body.Ground.VerticalVelocity)
			{
				Sequence.SetStep(1, static_cast<uint16>(Step + 1));
			}
			return;
		case 2:
			Gravity = Parameters.Float(Parameter::CrescentFallGravity);
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(0xDD);
			}
			if (Grounded())
			{
				EndAction(4);
			}
			return;
		default:
			return;
		}
	}
}
