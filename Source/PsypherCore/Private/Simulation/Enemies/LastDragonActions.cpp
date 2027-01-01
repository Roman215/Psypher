#include "Simulation/Enemies/LastDragon.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Effects/StageEffects.h"
#include "Simulation/Enemies/LastDragonParameters.h"
#include "Simulation/Math/EasedProgress.h"
#include "Simulation/Math/TableSine.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Objects/StageFixtures.h"
#include "Simulation/Shots/LastDragonShots.h"
#include "Text/GameTables.h"

#include <algorithm>

namespace Psypher
{
	using namespace ObjectFlags;
	namespace Parameter = LastDragonParameter;

	namespace
	{
		/** Its attacks: its bite, the gust of its wings. */
		constexpr int32 BiteAttack = 0x323, GustAttack = 0x324;
		constexpr float RadiansPerDegree = 0.017453292f;
	}

	void FLastDragon::ClassAction(uint16 Number)
	{
		constexpr uint32 Level = 1;
		switch (Number)
		{
		case LastDragonAction::Retreat: RetreatStep(Level); break;
		case LastDragonAction::Bite: BiteStep(Level); break;
		case LastDragonAction::Gust: GustStep(Level); break;
		case LastDragonAction::GroundLightning: GroundLightningStep(Level); break;
		case LastDragonAction::Thunder: ThunderStep(Level); break;
		case LastDragonAction::Bullets: BulletsStep(Level); break;
		default: break;
		}
	}

	void FLastDragon::RetreatStep(uint32 Level)
	{
		ObjectFlags[0] |= Object::PassesWalls;
		bFollows = false;
		switch (Sequence.Steps()[Level])
		{
		case 0:
		{
			const float Gain = Parameters.Float(Parameter::RetreatGain);
			SetVelocity({VelocityX - Gain * FacingX, Gain + Body.Ground.VerticalVelocity});
			if ((Body.Motion.ContactFlags & Contact::OutOfView) != 0)
			{
				Sequence.NextStep(Level);
			}
			break;
		}
		case 1:
		{
			ObjectFlags[2] |= Object2::Hidden;
			constexpr uint32 Away = 120;
			constexpr float BeyondView = 400.0f;
			if (Objects != nullptr && Away < Sequence.Ages()[Level])
			{
				// Turned about, it comes in from behind the other side, level with the view.
				FacingX = -FacingX;
				const FStageCameraTask& Camera = Objects->Camera();
				Body.Motion.Position = {FacingX <= 0.0f ? Camera.Right() + BeyondView : Camera.Left() - BeyondView,
					Camera.Pose().Y};
				// Stopped, its speeds keep their signs, by which it goes on toward her.
				LimitSpeed(0.0f);
				ChangeAnimation(10000);
				EndAction(0);
				bRetreats = false;
			}
			break;
		}
		default:
			break;
		}
	}

	void FLastDragon::BiteStep(uint32 Level)
	{
		AttackId = BiteAttack;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (BodySprite.Animation < 0 || BodySprite.MainTrackTurnedBack())
			{
				Sequence.NextStep(Level);
			}
			break;
		case 1:
			AnimationRate = Parameters.Float(Parameter::BitePace);
			if (PlayToEnd(Level + 1, 0xD))
			{
				Sequence.NextStep(Level);
			}
			break;
		case 2:
		{
			bFollows = false;
			const uint32 Age = Sequence.Ages()[Level];
			const FRefinedObject* Player = Objects != nullptr ? Objects->Player() : nullptr;
			if (Age == static_cast<uint32>(Parameters.Int(Parameter::BiteStart)) && Player != nullptr)
			{
				// It snaps at a place short of her.
				constexpr float ShortOf = -200.0f;
				const std::array<float, 2>& Hers = Player->Body.Motion.Position;
				const std::array<float, 2> Way = UnitWayTo({FacingX * ShortOf + Hers[0], Hers[1]});
				const float Speed = Parameters.Float(Parameter::BiteSpeed);
				SetVelocity({Speed * Way[0], Speed * Way[1]});
			}
			// It comes out of the stage toward the view as it does.
			const bool bNear = static_cast<uint32>(Parameters.Int(Parameter::BiteScaleFrom)) < Age
				&& Age < static_cast<uint32>(Parameters.Int(Parameter::BiteScaleTo));
			constexpr float Most = 100.0f;
			Simulation::StepToward(DrawScale[0], bNear ? Parameters.Float(Parameter::BiteScale) : 1.0f,
				Parameters.Float(Parameter::BiteScaleRate), Most, -Most);
			DrawScale[1] = DrawScale[0];
			DampSpeed(Parameters.Float(Parameter::BiteSlowing), 0.0f);
			PlayToEnd(Level + 1, 0xE);
			constexpr uint32 Longest = 120;
			if ((Body.Motion.ContactFlags & Contact::OutOfView) != 0 || Longest < Sequence.Ages()[Level])
			{
				EndAction(0);
			}
			break;
		}
		default:
			break;
		}
	}

	void FLastDragon::GustStep(uint32 Level)
	{
		bGusts = true;
		ObjectFlags[1] |= Object1::PlatformsUnposed;
		AttackId = GustAttack;
		const uint32 Age = Sequence.Ages()[Level];
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (PlayToEnd(Level + 1, 0x11))
			{
				Sequence.NextStep(Level);
			}
			break;
		case 1:
		{
			constexpr uint32 Blows = 180;
			PlayToEnd(Level + 1, 0x11);
			if (Blows < Age)
			{
				Sequence.NextStep(Level);
			}
			break;
		}
		case 2:
		{
			constexpr uint32 Longest = 60;
			if (PlayToEnd(Level + 1, 0x13) || Longest < Age)
			{
				EndAction(0);
			}
			break;
		}
		default:
			break;
		}
	}

	void FLastDragon::Roar()
	{
		constexpr int32 RoarOverView = 0x1F;
		if (FStageEffect* Effect = RaiseOverView(RoarOverView, false))
		{
			constexpr float Across = 0.9f;
			Effect->Scale = {Across, Across};
			Effect->Direction = {Random.Next() % 100 < 50 ? -1.0f : 1.0f, 0.0f};
		}
	}

	FLastDragon::FLitGround FLastDragon::GroundUnder(const FRefinedObject& Player) const
	{
		FLitGround Ground;
		if (PlayerAboard(false))
		{
			// Its own back, from well behind it to its neck, within the stage.
			const std::array<float, 2>& Own = Body.Motion.Position;
			constexpr float Reach = 1350.0f, Neck = 50.0f;
			const float Behind = Own[0] - FacingX * Reach, Ahead = Own[0] + Neck;
			const FStageCameraBounds& Bounds = Objects->Stage().Bounds;
			Ground.SoughtFrom = Own[1] - 200.0f;
			Ground.Least = std::max(FacingX < 0.0f ? Ahead : Behind, Bounds.Left);
			Ground.Most = std::min(FacingX < 0.0f ? Behind : Ahead, Bounds.Right);
			Ground.Floors[0] = Body.Collider.Owner;
			return Ground;
		}
		// The stage's floors by their heights, each sought from the one above it; she is as high as the floor below her, unless
		// that is far down.
		struct FStorey
		{
			float Above, SoughtFrom;
			std::string_view Floor;
		};
		constexpr FStorey Storeys[] = {{-2710.0f, -5000.0f, "MONE_BODY3"}, {-1900.0f, -2710.0f, "MONE_BODY2"},
			{-1130.0f, -1900.0f, "MONE_BODY1"}, {-500.0f, -1130.0f, "MONE_BODY0"}};
		constexpr float FarDown = 500.0f, Lowest = -500.0f;
		const float Hers = Player.Body.Motion.Position[1], Below = Player.Body.Ground.Contact.Position[1];
		const float At = FarDown < Below - Hers ? Hers : Below;
		const auto OwnerOf = [this](std::string_view Label)
		{
			return Objects->Fixtures != nullptr ? Objects->Fixtures->FloorOwner(Label) : 0;
		};
		for (const FStorey& Storey : Storeys)
		{
			if (At < Storey.Above)
			{
				Ground.SoughtFrom = Storey.SoughtFrom;
				Ground.Least = -1400.0f;
				Ground.Most = 3200.0f;
				Ground.Floors[0] = OwnerOf(Storey.Floor);
				return Ground;
			}
		}
		constexpr std::string_view LowestFloors[] = {"MONE_FLOOR0", "MONE_FLOOR1", "MONE_FLOOR2", "MONE_FLOOR3", "MONE_FLOOR4"};
		constexpr float AllAcross = 100000.0f;
		Ground.SoughtFrom = Lowest;
		Ground.Least = -AllAcross;
		Ground.Most = AllAcross;
		std::ranges::transform(LowestFloors, Ground.Floors.begin(), OwnerOf);
		return Ground;
	}

	void FLastDragon::GroundLightningStep(uint32 Level)
	{
		const FRefinedObject* Player = Objects != nullptr ? Objects->Player() : nullptr;
		if (Player == nullptr)
		{
			return;
		}
		if (Sequence.Steps()[Level] == 0)
		{
			if (Sequence.OnEntry(Level, true))
			{
				Roar();
			}
			constexpr uint32 Roars = 80;
			if (Roars < Sequence.Ages()[Level])
			{
				Sequence.NextStep(Level);
			}
			return;
		}
		if (Sequence.Steps()[Level] != 1)
		{
			return;
		}
		const FLitGround Ground = GroundUnder(*Player);
		const int32 Count = Parameters.Int(Parameter::BoltCount);
		const float Apart = Parameters.Float(Parameter::BoltsApart);
		// Before her standing on it, else behind most bodies.
		const int32 Rank = PlayerAboard(false) ? 7 : 1;
		float X = FacingX * Apart * static_cast<float>(Count - 1) * -0.5f + Player->Body.Motion.Position[0];
		int32 Wait = 0;
		for (int32 Index = 0; Index < Count; ++Index)
		{
			// One out of their reach is not loosed, and the game then goes no further along: nor is any after it.
			if (X < Ground.Least || Ground.Most < X)
			{
				break;
			}
			const std::array<float, 2> Place{X, FloorHeightAt({X, Ground.SoughtFrom})};
			if (auto* Bolt = static_cast<FLastDragonBolt*>(LaunchShot(LastDragonShot::GroundBolt, Place, {1.0f, 0.0f}, Wait)))
			{
				Bolt->SetFrames(Parameters.Int(Parameter::BoltFrames));
				Bolt->DrawRank = Rank;
				Bolt->RunAlong(Ground.Floors);
			}
			X = X + Apart * FacingX;
			Wait += Parameters.Int(Parameter::BoltDelay);
		}
		EndAction(0);
	}

	void FLastDragon::ThunderStep(uint32 Level)
	{
		const FRefinedObject* Player = Objects != nullptr ? Objects->Player() : nullptr;
		if (Player == nullptr)
		{
			return;
		}
		if (Sequence.Steps()[Level] == 0)
		{
			if (Sequence.OnEntry(Level, true))
			{
				Roar();
			}
			constexpr uint32 Roars = 120;
			if (Roars < Sequence.Ages()[Level])
			{
				Sequence.NextStep(Level);
			}
			return;
		}
		if (Sequence.Steps()[Level] != 1)
		{
			return;
		}
		// Three from the view's middle height, about her, fanned out.
		constexpr int32 Count = 3, Each = 30;
		constexpr float Fanned = 15.0f;
		const float Apart = Parameters.Float(Parameter::ThunderApart) * FacingX;
		std::array<float, 2> Place{Player->Body.Motion.Position[0] - Apart, Objects->Camera().Pose().Y};
		std::array<float, 2> Way{1.0f, 0.0f};
		const auto Turn = [&Way](float Degrees)
		{
			Simulation::TurnPoint(GameQuarterSine(), Degrees * RadiansPerDegree, Way[0], Way[1]);
		};
		Turn(FacingX * Fanned);
		for (int32 Index = 0; Index < Count; ++Index)
		{
			if (FRefinedShot* Bolt = LaunchShot(LastDragonShot::Thunder, Place, Way, Index * Each))
			{
				Bolt->HeadAlong(Way);
				Bolt->TurnWithFlight();
			}
			Place[0] = Apart + Place[0];
			Turn(-(FacingX * Fanned));
		}
		EndAction(0);
	}

	void FLastDragon::BulletsStep(uint32 Level)
	{
		if (Sequence.Steps()[Level] != 0)
		{
			return;
		}
		if (Sequence.OnEntry(Level, true))
		{
			constexpr uint32 MouthBox = 0x10, Mouth = 3;
			constexpr float Down = 0.2f, Round = 200.0f, Circle = 360.0f;
			constexpr int32 LatestBy = 15, LongerBy = 60;
			const int32 Count = Parameters.Int(Parameter::BulletCount);
			const std::array<float, 2> From = BoxCorner(MouthBox, 0, Mouth).value_or(Body.Motion.Position);
			const float Scatter = Parameters.Float(Parameter::BulletScatter);
			for (int32 Index = 0; Index < Count; ++Index)
			{
				const int32 Wait = Combat::RandomBelow(Random, LatestBy);
				std::array<float, 2> Way{FacingX, Down};
				Way[0] = Combat::RandomBetween(Random, -Scatter, Scatter) + Way[0];
				Way[1] = Combat::RandomBetween(Random, -Scatter, Scatter) + Way[1];
				auto* Bullet = static_cast<FLastDragonBullet*>(LaunchShot(LastDragonShot::Bullet, From, Way, Wait));
				if (Bullet == nullptr)
				{
					continue;
				}
				Bullet->SetFrames(Combat::RandomBelow(Random, LongerBy) + Bullet->FramesGiven());
				// Each makes for a place of its own round her.
				const float Degrees = static_cast<float>(Index) * (Circle / static_cast<float>(Count - 1));
				const std::array<float, 2> Off = Simulation::TableWay(GameQuarterSine(), Degrees * RadiansPerDegree);
				const float Spread = Parameters.Float(Parameter::BulletSpread);
				const float Across = Combat::RandomBetween(Random, -Spread, Spread);
				const float Under = Combat::RandomBetween(Random, -Spread, Spread);
				Bullet->MakeFor({Off[0] * Round + Across, Off[1] * Round + Under});
			}
		}
		if (static_cast<uint32>(Parameters.Int(Parameter::BulletWait)) < Sequence.Ages()[Level])
		{
			EndAction(0);
		}
	}
}
