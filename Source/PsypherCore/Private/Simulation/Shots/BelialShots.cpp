#include "Simulation/Shots/BelialShots.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Combat/CombatTables.h"
#include "Simulation/Combat/DownKinds.h"
#include "Simulation/Combat/StrikeBoxes.h"
#include "Simulation/Enemies/Belial.h"
#include "Simulation/Enemies/BelialParameters.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"

#include <cmath>

namespace Psypher
{
	using namespace ObjectFlags;
	namespace Parameter = BelialParameter;

	namespace
	{
		constexpr float Precision = 1.1920929e-07f;
		/** The flag (the second word's, kept as the last frame's) of a body a force zone moved. */
		constexpr uint32 Drawn = 1u << 13;
		/** Any side's strike meets it. */
		constexpr int32 AnySide = 3;
		/** The side of a grain lying on the ground. */
		constexpr int32 LyingSide = 2;
		/** Its attack while a force zone draws it; Belial's tackle, its vacuum; the strikes that pass it by. */
		constexpr int32 DrawnAttack = 0x3A, TackleAttack = 0x2A, VacuumAttack = 0x35;
		constexpr int32 PassingAttacks[] = {0x38, 0x39, 0x3B, 0x3C};
		/** The down kind a strike's own down kind (2-5) sends a grain off as. */
		constexpr int32 DownKindOf[] = {2, 3, 1, 5};
		/** Its turn a frame as it flies across. */
		constexpr float Spin = 0.2617994f;

		FBelial* BelialOf(FRefinedObject* Owner)
		{
			return Owner != nullptr && Owner->ObjectType == FBelial::Type ? static_cast<FBelial*>(Owner) : nullptr;
		}
	}

	FBelialDust::FBelialDust(int32 Kind, FRefinedObject& InOwner, const FShotLook& InLook, std::array<float, 2> Place,
		std::array<float, 2> Direction, int32 InDelay)
		: FRefinedShot(Kind, InOwner, InLook, Place, Direction, InDelay)
	{
		// Dressed, it is on the enemies' side.
		TakeSide(0);
	}

	void FBelialDust::TakeSide(int32 Side)
	{
		Group = Side;
		StruckSide = AnySide;
	}

	bool FBelialDust::WasDrawn() const
	{
		return (ObjectHistory[1] & Drawn) != 0;
	}

	void FBelialDust::Fly()
	{
		if (Sequence.OnEntry(0, true))
		{
			ChangeAnimation(Pose(10003));
		}
		ObjectFlags[1] &= ~Object1::Anchored;
		Drag = 0.1f;
		const bool bDrawn = WasDrawn();
		if (!bDrawn)
		{
			// It strikes once it has flown a while.
			if (15u < Sequence.Ages()[1])
			{
				StrikeWith(Record().Attack());
			}
		}
		else
		{
			// Drawn by a zone, it strikes for the zone's owner's side.
			StrikeWith(DrawnAttack);
			if (ZoneMover != nullptr)
			{
				TakeSide(ZoneMover->Group);
			}
		}
		constexpr uint32 NeverLands = 0x8u;
		if (Sequence.Ages()[1] <= 5u || (KindFlags() & NeverLands) != 0 || !Grounded())
		{
			return;
		}
		// On the ground: nearly still it lies there; else it springs off, slower across and up by its fall (drawn by a
		// zone, up by a draw instead).
		float Across = VelocityX;
		if (std::fabs(Across) <= 1.0f && !bDrawn)
		{
			Request(ShotAction::Landed);
			return;
		}
		constexpr int32 ThudSound = 442617;
		if (2.0f < Body.Ground.LandingSpeed)
		{
			PlaySound(ThudSound);
		}
		float Up = 0.0f;
		if (!bDrawn)
		{
			Across = Across * Parameters.Float(Parameter::DustLossAcross);
			Up = Parameters.Float(Parameter::DustLossUp) * Body.Ground.LandingSpeed;
		}
		else
		{
			Up = Combat::RandomBetween(Random, Parameters.Float(Parameter::DustDrawnLeast),
				Parameters.Float(Parameter::DustDrawnMost));
		}
		VelocityX = Across;
		Body.Ground.VerticalVelocity = -Up;
	}

	void FBelialDust::LandedStep()
	{
		if (Sequence.OnEntry(0, true))
		{
			OnLanding();
		}
		const bool bDrawn = WasDrawn();
		if (!bDrawn)
		{
			// Lying, it strikes nothing.
			TakeSide(LyingSide);
			StrikeWith(-1);
		}
		else
		{
			StrikeWith(DrawnAttack);
			if (ZoneMover != nullptr)
			{
				TakeSide(ZoneMover->Group);
			}
		}
		ObjectFlags[1] &= ~Object1::Anchored;
		Drag = 0.1f;
		if (bDrawn)
		{
			// Drawn off the ground, it flies again from the next frame.
			Request(ShotAction::Flight);
			Sequence.StopRepeating = true;
			return;
		}
		constexpr uint32 LandsAsFlown = 0x200u;
		if (PlayOut(1, Pose(10007), (KindFlags() & LandsAsFlown) == 0) && Kind() == BelialShot::StruckDust)
		{
			bTaskEnded = true;
		}
	}

	void FBelialDust::FaceAlongFlight(std::array<float, 2> Vector)
	{
		// Flying across it spins; it faces the way it flies (still, the way it was loosed).
		if (static_cast<uint16>(Action() - ShotAction::Launch) > 1u)
		{
			return;
		}
		const float Across = std::fabs(Vector[0]);
		if (Precision <= Across)
		{
			DrawTurn += Spin;
			FacingX = Vector[0] < 0.0f ? -1.0f : 1.0f;
			return;
		}
		FacingX = Way()[0] < 0.0f ? -1.0f : 1.0f;
	}

	bool FBelialDust::AdmitsStrike(FHitRecord& Hit)
	{
		FRefinedObject* Attacker = Hit.Attacker;
		FBelial* Belial = BelialOf(Owner());
		if (Owner() == nullptr || Attacker == nullptr || Hit.Record == nullptr)
		{
			return true;
		}
		// Struck, it is the striker's side's.
		TakeSide(Attacker->Group);
		const float Way = StrikeFacing(Hit);
		if (Kind() != BelialShot::StruckDust && Attacker->IsPlayer() && Belial != nullptr)
		{
			// Belial looses a struck grain of the same look from where it was, flying off the player's way.
			const float Across = Combat::RandomBetween(Random, Parameters.Float(Parameter::DustStruckLeastAcross),
				Parameters.Float(Parameter::DustStruckMostAcross));
			const float Up = -Combat::RandomBetween(Random, Parameters.Float(Parameter::DustStruckLeastUp),
				Parameters.Float(Parameter::DustStruckMostUp));
			const std::array<float, 2> Speed{Across * Way, Up};
			if (FRefinedShot* Grain = Belial->LooseShot(BelialShot::StruckDust, Body.Motion.Position, Speed))
			{
				Grain->SetStartSpeed(Parameters.Float(Parameter::SpewStruckSpeed));
				Grain->SetVelocity(Speed);
				Grain->Group = Attacker->Group;
				Grain->SetLookPose(10003, Pose(10003));
				Grain->SetLookPose(10007, Pose(10007));
			}
			bTaskEnded = true;
			return false;
		}
		const int32 Attack = Hit.Record->Number();
		if (std::find(std::begin(PassingAttacks), std::end(PassingAttacks), Attack) != std::end(PassingAttacks))
		{
			return false;
		}
		if (Attack == TackleAttack)
		{
			// Belial's tackle sweeps it up along with it.
			const std::array<float, 2> Launch = DownKinds::Launch(Parameters, 2);
			SetVelocity({(Parameters.Float(Parameter::TackleDustAcross) + Launch[0]) * Way + Attacker->Velocity()[0],
				Parameters.Float(Parameter::TackleDustUp)});
			Request(ShotAction::Flight);
			Attacker->HoldStruck(*this);
			return false;
		}
		if (Attack == VacuumAttack)
		{
			// Met by Belial's vacuum as it flies, it is eaten.
			if (Belial != nullptr && Action() == ShotAction::Flight)
			{
				++Belial->DustEaten;
				--Belial->DustOut;
				Request(ShotAction::Vanish);
			}
			return false;
		}
		// Any other strike sends it off as the strike's down sends a body (the player's at a speed of its own).
		const uint32 Kind = static_cast<uint32>(Hit.Record->DownKind() - 2);
		const std::array<float, 2> Launch = DownKinds::Launch(Parameters, Kind < 4u ? DownKindOf[Kind] : 1);
		SetVelocity({Way * Launch[0], Launch[1]});
		if (Attacker->IsPlayer())
		{
			const float Across = Combat::RandomBetween(Random, Parameters.Float(Parameter::DustStruckLeastAcross),
				Parameters.Float(Parameter::DustStruckMostAcross));
			const float Up = -Combat::RandomBetween(Random, Parameters.Float(Parameter::DustStruckLeastUp),
				Parameters.Float(Parameter::DustStruckMostUp));
			SetVelocity({Across * Way, Up});
			const float Speed = Parameters.Float(Parameter::SpewStruckSpeed);
			SetStartSpeed(Speed);
			const std::array<float, 2> Moving = Velocity();
			const float Length = std::sqrt(Moving[0] * Moving[0] + Moving[1] * Moving[1]);
			std::array<float, 2> Unit{};
			if (Precision <= Length)
			{
				const float Inverse = 1.0f / Length;
				Unit = {Inverse * Moving[0], Inverse * Moving[1]};
			}
			SetVelocity({Speed * Unit[0], Speed * Unit[1]});
		}
		Request(ShotAction::Flight);
		Attacker->HoldStruck(*this);
		return false;
	}

	FBelialDustBall::FBelialDustBall(int32 Kind, FRefinedObject& InOwner, const FShotLook& InLook,
		std::array<float, 2> Place, std::array<float, 2> Direction, int32 InDelay)
		: FBouncingShot(Kind, InOwner, InLook, Place, Direction, InDelay), Pieces(InLook.Pieces)
	{
		StruckSide = AnySide;
	}

	bool FBelialDustBall::AdmitsStrike(FHitRecord& Hit)
	{
		// Belial's vacuum does not meet it.
		return Hit.Record == nullptr || Hit.Record->Number() != VacuumAttack;
	}

	void FBelialDustBall::DressShot(int32 Kind, FShotLook& Look)
	{
		using namespace BelialShot;
		if (Kind == StruckBall)
		{
			// Turned back: Belial's ball, bouncing on toward it, breaking into more dust.
			Look = FShotLook{};
			Look.Animations = &Animations;
			Look.Poses[3] = 0x34;
			Look.Bounce.bLands = true;
			Look.Bounce.Bounces = static_cast<int32>(Parameters.Float(Parameter::StruckBallBounces));
			Look.Bounce.Across = Parameters.Float(Parameter::StruckBallBounceAcross);
			Look.Bounce.Up = Parameters.Float(Parameter::StruckBallBounceUp);
			Look.Gravity = Parameters.Float(Parameter::StruckBallGravity);
			Look.Pieces = static_cast<int32>(Parameters.Float(Parameter::StruckBallDust));
			return;
		}
		if (Kind == Dust || Kind == StruckDust)
		{
			if (FBelial* Belial = BelialOf(Owner()))
			{
				Belial->DressOwnShot(Kind, Look);
			}
		}
	}

	bool FBelialDustBall::Reflect()
	{
		// Loosed again from where it is toward Belial at the struck ball's speeds, on its striker's side.
		if (Owner() == nullptr)
		{
			return false;
		}
		std::array<float, 2> Centre = Owner()->DamageCentre();
		Centre[0] = NearerX(Body.Motion.Position[0], Centre[0]);
		const float Toward = Body.Motion.Position[0] <= Centre[0] ? 1.0f : -1.0f;
		const std::array<float, 2> Speed{Parameters.Float(Parameter::StruckBallAcross) * Toward,
			Parameters.Float(Parameter::StruckBallUp)};
		if (FRefinedShot* Again = LaunchShot(BelialShot::StruckBall, Body.Motion.Position, Speed))
		{
			Again->Group = LastStriker != nullptr ? LastStriker->Group : (Again->Group != 1 ? 1 : 0);
			Again->SetStartSpeed(std::sqrt(Speed[0] * Speed[0] + Speed[1] * Speed[1]));
		}
		return true;
	}

	void FBelialDustBall::TurnBackOffGuard(FRefinedObject& Guard)
	{
		if (Reflect())
		{
			bTaskEnded = true;
			return;
		}
		FRefinedShot::TurnBackOffGuard(Guard);
	}

	void FBelialDustBall::BreakUp(int32 Side)
	{
		const FStrikeBox Box = LocalBoxes.Kinds[StrikeKind::Body].At(Body.Motion.Position[0], Body.Motion.Position[1]);
		for (int32 Index = 0; Index < Pieces; ++Index)
		{
			const std::array<float, 2> Point = PointIn(Box);
			const std::array<float, 2> Way{Point[0] - (Box.X0 + Box.X1) * 0.5f, Point[1] - (Box.Y0 + Box.Y1) * 0.5f};
			if (FRefinedShot* Grain = LaunchShot(BelialShot::Dust, Point, Way); Grain != nullptr && 0 <= Side)
			{
				Grain->Group = Side;
			}
		}
	}

	void FBelialDustBall::OnLanding()
	{
		// It breaks into its dust where it lands, shaking the stage.
		BreakUp(-1);
		if (Objects != nullptr)
		{
			Objects->Camera().Sequence.Shake.QueuePreset(ECameraShakeAxis::Vertical, 2);
		}
		bTaskEnded = true;
	}

	void FBelialDustBall::AfterStrike(FHitRecord& Hit)
	{
		FRefinedShot::AfterStrike(Hit);
		if (Kind() != BelialShot::StruckBall)
		{
			return;
		}
		// The struck ball breaks into its side's dust where it strikes.
		StruckSide = AnySide;
		BreakUp(Group);
		bTaskEnded = true;
	}

	void FBelialDustBall::Bounce()
	{
		// Each bounce shakes the stage and sounds one of two thuds, even odds.
		if (Objects != nullptr)
		{
			Objects->Camera().Sequence.Shake.QueuePreset(ECameraShakeAxis::Vertical, 1);
		}
		constexpr int32 Thuds[] = {584, 585};
		constexpr uint32 Odds = 655;
		PlaySound(Thuds[Odds < Random.Next() % (2 * Odds) ? 1 : 0], 88);
		FBouncingShot::Bounce();
	}
}
