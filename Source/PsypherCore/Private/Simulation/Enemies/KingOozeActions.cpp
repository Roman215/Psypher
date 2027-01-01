#include "Simulation/Enemies/KingOoze.h"

#include "Simulation/Combat/DownKinds.h"
#include "Simulation/Effects/StageEffects.h"
#include "Simulation/Enemies/KingOozeParameters.h"
#include "Simulation/Enemies/Ooze.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Shots/RefinedShot.h"

namespace Psypher
{
	using namespace ObjectFlags;
	namespace Parameter = KingOozeParameter;

	namespace
	{
		/** Its hand or mouth: the box its waves and its effects leave from. */
		constexpr uint32 HandBox = 3;
		/** Its attacks, each the first of its three sizes' (its leap's alone its own). */
		constexpr int32 LungeAttack = 0x2F6, RollAttack = 0x2F9, SwallowAttack = 0x2FC, ChewAttack = 0x2FF,
			FallAttack = 0x302, LandAttack = 0x305, StampAttack = 0x308, SlamAttack = 0x30B, PunchAttack = 0x311,
			GrabAttack = 0x314, ThrowAttack = 0x317, RushAttack = 0x31A, ReboundAttack = 0x31D, SettleAttack = 0x320;
		/** The pose its grab holds a body up in. */
		constexpr int32 HeldUp = 0x44;
		/** Holding, it keeps the body where it stands (inside itself), not at a hand; the body held takes no reaction. */
		/** It meets no wall. */
		constexpr uint32 PassesWalls = 1u << 5;
	}

	void FKingOoze::ClassAction(uint16 Number)
	{
		switch (Number)
		{
		case KingOozeAction::Leap:
			LeapSteps();
			break;
		case KingOozeAction::Bounds:
			BoundsSteps();
			break;
		case KingOozeAction::Lunge:
			LungeSteps(0x20);
			break;
		case KingOozeAction::HighLunge:
			LungeSteps(0x24);
			break;
		case KingOozeAction::Bite:
			if (RollSteps(1, RollAttack, false))
			{
				EndAction(0);
			}
			break;
		case KingOozeAction::Stamp:
			StampSteps();
			break;
		case KingOozeAction::Slam:
			SlamSteps();
			break;
		case KingOozeAction::Punches:
			PunchesSteps();
			break;
		case KingOozeAction::Swallow:
			if (RollSteps(1, SwallowAttack, true))
			{
				EndAction(0);
			}
			break;
		case KingOozeAction::Grab:
			GrabSteps();
			break;
		case KingOozeAction::Absorb:
			AbsorbSteps();
			break;
		case KingOozeAction::Rushes:
			RushesSteps();
			break;
		case KingOozeAction::Send:
			if (100 <= Sequence.Ages()[1])
			{
				EndAction(0);
			}
			break;
		case KingOozeAction::Rebound:
			ReboundSteps();
			break;
		default:
			break;
		}
	}

	void FKingOoze::RaiseAtHand(int32 Animation)
	{
		if (!ShotPointPosed())
		{
			return;
		}
		if (const std::optional<std::array<float, 2>> Hand = BoxCorner(HandBox, 0))
		{
			if (FStageEffect* Effect = RaiseOwnEffect(Animation))
			{
				Effect->Place = *Hand;
			}
		}
	}

	void FKingOoze::LeapSteps()
	{
		// Onto its point, ahead of the way its target faces, in so many frames.
		ObjectFlags[0] |= Object::PassesCeilings | Object::NoPush;
		const float Pull = Parameters.Float(Parameter::LeapGravity) * DrawScale[0];
		const FRefinedObject& Faced = Engaged != nullptr ? *Engaged : static_cast<const FRefinedObject&>(*this);
		const std::array<float, 2> Goal{Parameters.Float(Parameter::LeapAhead) * Faced.Facing() + Point[0], Point[1]};
		const std::array<float, 2> Sent = LeapSpeedInFrames(Pull, Body.Motion.Position, Goal,
			static_cast<uint32>(static_cast<int64>(Parameters.Float(Parameter::LeapFrames))));
		if (RollSwing(Pull, 1, 10016, 10017, 10018, 10020, Sent, FallAttack, FallAttack, LandAttack, false))
		{
			EndAction(0);
		}
	}

	void FKingOoze::BoundsSteps()
	{
		ObjectFlags[0] |= Object::PassesCeilings | Object::OwnMotion | Object::NoPush;
		Gravity = Parameters.Float(Parameter::BoundGravity + static_cast<std::size_t>(Size));
		bool bToward = true, bFaces = false;
		if (Engaged != nullptr && Engaged->CanBeTargeted())
		{
			const float Side = SideOf(Body.Motion.Position[0], Engaged->Body.Motion.Position[0]);
			bFaces = (0.0f < Side && 0.0f < FacingX) || (Side < 0.0f && FacingX < 0.0f);
			bToward = !NotFacing(Engaged);
		}
		const auto Bound = [this]
		{
			VelocityX = BoundSpeed[0];
			Body.Ground.VerticalVelocity = BoundSpeed[1];
		};
		switch (Sequence.Steps()[1])
		{
		case 0:
			// Crouching, then sent off its target's way.
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(0xA);
			}
			if (AnimationEnded())
			{
				Bound();
				if ((!bToward && 0.0f < FacingX) || (FacingX < 0.0f && bFaces))
				{
					VelocityX = -VelocityX;
				}
				Sequence.SetStep(1, 1);
			}
			break;
		case 1:
			// Rising, through every floor.
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(0xB);
			}
			ObjectFlags[0] |= Object::Rising | Object::PassesFloors;
			if (0.0f <= Body.Ground.VerticalVelocity)
			{
				Sequence.SetStep(1, 2);
			}
			break;
		case 2:
			// Falling, striking once fast enough, until it lands.
			if (Sequence.OnEntry(1, true))
			{
				ChangeAnimation(0xC);
			}
			if (10.0f <= Body.Ground.VerticalVelocity)
			{
				AttackId = BySize(FallAttack);
			}
			if (Grounded())
			{
				++BoundsMade;
				Sequence.SetStep(1, BoundsMade < BoundCount ? 3 : 4);
			}
			break;
		case 3:
			// Landed, turned about when its target lies behind it; sent off again.
			if (Sequence.OnEntry(1, true))
			{
				if (Size != Smallest && Objects != nullptr)
				{
					Objects->Camera().Sequence.Shake.QueuePreset(ECameraShakeAxis::Vertical, Size == Largest ? 1 : 0);
				}
				if (bFaces)
				{
					SetAnimation(0xE);
				}
				else
				{
					SetAnimation(0xF);
					FacingX = -FacingX;
				}
			}
			AttackId = BySize(LandAttack);
			if (AnimationEnded())
			{
				ObjectFlags[0] |= Object::Rising | Object::PassesFloors;
				Bound();
				VelocityX = VelocityX * FacingX;
				Sequence.SetStep(1, 1);
			}
			break;
		case 4:
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(0xD);
			}
			if (AnimationEnded())
			{
				EndAction(0);
			}
			break;
		default:
			break;
		}
	}

	void FKingOoze::LungeSteps(int32 WindUp)
	{
		AttackId = BySize(LungeAttack);
		if (AttackSequence(1.0f, 0.0f, 0.5f, 1, WindUp, WindUp + 1, WindUp + 2, -1, -1, false))
		{
			EndAction(0);
		}
	}

	bool FKingOoze::RollSteps(uint32 Level, int32 Attack, bool bSwallow)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x18);
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
		{
			// Rolling on, faster and faster.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x19);
				VelocityX = Parameters.Float(Parameter::RollGain) * FacingX / DrawScale[0];
			}
			AttackId = BySize(Attack);
			VelocityX = Gain(VelocityX, Parameters.Float(Parameter::RollGain) / DrawScale[0],
				Parameters.Float(Parameter::RollSpeed) / DrawScale[0]);
			const auto Frames = [this](std::size_t Index)
			{
				return static_cast<uint32>(static_cast<int64>(Parameters.Float(Index)));
			};
			const uint32 Age = Sequence.Ages()[Level];
			if (Age <= Frames(bSwallow ? Parameter::SwallowRollLeast : Parameter::BiteRollLeast))
			{
				return false;
			}
			if (Age <= Frames(bSwallow ? Parameter::SwallowRollMost : Parameter::BiteRollMost)
				&& (bSwallow || (!TargetInZone(Engaged, 0) && TargetInZone(Engaged, 1))))
			{
				return false;
			}
			Sequence.SetStep(Level, 2);
			return false;
		}
		case 2:
			AttackId = BySize(LungeAttack);
			return AttackSequence(1.0f, Parameters.Float(Parameter::BiteSpeed) / DrawScale[0],
				Parameters.Float(Parameter::BiteSlowing) / DrawScale[0], Level + 1, -1, 0x1A, 0x1B, -1, -1, false);
		default:
			return false;
		}
	}

	void FKingOoze::StampSteps()
	{
		switch (Sequence.Steps()[1])
		{
		case 0:
			if (Sequence.OnEntry(1, true))
			{
				SetVelocity({0.0f, 0.0f});
			}
			if (PlayToEnd(2, 0x5C))
			{
				Sequence.SetStep(1, 1);
			}
			break;
		case 1:
			AttackId = BySize(StampAttack);
			if (PlayToEnd(2, 0x5D))
			{
				Sequence.SetStep(1, 2);
			}
			break;
		case 2:
			if (PlayToEnd(2, 0x5E))
			{
				EndAction(0);
			}
			break;
		default:
			break;
		}
	}

	void FKingOoze::SlamSteps()
	{
		switch (Sequence.Steps()[1])
		{
		case 0:
			if (Sequence.OnEntry(1, true))
			{
				SetVelocity({0.0f, 0.0f});
			}
			if (PlayToEnd(2, 0x39))
			{
				Sequence.SetStep(1, 1);
			}
			break;
		case 1:
			AttackId = BySize(SlamAttack);
			if (PlayToEnd(2, 0x3A))
			{
				Sequence.SetStep(1, 2);
			}
			// As its hand comes down: a splash, its wave sent out, the larger two shaking the view.
			if (const std::optional<std::array<float, 2>> Hand = ShotPointPosed() ? BoxCorner(HandBox, 0) : std::nullopt)
			{
				RaiseAtHand(0x3C);
				if (FRefinedShot* Wave = LaunchShot(KingOozeShot::Wave + Size, *Hand, {FacingX, 0.0f}))
				{
					Wave->Rescale(DrawScale);
				}
				if (Size != Smallest && Objects != nullptr)
				{
					Objects->Camera().Sequence.Shake.QueuePreset(ECameraShakeAxis::Vertical, Size == Largest ? 1 : 0);
				}
			}
			break;
		case 2:
			if (PlayToEnd(2, 0x3B))
			{
				EndAction(0);
			}
			break;
		default:
			break;
		}
	}

	void FKingOoze::PunchesSteps()
	{
		AttackId = BySize(PunchAttack);
		// Its first punch wound up, then one hand's and the other's by turns, each wound up out of the last, until it has
		// made as many as it makes; each hand's has a way to end it.
		struct FPunch
		{
			int32 Animation, Next, Last;
		};
		constexpr int32 Ends = -1;
		constexpr FPunch Steps[] = {{0x4E, 1, 1}, {0x4F, 4, 7}, {0x54, 3, 3}, {0x55, 4, 7}, {0x51, 5, 5}, {0x52, 2, 6},
			{0x53, Ends, Ends}, {0x50, Ends, Ends}};
		const uint16 Step = Sequence.Steps()[1];
		if (std::size(Steps) <= Step)
		{
			return;
		}
		if (Step == 0)
		{
			AnimationRate = Parameters.Float(Parameter::PunchRate);
		}
		const FPunch& Punch = Steps[Step];
		if (!PlayToEnd(2, Punch.Animation))
		{
			return;
		}
		if (Punch.Next == Ends)
		{
			EndAction(0);
			return;
		}
		const bool bStruck = Punch.Next != Punch.Last;
		PunchesMade += bStruck ? 1 : 0;
		Sequence.SetStep(1, static_cast<uint16>(bStruck && PunchCount <= PunchesMade ? Punch.Last : Punch.Next));
	}

	void FKingOoze::GrabSteps()
	{
		switch (Sequence.Steps()[1])
		{
		case 0:
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(HeldUp);
			}
			AnimationRate = Parameters.Float(Parameter::GrabRate);
			ObjectFlags[2] |= Object2::HoldsStill;
			AttackId = BySize(GrabAttack);
			if (AnimationEnded())
			{
				Sequence.SetStep(1, 1);
			}
			break;
		case 1:
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(0x47);
			}
			if (AnimationEnded())
			{
				EndAction(0);
			}
			break;
		default:
			break;
		}
	}

	bool FKingOoze::HoldStep(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// Caught in its grab it is thrown; in its jaws, chewed.
			Sequence.SetStep(Level, BodySprite.Animation == HeldUp ? 2 : 1);
			return false;
		case 1:
			return ChewSteps(Level + 1);
		case 2:
			return ThrowSteps(Level + 1);
		default:
			return false;
		}
	}

	bool FKingOoze::ChewSteps(uint32 Level)
	{
		ObjectFlags[2] |= Object2::HoldsAtPlace | Object2::HoldsStill;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x1C);
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(0x1D);
			}
			AttackId = BySize(ChewAttack);
			if (Parameters.Float(Parameter::HoldFrames) < static_cast<float>(Sequence.Ages()[Level]))
			{
				ReleaseHeld(0.0f, DownKinds::Launch(Parameters, 1));
				Sequence.SetStep(Level, 2);
			}
			return false;
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(0x1E);
			}
			return AnimationEnded();
		default:
			return false;
		}
	}

	bool FKingOoze::ThrowSteps(uint32 Level)
	{
		ObjectFlags[2] |= Object2::HoldsStill;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true) && BodySprite.Animation != HeldUp)
			{
				Sequence.SetStep(Level, 1);
			}
			RaiseAtHand(0x3E);
			if (AnimationEnded())
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x45);
			}
			AttackId = BySize(ThrowAttack);
			RaiseAtHand(0x3C);
			if (AnimationEnded())
			{
				ReleaseHeld(0.0f, DownKinds::Launch(Parameters, 1));
				Sequence.SetStep(Level, 2);
			}
			return false;
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x46);
			}
			return AnimationEnded();
		default:
			return false;
		}
	}

	void FKingOoze::AbsorbSteps()
	{
		switch (Sequence.Steps()[1])
		{
		case 0:
		{
			// Open while any it called is on its way or going in.
			if (Sequence.OnEntry(1, true))
			{
				bTookOoze = false;
				ChangeAnimation(10000);
			}
			const bool bAnyComes = std::ranges::any_of(ToAbsorb, [](const FOoze* Ooze)
			{
				return Ooze->Action() == ObjectAction::Vanishing || Ooze->Action() == OozeAction::Absorbed
					|| Ooze->Call() == FOoze::ECall::IntoKing;
			});
			if (!bAnyComes)
			{
				EndAction(0);
			}
			else if (bTookOoze)
			{
				Sequence.SetStep(1, 1);
			}
			break;
		}
		case 1:
			// Taking one in.
			if (std::exchange(bTookOoze, false))
			{
				SetAnimation(0x3D);
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(1, 0);
			}
			break;
		default:
			break;
		}
	}

	void FKingOoze::RushesSteps()
	{
		switch (Sequence.Steps()[1])
		{
		case 0:
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(0x18);
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(1, 1);
			}
			break;
		case 1:
			if (RushCount <= RushesMade)
			{
				EndAction(0);
				break;
			}
			++RushesMade;
			Sequence.SetStep(1, 2);
			break;
		case 2:
			AttackId = BySize(RushAttack);
			if (AttackSequence(1.0f, Parameters.Float(Parameter::RushSpeed) / DrawScale[0],
				Parameters.Float(Parameter::RushSlowing) / DrawScale[0], 2, -1, 0x1A, 0x1B, -1, -1, false))
			{
				Sequence.SetStep(1, 1);
			}
			break;
		default:
			break;
		}
	}

	void FKingOoze::ReboundSteps()
	{
		ObjectFlags[0] |= Object::PassesCeilings | PassesWalls | Object::Rising | Object::OwnMotion | Object::NoPush;
		// Slower by a share for each bounce, across and up alike.
		float Speed = Parameters.Float(Parameter::ReboundSpeed);
		const float Share = Parameters.Float(Parameter::ReboundShare);
		for (int32 Index = 0; Index < Bounces; ++Index)
		{
			Speed = Share * Speed;
		}
		const float Friction = Parameters.Float(Parameter::ReboundDrag);
		Gravity = Parameters.Float(Parameter::ReboundGravity);
		float& Falling = Body.Ground.VerticalVelocity;
		constexpr float Heavy = 0.3f;
		switch (Sequence.Steps()[1])
		{
		case 0:
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(0x16);
				VelocityX = ReboundWay * Speed;
				Falling = -Speed;
				FacingX = ReboundWay;
			}
			Sequence.SetStep(1, 1);
			return;
		case 1:
		{
			AttackId = BySize(ReboundAttack);
			if (Objects == nullptr)
			{
				return;
			}
			const FStrikeBox Box = Boxes().Kinds[StrikeKind::Body].At(Body.Motion.Position[0], Body.Motion.Position[1]);
			const FStageCameraPose View = Objects->Camera().Pose();
			switch (Sequence.Steps()[2])
			{
			case 0:
				// Up, until it meets the view's top.
				ObjectFlags[0] |= Object::Rising;
				if (Box.Y0 < -224.0f / View.Zoom + View.Y)
				{
					Sequence.SetStep(2, 1);
				}
				break;
			case 1:
				if (Sequence.OnEntry(2, true))
				{
					Falling = 0.0f;
					ChangeAnimation(0x13);
				}
				if (AnimationEnded())
				{
					ChangeAnimation(0x17);
					Falling = Speed;
					++Bounces;
					Sequence.SetStep(2, 2);
				}
				break;
			case 2:
				// Down, until it lands, or the view's bottom throws it up again.
				if (Grounded())
				{
					++Bounces;
					Sequence.SetStep(1, Bounces < MostBounces ? 2 : (HitPoints == 0 ? 4 : 3));
				}
				else if (Bounces < MostBounces && 224.0f / View.Zoom + View.Y < Box.Y1)
				{
					ChangeAnimation(0x16);
					Falling = -Speed;
					++Bounces;
					Sequence.SetStep(2, 0);
				}
				break;
			default:
				break;
			}
			// Off the view's sides, turned about.
			const bool bOffLeft = VelocityX < 0.0f && NearerX(View.X, Box.X0) < -400.0f / View.Zoom + View.X;
			const bool bOffRight = 0.0f < VelocityX && 400.0f / View.Zoom + View.X < NearerX(View.X, Box.X1);
			if (bOffLeft || bOffRight)
			{
				FacingX = bOffLeft ? 1.0f : -1.0f;
				VelocityX = 0.0f;
				ChangeAnimation(0.0f <= Falling ? 0x12 : 0x11);
			}
			if (AnimationEnded() && (BodySprite.Animation == 0x11 || BodySprite.Animation == 0x12))
			{
				ChangeAnimation(BodySprite.Animation == 0x12 ? 0x17 : 0x16);
				VelocityX = Speed * FacingX;
				++Bounces;
			}
			break;
		}
		case 2:
			// Off the ground.
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(0x10);
			}
			AttackId = BySize(SettleAttack);
			Drag = Friction;
			if (AnimationEnded())
			{
				VelocityX = Speed * FacingX;
				Falling = -Speed;
				SetAnimation(0x16);
				Sequence.SetStep(1, 1);
			}
			break;
		case 3:
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(0xD);
			}
			AttackId = BySize(SettleAttack);
			Gravity = Heavy;
			Drag = Friction;
			if (AnimationEnded())
			{
				EndAction(0);
			}
			break;
		case 4:
			// Spent, its last.
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(0x33);
			}
			Gravity = Heavy;
			Drag = Friction;
			if (AnimationEnded())
			{
				Request(ObjectAction::Death);
			}
			break;
		default:
			break;
		}
	}
}
