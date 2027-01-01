#include "Simulation/Enemies/LastDragon.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Effects/StageEffects.h"
#include "Simulation/Enemies/LastDragonParameters.h"
#include "Simulation/Math/EasedProgress.h"
#include "Simulation/Math/TableSine.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Objects/StageFixtures.h"
#include "Simulation/Shots/RefinedShot.h"
#include "Text/GameTables.h"

#include <algorithm>

namespace Psypher
{
	using namespace ObjectFlags;
	namespace Parameter = LastDragonParameter;

	namespace
	{
		/** It hangs in the sky before the player has climbed to it. */
		constexpr std::array<float, 2> FirstPlace{1100.0f, -1200.0f};
		/** Its poses: at rest, struck, falling. */
		constexpr int32 RestingPose = 8, StruckPose = 9, FallingPose = 0xA;
		/** The view an effect lies over everything in, about its middle. */
		constexpr int32 WholeView = 40;
		/** The burst as a part of it breaks off and as it falls; what it breathes its last in. */
		constexpr int32 Burst = 0x29, LastBreath = 0x28;
		/** The boxes its parts burst off it at; the frames the burst and its phase wait for the view to turn to it. */
		constexpr uint32 PartBox = 0x10;
		constexpr int32 ShedWait = 40;
		/** Felled, the whole view goes white from this frame on, over so many. */
		constexpr uint32 WhitensAt = 180;
		constexpr int32 Whitens = 90;
		/** Below this height of the view its tail is out of it. */
		constexpr float TailFloor = -1200.0f;

		/** Where it keeps to once it follows her: behind the view's middle, within these places across; over its middle as it
		 * gusts; and how far above it she may stand on it before it rises under her. */
		constexpr float BehindMiddle = -250.0f, LeastX = 1250.0f, MostX = 3552.0f, AboveMiddle = -80.0f, StoodOnAbove = -300.0f;
		constexpr float AnyDistance = 100000.0f;

		constexpr float BiteReach = 400.0f;
	}

	FLastDragon::FLastDragon(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FRefinedEnemy(BodyAnimations, InParameters, InRandom)
	{
		ObjectType = Type;
		Variant = InVariant;
		SetSpriteCount(2);
		bSuppliesStageCollision = true;
		bQuietEnd = true;
		bKeepsColoursFallen = true;
		DrawRank = 3;
		Height = 100.0f + Combat::RandomBetween(Random, -0.0f, 0.0f);
	}

	void FLastDragon::ClassSetUp()
	{
		FRefinedEnemy::ClassSetUp();
		Body.Motion.Position = FirstPlace;
	}

	int32 FLastDragon::MapAnimation(int32 Request)
	{
		switch (Request)
		{
		case 10000: return RestingPose;
		case 10001: return StruckPose;
		case 10030: return FallingPose;
		default: return -1;
		}
	}

	// Its frame.

	void FLastDragon::ClassFrameFlags()
	{
		bFollows = true;
		bGusts = false;
		if (Objects == nullptr)
		{
			return;
		}
		constexpr float RadiansPerDegree = 0.017453292f;
		const std::array<float, 2> Way = Simulation::TableWay(GameQuarterSine(),
			static_cast<float>(Objects->StageTicks()) * RadiansPerDegree);
		const float Radius = Parameters.Float(Parameter::WaftRadius);
		DrawOffset[0] = Parameters.Float(Parameter::WaftAcross) * Way[0] * Radius + DrawOffset[0];
		DrawOffset[1] = Parameters.Float(Parameter::WaftDown) * Way[1] * Radius + DrawOffset[1];
		if (bBroken)
		{
			bBroken = false;
			BreakPart();
		}
	}

	void FLastDragon::BreakPart()
	{
		RaiseOverView(Burst, true);
		const auto TakeLayer = [this](std::string_view Label)
		{
			if (Objects->Fixtures != nullptr)
			{
				Objects->Fixtures->SelectLayer(Label, 0);
			}
		};
		switch (Gone)
		{
		case 0:
			ShedPart(0x26, 1);
			TakeLayer("LY_BODY1");
			break;
		case 1:
			ShedPart(0x27, 0);
			TakeLayer("LY_BODY2");
			break;
		case 2:
			TakeLayer("LY_BODY3");
			[[fallthrough]];
		default:
			Gone = std::min(Gone + 1, LastPhase);
			return;
		}
		// Either drives it out of the view.
		bRetreats = true;
		ObjectFlags[0] |= Object::Sixteen;
	}

	void FLastDragon::ShedPart(int32 Animation, uint32 Box)
	{
		const std::array<float, 2> Place = BoxCorner(PartBox, 0, Box).value_or(std::array<float, 2>{});
		FStageEffect& Shed = Objects->Effects().Make(StageEffectKind::Plain);
		Shed.SetAnimation(Animations, Animation);
		Shed.Place = Place;
		Shed.Direction = {FacingX, 0.0f};
		Shed.Delay = ShedWait;
		constexpr int32 TurnsIn = 20, Stays = 45;
		Objects->RequestPointFocus(Place, 1.0f, TurnsIn, Stays, true);
		ShedFrames = 0;
	}

	void FLastDragon::RunOwnTasks()
	{
		FRefinedEnemy::RunOwnTasks();
		// Counted through the pause the view's turn holds the objects for.
		if (ShedFrames < 0)
		{
			return;
		}
		if (ShedFrames < ShedWait)
		{
			++ShedFrames;
			return;
		}
		Gone = std::min(Gone + 1, LastPhase);
		ShedFrames = -1;
	}

	void FLastDragon::AfterStep()
	{
		ObjectFlags[0] |= Object::Floating | Object::PassesFloors | Object::NoPush;
		if (Action() != ObjectAction::Death)
		{
			return;
		}
		ObjectFlags[0] |= Object::TwentyFour;
		if (Sequence.Ages()[0] == WhitensAt && Objects != nullptr)
		{
			Objects->Screens.Fade.Begin(FScreenFade::EWay::Out, Whitens, FScreenFade::EShade::White);
		}
	}

	void FLastDragon::ClassAfterSequence()
	{
		ObjectFlags[1] |= Object1::KeepsFacing;
		if (bRetreats)
		{
			ObjectFlags[0] |= Object::Sixteen;
			bFollows = false;
		}
		if (Objects == nullptr)
		{
			return;
		}
		WhipTail();
		Follow();
	}

	void FLastDragon::WhipTail()
	{
		++TailFrames;
		if (Gone < 2 || TailFrames < static_cast<uint32>(Parameters.Int(Parameter::TailEvery)))
		{
			return;
		}
		const FStageCameraPose& View = Objects->Camera().Pose();
		if (View.Y < TailFloor)
		{
			TailFrames = 0;
			LaunchShot(LastDragonShot::Tail, {View.X, View.Y}, {FacingX, 0.0f});
		}
	}

	void FLastDragon::Follow()
	{
		const FRefinedObject* Player = Objects->Player();
		if (!bFollows || HitPoints == 0 || Player == nullptr)
		{
			return;
		}
		std::array<float, 2>& Place = Body.Motion.Position;
		std::array<float, 2> To{};
		if (Gone == 0)
		{
			To = {Parameters.Float(Parameter::FirstX), Parameters.Float(Parameter::FirstY)};
		}
		else if (Gone == 1)
		{
			To = {Parameters.Float(Parameter::SecondX), Parameters.Float(Parameter::SecondY)};
		}
		else
		{
			const FStageCameraPose& View = Objects->Camera().Pose();
			To = {FacingX * BehindMiddle + View.X, View.Y + AboveMiddle};
			if (!bGusts)
			{
				// Stood on, it keeps its height, or she would never reach the ground above it.
				const float Hers = Player->Body.Motion.Position[1];
				To[0] = std::clamp(To[0], LeastX, MostX);
				if (PlayerAboard(false) && StoodOnAbove < Hers - Place[1])
				{
					To[1] = Place[1];
				}
			}
		}
		To[0] = NearerX(Place[0], To[0]);
		Simulation::StepToward(Place[0], To[0], Parameters.Float(Parameter::FollowAcross), AnyDistance, 1.0f);
		Simulation::StepToward(Place[1], To[1], Parameters.Float(Parameter::FollowDown), AnyDistance, 1.0f);
	}

	void FLastDragon::DrawPass()
	{
		// What is gone of it is not shown, and what comes out from under it is not yet. Its bite's poses have a track less
		// before these.
		const int32 Before = BodySprite.Animation == 13 || BodySprite.Animation == 14 ? 1 : 0;
		const auto Show = [&](int32 Track, bool bShown) { BodySprite.ShowTrack(Track - Before, bShown); };
		Show(14, Gone < 1);
		Show(13, Gone < 2);
		Show(15, 3 <= Gone);
		Show(16, 4 <= Gone);
		Show(17, LastPhase <= Gone);
		// The game hides one more, whose number was never set: it takes what is left over of the last, that track's flags as
		// they now stand.
		const auto Last = static_cast<std::size_t>(17 - Before);
		if (Last < BodySprite.Tracks.size())
		{
			BodySprite.ShowTrack(BodySprite.Tracks[Last].Flags, false);
		}
		FRefinedEnemy::DrawPass();
	}

	void FLastDragon::ActionChanging(uint16 Next)
	{
		if (Next != ObjectAction::Death || Objects == nullptr)
		{
			return;
		}
		RaiseOverView(Burst, true);
		const std::array<float, 2>& Place = Body.Motion.Position;
		FStageCameraFocus Focus;
		Focus.Position = {Place[0] + FacingX * -60.0f, Place[1] - 60.0f};
		Focus.Zoom = 0.8f;
		Focus.PositionIn = Focus.ZoomIn = Focus.PositionOut = Focus.ZoomOut = {0, 20};
		Objects->Camera().Sequence.BeginFocus(Focus);
		if (FStageEffect* Breath = RaiseOwnEffect(LastBreath))
		{
			Breath->Place = {FacingX * -62.0f + Place[0], Place[1] - 150.0f};
		}
	}

	FStageEffect* FLastDragon::RaiseOverView(int32 Animation, bool bUnheld)
	{
		FStageEffect* Effect = RaiseOwnEffect(Animation, bUnheld);
		if (Effect != nullptr)
		{
			Effect->View = WholeView;
			Effect->Place = {};
		}
		return Effect;
	}

	// Struck.

	void FLastDragon::GaugeBroken()
	{
		FRefinedEnemy::GaugeBroken();
		bBroken = true;
		ObjectFlags[0] |= Object::Sixteen;
	}

	void FLastDragon::AfterHit(FHitRecord& Hit)
	{
		FRefinedEnemy::AfterHit(Hit);
		// With no gauge left to break it is its hit points that tell.
		if (Objects == nullptr || Objects->Gauges().StandingFor(*this) == nullptr)
		{
			Gone = std::max(Gone, HitPointShare() < 0.5f ? LastPhase : LastPhase - 1);
		}
	}

	// Its choice.

	bool FLastDragon::MayChooseAfter(uint16 Number) const
	{
		return Number == LastDragonAction::Bite || Number == LastDragonAction::Gust || FRefinedEnemy::MayChooseAfter(Number);
	}

	bool FLastDragon::ChooseAttacking()
	{
		using namespace LastDragonAction;
		if (!bRetreats)
		{
			// Between its attacks it rests long.
			constexpr int32 Rests = 180;
			IdleFrames = Rests;
		}
		if (bRetreats || ChosenAfter == Bite || ChosenAfter == Gust)
		{
			Request(Retreat);
			return true;
		}
		const FTargetMeasure Measure = MeasureTarget(*Engaged);
		Combat::FWeightedChoices Table;
		if (Choices % 3 == 0)
		{
			Table.Add(ObjectAction::Idle, 0xFFFF);
		}
		else
		{
			if (Measure.Gap < BiteReach && 2 <= Gone)
			{
				Table.Add(Bite, 0x7FFF);
			}
			if (2 <= Gone && Choices % 5 == 0)
			{
				Table.Add(Gust, 0xFFFF);
			}
			else
			{
				Table.Add(Bullets, 0x6666);
				if (1 <= Gone)
				{
					Table.Add(Thunder, 0x7FFF);
				}
				if (Gone < 2)
				{
					Table.Add(ObjectAction::Idle, 0x4CCC);
				}
				else if (Measure.bBehind)
				{
					Table.Add(GroundLightning, 0x7FFF);
				}
			}
		}
		Request(static_cast<uint16>(Table.Pick(Random)));
		++Choices;
		return true;
	}

	void FLastDragon::DressShot(int32 Kind, FShotLook& Look)
	{
		constexpr int32 BulletAttack = 0x329;
		Look.Animations = &Animations;
		switch (Kind)
		{
		case LastDragonShot::Thunder:
			Look.Poses[3] = 0x20;
			break;
		case LastDragonShot::GroundBolt:
			Look.Poses[3] = 0x21;
			Look.Poses[8] = 0x22;
			break;
		case LastDragonShot::Bullet:
			Look.Poses[3] = 0x23;
			Look.Poses[4] = 0x24;
			Look.Poses[8] = 0x25;
			Look.StruckAttack = Look.VanishAttack = BulletAttack;
			break;
		case LastDragonShot::Tail:
			Look.Poses[0] = 0x1C;
			Look.Poses[3] = 0x1D;
			break;
		default:
			break;
		}
	}
}
