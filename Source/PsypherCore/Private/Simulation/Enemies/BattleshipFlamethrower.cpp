#include "Simulation/Enemies/Battleship.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Effects/StageEffects.h"
#include "Simulation/Enemies/BattleshipParameters.h"
#include "Simulation/Enemies/Dwarf.h"
#include "Simulation/Math/TableSine.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/RefinedSpriteEvents.h"
#include "Simulation/Shots/BattleshipShots.h"
#include "Simulation/Sprites/PosedBox.h"
#include "Text/GameTables.h"

#include <cmath>

namespace Psypher
{
	using namespace ObjectFlags;
	namespace Parameter = BattleshipParameter;

	namespace
	{
		constexpr float RadiansPerDegree = 0.017453292f, DegreesPerRadian = 57.295776f, FullTurn = 6.2831855f;
		/** Frame flags: spared its last blow, out of play. */
		constexpr uint32 Spared = 1u << 20, OutOfPlay = 1u << 16;
		/** The boxes its barrels turn about, and its jets leave along. */
		constexpr uint32 MuzzleBox = 5, JetBox = 3;
	}

	FBattleshipFlamethrower::FBattleshipFlamethrower(const FSpriteAnimationSet& BodyAnimations,
		const FRefinedParameters& InParameters, Simulation::FMersenneTwister& InRandom, int32 InVariant, int32 AsType)
		: FRefinedEnemy(BodyAnimations, InParameters, InRandom)
	{
		ObjectType = AsType;
		Variant = InVariant;
		DrawRank = 0;
		// The factory's set-up: its height within a spread of none.
		Height = 100.0f + Combat::RandomBetween(Random, -0.0f, 0.0f);
		SetSpriteCount(2);
	}

	void FBattleshipFlamethrower::Forget(const FRefinedObject& Gone)
	{
		FRefinedEnemy::Forget(Gone);
		for (FRefinedShot*& Jet : Jets)
		{
			if (static_cast<const FRefinedObject*>(Jet) == &Gone)
			{
				Jet = nullptr;
			}
		}
		if (static_cast<const FRefinedObject*>(Ship) == &Gone)
		{
			Ship = nullptr;
			bTaskEnded = true;
		}
	}

	int32 FBattleshipFlamethrower::MapAnimation(int32 Request)
	{
		switch (Request)
		{
		case 10000: return bUp ? 0x37 : 0x31;
		case 10001: return 0x38;
		default: return -1;
		}
	}

	void FBattleshipFlamethrower::ClassSetUp()
	{
		FRefinedEnemy::ClassSetUp();
		ChangeAnimation(0x31);
		Simulation::FSprite& Barrels = *SpriteAt(1);
		if (Barrels.Animation != 0x3E)
		{
			SetRefinedSpritePose(Barrels, 0x3E, 0.0f, &ExtraEvents[0]);
		}
	}

	void FBattleshipFlamethrower::ClassFrameFlags()
	{
		if (!bAppeared)
		{
			return;
		}
		ObjectFlags[1] |= Object1::NeverLeftBehind;
		ObjectFlags[2] |= 1u << 8;
		for (FRefinedShot* Jet : Jets)
		{
			if (Jet != nullptr)
			{
				static_cast<FBattleshipFlame*>(Jet)->Trail(Body.Motion.Position);
			}
		}
	}

	void FBattleshipFlamethrower::AfterStep()
	{
		ObjectFlags[0] |= Object::OwnMotion | Object::NoPush | Object::Floating | Spared;
		if (!bUp)
		{
			ObjectFlags[0] |= OutOfPlay | Object::OutOfSight;
			ObjectFlags[2] |= 1u << 16;
		}
		ObjectFlags[1] |= Object1::NeverFallenAway;
		if (!bUp || (Ship != nullptr && Ship->LeavesMap()))
		{
			ObjectFlags[2] |= Object2::FadesOffRadar;
		}
	}

	void FBattleshipFlamethrower::EndFlames()
	{
		for (FRefinedShot* Jet : Jets)
		{
			if (Jet != nullptr)
			{
				Jet->ExpireIn(0);
			}
		}
	}

	void FBattleshipFlamethrower::Drop()
	{
		if (Action() == BattleshipFlamethrowerAction::KnockedDown || !bUp)
		{
			return;
		}
		EndFlames();
		EndStatuses();
		Request(BattleshipFlamethrowerAction::KnockedDown);
	}

	void FBattleshipFlamethrower::AfterHit(FHitRecord& Hit)
	{
		FRefinedEnemy::AfterHit(Hit);
		if (HitPoints != 1 || Action() == BattleshipFlamethrowerAction::KnockedDown)
		{
			return;
		}
		Drop();
		ObjectFlags[0] |= OutOfPlay;
		UpFrames = static_cast<int32>(Parameters.Float(Parameter::ReviveSeconds) * 60.0f);
		if (Objects != nullptr)
		{
			constexpr int32 Burst = 0x1AF;
			Objects->Effects().MakeCommon(StageEffectKind::Plain, Burst, Body.Motion.Position).Delay = 20;
			Objects->RequestObjectFocus(*this, {0.0f, 0.0f}, 1.0f, 20, 30, true);
		}
	}

	bool FBattleshipFlamethrower::ShipFliesAway() const
	{
		return Ship != nullptr && (Parameters.Float(Parameter::CloseInSpeed) < std::fabs(Ship->Velocity()[0])
			|| Ship->FliesAway()) && Ship->FramesNear() < 0xF0;
	}

	bool FBattleshipFlamethrower::TargetAhead() const
	{
		const std::optional<std::array<float, 2>> Muzzle = BoxCorner(MuzzleBox, 0);
		if (!Muzzle || Engaged == nullptr)
		{
			return false;
		}
		// Which side of its barrels' way its target lies on.
		const std::array<float, 2> Back = Engaged->UnitWayTo(*Muzzle);
		const std::array<float, 2> Toward{-Back[0], -Back[1]};
		const std::array<float, 2> Way = Simulation::TableWay(GameQuarterSine(),
			(Barrel * DegreesPerRadian + FacingX * 110.0f) * RadiansPerDegree);
		const float Cross = Way[0] * Toward[1] - Way[1] * Toward[0];
		return 0.0f <= (FacingX < 0.0f ? -Cross : Cross);
	}

	bool FBattleshipFlamethrower::ChooseAttacking()
	{
		if (!bUp)
		{
			Request(BattleshipFlamethrowerAction::Gone);
			return true;
		}
		if (Action() != ObjectAction::Idle)
		{
			IdleFrames = 120;
			Request(ObjectAction::Idle);
			return true;
		}
		// Flown, it never waits on the ship, and looses its flames as shots.
		const bool bFlown = Objects != nullptr && Objects->Flown();
		if (!bFlown && ShipFliesAway())
		{
			IdleFrames = 30;
			Request(ObjectAction::Idle);
			return true;
		}
		TurnWay = TargetAhead() ? 1 : -1;
		Request(bFlown ? BattleshipFlamethrowerAction::FlameShots : BattleshipFlamethrowerAction::Flames);
		return true;
	}

	void FBattleshipFlamethrower::ClassAction(uint16 Number)
	{
		switch (Number)
		{
		case BattleshipFlamethrowerAction::Flames:
			FlamesSteps();
			break;
		case BattleshipFlamethrowerAction::FlameShots:
			FlameShotsSteps();
			break;
		case BattleshipFlamethrowerAction::KnockedDown:
			KnockedDownSteps();
			break;
		case BattleshipFlamethrowerAction::ComeUp:
			ComeUpSteps();
			break;
		case BattleshipFlamethrowerAction::Gone:
			StayGone();
			break;
		default:
			break;
		}
	}

	void FBattleshipFlamethrower::FlamesSteps()
	{
		const bool bBack = TurnWay < 1;
		switch (Sequence.Steps()[1])
		{
		case 0:
		{
			const int32 Time = static_cast<int32>(Parameters.Float(Parameter::FlameTime));
			if (Sequence.OnEntry(1, true))
			{
				EndFlames();
				for (FRefinedShot*& Jet : Jets)
				{
					Jet = LaunchShot(BattleshipShot::Flame, Body.Motion.Position, {FacingX, 0.0f});
					if (Jet != nullptr)
					{
						Jet->ExpireIn(Time + 10);
					}
				}
			}
			PlayToEnd(2, bBack ? 0x3C : 0x3A);
			if (static_cast<uint32>(Time) < Sequence.Ages()[1])
			{
				Sequence.SetStep(1, 1);
				break;
			}
			if ((Objects == nullptr || !Objects->Flown()) && ShipFliesAway())
			{
				EndFlames();
				Sequence.SetStep(1, 1);
				break;
			}
			// Its barrels turned on, round and round.
			Barrel = Parameters.Float(Parameter::FlameTurn) * RadiansPerDegree * static_cast<float>(TurnWay) + Barrel;
			if (Barrel < 0.0f)
			{
				Barrel = Barrel + FullTurn;
			}
			else if (FullTurn <= Barrel)
			{
				Barrel = Barrel + -FullTurn;
			}
			break;
		}
		case 1:
			if (PlayToEnd(2, bBack ? 0x3D : 0x3B))
			{
				Sequence.SetStep(1, 2);
			}
			break;
		case 2:
			if (0x96 < Sequence.Ages()[1])
			{
				EndAction(0);
			}
			break;
		default:
			break;
		}
	}

	void FBattleshipFlamethrower::FlameShotsSteps()
	{
		const bool bBack = TurnWay < 1;
		switch (Sequence.Steps()[1])
		{
		case 0:
		{
			PlayToEnd(2, bBack ? 0x3C : 0x3A);
			const uint32 Age = Sequence.Ages()[1];
			if (Age % static_cast<uint32>(Parameters.Int(Parameter::FlameShotInterval)) == 0)
			{
				// Every so often a flame along each of its three barrels; a barrel unposed, it waits on it.
				constexpr int32 BarrelSprite = 1;
				for (uint32 Each = 0; Each < 3; ++Each)
				{
					std::array<float, 2> Way{}, Start{};
					if (!AimAlongBox(JetBox, 0, 3, Way, Start, Each, BarrelSprite))
					{
						return;
					}
					if (FRefinedShot* Shot = LaunchShot(BattleshipShot::FlameShot, Start, Way))
					{
						Shot->SetLookPose(10003, 0x44);
						const float Speed = Parameters.Float(Parameter::FlameShotSpeed);
						Shot->SetStartSpeed(Speed);
						Shot->SetTopSpeed(Speed);
						const float Scale = Parameters.Float(Parameter::FlameShotScale);
						Shot->Rescale({Scale, Scale});
						Shot->ExpireIn(static_cast<int32>(Parameters.Float(Parameter::FlameShotFrames)));
						Shot->SetFade(-300);
						Shot->TurnWithFlight();
					}
				}
			}
			if (static_cast<uint32>(static_cast<int32>(Parameters.Float(Parameter::FlameShotTime))) < Age)
			{
				Sequence.SetStep(1, 1);
			}
			// Its barrels turned on, round and round.
			Barrel = Parameters.Float(Parameter::FlameTurn) * RadiansPerDegree * static_cast<float>(TurnWay) + Barrel;
			if (Barrel < 0.0f)
			{
				Barrel = Barrel + FullTurn;
			}
			else if (FullTurn <= Barrel)
			{
				Barrel = Barrel + -FullTurn;
			}
			break;
		}
		case 1:
			if (PlayToEnd(2, bBack ? 0x3D : 0x3B))
			{
				EndAction(0);
			}
			break;
		default:
			break;
		}
	}

	void FBattleshipFlamethrower::KnockedDownSteps()
	{
		ObjectFlags[0] |= OutOfPlay;
		if (Sequence.Steps()[1] != 0)
		{
			return;
		}
		if (Sequence.OnEntry(1, true))
		{
			// Its gunner falls out of it, dead.
			FRefinedEnemy* Gunner = Objects != nullptr ? Objects->MakeActor(FDwarf::Type, FBattleship::DwarfVariant,
				*this, Body.Motion.Position, FacingX) : nullptr;
			if (Gunner != nullptr)
			{
				Gunner->bEntersInTheAir = true;
				Gunner->bShowsNoNumbers = true;
				Gunner->MarkToBeFelled();
			}
			bUp = false;
			if (Ship == nullptr || Ship->HitPoints == 0)
			{
				bMayComeUp = false;
				Request(BattleshipFlamethrowerAction::Gone);
				return;
			}
			if (Barrel == 0.0f)
			{
				Barrel = Barrel + FullTurn;
			}
			ChangeAnimation(0x33);
			EndFlames();
			Jets = {};
			Restore();
		}
		// Its barrels spin down.
		float Turned = Parameters.Float(Parameter::DownTurn) * RadiansPerDegree + Barrel;
		if (Turned < 0.0f)
		{
			Request(BattleshipFlamethrowerAction::Gone);
			Turned = 0.0f;
		}
		Barrel = Turned;
	}

	void FBattleshipFlamethrower::ComeUpSteps()
	{
		if (Ship == nullptr)
		{
			return;
		}
		switch (Sequence.Steps()[1])
		{
		case 0:
			if (Sequence.OnEntry(1, true))
			{
				PlaySound(BattleshipSound::FlamethrowerComesUp);
			}
			if (Ship->HatchStill() && 0x3B < Sequence.Ages()[1])
			{
				Sequence.SetStep(1, 1);
			}
			break;
		case 1:
			if (Sequence.OnEntry(1, true))
			{
				Ship->OpenHatch();
			}
			else if (Ship->HatchStill())
			{
				Sequence.SetStep(1, 2);
			}
			break;
		case 2:
			if (PlayToEnd(2, 0x36))
			{
				bUp = true;
				EndAction(0);
			}
			break;
		default:
			break;
		}
	}

	void FBattleshipFlamethrower::StayGone()
	{
		if (Sequence.Steps()[1] != 0)
		{
			return;
		}
		if (Sequence.OnEntry(1, true))
		{
			SetAnimation(0x31);
		}
		if (!bMayComeUp)
		{
			return;
		}
		if (UpFrames != 0)
		{
			--UpFrames;
		}
		else if (Ship != nullptr && Ship->Action() != ObjectAction::Turn && Ship->HitPoints != 0
			&& 0x3C < Sequence.Ages()[1])
		{
			Request(BattleshipFlamethrowerAction::ComeUp);
		}
	}

	void FBattleshipFlamethrower::DressShot(int32 Kind, FShotLook& Look)
	{
		if (Kind == BattleshipShot::Flame)
		{
			Look = FShotLook{};
			Look.Animations = &Animations;
			Look.Poses[3] = 0xC8;
			Look.Poses[8] = 0xC9;
			Look.DrawRank = 8;
		}
	}

	void FBattleshipFlamethrower::PlaceAboard(std::array<float, 2> Place, float Turn, int32 Depth, float Facing)
	{
		Body.Motion.Position = Place;
		Body.Motion.Previous = Place;
		FacingX = Facing;
		DrawTurn = Turn;
		DepthAboard = Depth;
	}

	void FBattleshipFlamethrower::SyncSprites()
	{
		FRefinedObject::SyncSprites();
		BodySprite.Depth += DepthAboard;
		// Its barrels at its muzzle, turned; its jets along them as they were last posed.
		Simulation::FSprite& Barrels = *SpriteAt(1);
		Barrels.Depth = BodySprite.Depth;
		const float Scale = Parameters.Float(Parameter::FlameScale);
		const float X = Body.Motion.Position[0];
		for (uint32 Index = 0; Index < Jets.size(); ++Index)
		{
			const std::optional<Simulation::FPosedBox> Box = Simulation::FindPosedBox(Barrels, JetBox,
				Simulation::ESpriteSpace::World, Index);
			if (!Box)
			{
				break;
			}
			FRefinedShot* Jet = Jets[Index];
			if (Jet == nullptr)
			{
				continue;
			}
			const std::array<float, 2> From = Box->Corner(0, Simulation::EMultiplyAdd::Rounded);
			const std::array<float, 2> To = Box->Corner(3, Simulation::EMultiplyAdd::Rounded);
			const float StartX = NearerX(X, From[0]);
			const float Across = NearerX(X, To[0]) - StartX, Down = To[1] - From[1];
			const float Length = std::sqrt(Down * Down + Across * Across);
			std::array<float, 2> Way{};
			if (1.1920929e-07f <= Length)
			{
				const float Inverse = 1.0f / Length;
				Way = {Across * Inverse, Down * Inverse};
			}
			Jet->Rescale({Index == 2 ? Scale * 0.75f : Scale, Scale});
			Jet->Body.Motion.Position = {StartX, From[1]};
			Jet->HeadAlong(Way);
		}
		PlaceExtraSprite(Barrels, BoxCorner(MuzzleBox, 0).value_or(std::array<float, 2>{}), DrawTurn + Barrel,
			FacingX < 0.0f);
	}
}
