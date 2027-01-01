#include "Simulation/Shots/SixEyedBeastShots.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Enemies/SixEyedBeast.h"
#include "Simulation/Enemies/SixEyedBeastParameters.h"
#include "Simulation/Math/TableSine.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Text/GameTables.h"

#include <algorithm>
#include <cmath>

namespace Psypher
{
	using namespace ObjectFlags;
	namespace Parameter = BeastParameter;

	// A ball of fire.

	FBeastFireball::FBeastFireball(int32 Kind, FRefinedObject& InOwner, const FShotLook& InLook, std::array<float, 2> Place,
		std::array<float, 2> Direction, int32 Delay)
		: FRefinedShot(Kind, InOwner, InLook, Place, Direction, Delay)
		, Side(InOwner.Facing())
	{
	}

	void FBeastFireball::OnLaunch()
	{
		// A head turned back on itself looses it all but straight down.
		constexpr float Barely = 0.01f;
		if (0.0f <= Side ? Heading[0] < 0.0f : 0.0f < Heading[0])
		{
			Heading[0] = 0.0f <= Side ? Barely : -Barely;
		}
	}

	bool FBeastFireball::FlightEnds(uint32 Level)
	{
		SetLookGravity(0.0f);
		Drag = 0.0f;
		if (Sequence.Steps()[Level] == 1)
		{
			VelocityX = Parameters.Float(Parameter::FireballRolls) * Side;
		}
		else if (Sequence.Steps()[Level] == 0)
		{
			const float Speed = Parameters.Float(Parameter::FireballSpeed);
			SetVelocity({Speed * Heading[0], Speed * Heading[1]});
			if (Grounded())
			{
				Sequence.SetStep(Level, 1);
			}
		}
		return false;
	}

	// A ring of fire.

	void FBeastFireRing::Drift()
	{
		constexpr std::array<float, 2> Pull{0.15f, 0.05f}, Most{20.0f, 5.0f};
		ObjectFlags[0] |= Object::Floating | Object::PassesCeilings | Object::NearFallStart | Object::PassesMovingFloors
			| Object::Rising | Object::PassesFloors;
		std::array<float, 2> Toward = DamageCentre();
		Toward[0] += FacingX;
		const FRefinedEnemy* Head = Owner() != nullptr ? Owner()->AsEnemy() : nullptr;
		if (Head != nullptr && Head->Engaged != nullptr && Head->Engaged->CanBeTargeted())
		{
			Toward = Head->Engaged->DamageCentre();
		}
		std::array<float, 2> Speed{VelocityX, Body.Ground.VerticalVelocity};
		for (std::size_t Axis = 0; Axis < Speed.size(); ++Axis)
		{
			Speed[Axis] += Toward[Axis] - Body.Motion.Position[Axis] < 0.0f ? -Pull[Axis] : Pull[Axis];
			Speed[Axis] = std::copysign(std::min(std::fabs(Speed[Axis]), Most[Axis]), Speed[Axis]);
		}
		SetVelocity(Speed);
	}

	bool FBeastFireRing::FlightEnds(uint32 /*Level*/)
	{
		Drift();
		return false;
	}

	void FBeastFireRing::VanishStep()
	{
		Drift();
		const std::array<float, 2> Speed{VelocityX, Body.Ground.VerticalVelocity};
		FRefinedShot::VanishStep();
		SetVelocity(Speed);
	}

	bool FBeastFireRing::PlayOut(uint32 Level, int32 /*Animation*/, bool /*bUpright*/)
	{
		constexpr int32 EndPose = 0x69;
		Drift();
		if (Sequence.OnEntry(Level, true))
		{
			ChangeAnimation(EndPose);
		}
		return AnimationEnded();
	}

	void FBeastFireRing::FaceAlongFlight(std::array<float, 2> Velocity)
	{
		constexpr float Fastest = 20.0f, MostTurned = 0.5235988f;
		DrawTurn = (Velocity[0] / Fastest) * MostTurned;
	}

	// A block of ice, and what it breaks in.

	void FBeastIceBlock::BeforeSteps()
	{
		ObjectFlags[0] |= Object::PassesCeilings | Object::NearFallStart | Object::PassesMovingFloors;
	}

	void FBeastIceBlock::Break()
	{
		LaunchShot(BeastShot::IceShardBack, Body.Motion.Position, {FacingX, 0.0f});
		LaunchShot(BeastShot::IceShardOn, Body.Motion.Position, {FacingX, 0.0f});
	}

	void FBeastIceBlock::DressShot(int32 Kind, FShotLook& Look)
	{
		constexpr int32 ShatterPose = 0x73;
		Look.Animations = &OwnerAnimations();
		Look.Poses[3] = Kind == BeastShot::IceShardBack ? 0x71 : 0x72;
		std::fill(Look.Poses.begin() + 4, Look.Poses.end(), ShatterPose);
	}

	void FBeastIceBlock::ShotLoosed(FRefinedShot& Shot)
	{
		constexpr int32 Weight = 0x28F;
		constexpr std::array<float, 3> Rates{1.2f, 1.0f, 0.8f}, Angles{-70.0f, -60.0f, -45.0f};
		const auto Drawn = [this](const std::array<float, 3>& Of)
		{
			return Of[static_cast<std::size_t>(Combat::WeightedPick(Random, {0, 1, 2}, {Weight, Weight, Weight}, 3 * Weight))];
		};
		const bool bBack = Shot.Kind() == BeastShot::IceShardBack;
		const float Speed = Drawn(Rates) * Parameters.Float(bBack ? Parameter::ShardBack : Parameter::ShardOn);
		Shot.SetStartSpeed(Speed);
		Shot.SetTopSpeed(Speed);
		const float Angle = Drawn(Angles);
		const float Sent = bBack ? -FacingX : FacingX;
		Shot.HeadAlong(Simulation::TableWay(GameQuarterSine(), (Sent <= 0.0f ? 180.0f - Angle : Angle) * 0.017453292f));
		Shot.SetLookGravity(Parameters.Float(Parameter::ShardGravity));
		Shot.PassMovingFloors();
	}

	void FBeastIceShard::BeforeSteps()
	{
		ObjectFlags[0] |= Object::Rising;
	}

	bool FBeastIceShard::FlightEnds(uint32 Level)
	{
		if (Sequence.Steps()[Level] == 1)
		{
			return Grounded();
		}
		if (Sequence.Steps()[Level] == 0 && 0.0f < Body.Ground.VerticalVelocity)
		{
			Sequence.SetStep(Level, 1);
		}
		return false;
	}

	// The ice on the ground.

	bool FBeastIceFloor::FlightEnds(uint32 Level)
	{
		constexpr float Behind = 250.0f, Ahead = 950.0f, Share = 0.1f;
		FRefinedObject* Player = Objects != nullptr ? Objects->Player() : nullptr;
		if (Player == nullptr)
		{
			return false;
		}
		float Asked = Player->Velocity()[0];
		if (Sequence.Steps()[Level] == 0)
		{
			if (Sequence.OnEntry(Level, true))
			{
				Kept = Asked;
			}
			if (Player->Grounded() && Player->Body.Ground.Contact.Owner == -1)
			{
				const float Own = Body.Motion.Position[0];
				const float Its = NearerX(Own, Player->Body.Motion.Position[0]);
				const bool bRight = 0.0f <= FacingX;
				if (Own - (bRight ? Behind : Ahead) <= Its && Its <= Own + (bRight ? Ahead : Behind))
				{
					Asked = Kept + (Asked - Kept) * Share;
					Player->SetVelocity({Asked, Player->Velocity()[1]});
				}
			}
		}
		Kept = Asked;
		return false;
	}

	// The mist.

	void FBeastMist::StayInView()
	{
		if (Objects != nullptr)
		{
			Body.Motion.Position[0] = Objects->Camera().Sequence.Pose.X;
		}
	}

	bool FBeastMist::FlightEnds(uint32 /*Level*/)
	{
		StayInView();
		return false;
	}

	void FBeastMist::VanishStep()
	{
		FRefinedShot::VanishStep();
		StayInView();
	}
}
