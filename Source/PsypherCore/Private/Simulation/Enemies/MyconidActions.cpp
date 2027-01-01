#include "Simulation/Enemies/Myconid.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Effects/StageEffects.h"
#include "Simulation/Enemies/MyconidParameters.h"
#include "Simulation/Math/TableArctangent.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Shots/MyconidShots.h"

#include <cmath>

namespace Psypher
{
	using namespace ObjectFlags;
	namespace Parameter = MyconidParameter;

	namespace
	{
		/** Its keyframes' strike event. */
		constexpr uint32 StrikeEvent = 1u << 5;
		/** Changing form, it is spared its last hit point. */
		constexpr uint32 Spared = 1u << 20;
		constexpr uint32 Changing = 1u << 14;
		/** The box its shots leave from, and the box its heel's charge flashes at. */
		constexpr uint32 ShotBox = 3, ChargeBox = 6;
		/** Its attacks: changing form; its rocket dive and the dive's slide; somersault, heel drop, kick, whips; its
		 * giant's charged punch, upper and charged upper. */
		constexpr int32 RiseAttack = 0x3E6, ChangeAttack = 0x3E7, DiveAttack = 0x3E8, SlideAttack = 0x3E9,
			SomersaultAttack = 0x3EE, HeelAttack = 0x3EF, KickAttack = 0x3F0,
			WhipAttacks[] = {0x3F1, 0x3F2, 0x3F3, 0x3F4},
			ChargedPunchAttack = 0x3FB, UpperAttack = 0x3FC, ChargedUpperAttack = 0x3FD, WhipCounterAttack = 0x3EB;
		/** Its rocket dive's flame and its heel's charge flash, in the common effects. */
		constexpr int32 DiveFlame = 0x8E, ChargeFlash = 0x1A2;
		constexpr float Least = 1.1920929e-07f;
	}

	void FMyconid::ClassAction(uint16 Number)
	{
		using namespace MyconidAction;
		const auto Ends = [this](bool bDone)
		{
			if (bDone)
			{
				EndAction(0);
			}
		};
		const auto Frames = [this](std::size_t Index) { return static_cast<uint32>(Parameters.Float(Index)); };
		switch (Number)
		{
		case Change:
			ChangeAction();
			return;
		case RocketDive:
			Ends(this->RocketDiveSteps(1, Point, Frames(Parameter::RocketStart)));
			return;
		case PoisonSpores:
			Ends(this->PoisonSporeSteps(Frames(Parameter::SporeStart), Frames(Parameter::SporeFrames)));
			return;
		case WalkClose:
			if (WalkStep(1))
			{
				EndAction(0);
			}
			return;
		case Spit:
			SpitAction();
			return;
		case Mushrooms:
			Ends(this->MushroomSteps(Frames(Parameter::MushroomStart)));
			return;
		case Somersault:
			Ends(this->SomersaultSteps(1));
			return;
		case HeelDrop:
			Ends(this->HeelDropSteps(1, Frames(Parameter::HeelStart)));
			return;
		case Kick:
			Ends(this->KickSteps(Frames(Parameter::KickStart)));
			return;
		case Whips:
			Ends(this->WhipSteps());
			return;
		case Hearts:
			HeartsAction();
			return;
		case Punches:
			Ends(this->PunchSteps(Frames(Parameter::PunchStart),
				static_cast<int32>(Parameters.Float(Parameter::PunchCount))));
			return;
		case ChargedPunch:
			AttackId = ChargedPunchAttack;
			Ends(SecondSequence(1.0f, 1.0f, 0.0f, 0.5f, 1, 0xA8, 0xA9, 0xAA,
				static_cast<int32>(Parameters.Float(Parameter::ChargedPunchStart)),
				static_cast<int32>(Parameters.Float(Parameter::ChargedPunchEnd))));
			return;
		case Upper:
			AttackId = UpperAttack;
			Ends(AttackSequence(1.0f, 0.0f, 0.5f, 1, 0xAF, 0xB0, 0xB1,
				static_cast<int32>(Parameters.Float(Parameter::UpperStart)), -1, false));
			return;
		case ChargedUpper:
			AttackId = ChargedUpperAttack;
			Ends(SecondSequence(1.0f, 1.0f, 0.0f, 0.5f, 1, 0xAF, 0xB0, 0xB1,
				static_cast<int32>(Parameters.Float(Parameter::ChargedUpperStart)),
				static_cast<int32>(Parameters.Float(Parameter::ChargedUpperEnd))));
			return;
		case MushroomPunch:
			if (Sequence.OnEntry(0, true))
			{
				MushroomWait = static_cast<int32>(Parameters.Float(Parameter::MushroomInterval));
			}
			Ends(this->MushroomPunchSteps(Frames(Parameter::MushroomPunchStart),
				static_cast<int32>(Parameters.Float(Parameter::PunchMushrooms))));
			return;
		case Stamps:
			Ends(this->StampSteps(1, Frames(Parameter::StampStart),
				static_cast<int32>(Parameters.Float(Parameter::StampCount))));
			return;
		case Roll:
			Ends(this->RollSteps(Frames(Parameter::RollStart),
				static_cast<int32>(Parameters.Float(Parameter::RollLeast)),
				static_cast<int32>(Parameters.Float(Parameter::RollMost))));
			return;
		case MushroomStamp:
			if (Sequence.OnEntry(0, true))
			{
				MushroomWait = static_cast<int32>(Parameters.Float(Parameter::MushroomInterval));
			}
			Ends(this->MushroomStampSteps(Frames(Parameter::MushroomStampStart)));
			return;
		default:
			return;
		}
	}

	void FMyconid::ChangeAction()
	{
		constexpr uint32 Level = 1;
		ObjectFlags[0] |= Changing;
		switch (Sequence.Steps()[Level])
		{
		case 0:
		{
			// Each change from each form its own steps: plain to floating 1, to giant 2; floating to plain 3, to giant
			// 4; giant to plain 5, to floating 6. None to its own form.
			const int32 Form = NextForm();
			int32 Step = -1;
			if (Variant == Giant)
			{
				Step = Form == Plain ? 5 : (Form == Floating ? 6 : -1);
			}
			else if (Variant == Floating)
			{
				Step = Form == Plain ? 3 : (Form == Giant ? 4 : -1);
			}
			else if (Variant == Plain)
			{
				Step = Form == Floating ? 1 : (Form == Giant ? 2 : -1);
			}
			if (Step < 0)
			{
				EndAction(0);
				return;
			}
			Sequence.SetStep(Level, static_cast<uint16>(Step));
			return;
		}
		case 1:
			if (RiseFloating(Level + 1, 0xDC))
			{
				BecomeForm(Floating);
			}
			return;
		case 2:
			AttackId = ChangeAttack;
			ObjectFlags[0] |= Spared;
			ObjectFlags[1] |= Object1::RefusesStagger | Object1::RefusesDown | Object1::Weightless;
			if (PlayToEnd(Level + 1, 0xDD))
			{
				BecomeForm(Giant);
			}
			return;
		case 3:
			if (SettleFrom(Level + 1, 0xDE))
			{
				BecomeForm(Plain);
			}
			return;
		case 4:
			AttackId = ChangeAttack;
			if (SettleFrom(Level + 1, 0xDF))
			{
				BecomeForm(Giant);
			}
			return;
		case 5:
			ObjectFlags[0] |= Spared;
			ObjectFlags[1] |= Object1::RefusesStagger | Object1::RefusesDown | Object1::Weightless;
			if (PlayToEnd(Level + 1, 0xE0))
			{
				BecomeForm(Plain);
			}
			return;
		case 6:
			if (RiseFloating(Level + 1, 0xE1))
			{
				BecomeForm(Floating);
			}
			return;
		default:
			return;
		}
	}

	bool FMyconid::RiseFloating(uint32 Level, int32 Pose)
	{
		ObjectFlags[0] |= Spared;
		ObjectFlags[1] |= Object1::RefusesStagger | Object1::RefusesDown | Object1::Weightless | Object1::AirAttacking;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(Pose);
			}
			if ((BodyEvents.Flags & StrikeEvent) != 0)
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			// Up, slowing, until its pose ends.
			if (Sequence.OnEntry(Level, true))
			{
				VelocityX = 0.0f;
				Body.Ground.VerticalVelocity = -Parameters.Float(Parameter::RiseSpeedL);
			}
			ObjectFlags[0] |= Object::Floating;
			Body.Ground.VerticalVelocity = Ease(Body.Ground.VerticalVelocity,
				Parameters.Float(Parameter::RiseSlowingL));
			AttackId = RiseAttack;
			if (AnimationEnded())
			{
				VelocityX = 0.0f;
				Body.Ground.VerticalVelocity = 0.0f;
				return true;
			}
			return false;
		default:
			return false;
		}
	}

	bool FMyconid::SettleFrom(uint32 Level, int32 Pose)
	{
		ObjectFlags[0] |= Spared;
		ObjectFlags[1] |= Object1::RefusesStagger | Object1::RefusesDown | Object1::Weightless;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// Down to the floor first.
			if (FloatToHeight(0.0f, Level + 1, Pose))
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			ObjectFlags[0] = (ObjectFlags[0] | Object::OwnMotion) & ~Object::Floating;
			return PlayToEnd(Level, Pose);
		default:
			return false;
		}
	}

	void FMyconid::BecomeForm(int32 Form)
	{
		const std::size_t Wait = Form == Floating ? Parameter::ChangeWaitL
			: (Form == Giant ? Parameter::ChangeWaitG : Parameter::ChangeWaitN);
		ChangeWait = static_cast<int32>(static_cast<float>(static_cast<int32>(Parameters.Float(Wait))) * 60.0f);
		if (Form == Giant)
		{
			// A giant walks by its pose, and may not become one again for a while.
			GiantWait = static_cast<int32>(
				static_cast<float>(static_cast<int32>(Parameters.Float(Parameter::GiantInterval))) * 60.0f);
			Body.Motion.ContactFlags |= Contact::MovesByPose;
		}
		else
		{
			Body.Motion.ContactFlags &= ~Contact::MovesByPose;
		}
		BecomeVariant(Form, true);
		EndAction(0);
	}

	bool FMyconid::RocketDiveSteps(uint32 Level, std::array<float, 2> Goal, uint32 Start)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// Turned toward its point, crouched (lower when it lies beyond its own width).
			if (Sequence.OnEntry(Level, true))
			{
				if (!LiesAhead(Goal[0]))
				{
					FacingX = -FacingX;
				}
				SetAnimation(ScaledWidth() < DistanceAcrossTo(Goal[0]) ? 0x25 : 0x24);
			}
			ObjectFlags[1] |= Object1::Weightless;
			ObjectFlags[0] |= Object::TwentyFour;
			if (Start < Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
		{
			// Off at its pace straight at its point, a flame behind it, turned along its way, until there or (a moment
			// on) on the ground.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x27);
				const float X = Point[0] - Body.Motion.Position[0], Y = Point[1] - Body.Motion.Position[1];
				const float Pace = Parameters.Float(Parameter::RocketSpeed);
				const float Length = std::sqrt(X * X + Y * Y);
				if (Least <= Length)
				{
					const float Share = Pace / Length;
					VelocityX = X * Share;
					Body.Ground.VerticalVelocity = Y * Share;
				}
				else
				{
					VelocityX = 0.0f;
					Body.Ground.VerticalVelocity = 0.0f;
				}
				const float Turn = Simulation::VectorAngle(Velocity(), FacingX, DrawTurn);
				if (FStageEffect* Flame = RaiseCommonEffect(DiveFlame))
				{
					Flame->Place = DamageCentre();
					Flame->Direction = {FacingX, 0.0f};
					Flame->Turn = Turn;
				}
			}
			ObjectFlags[0] |= Object::OwnMotion | Object::NoPush;
			AttackId = DiveAttack;
			Gravity = 0.07f;
			DrawTurn = Simulation::VectorAngle(Velocity(), FacingX, DrawTurn);
			ObjectFlags[0] |= Object::Repellable;
			if (!WithinReach(Goal) && (Sequence.Ages()[Level] < 6 || !Grounded()))
			{
				return false;
			}
			Sequence.SetStep(Level, Grounded() ? 3 : 2);
			return false;
		}
		case 2:
			// Sliding on, slowing to its least, until it lands (harmless once it has struck).
			Sequence.OnEntry(Level, true);
			DrawTurn = Simulation::VectorAngle(Velocity(), FacingX, DrawTurn);
			VelocityX = Ease(VelocityX, Parameters.Float(Parameter::RocketSlowing),
				Parameters.Float(Parameter::RocketLeast));
			if ((Body.Motion.ContactFlags & Contact::Struck) == 0)
			{
				AttackId = SlideAttack;
			}
			ObjectFlags[0] |= Object::OwnMotion | Object::NoPush;
			if (Grounded())
			{
				Sequence.SetStep(Level, 3);
			}
			return false;
		case 3:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x28);
				DrawTurn = 0.0f;
			}
			if (AnimationEnded())
			{
				VelocityX = 0.0f;
				Body.Ground.VerticalVelocity = 0.0f;
				return true;
			}
			return false;
		default:
			return false;
		}
	}

	bool FMyconid::PoisonSporeSteps(uint32 Start, uint32 Frames)
	{
		constexpr uint32 Level = 1;
		ObjectFlags[1] |= Object1::Weightless;
		if (AttackSequence(1.0f, 0.0f, 0.5f, Level, 0x2A, 0x2B, 0x2C, static_cast<int32>(Start),
			static_cast<int32>(Frames), false))
		{
			return true;
		}
		// Every so often, a spore from each of its two shot points, away from it.
		const uint32 Every = static_cast<uint32>(static_cast<int32>(Parameters.Float(Parameter::SporeEvery)));
		if (Sequence.Ages()[Level] % Every == 0)
		{
			for (uint32 Occurrence = 0; Occurrence < 2; ++Occurrence)
			{
				if (const auto Corner = BoxCorner(ShotBox, 0, Occurrence))
				{
					const float Away = SideOf(Body.Motion.Position[0], (*Corner)[0]);
					LaunchShot(MyconidShot::PoisonSpore, *Corner, {Away, 0.0f});
				}
			}
		}
		return false;
	}

	void FMyconid::SpitAction()
	{
		if (AttackSequence(1.0f, 0.0f, 0.5f, 1, 0x4E, 0x4F, 0x50, -1, -1, false))
		{
			EndAction(0);
		}
		// Three gobs as its mouth is posed: straight ahead, one rising and one falling, those two a little late.
		if (!ShotPointPosed())
		{
			return;
		}
		const auto Mouth = BoxCorner(ShotBox, 0);
		if (!Mouth)
		{
			return;
		}
		LaunchShot(MyconidShot::Spit, *Mouth, {FacingX, 0.0f});
		const float Rising = Combat::RandomBetween(Random, -1.0f, -0.5f);
		const int32 RisingDelay = static_cast<int32>(Random.Next() % 5u);
		LaunchShot(MyconidShot::Spit, *Mouth, {FacingX, Rising}, RisingDelay);
		const float Falling = Combat::RandomBetween(Random, 0.5f, 1.0f);
		const int32 FallingDelay = static_cast<int32>(Random.Next() % 5u);
		LaunchShot(MyconidShot::Spit, *Mouth, {FacingX, Falling}, FallingDelay);
	}

	bool FMyconid::MushroomSteps(uint32 Start)
	{
		constexpr uint32 Level = 1;
		ObjectFlags[1] |= Object1::Weightless;
		switch (Sequence.Steps()[Level])
		{
		case 0:
		{
			// It sows: a mushroom at each of its four shot points, each a little later, from those it sowed before
			// let go.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x6A);
				Sown.clear();
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(Level, 1);
			}
			if (ShotPointPosed())
			{
				const std::array<float, 2> Centre = DamageCentre();
				const int32 Every = static_cast<int32>(Parameters.Float(Parameter::MushroomEvery));
				for (uint32 Index = 0; Index < 4; ++Index)
				{
					const auto Corner = BoxCorner(ShotBox, 0, Index);
					if (!Corner)
					{
						continue;
					}
					const float Lean = Centre[1] <= (*Corner)[1] ? 0.1f : -0.1f;
					FRefinedShot* Made = LaunchShot(MyconidShot::Mushroom, *Corner, {FacingX, Lean},
						Every * static_cast<int32>(Index));
					if (Made != nullptr)
					{
						static_cast<FMyconidMushroom*>(Made)->SowDuring(Action());
						Sown.push_back(Made);
					}
				}
			}
			return false;
		}
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x6B);
			}
			if (Start < Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 2);
			}
			return false;
		case 2:
			// It sets them off.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x6C);
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(Level, 3);
			}
			if (ShotPointPosed())
			{
				for (FRefinedShot* Mushroom : Sown)
				{
					if (Mushroom != nullptr)
					{
						static_cast<FMyconidMushroom*>(Mushroom)->SetOff();
					}
				}
			}
			return false;
		case 3:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x6D);
			}
			return AnimationEnded();
		default:
			return false;
		}
	}

	bool FMyconid::SomersaultSteps(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x55);
				VelocityX = Parameters.Float(Parameter::SomersaultStartAcross) * FacingX;
				Body.Ground.VerticalVelocity = Parameters.Float(Parameter::SomersaultStartDown);
			}
			AnimationRate = Parameters.Float(Parameter::SomersaultStartPace);
			if (AnimationEnded())
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x56);
			}
			if ((BodyEvents.Flags & StrikeEvent) != 0)
			{
				Sequence.SetStep(Level, 2);
			}
			return false;
		case 2:
			// Up and over, striking, slowing.
			if (Sequence.OnEntry(Level, true))
			{
				VelocityX = Parameters.Float(Parameter::SomersaultAcross) * FacingX;
				Body.Ground.VerticalVelocity = -Parameters.Float(Parameter::SomersaultUp);
			}
			ObjectFlags[0] |= Object::NoPush;
			AttackId = SomersaultAttack;
			VelocityX = Ease(VelocityX, Parameters.Float(Parameter::SomersaultSlowingAcross));
			Body.Ground.VerticalVelocity = Ease(Body.Ground.VerticalVelocity,
				Parameters.Float(Parameter::SomersaultSlowingDown));
			if (AnimationEnded())
			{
				Sequence.SetStep(Level, 3);
			}
			return false;
		case 3:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x57);
			}
			ObjectFlags[0] |= Object::NoPush;
			VelocityX = Ease(VelocityX, Parameters.Float(Parameter::SomersaultEndSlowingAcross));
			Body.Ground.VerticalVelocity = Ease(Body.Ground.VerticalVelocity,
				Parameters.Float(Parameter::SomersaultEndSlowingDown));
			if (AnimationEnded())
			{
				VelocityX = 0.0f;
				Body.Ground.VerticalVelocity = 0.0f;
				return true;
			}
			return false;
		default:
			return false;
		}
	}

	bool FMyconid::HeelDropSteps(uint32 Level, uint32 Start)
	{
		const auto SlowStart = [this]
		{
			VelocityX = Ease(VelocityX, Parameters.Float(Parameter::HeelStartSlowingAcross));
			Body.Ground.VerticalVelocity = Ease(Body.Ground.VerticalVelocity,
				Parameters.Float(Parameter::HeelStartSlowingDown));
		};
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// It rises, slowing, until its heel's charge flashes.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x58);
				VelocityX = Parameters.Float(Parameter::HeelStartAcross) * FacingX;
				Body.Ground.VerticalVelocity = -Parameters.Float(Parameter::HeelStartUp);
			}
			AnimationRate = Parameters.Float(Parameter::HeelStartPace);
			SlowStart();
			if (const auto Heel = BoxCorner(ChargeBox, 0))
			{
				if (FStageEffect* Flash = RaiseCommonEffect(ChargeFlash))
				{
					Flash->Layer = 4;
					Flash->Place = *Heel;
				}
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			SlowStart();
			if (Start < Sequence.Ages()[Level])
			{
				VelocityX = 0.0f;
				Body.Ground.VerticalVelocity = 0.0f;
				Sequence.SetStep(Level, 2);
			}
			return false;
		case 2:
			// Down onto its target, striking.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x59);
				VelocityX = Parameters.Float(Parameter::HeelAcross) * FacingX;
				Body.Ground.VerticalVelocity = Parameters.Float(Parameter::HeelDown);
			}
			ObjectFlags[0] |= Object::NoPush;
			VelocityX = Ease(VelocityX, Parameters.Float(Parameter::HeelSlowingAcross));
			Body.Ground.VerticalVelocity = Ease(Body.Ground.VerticalVelocity,
				Parameters.Float(Parameter::HeelSlowingDown));
			AttackId = HeelAttack;
			if (AnimationEnded())
			{
				Sequence.SetStep(Level, 3);
			}
			return false;
		case 3:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x5A);
				VelocityX = 0.0f;
				Body.Ground.VerticalVelocity = 0.0f;
			}
			return AnimationEnded();
		default:
			return false;
		}
	}

	bool FMyconid::KickSteps(uint32 Start)
	{
		constexpr uint32 Level = 1;
		ObjectFlags[0] |= Object::NoPush;
		const auto SlowStart = [this]
		{
			VelocityX = Ease(VelocityX, Parameters.Float(Parameter::KickStartSlowingAcross));
			Body.Ground.VerticalVelocity = Ease(Body.Ground.VerticalVelocity,
				Parameters.Float(Parameter::KickStartSlowingDown));
		};
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// Back and up, slowing.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x5B);
				VelocityX = -(Parameters.Float(Parameter::KickStartAcross) * FacingX);
				Body.Ground.VerticalVelocity = -Parameters.Float(Parameter::KickStartUp);
			}
			SlowStart();
			if (BodySprite.MainTrackTurnedBack())
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			SlowStart();
			if (Start < Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 2);
			}
			return false;
		case 2:
			// Down ahead at its kick's pace, striking, until it lands.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x5C);
				const float Facing = FacingX;
				const float Length = std::sqrt(Facing * Facing + 0.8f * 0.8f);
				if (Least <= Length)
				{
					const float Share = Parameters.Float(Parameter::KickSpeed) / Length;
					VelocityX = Facing * Share;
					Body.Ground.VerticalVelocity = Share * 0.8f;
				}
				else
				{
					VelocityX = 0.0f;
					Body.Ground.VerticalVelocity = 0.0f;
				}
			}
			AttackId = KickAttack;
			if (Grounded())
			{
				Sequence.SetStep(Level, 3);
			}
			return false;
		case 3:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x5D);
			}
			ObjectFlags[0] = (ObjectFlags[0] & ~Object::Floating) | Object::OwnMotion;
			Drag = 0.0f;
			EaseSpeeds(Parameters.Float(Parameter::KickSlowing));
			if (AnimationEnded())
			{
				VelocityX = 0.0f;
				Body.Ground.VerticalVelocity = 0.0f;
				return true;
			}
			return false;
		default:
			return false;
		}
	}

	bool FMyconid::WhipSteps()
	{
		constexpr uint32 Level = 1;
		// Each lash at its own pace forward (the last back), slowing, striking; between them its poses played out.
		const auto Lash = [this](int32 Pose, std::size_t Speed, std::size_t Slowing, int32 Attack, bool bBack)
		{
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(Pose);
				const float Across = Parameters.Float(Speed) * FacingX;
				VelocityX = bBack ? -Across : Across;
			}
			if (bBack)
			{
				ObjectFlags[0] |= Object::NoPush;
			}
			else
			{
				ObjectFlags[1] |= Object1::Weightless;
			}
			VelocityX = Ease(VelocityX, Parameters.Float(Slowing));
			AttackId = Attack;
		};
		const auto Next = [this](uint16 Step)
		{
			if (AnimationEnded())
			{
				Sequence.SetStep(Level, Step);
			}
		};
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(0x5E);
			}
			Next(1);
			return false;
		case 1:
			Lash(0x5F, Parameter::WhipSpeed1, Parameter::WhipSlowing1, WhipAttacks[0], false);
			Next(2);
			return false;
		case 2:
			Lash(0x62, Parameter::WhipSpeed2, Parameter::WhipSlowing2, WhipAttacks[1], false);
			Next(3);
			return false;
		case 3:
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(0x64);
			}
			AnimationRate = Parameters.Float(Parameter::WhipPace3);
			Next(4);
			return false;
		case 4:
			Lash(0x65, Parameter::WhipSpeed3, Parameter::WhipSlowing3, WhipAttacks[2], false);
			Next(5);
			return false;
		case 5:
			Lash(0x68, Parameter::WhipSpeed4, Parameter::WhipSlowing4, WhipAttacks[3], true);
			Next(6);
			return false;
		case 6:
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(0x69);
			}
			ObjectFlags[0] |= Object::NoPush;
			VelocityX = Ease(VelocityX, Parameters.Float(Parameter::WhipSlowing4));
			if (AnimationEnded())
			{
				VelocityX = 0.0f;
				Body.Ground.VerticalVelocity = 0.0f;
				return true;
			}
			return false;
		default:
			return false;
		}
	}

	void FMyconid::HeartsAction()
	{
		if (AttackSequence(1.0f, 0.0f, 0.5f, 1, 0x4E, 0x4F, 0x50, -1, -1, false))
		{
			EndAction(0);
		}
		if (!ShotPointPosed())
		{
			return;
		}
		// A heart at its target (another kind for a man: Cornelius or Oswald).
		int32 Kind = MyconidShot::Heart;
		if (Engaged != nullptr && Engaged->IsPlayer() && (Engaged->Variant | 2) == 3)
		{
			Kind = MyconidShot::ManHeart;
		}
		if (const auto Mouth = BoxCorner(ShotBox, 0))
		{
			LaunchShot(Kind, *Mouth, {FacingX, 0.0f});
		}
	}

	bool FMyconid::CounterStep(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
		{
			int32 Next = 1;
			if (Variant == Giant)
			{
				constexpr int32 Choices[] = {5, 6};
				constexpr int32 Weights[] = {0x9999, 0x6666};
				Next = Combat::WeightedPick(Random, Choices, Weights, 0xFFFF);
			}
			else if (Variant == Floating)
			{
				constexpr int32 Choices[] = {2, 3, 4};
				constexpr int32 Weights[] = {0x4CCC, 0x4CCC, 0x4CCC};
				Next = Combat::WeightedPick(Random, Choices, Weights, 0xE664);
			}
			Sequence.SetStep(Level, static_cast<uint16>(Next));
			return false;
		}
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				// At its target's centre, or (none) 500 straight above it.
				Point = {Body.Motion.Position[0], Body.Motion.Position[1] - 500.0f};
				if (Engaged != nullptr && Engaged->CanBeTargeted())
				{
					Point = Engaged->DamageCentre();
				}
			}
			return RocketDiveSteps(Level + 1, Point, static_cast<uint32>(Parameters.Float(Parameter::CounterDiveStart)));
		case 2:
			AnimationRate = Parameters.Float(Parameter::WhipCounterPace);
			AttackId = WhipCounterAttack;
			return AttackSequence(1.0f, 0.0f, 0.5f, Level + 1, 0x61, 0x62, 0x63, -1, -1, false);
		case 3:
			return SomersaultSteps(Level + 1);
		case 4:
			return HeelDropSteps(Level + 1, static_cast<uint32>(Parameters.Float(Parameter::HeelStart)));
		case 5:
			AttackId = UpperAttack;
			return AttackSequence(1.0f, 0.0f, 0.5f, Level + 1, 0xAF, 0xB0, 0xB1, 0, -1, false);
		case 6:
			return StampSteps(Level + 1, 0, 1);
		default:
			return false;
		}
	}
}
