#include "Simulation/Enemies/Battleship.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Enemies/BattleshipParameters.h"
#include "Simulation/Enemies/Dwarf.h"
#include "Simulation/Math/TableSine.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Shots/RefinedShot.h"
#include "Text/GameTables.h"

#include <cmath>

namespace Psypher
{
	using namespace ObjectFlags;
	namespace Parameter = BattleshipParameter;

	namespace
	{
		constexpr float RadiansPerDegree = 0.017453292f;
		/** Frame flags: spared its last blow, out of play. */
		constexpr uint32 Spared = 1u << 20, OutOfPlay = 1u << 16;
	}

	FBattleshipCaptain::FBattleshipCaptain(const FSpriteAnimationSet& BodyAnimations,
		const FRefinedParameters& InParameters, Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FRefinedEnemy(BodyAnimations, InParameters, InRandom)
	{
		ObjectType = FBattleship::Type;
		Variant = InVariant;
		DrawRank = 0;
		// The factory's set-up: its height within a spread of none.
		Height = 100.0f + Combat::RandomBetween(Random, -0.0f, 0.0f);
	}

	void FBattleshipCaptain::Forget(const FRefinedObject& Gone)
	{
		FRefinedEnemy::Forget(Gone);
		if (static_cast<const FRefinedObject*>(Ship) == &Gone)
		{
			// He goes with his ship.
			Ship = nullptr;
			bTaskEnded = true;
		}
	}

	int32 FBattleshipCaptain::MapAnimation(int32 Request)
	{
		switch (Request)
		{
		case 10000: return 0x94;
		case 10001: return 0xA2;
		case 10031: return 0xA4;
		case 10032: return 0xA5;
		case 10033: return 0xA6;
		case 10034: return 0xA7;
		case 10062: return 0x95;
		default: return -1;
		}
	}

	void FBattleshipCaptain::EntranceEnded()
	{
		Request(BattleshipCaptainAction::Gone);
	}

	bool FBattleshipCaptain::Point(uint16 As, int32 Line)
	{
		if (Action() != ObjectAction::Idle)
		{
			return false;
		}
		Ordered = As;
		OrderLine = Line;
		IdleFrames = 0;
		return true;
	}

	void FBattleshipCaptain::FallOverboard()
	{
		if (Action() == BattleshipCaptainAction::Gone)
		{
			return;
		}
		EndStatuses();
		// A dwarf falls from the deck in his stead: thrown, or dead with his ship felled.
		FRefinedEnemy* Out = Objects != nullptr
			? Objects->MakeActor(FDwarf::Type, FBattleship::DwarfVariant, *this, Body.Motion.Position, FacingX) : nullptr;
		if (Out != nullptr)
		{
			constexpr int32 ThrownIn = 5;
			if (Ship == nullptr || Ship->HitPoints != 0)
			{
				Out->SetEntranceMode(ThrownIn);
			}
			else
			{
				Out->bShowsNoNumbers = true;
				Out->bEntersInTheAir = true;
				Out->MarkToBeFelled();
			}
		}
		Request(BattleshipCaptainAction::Gone);
		Hide();
		AwayFrames = static_cast<int32>(Parameters.Float(Parameter::AwaySeconds) * 60.0f);
	}

	void FBattleshipCaptain::PlaceAboard(std::array<float, 2> Place, float Turn, int32 Depth)
	{
		Body.Motion.Position = Place;
		Body.Motion.Previous = Place;
		DrawTurn = Turn;
		DepthAboard = Depth;
	}

	void FBattleshipCaptain::SyncSprites()
	{
		FRefinedObject::SyncSprites();
		BodySprite.Depth += DepthAboard;
	}

	void FBattleshipCaptain::AfterStep()
	{
		ObjectFlags[0] |= Object::OwnMotion | Object::NoPush | Spared | Object::PassesFloors | Object::Floating;
		ObjectFlags[1] |= Object1::NeverLeftBehind | Object1::NeverFallenAway;
		if (Ship != nullptr && Ship->LeavesMap())
		{
			ObjectFlags[2] |= Object2::FadesOffRadar;
		}
		if (Action() == BattleshipCaptainAction::Gone)
		{
			ObjectFlags[2] |= 1u << 16;
		}
	}

	void FBattleshipCaptain::AfterHit(FHitRecord& Hit)
	{
		FRefinedEnemy::AfterHit(Hit);
		if (HitPoints == 1 && Action() != BattleshipCaptainAction::Gone)
		{
			FallOverboard();
			ObjectFlags[0] |= OutOfPlay;
		}
	}

	bool FBattleshipCaptain::ChooseAttacking()
	{
		// The ship's order first.
		if (0 <= Ordered)
		{
			Request(static_cast<uint16>(Ordered));
			Ordered = -1;
			return true;
		}
		const FTargetMeasure Measure = MeasureTarget(*Engaged);
		Combat::FWeightedChoices Out;
		if (Measure.bBehind)
		{
			Out.Add(ObjectAction::Turn, 0xFFFF);
		}
		else if (ChosenAfter != ObjectAction::Idle)
		{
			Out.Add(ObjectAction::Idle, 0xFFFF);
			IdleFrames = 180;
		}
		else if (300.0f <= Measure.Straight)
		{
			IdleFrames = 60;
			Out.Add(ObjectAction::Idle, 0xFFFF);
		}
		else
		{
			Out.Add(BattleshipCaptainAction::LookOut, 0x7FFF);
			Out.Add(BattleshipCaptainAction::ScatterBombs, 0x4CCC);
			if (HitPointShare() < 0.5f)
			{
				Out.Add(ObjectAction::Guard, 0x6666);
			}
		}
		Request(static_cast<uint16>(FBattleship::PickOf(Random, Out)));
		return true;
	}

	void FBattleshipCaptain::ClassAction(uint16 Number)
	{
		switch (Number)
		{
		case BattleshipCaptainAction::Order:
			PointSteps(0x96, 0x97, Object1::RefusesStagger);
			break;
		case BattleshipCaptainAction::OrderAhead:
			PointSteps(0x98, 0x99, Object1::RefusesStagger | Object1::BodySilent);
			break;
		case BattleshipCaptainAction::OrderTwice:
			PointTwiceSteps();
			break;
		case BattleshipCaptainAction::LookOut:
			LookOut();
			break;
		case BattleshipCaptainAction::ScatterBombs:
			ScatterBombs();
			break;
		case BattleshipCaptainAction::ComeUp:
			ObjectFlags[1] |= Object1::RefusesStagger;
			if (PlayToEnd(2, 0xA9))
			{
				EndAction(0);
			}
			break;
		case BattleshipCaptainAction::Gone:
			StayGone();
			break;
		default:
			break;
		}
	}

	void FBattleshipCaptain::PointSteps(int32 Raising, int32 Pointing, uint32 Flags)
	{
		ObjectFlags[1] |= Flags;
		switch (Sequence.Steps()[1])
		{
		case 0:
			PlayToEnd(2, Raising);
			if (Sequence.Ages()[1] == 0x1E)
			{
				PlaySound(OrderLine);
			}
			if (0x5A < Sequence.Ages()[1])
			{
				Sequence.SetStep(1, 1);
			}
			break;
		case 1:
			if (PlayToEnd(2, Pointing))
			{
				Sequence.SetStep(1, 2);
			}
			break;
		case 2:
			if (0x3C < Sequence.Ages()[1])
			{
				EndAction(0);
			}
			break;
		default:
			break;
		}
	}

	void FBattleshipCaptain::PointTwiceSteps()
	{
		ObjectFlags[1] |= Object1::RefusesStagger | Object1::BodySilent;
		const uint16 Step = Sequence.Steps()[1];
		switch (Step)
		{
		case 0:
		case 1:
			if (Step == 1 && Sequence.OnEntry(1, true))
			{
				PlaySound(OrderLine);
			}
			PlayToEnd(2, Step == 0 ? 0x9A : 0x9B);
			if (0x28 < Sequence.Ages()[1])
			{
				Sequence.SetStep(1, static_cast<uint16>(Step + 1));
			}
			break;
		case 2:
			if (PlayToEnd(2, 0x9C))
			{
				Sequence.SetStep(1, 3);
			}
			break;
		case 3:
			if (0x3C < Sequence.Ages()[1])
			{
				EndAction(0);
			}
			break;
		default:
			break;
		}
	}

	void FBattleshipCaptain::LookOut()
	{
		constexpr int32 LookAttack = 0x21;
		AttackId = LookAttack;
		switch (Sequence.Steps()[1])
		{
		case 0:
			if (PlayToEnd(2, 0x9D))
			{
				Sequence.SetStep(1, 1);
			}
			break;
		case 1:
			// His spyglass put out ahead, while the ship lies still.
			if (Sequence.OnEntry(1, true) && Ship != nullptr && std::fabs(Ship->Velocity()[0]) < 5.0f)
			{
				const auto& Place = Body.Motion.Position;
				if (FRefinedShot* Glass = LaunchShot(BattleshipShot::Spyglass, {Place[0] + FacingX * 50.0f, Place[1]},
					{FacingX, 0.0f}))
				{
					const float Speed = Parameters.Float(Parameter::SpyglassSpeed);
					Glass->SetStartSpeed(Speed);
					Glass->SetTopSpeed(Speed);
					Glass->ExpireIn(static_cast<int32>(Parameters.Float(Parameter::SpyglassTime)));
					Glass->SetFade(-0x20);
				}
			}
			if (PlayToEnd(2, 0x9E))
			{
				EndAction(0);
			}
			break;
		default:
			break;
		}
	}

	void FBattleshipCaptain::ScatterBombs()
	{
		switch (Sequence.Steps()[1])
		{
		case 0:
			PlayToEnd(2, 0xA0);
			if (0x78 < Sequence.Ages()[1])
			{
				Sequence.SetStep(1, 1);
			}
			break;
		case 1:
		{
			if (PlayToEnd(2, 0xA1))
			{
				EndAction(0);
			}
			if (!ShotPointPosed())
			{
				break;
			}
			// A fan of them, up and out to either side.
			const auto& Place = Body.Motion.Position;
			const std::array<float, 2> From{Place[0] + FacingX * 19.0f,
				Parameters.Float(Parameter::CaptainBombDown) + Place[1]};
			const int32 Count = static_cast<int32>(Parameters.Float(Parameter::CaptainBombs));
			const float Spread = Parameters.Float(Parameter::CaptainBombSpread);
			const float Speed = Parameters.Float(Parameter::CaptainBombSpeed);
			float Degrees = Spread * -0.5f + 90.0f;
			for (int32 Left = Count; Left != 0; --Left)
			{
				const std::array<float, 2> Way = Simulation::TableWay(GameQuarterSine(), Degrees * RadiansPerDegree);
				Degrees = Degrees + Spread / static_cast<float>(Count - 1);
				if (FRefinedShot* Bomb = LaunchShot(BattleshipShot::CaptainBomb, From,
					{Speed * Way[0], -(Way[1] * Speed)}))
				{
					Bomb->SetStartSpeed(Speed);
				}
			}
			break;
		}
		default:
			break;
		}
	}

	void FBattleshipCaptain::StayGone()
	{
		ObjectFlags[2] |= Object2::Hidden;
		ObjectFlags[0] |= OutOfPlay | Object::OutOfSight;
		if (!bMayComeBack)
		{
			return;
		}
		if (AwayFrames != 0)
		{
			--AwayFrames;
		}
		else if (Ship != nullptr && Ship->Action() != ObjectAction::Turn)
		{
			Request(BattleshipCaptainAction::ComeUp);
			Restore();
		}
	}

	void FBattleshipCaptain::DressShot(int32 Kind, FShotLook& Look)
	{
		if (Kind == BattleshipShot::Spyglass)
		{
			Look.Poses[3] = 0x8F;
		}
		else if (Kind == BattleshipShot::CaptainBomb)
		{
			// A dwarf's bomb, harmless as it flies: it bursts in the common effects' blast where it lands.
			const FSpriteAnimationSet* Dwarfs = Objects != nullptr ? Objects->BodyAnimations(FDwarf::Type) : nullptr;
			if (Dwarfs != nullptr)
			{
				Look = FShotLook{};
				Look.Animations = Dwarfs;
			}
			Look.Poses[3] = 0x2D;
			Look.Poses[7] = 7;
			Look.bEndsInCommonEffects = true;
			Look.bHarmlessInFlight = true;
			Look.LandedAttack = 0x22;
		}
	}
}
