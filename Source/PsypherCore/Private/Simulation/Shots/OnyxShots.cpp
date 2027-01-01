#include "Simulation/Shots/OnyxShots.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Enemies/Onyx.h"
#include "Simulation/Enemies/OnyxParameters.h"
#include "Simulation/Math/TableArctangent.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/RefinedSpriteEvents.h"
#include "Simulation/StageCameraShake.h"

#include <algorithm>
#include <cmath>

namespace Psypher
{
	using namespace ObjectFlags;
	namespace Parameter = OnyxParameter;

	namespace
	{
		/** A fist's attacks: in flight, dashing, rising, slamming down and landing. */
		constexpr int32 FlightAttack = 0x433, DashAttack = 0x434, RiseAttack = 0x435, SlamAttack = 0x436,
			SlamLandingAttack = 0x437;
		/** A seed's flare's attack, and its wall's. */
		constexpr int32 FlareAttack = 0x431, WallAttack = 0x432;
		/** The colour of a fist's after-images in its dash. */
		constexpr uint32 DashImageColour = 0xC0FF2020u;
		constexpr float RadiansPerDegree = 0.017453292f;
	}

	void FOnyxBullet::OnStruck()
	{
		LaunchShot(OnyxShot::BulletBurst, Body.Motion.Position, {FacingX, 0.0f}, 0);
	}

	void FOnyxBullet::OnLanding()
	{
		if (Objects != nullptr && Grounded() && !Body.Ground.PreviouslyGrounded)
		{
			Objects->Camera().Sequence.Shake.QueuePreset(ECameraShakeAxis::Vertical, 0);
		}
		LaunchShot(OnyxShot::BulletFire, Body.Motion.Position, {FacingX, 0.0f}, 0);
	}

	void FOnyxBullet::VanishStep()
	{
		if (Sequence.OnEntry(0))
		{
			LaunchShot(OnyxShot::BulletBurst, Body.Motion.Position, {FacingX, 0.0f}, 0);
		}
		FRefinedShot::VanishStep();
	}

	void FOnyxBullet::DressShot(int32 Kind, FShotLook& Look)
	{
		if (Kind == OnyxShot::BulletFire)
		{
			// One of Onyx's two fires (a draw), each with its ending.
			const int32 Fire = Combat::RandomBelow(Random, 100) < 50 ? 2 : 0;
			Look = FShotLook{};
			Look.Animations = &Animations;
			Look.Poses[3] = 0x86 + Fire;
			Look.Poses[7] = 0x87 + Fire;
		}
		else if (Kind == OnyxShot::BulletBurst)
		{
			Look = FShotLook{};
			Look.Animations = &Animations;
			Look.Poses[3] = 0x9F;
		}
	}

	FOnyxSeed::FOnyxSeed(int32 Kind, FRefinedObject& InOwner, const FShotLook& InLook, std::array<float, 2> Place,
		std::array<float, 2> Direction, int32 InDelay)
		: FRefinedShot(Kind, InOwner, InLook, Place, Direction, InDelay)
	{
		bSuppliesStageCollision = true;
	}

	void FOnyxSeed::LandedStep()
	{
		constexpr uint32 Level = 1;
		const uint16 Step = Sequence.Steps()[Level];
		if (Step == 0)
		{
			// Rooted: still, upright, no longer turned along a flight, its base.
			if (Sequence.OnEntry(Level, true))
			{
				DrawTurn = 0.0f;
				VelocityX = 0.0f;
				Body.Ground.VerticalVelocity = 0.0f;
				ShotFlags() &= ~0x2u;
				SetAnimation(0x8C);
			}
			if (static_cast<uint32>(Parameters.Int(Parameter::WallBaseFrames)) <= Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 1);
			}
			return;
		}
		if (Step != 1)
		{
			return;
		}
		// Flaring; Onyx gone, it goes. Its time out, Onyx raises his wall there.
		StrikeWith(FlareAttack);
		if (Sequence.OnEntry(Level, true))
		{
			SetAnimation(0x8D);
		}
		const FRefinedObject* Raiser = Owner();
		if (Raiser != nullptr && Raiser->ObjectType != FOnyx::Type)
		{
			GoUnlessGoing();
			return;
		}
		if (static_cast<uint32>(Parameters.Int(Parameter::WallFireFrames)) <= Sequence.Ages()[Level])
		{
			if (Raiser != nullptr)
			{
				LaunchAsOwner(OnyxShot::Wall, Body.Motion.Position, {FacingX, 0.0f});
			}
			bTaskEnded = true;
		}
	}

	FOnyxWall::FOnyxWall(int32 Kind, FRefinedObject& InOwner, const FShotLook& InLook, std::array<float, 2> Place,
		std::array<float, 2> Direction, int32 InDelay)
		: FRefinedShot(Kind, InOwner, InLook, Place, Direction, InDelay)
	{
		bSuppliesStageCollision = true;
	}

	void FOnyxWall::Fly()
	{
		constexpr uint32 Level = 1;
		StrikeWith(WallAttack);
		if (Sequence.OnEntry(Level, true))
		{
			SetAnimation(0x8F);
		}
		const FRefinedObject* Raiser = Owner();
		if (Raiser != nullptr && Raiser->ObjectType != FOnyx::Type)
		{
			Request(ShotAction::Spent);
		}
		if (static_cast<uint32>(Parameters.Int(Parameter::WallFrames)) <= Sequence.Ages()[Level])
		{
			Request(ShotAction::Spent);
		}
	}

	void FOnyxWall::SpentStep()
	{
		// It crumbles, struck down or its time out.
		if (Sequence.OnEntry(1, true))
		{
			SetAnimation(0x90);
		}
		if (AnimationEnded())
		{
			bTaskEnded = true;
		}
	}

	FOnyxFist::FOnyxFist(int32 Kind, FRefinedObject& InOwner, const FShotLook& InLook, std::array<float, 2> Place,
		std::array<float, 2> Direction, int32 InDelay)
		: FRefinedShot(Kind, InOwner, InLook, Place, Direction, InDelay)
	{
		SetSpriteCount(2);
	}

	int32 FOnyxFist::OwnPose(int32 First) const
	{
		return Kind() == OnyxShot::FirstFist ? First : First + 1;
	}

	void FOnyxFist::LogicPass()
	{
		// As it appears, its own pose.
		if (!bPosed)
		{
			bPosed = true;
			ChangeAnimation(OwnPose(0x91));
		}
		FRefinedShot::LogicPass();
	}

	void FOnyxFist::Forget(const FRefinedObject& Gone)
	{
		FRefinedShot::Forget(Gone);
		if (Target == &Gone)
		{
			Target = nullptr;
		}
	}

	void FOnyxFist::ClassStep()
	{
		// Its jet: none as it goes; else by its pose and the share of its frames left, its full flame, then the
		// lesser. (Its least flame, below three tenths, is never shown: the game tests for it only within the test for
		// seven tenths or more.)
		if (Simulation::FSprite* Jet = SpriteAt(1))
		{
			int32 Flame = -1;
			if (StepAction != ShotAction::Vanish)
			{
				const float Share = FramesLeftShare();
				const int32 Pose = BodySprite.Animation;
				if (Pose == 0x97 || Pose == 0x98)
				{
					Flame = Share < 0.7f ? 0x9A : 0x99;
				}
				else if (Pose == 0x91 || Pose == 0x92)
				{
					Flame = Share < 0.7f ? 0x94 : 0x93;
				}
				else
				{
					Flame = 0x93;
				}
			}
			if (Jet->Animation != Flame)
			{
				SetRefinedSpritePose(*Jet, Flame, 0.0f, &ExtraEvents[0]);
			}
			if (StepAction != ShotAction::Vanish)
			{
				Jet->Priority = 2;
			}
		}
		// It shakes the ground as it lands.
		if (Objects != nullptr && Grounded() && !Body.Ground.PreviouslyGrounded)
		{
			Objects->Camera().Sequence.Shake.QueuePreset(ECameraShakeAxis::Vertical, 1);
		}
	}

	void FOnyxFist::SyncSprites()
	{
		// Its jet stands and turns with it, in its own layer.
		if (Simulation::FSprite* Jet = SpriteAt(1))
		{
			CopySpriteState(*Jet, BodySprite, SpritePart::All & ~SpritePart::Layer);
		}
	}

	void FOnyxFist::Fly()
	{
		constexpr uint32 Phase = 1, Part = 2;
		const bool bOut = FramesOut();
		switch (Sequence.Steps()[Phase])
		{
		case 0:
		{
			if (Sequence.OnEntry(Part, true))
			{
				ChangeAnimation(OwnPose(0x91));
				VelocityX = StartSpeed * Heading[0];
				Body.Ground.VerticalVelocity = 0.0f;
			}
			StrikeWith(FlightAttack);
			if (Sequence.Ages()[Part] < 49)
			{
				return;
			}
			if (bOut)
			{
				Sequence.SetStep(Phase, 3);
				return;
			}
			if (Target == nullptr)
			{
				Sequence.SetStep(Phase, 0);
				return;
			}
			if (NotFacing(Target))
			{
				Sequence.SetStep(Phase, Combat::RandomBelow(Random, 100) < 50 ? 1 : 3);
				return;
			}
			const std::array<float, 2>& Place = Body.Motion.Position;
			const std::array<float, 2>& At = Target->Body.Motion.Position;
			const float Across = std::fabs(Place[0] - NearerX(Place[0], At[0]));
			const float Down = std::fabs(Place[1] - At[1]);
			if (Across < 400.0f && Down < 60.0f)
			{
				Sequence.SetStep(Phase, 2);
				return;
			}
			Sequence.SetStep(Phase, 100.0f < Down ? 3 : 0);
			return;
		}
		case 1:
			if (TurnStep(Part))
			{
				Sequence.SetStep(Phase, 0);
			}
			return;
		case 2:
			if (DashStep(Part, 15))
			{
				Sequence.SetStep(Phase, 0);
			}
			return;
		case 3:
			if (RiseStep(Part))
			{
				Sequence.SetStep(Phase, 5);
			}
			return;
		case 4:
			if (SlamStep(Part))
			{
				Sequence.SetStep(Phase, 5);
			}
			return;
		case 5:
			// Above the stage, out of sight and held, until its frames are out or it comes back.
			if (Sequence.OnEntry(Phase, true))
			{
				Body.Motion.Position[1] = Parameters.Float(Parameter::FistRoof);
			}
			ObjectFlags[2] |= Object2::Hidden;
			ObjectFlags[0] |= Object::TwentyFour;
			if (bOut)
			{
				bTaskEnded = true;
				return;
			}
			if (Sequence.Ages()[Phase] < 31)
			{
				return;
			}
			Sequence.SetStep(Phase, Combat::RandomBelow(Random, 100) < 30 ? 4 : 6);
			return;
		case 6:
			if (SwoopStep(Part))
			{
				Sequence.SetStep(Phase, 0);
			}
			return;
		default:
			return;
		}
	}

	bool FOnyxFist::TurnStep(uint32 Level)
	{
		if (Sequence.OnEntry(Level, true))
		{
			// It turns about; its facing is set to the left whichever way it turns.
			ChangeAnimation(OwnPose(0x97));
			FacingX = -1.0f;
			Heading = {-Heading[0], 0.0f};
			if (Target != nullptr)
			{
				const float Speed = Combat::RandomBetween(Random, 1.0f, 1.5f);
				const float Way = Target->Body.Motion.Position[1] < Body.Motion.Position[1] ? -1.0f : 1.0f;
				Body.Ground.VerticalVelocity = Way * Speed;
			}
		}
		VelocityX = Ease(VelocityX, 3.0f, 5.0f);
		return AnimationEnded();
	}

	bool FOnyxFist::DashStep(uint32 Level, uint32 Frames)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(OwnPose(0x91));
			}
			VelocityX = Ease(VelocityX, 5.0f, 5.0f);
			if (std::fabs(VelocityX) <= 5.0f)
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				VelocityX = Heading[0] * 40.0f;
				Body.Ground.VerticalVelocity = 0.0f;
			}
			StrikeWith(DashAttack);
			RaiseAfterImage(Sequence.Ages()[Level], Parameters.Int(Parameter::FistImageEvery),
				Parameters.Int(Parameter::FistImageFrames), Parameters.Int(Parameter::FistImageFade), DashImageColour);
			if (Frames < Sequence.Ages()[Level])
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 2:
			VelocityX = Ease(VelocityX, 5.0f, StartSpeed);
			return std::fabs(VelocityX) <= StartSpeed;
		default:
			return false;
		}
	}

	bool FOnyxFist::RiseStep(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			VelocityX = Ease(VelocityX, 1.0f, 5.0f);
			Body.Ground.VerticalVelocity += -1.0f;
			if (std::fabs(VelocityX) <= 5.0f)
			{
				Sequence.NextStep(Level);
			}
			break;
		case 1:
			VelocityX = Ease(VelocityX, 1.0f, 0.0f);
			Body.Ground.VerticalVelocity += -5.0f;
			StrikeWith(RiseAttack);
			if ((Body.Motion.ContactFlags & Contact::AboveView) != 0)
			{
				return true;
			}
			break;
		default:
			break;
		}
		DrawTurn = Simulation::VectorAngle(Velocity(), FacingX, DrawTurn);
		return false;
	}

	bool FOnyxFist::SlamStep(uint32 Level)
	{
		const auto TurnDown = [this] { DrawTurn = Simulation::VectorAngle({0.0f, 1.0f}, FacingX, DrawTurn); };
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// Above its target, held a moment.
			if (Sequence.OnEntry(Level, true) && Target != nullptr)
			{
				Body.Motion.Position[0] = Target->Body.Motion.Position[0];
			}
			ObjectFlags[0] |= Object::TwentyFour;
			if (30 < Sequence.Ages()[Level])
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				VelocityX = 0.0f;
				Body.Ground.VerticalVelocity = 40.0f;
			}
			ObjectFlags[0] &= ~Object::Rising;
			StrikeWith(SlamAttack);
			DrawTurn = Simulation::VectorAngle(Velocity(), FacingX, DrawTurn);
			if (Grounded())
			{
				// Waves either way along the ground, each further and later.
				const float Spacing = Parameters.Float(Parameter::FistWaveSpacing);
				const float Step = Parameters.Float(Parameter::FistWaveStep);
				const int32 Count = Parameters.Int(Parameter::FistWaves);
				const int32 Wait = Parameters.Int(Parameter::FistWaveDelay);
				LaunchGroundRow(OnyxShot::FistWave, Body.Motion.Position, Spacing, Step, 1.0f, 0.0f, Count, 0, Wait, 1);
				LaunchGroundRow(OnyxShot::FistWave, Body.Motion.Position, -Spacing, Step, 1.0f, 0.0f, Count, 0, Wait, 1);
				Sequence.NextStep(Level);
			}
			return false;
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				SetVelocity({0.0f, 0.0f});
				ShakeFor(10);
			}
			StrikeWith(SlamLandingAttack);
			TurnDown();
			if (10 < Sequence.Ages()[Level])
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 3:
			if (Sequence.OnEntry(Level, true))
			{
				VelocityX = 0.0f;
				Body.Ground.VerticalVelocity = -40.0f;
			}
			TurnDown();
			return (Body.Motion.ContactFlags & Contact::AboveView) != 0;
		default:
			return false;
		}
	}

	bool FOnyxFist::SwoopStep(uint32 Level)
	{
		StrikeWith(FlightAttack);
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				// To one side of its target (or of Onyx, or of itself), well off, heading back in.
				const float Side = Combat::RandomBelow(Random, 100) < 50 ? -1.0f : 1.0f;
				const FRefinedObject* About = Target != nullptr ? Target : Owner();
				const float From = About != nullptr ? About->Body.Motion.Position[0]
					: Side * 300.0f + Body.Motion.Position[0];
				const float Off = Combat::RandomBetween(Random, 1000.0f, 1200.0f);
				Body.Motion.Position[0] = NearerX(Body.Motion.Position[0], From - Off * Side);
				VelocityX = Side * 0.1f;
				FacingX = Side;
				Heading = {Side, 1.0f};
			}
			ObjectFlags[0] |= Object::TwentyFour;
			if (30 < Sequence.Ages()[Level])
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				Body.Ground.VerticalVelocity = Combat::RandomBetween(Random, 15.0f, 20.0f);
			}
			Body.Ground.VerticalVelocity = Ease(Body.Ground.VerticalVelocity, 0.2f, 0.0f);
			VelocityX = GainedSpeed(VelocityX, 0.4f, StartSpeed);
			DrawTurn = Simulation::VectorAngle(Velocity(), FacingX, DrawTurn);
			return std::fabs(Body.Ground.VerticalVelocity) <= 0.0f;
		default:
			return false;
		}
	}

	void FOnyxFist::TurnBackOffGuard(FRefinedObject& /*Guard*/)
	{
		if (Action() != ShotAction::Spent)
		{
			Request(ShotAction::Spent);
		}
	}

	void FOnyxFist::SpentStep()
	{
		constexpr uint32 Level = 1;
		// Struck down: a moment's hit stop, then it tumbles away, spinning, until its frames are out.
		if (Sequence.Steps()[Level] == 0)
		{
			if (Sequence.OnEntry(Level, true) && Objects != nullptr)
			{
				Objects->RequestHitStop(15);
			}
			Sequence.SetStep(Level, 1);
			return;
		}
		if (Sequence.Steps()[Level] != 1)
		{
			return;
		}
		if (Sequence.OnEntry(Level, true))
		{
			const float Most = Parameters.Float(Parameter::FistStruckAcross);
			if (Most < std::fabs(VelocityX))
			{
				VelocityX = VelocityX < 0.0f ? -Most : Most;
			}
			Body.Ground.VerticalVelocity = Parameters.Float(Parameter::FistStruckUp);
		}
		SetLookGravity(Parameters.Float(Parameter::FistStruckGravity));
		DrawTurn = Parameters.Float(Parameter::FistStruckSpin) * RadiansPerDegree + DrawTurn;
		if (static_cast<uint32>(Parameters.Int(Parameter::FistStruckFrames)) < Sequence.Ages()[Level])
		{
			bTaskEnded = true;
		}
	}

	void FOnyxFist::DressShot(int32 Kind, FShotLook& Look)
	{
		if (Kind != OnyxShot::FistWave)
		{
			return;
		}
		// One of the common effects' two waves (a draw).
		Look = FShotLook{};
		Look.Animations = Objects != nullptr ? Objects->EffectAnimations() : nullptr;
		Look.Poses[3] = static_cast<int32>(Random.Next() & 1u) + 0x37;
	}
}
