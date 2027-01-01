#include "Simulation/Enemies/Galon.h"

#include "Simulation/Combat/BossGauge.h"
#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Enemies/GalonParameters.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Shots/RefinedShot.h"

#include <cmath>

namespace Psypher
{
	using namespace ObjectFlags;
	namespace Parameter = GalonParameter;

	namespace
	{
		/** The body's poses as a head has it thrown down or struck, through which the head lies too. */
		constexpr int32 ThrownPose = 0x4A, RisingPose = 0x4B, MourningPose = 0x4F;

		/** A head's tracks in one of the ways the necks are drawn: the head whole, its stump once it is lost, and (as the
		 * beast is struck) the neck of one that lies. */
		struct FNeckTracks
		{
			std::array<int32, 3> Whole, Stump, Limp;
		};
		constexpr int32 None = -1;
		constexpr std::array<FNeckTracks, FGalonPart::HeadCount> StandingNecks{{
			{{4, 13, None}, {3, None, None}, {}},
			{{9, 14, None}, {8, None, None}, {}},
			{{12, 15, None}, {11, None, None}, {}},
		}};
		constexpr std::array<FNeckTracks, FGalonPart::HeadCount> StruckNecks{{
			{{4, 16, None}, {3, None, None}, {5, None, None}},
			{{10, 17, None}, {9, None, None}, {11, None, None}},
			{{14, 18, None}, {13, None, None}, {15, None, None}},
		}};
		constexpr std::array<FNeckTracks, FGalonPart::HeadCount> DrawnInNecks{{
			{{2, 5, 16}, {3, 4, None}, {}},
			{{8, 11, 17}, {9, 10, None}, {}},
			{{12, 15, 18}, {13, 14, None}, {}},
		}};
	}

	FGalonPart::FGalonPart(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FRefinedEnemy(BodyAnimations, InParameters, InRandom)
	{
		ObjectType = Type;
		Variant = InVariant;
		Height = 100.0f + Combat::RandomBetween(Random, -0.0f, 0.0f);
	}

	void FGalonPart::Forget(const FRefinedObject& Gone)
	{
		FRefinedEnemy::Forget(Gone);
		if (static_cast<const FRefinedObject*>(Beast) == &Gone)
		{
			Beast = nullptr;
		}
	}

	int32 FGalonPart::MapAnimation(int32 Request)
	{
		switch (Request)
		{
		case 10000: return 0;
		case 10002:
		case 10062: return 9;
		case 10001: return 0x49;
		case 10003: return 0xB;
		case 10004: return 0xC;
		case 10005: return 0xD;
		case 10021: return ThrownPose;
		case 10029: return RisingPose;
		// A head has no death of its own: it lies until its beast has seen to it.
		case 10030: return Variant == HeadVariant ? -1 : ThrownPose;
		default: return -1;
		}
	}

	void FGalonPart::ClassFrameFlags()
	{
		ObjectFlags[0] |= Object::NoPush | Object::OwnMotion | Object::KeepsToFloor;
		ObjectFlags[1] |= Object1::KeepsFacing | Object1::KeepsFacingDown;
	}

	void FGalonPart::LogicPass()
	{
		// A stump is no ground again once she has left it.
		const FRefinedObject* Player = Objects != nullptr ? Objects->Player() : nullptr;
		if (Player != nullptr && (!Player->Grounded() || Player->Body.Ground.Contact.Owner == -1))
		{
			bShowsStump = false;
		}
		FRefinedEnemy::LogicPass();
	}

	uint32 FGalonPart::PlatformsLeftOut() const
	{
		uint32 Out = 0;
		for (int32 Number = 0; Number < HeadCount; ++Number)
		{
			const FGalonHead* Head = Beast != nullptr ? Beast->Head(Number) : nullptr;
			Out |= Head != nullptr && Head->bShowsStump ? 1u << Number : 0u;
		}
		return Out;
	}

	void FGalonPart::MoveByPose(bool bStill)
	{
		SetVelocity({bStill ? 0.0f : PoseMotion()[0], 0.0f});
	}

	void FGalonPart::Depart()
	{
		bDeparted = true;
		ObjectFlags[1] |= Object1::Unshaded | Object1::Numberless;
		ObjectFlags[0] &= ~(Object::Sixteen | Object::Twenty);
		TakeFinalBlow();
	}

	FGalonPart::ENecks FGalonPart::NecksIn(int32 Animation)
	{
		constexpr int32 FirstStruck = 0x48;
		constexpr uint32 StruckPoses = 0x19F, OpenPoses = 0x18000;
		constexpr uint64 StandingPoses = 0xFFC7C3A39, UndergroundPoses = 0xC000000000;
		if (0 <= Animation && Animation < 0x28)
		{
			const uint64 Pose = uint64{1} << Animation;
			return (StandingPoses & Pose) != 0 ? ENecks::Standing
				: (UndergroundPoses & Pose) != 0 ? ENecks::DrawnIn : ENecks::Unchanged;
		}
		if (FirstStruck <= Animation && Animation <= FirstStruck + 0x10)
		{
			const uint32 Pose = 1u << (Animation - FirstStruck);
			return (StruckPoses & Pose) != 0 ? ENecks::Struck : (OpenPoses & Pose) != 0 ? ENecks::Standing : ENecks::Unchanged;
		}
		return ENecks::Unchanged;
	}

	void FGalonPart::ShowNeck(ENecks Necks, const FGalonHead& Head)
	{
		if (Head.Number() < 0 || Necks == ENecks::Unchanged)
		{
			return;
		}
		const auto Index = static_cast<std::size_t>(Head.Number());
		const FNeckTracks& Tracks = Necks == ENecks::Struck ? StruckNecks[Index]
			: Necks == ENecks::DrawnIn ? DrawnInNecks[Index] : StandingNecks[Index];
		const std::array<int32, 3>* Shown = &Tracks.Whole;
		if (Necks != ENecks::Struck)
		{
			Shown = Head.IsLeft() ? &Tracks.Whole : &Tracks.Stump;
		}
		else if (Head.IsLost())
		{
			Shown = &Tracks.Stump;
		}
		else if (const uint16 Action = Head.Action(); Action == ObjectAction::Flinch || Action == ObjectAction::Down
			|| Action == ObjectAction::GetUp)
		{
			Shown = &Tracks.Limp;
		}
		for (const int32 Track : *Shown)
		{
			if (Track != None)
			{
				BodySprite.ShowTrack(Track, true);
			}
		}
		bShowsStump = bShowsStump || Shown != &Tracks.Whole;
	}

	void FGalonPart::DressShot(int32 Kind, FShotLook& Look)
	{
		constexpr int32 Behind = 1, Before = 3;
		Look.Animations = &Animations;
		switch (Kind)
		{
		case GalonShot::Breath:
			Look.Poses[3] = 2;
			break;
		case GalonShot::BreathBehind:
			Look.Poses[3] = 6;
			Look.DrawRank = Behind;
			break;
		case GalonShot::Wraith:
			Look.Animations = Objects != nullptr ? Objects->BodyAnimations(Type, WraithSprites) : nullptr;
			Look.Poses[1] = 9;
			Look.Poses[3] = 0x18;
			Look.Poses[8] = 10;
			Look.DrawRank = Before;
			break;
		case GalonShot::LostBreath:
			Look.Poses[3] = 0x59;
			Look.DrawRank = Behind;
			break;
		case GalonShot::LostBreath + 1:
			Look.Poses[3] = 0x5A;
			break;
		case GalonShot::LostBreath + 2:
			Look.Poses[3] = 0x5B;
			break;
		default:
			break;
		}
	}

	// A head.

	void FGalonHead::AnimationSet()
	{
		bShowsStump = false;
		if (const ENecks Necks = NecksIn(BodySprite.Animation); Necks != ENecks::Unchanged)
		{
			for (std::size_t Track = 0; Track < BodySprite.Tracks.size(); ++Track)
			{
				BodySprite.ShowTrack(static_cast<int32>(Track), false);
			}
			if (Beast != nullptr)
			{
				ShowNeck(Necks, *this);
			}
		}
		BodySprite.Update(false, &BodyEvents);
	}

	void FGalonHead::ClassSetUp()
	{
		FRefinedEnemy::ClassSetUp();
		BodySprite.Flags |= Simulation::SpriteFlags::Undrawn;
		SilenceBody();
		if (Objects != nullptr)
		{
			Objects->Gauges().Assign(*this, false, FBossGauges::MiddleBossKind, Settings().StageLevel, Settings().StageMode);
		}
		bStaysFelled = bStaysFelled || (Beast != nullptr && Beast->bStaysFelled);
	}

	void FGalonHead::ClassFrameFlags()
	{
		FGalonPart::ClassFrameFlags();
		ObjectFlags[1] |= Object1::Unshaken;
	}

	void FGalonHead::AfterStep()
	{
		if (bLost)
		{
			ObjectFlags[0] |= Object::Sixteen;
		}
		if (Beast == nullptr)
		{
			return;
		}
		Body.Motion.Position = Beast->Body.Motion.Position;
		FacingX = Beast->FacingX;
		BodySprite.SetTime(Beast->BodySprite.TimeUnlooped, &BodyEvents);
		if (NecksIn(BodySprite.Animation) == ENecks::DrawnIn)
		{
			ObjectFlags[1] |= Object1::RefusesStagger | Object1::RefusesDown;
		}
		const uint16 Bodys = Beast->Action();
		if (Bodys == ObjectAction::Flinch || Bodys == ObjectAction::Down || Bodys == GalonAction::CallDead)
		{
			ObjectFlags[1] |= Object1::Anchored;
		}
	}

	void FGalonHead::AfterHit(FHitRecord& /*Hit*/)
	{
		if (Beast != nullptr)
		{
			Beast->bHeadStruck = true;
		}
	}

	void FGalonHead::FlinchAction()
	{
		// It is the body that flinches, and the head until the body is done.
		if (Beast != nullptr)
		{
			if (Sequence.OnEntry(0, true))
			{
				Beast->Flinch(-FacingX, 0);
				Beast->SteadyHeads();
			}
			if (Beast->Action() == ObjectAction::Flinch)
			{
				return;
			}
		}
		EndAction(0);
	}

	void FGalonHead::DownAction()
	{
		if (Beast == nullptr)
		{
			EndAction(0);
			return;
		}
		if (Sequence.OnEntry(0, true))
		{
			if (!bLost && HitPoints == 0)
			{
				BeLost();
			}
			else if (!bLost && Beast->HitPoints != 0)
			{
				Beast->KnockDown(-FacingX, 0, nullptr);
			}
			Beast->SteadyHeads();
		}
		const int32 Pose = Beast->BodySprite.Animation;
		const uint16 Bodys = Beast->Action();
		if (Pose != ThrownPose && Pose != RisingPose && Pose != MourningPose && Bodys != ObjectAction::Down
			&& Bodys != ObjectAction::GetUp && Bodys != GalonAction::CallDead)
		{
			EndAction(0);
		}
	}

	void FGalonHead::BeLost()
	{
		bLost = true;
		if (Beast->HitPoints == 0)
		{
			return;
		}
		Beast->Request(GalonAction::CallDead);
		constexpr int32 LastBreak = 2;
		const int32 Breaks = Beast->GaugeBreaks;
		Beast->ChestShut = 0 <= Breaks && Breaks <= LastBreak
			? Parameters.Int(Parameter::ChestShut + static_cast<std::size_t>(Breaks)) : 0;
	}

	void FGalonHead::StandUp()
	{
		constexpr int32 Rests = 180;
		Request(ObjectAction::Idle);
		IdleFrames = Rests;
	}

	void FGalonHead::FlashBegun(bool bBlinking)
	{
		if (Beast != nullptr)
		{
			PassFlash(*Beast, bBlinking, true);
		}
	}

	// A wall.

	int32 FGalonWall::MapAnimation(int32 Request)
	{
		switch (Kind)
		{
		case EKind::Standing: return Request == 10000 ? 0xF : Request == 10030 ? 0x10 : -1;
		case EKind::Fallen: return Request == 10000 ? 0x66 : Request == 10001 ? 0x68 : Request == 10030 ? 0x69 : -1;
		default: return Request == 10000 ? 0xE : -1;
		}
	}

	void FGalonWall::ClassFrameFlags()
	{
		FGalonPart::ClassFrameFlags();
		ObjectFlags[0] |= Object::NearFallStart | Object::PassesMovingFloors;
		ObjectFlags[1] |= Object1::NeverSeized | Object1::Anchored;
	}

	float FGalonWall::FromBeast() const
	{
		return Beast != nullptr ? DistanceAcross(*Beast, false) : 100000.0f;
	}

	bool FGalonWall::IdleStep(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0: Sequence.SetStep(Level, static_cast<uint16>(1 + static_cast<int32>(Kind))); break;
		case 1: DustStep(Level + 1); break;
		case 2:
			if (StandStep(Level + 1))
			{
				Sequence.SetStep(Level, 0);
			}
			break;
		case 3: BurnStep(Level + 1); break;
		default: break;
		}
		return false;
	}

	void FGalonWall::DustStep(uint32 Level)
	{
		if (Sequence.OnEntry(Level, true))
		{
			ChangeAnimation(10000);
		}
		if (AnimationEnded())
		{
			Depart();
		}
	}

	bool FGalonWall::StandStep(uint32 Level)
	{
		constexpr int32 ShowingPose = 99, FallingPose = 100, FallingAttack = 0x201;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(10000);
			}
			if (Parameters.Float(Parameter::WallFrames) <= static_cast<float>(Age))
			{
				Depart();
				break;
			}
			if (!bFallsAtOnce && (FromBeast() < Parameters.Float(Parameter::WallFromBody)
				|| (Engaged != nullptr && Engaged->CanBeTargeted()
					&& Parameters.Float(Parameter::WallToTarget) < DistanceAcross(*Engaged, false))))
			{
				break;
			}
			Sequence.SetStep(Level, 1);
			break;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(ShowingPose);
			}
			if (Shows <= Sequence.Ages()[Level] && BodySprite.MainTrackTurnedBack())
			{
				Sequence.SetStep(Level, 2);
			}
			break;
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				Kind = EKind::Fallen;
				DrawRank = 3;
				ChangeAnimation(FallingPose);
			}
			if (!CommandWindowOpen())
			{
				ObjectFlags[1] |= Object1::RefusesStagger;
			}
			AttackId = FallingAttack;
			return AnimationEnded();
		default:
			break;
		}
		return false;
	}

	void FGalonWall::BurnStep(uint32 Level)
	{
		constexpr int32 BurningAttack = 0x202;
		if (Sequence.OnEntry(Level, true))
		{
			ChangeAnimation(10000);
		}
		AttackId = BurningAttack;
		if (Parameters.Float(Parameter::WallEndsNear) <= FromBeast()
			&& static_cast<float>(Burnt) < Parameters.Float(Parameter::WallBurns))
		{
			++Burnt;
			return;
		}
		Depart();
	}
}
