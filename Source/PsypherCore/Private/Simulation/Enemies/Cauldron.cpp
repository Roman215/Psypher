#include "Simulation/Enemies/Cauldron.h"

#include "Simulation/Combat/BossGauge.h"
#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Enemies/CauldronDrone.h"
#include "Simulation/Enemies/CauldronParameters.h"
#include "Simulation/Enemies/WizardEye.h"
#include "Simulation/Math/TableArctangent.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"

#include <algorithm>

namespace Psypher
{
	using namespace ObjectFlags;
	using namespace CauldronAction;
	namespace Parameter = CauldronParameter;

	namespace
	{
		constexpr float FramesPerSecond = 60.0f;
		/** How fast it walks. */
		constexpr float Pace = 1.3333334f;
		/** Its extra sprites: what is drawn behind its parts, and before them. */
		constexpr int32 BehindSprite = 1, BeforeSprite = 2, SpriteCount = 3;
		/** The box of its pose each part stands in, and the poses its tentacles have no place in. */
		constexpr uint32 PartBox = 0x10;
		constexpr std::array<int32, 12> WithoutTentacles{0x25, 0x26, 0x27, 0x2B, 0x2C, 0x2D, 0x91, 0x93, 0x94, 0x95, 0x9A,
			0x9B};
		constexpr float QuakeSize = 8.0f, QuakeFades = 0.9f;

		/** The poses its extra sprites take in one of its own, behind its parts and before them. */
		std::array<int32, 2> PosesAbout(int32 Pose)
		{
			switch (Pose)
			{
			case 0:
			case 0x28:
			case 0x2A: return {1, 2};
			case 0x4B: return {0x4C, 0x4E};
			case 0x4F: return {0x52, 0x55};
			case 0x50: return {0x53, 0x56};
			case 0x51: return {0x54, 0x57};
			case 0x96: return {0x97, 0x98};
			default: return {-1, -1};
			}
		}
	}

	FCauldronPart::FCauldronPart(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FRefinedEnemy(BodyAnimations, InParameters, InRandom)
	{
		ObjectType = Type;
		Variant = InVariant;
		Height = 100.0f + Combat::RandomBetween(Random, -0.0f, 0.0f);
	}

	void FCauldronPart::Forget(const FRefinedObject& Gone)
	{
		FRefinedEnemy::Forget(Gone);
		if (static_cast<const FRefinedObject*>(Whole) == &Gone)
		{
			Whole = nullptr;
		}
	}

	void FCauldronPart::RaiseRing(FLightRing::EWay Way, std::array<float, 2> Place)
	{
		if (Objects != nullptr)
		{
			Objects->Effects().MakeOf<FLightRing>(StageEffectKind::LightRing, Way).Place = Place;
		}
	}

	void FCauldronPart::RequestOnce(uint16 Wanted)
	{
		if (Action() != Wanted)
		{
			Request(Wanted);
		}
	}

	void FCauldronPart::RestoreInto(uint16 Wanted)
	{
		if (Action() != Wanted)
		{
			Restore();
			Request(Wanted);
		}
	}

	FCauldron::FCauldron(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FCauldronPart(BodyAnimations, InParameters, InRandom, InVariant)
	{
		Whole = this;
		bSuppliesStageCollision = true;
		SetSpriteCount(SpriteCount);
	}

	void FCauldron::Forget(const FRefinedObject& Gone)
	{
		FCauldronPart::Forget(Gone);
		const auto LetGo = [&Gone](auto*& Link)
		{
			if (static_cast<const FRefinedObject*>(Link) == &Gone)
			{
				Link = nullptr;
			}
		};
		std::for_each(Limbs.begin(), Limbs.end(), LetGo);
		std::for_each(Sunken.begin(), Sunken.end(), LetGo);
	}

	float FCauldron::DroneHeight() const
	{
		switch (Stance)
		{
		case EStance::Standing:
		case EStance::LastStand: return Parameters.Float(CauldronDroneParameter::StandingHeight);
		case EStance::Open: return Parameters.Float(CauldronDroneParameter::CoreHeight);
		default: return Parameters.Float(CauldronDroneParameter::SunkenHeight);
		}
	}

	bool FCauldron::EyeStands() const
	{
		return Eye() != nullptr && Eye()->HitPoints != 0 && Eye()->Action() != CauldronPartAction::Withdrawn;
	}

	int32 FCauldron::OpenFramesLeft() const
	{
		return static_cast<int32>(Parameters.Float(Parameter::CoreSeconds) * FramesPerSecond) - OpenFrames;
	}

	bool FCauldron::BrokenFrom(std::size_t Number) const
	{
		return static_cast<int32>(Parameters.Float(Number)) <= GaugeBreaks;
	}

	void FCauldron::ShakeView(float Size, float Decay, int32 Frames)
	{
		if (Objects != nullptr)
		{
			Objects->Camera().Sequence.Shake.Queue(ECameraShakeAxis::Vertical, {0.0f, Size, Size, Decay, Frames});
		}
	}

	// Its poses.

	int32 FCauldron::MapAnimation(int32 Request)
	{
		const bool bSunken = Stance == EStance::Sunken, bStanding = Stance == EStance::Standing;
		switch (Request)
		{
		case 10000:
			return bSunken ? 0x2B : bStanding ? 0 : Stance == EStance::Open ? 0x93 : 0x96;
		case 10001: return Stance == EStance::Open ? 0x94 : -1;
		case 20012: return bSunken ? 0x58 : bStanding ? 0x4F : -1;
		case 20013: return bSunken ? 0x59 : bStanding ? 0x50 : -1;
		case 20014: return bSunken ? 0x5A : bStanding ? 0x51 : -1;
		default: return -1;
		}
	}

	void FCauldron::AnimationSet()
	{
		const std::array<int32, 2> About = PosesAbout(BodySprite.Animation);
		for (const int32 Index : {BeforeSprite, BehindSprite})
		{
			SetRefinedSpritePose(*SpriteAt(Index), About[static_cast<std::size_t>(Index - 1)], 0.0f,
				&ExtraEvents[static_cast<std::size_t>(Index - 1)]);
		}
		// Its tentacles and engines turn with it, and begin their poses with its.
		for (int32 Index = FirstTentacle; Index < LimbCount; ++Index)
		{
			if (FCauldronLimb* Limb = Limbs[static_cast<std::size_t>(Index)])
			{
				Limb->FacingX = FacingX;
				Limb->PlayAnimation(Limb->BodySprite.Animation, 0.0f, false);
			}
		}
	}

	// Its frame.

	void FCauldron::ClassSetUp()
	{
		FCauldronPart::ClassSetUp();
		FacingX = -1.0f;
		MakeLimbs();
		FaceArms();
		for (int32 Index = 0; Index < 2; ++Index)
		{
			if (Arm(Index) != nullptr)
			{
				Arm(Index)->bNotOut = false;
			}
		}
		if (Objects != nullptr && Eye() != nullptr)
		{
			Objects->RequestObjectFocus(*Eye(), {0.0f, 0.0f}, 0.7f, 60, 80, false);
		}
	}

	void FCauldron::MakeLimbs()
	{
		constexpr std::array<int32, LimbCount> Order{0, 1, 2, 3, 4, 14, 15, 5, 6, 7, 8, 9, 10, 11, 12, 13};
		for (const int32 Index : Order)
		{
			const int32 LimbVariant = Index == EyeNumber ? EyeVariant : Index < FirstTentacle ? ArmVariant
				: Index < FirstEngine ? TentacleVariant : EngineVariant;
			auto* Made = Objects != nullptr
				? static_cast<FCauldronLimb*>(Objects->MakeActor(Type, LimbVariant, *this, Body.Motion.Position, FacingX)) : nullptr;
			Limbs[static_cast<std::size_t>(Index)] = Made;
			if (Made != nullptr)
			{
				Made->Whole = this;
				Made->Number = Index;
			}
		}
	}

	void FCauldron::FaceArms()
	{
		for (int32 Index = 0; Index < ArmCount; ++Index)
		{
			if (Arm(Index) != nullptr)
			{
				Arm(Index)->FacingX = Index % 2 == 0 ? -FacingX : FacingX;
			}
		}
	}

	void FCauldron::ClassFirstPass()
	{
		if (Parameters.Float(Parameter::CoreCloses) != 0.0f)
		{
			OpenFrames = Stance == EStance::Open ? OpenFrames + 1 : 0;
		}
	}

	void FCauldron::ClassFrameFlags()
	{
		ObjectFlags[0] |= Object::NoPush;
		ObjectFlags[1] |= Object1::KeepsFacing | Object1::KeepsFacingDown | Object1::AlwaysFlinches;
	}

	void FCauldron::AfterStep()
	{
		ObjectFlags[0] |= Object::PassesMovingFloors;
		// Its parts stand where its pose, as its last step left it, carries them.
		BodySprite.Pose();
		const bool bTentacles = std::find(WithoutTentacles.begin(), WithoutTentacles.end(), BodySprite.Animation)
			== WithoutTentacles.end();
		float Angle = 0.0f;
		for (int32 Index = 0; Index < LimbCount; ++Index)
		{
			FCauldronLimb* Limb = Limbs[static_cast<std::size_t>(Index)];
			if (Limb == nullptr)
			{
				continue;
			}
			const std::optional<std::array<float, 2>> At = BoxCorner(PartBox, 3, static_cast<uint32>(Index));
			const std::optional<std::array<float, 2>> From = BoxCorner(PartBox, 0, static_cast<uint32>(Index));
			if (At && From && *At != *From)
			{
				Angle = static_cast<float>(Simulation::TableArctangent(-((*From)[1] - (*At)[1]), -((*From)[0] - (*At)[0])))
					* 9.58738e-05f;
				Angle = FacingX < 0.0f ? -Angle : Angle;
			}
			const bool bIsTentacle = FirstTentacle <= Index && Index < FirstEngine;
			Limb->bNoPlace = !At || (bIsTentacle && !bTentacles);
			Limb->Body.Motion.Position = At.value_or(std::array<float, 2>{0.0f, 0.0f});
			Limb->Angle = FacingX < 0.0f ? 3.1415927f - Angle : Angle;
		}
	}

	// Its parts.

	void FCauldron::LetArmsOut()
	{
		for (int32 Index = 0; Index < ArmCount; ++Index)
		{
			if (Arm(Index) != nullptr)
			{
				Arm(Index)->bNotOut = false;
			}
		}
	}

	void FCauldron::TurnArms()
	{
		if (Turn < ArmCount - 1)
		{
			++Turn;
		}
		else
		{
			Turn = 0;
			Round = 0 < Round ? 0 : Round + 1;
		}
		for (int32 Index = 0; Index < ArmCount; ++Index)
		{
			if (Arm(Index) != nullptr)
			{
				Arm(Index)->Turn = Turn;
				Arm(Index)->Round = Round;
			}
		}
	}

	void FCauldron::ReviveArms()
	{
		if (!EyeStands())
		{
			return;
		}
		for (int32 Index = 0; Index < ArmCount; ++Index)
		{
			if (Arm(Index) != nullptr)
			{
				Arm(Index)->RestoreInto(CauldronPartAction::ComeOut);
			}
		}
		FaceArms();
	}

	void FCauldron::BringArmsBack()
	{
		for (int32 Index = 0; Index < ArmCount; ++Index)
		{
			const FCauldronArm* Which = Arm(Index);
			if (Which != nullptr && !Which->bNotOut
				&& (Which->HitPoints != 0 || Which->Action() != CauldronPartAction::Withdrawn))
			{
				ArmsWait = static_cast<int32>(Parameters.Float(Parameter::ArmsCome));
				return;
			}
		}
		if (0 < ArmsWait)
		{
			--ArmsWait;
			return;
		}
		TurnArms();
		ReviveArms();
	}

	void FCauldron::Withdraw(FCauldronLimb* Limb)
	{
		if (Limb != nullptr && Limb->Action() != CauldronPartAction::Withdrawn
			&& (Limb->Action() != ObjectAction::Death || Limb->HitPoints != 0))
		{
			Limb->Request(CauldronPartAction::Withdrawn);
		}
	}

	void FCauldron::WithdrawArms()
	{
		for (int32 Index = 0; Index < ArmCount; ++Index)
		{
			Withdraw(Arm(Index));
		}
	}

	void FCauldron::BringEyeOut()
	{
		if (Eye() != nullptr)
		{
			Eye()->RestoreInto(CauldronPartAction::ComeOut);
		}
	}

	void FCauldron::HealEye(int32 FramesLeft)
	{
		if (FramesLeft < 0 || Eye() == nullptr)
		{
			return;
		}
		const int32 Most = Eye()->MostHitPoints();
		if (FramesLeft == 0)
		{
			Eye()->HitPoints = Most;
			return;
		}
		Eye()->Heal((Most - Eye()->HitPoints) / FramesLeft, false, true);
	}

	void FCauldron::FellSunken()
	{
		for (FSunkenTentacle* Tip : Sunken)
		{
			if (Tip != nullptr)
			{
				Tip->ObjectFlags[0] &= ~Object::Sixteen;
				Tip->TakeFinalBlow();
			}
		}
	}

	void FCauldron::SendSunken()
	{
		const float Reach = Parameters.Float(Parameter::SunkenReach);
		const float Toward = Engaged != nullptr && Engaged->CanBeTargeted() ? Engaged->Body.Motion.Position[0]
			: Reach * FacingX + Body.Motion.Position[0];
		const auto Free = std::find(Sunken.begin(), Sunken.end(), nullptr);
		if (DistanceAcrossTo(Toward) < Reach || Free == Sunken.end() || Objects == nullptr)
		{
			return;
		}
		constexpr float Beyond = 1200.0f;
		const float Side = (Random.Next() & 1u) != 0 ? Beyond : -Beyond;
		auto* Made = static_cast<FSunkenTentacle*>(
			Objects->MakeActor(Type, SunkenVariant, *this, {Toward + Side, Body.Motion.Position[1]}, FacingX));
		*Free = Made;
		if (Made != nullptr)
		{
			Made->Whole = this;
		}
	}

	void FCauldron::RingStep(bool bAnew)
	{
		constexpr uint32 Every = 32;
		if (bAnew)
		{
			RingFrames = 0;
		}
		if (RingFrames % Every == 0)
		{
			RaiseRing(RingFrames % (2 * Every) == 0 ? FLightRing::EWay::Closing : FLightRing::EWay::Spreading,
				{FacingX * -156.0f + Body.Motion.Position[0], Body.Motion.Position[1] - 40.0f});
		}
		++RingFrames;
	}

	// What it calls in.

	void FCauldron::CallIn(int32 CalledType, std::size_t AtOnce, std::size_t Most)
	{
		if (Objects == nullptr)
		{
			return;
		}
		constexpr float Beyond = 200.0f, Astray = 30.0f;
		const int32 Room = static_cast<int32>(Parameters.Float(Most)) - Objects->Count(CalledType, 0);
		for (int32 Left = std::min(static_cast<int32>(Parameters.Float(AtOnce)), Room); 0 < Left; --Left)
		{
			const bool bRight = (Random.Next() & 1u) == 0;
			const float Edge = bRight ? Objects->Camera().Right() + Beyond : Objects->Camera().Left() - Beyond;
			const float Across = Combat::RandomBetween(Random, -Astray, Astray);
			const float Up = Combat::RandomBetween(Random, -Astray, Astray);
			Objects->MakeActor(CalledType, 0, *this, {Across + Edge, Up + Body.Motion.Position[1] - DroneHeight()}, FacingX);
		}
	}

	void FCauldron::CallDrones()
	{
		CallIn(FCauldronDrone::Type, Parameter::DronesAtOnce,
			BrokenFrom(Parameter::MoreDronesFrom) ? Parameter::MoreDrones : Parameter::MostDrones);
	}

	void FCauldron::CallWizardEyes()
	{
		CallIn(FWizardEye::Type, Parameter::EyesAtOnce,
			BrokenFrom(Parameter::MoreEyesFrom) ? Parameter::MoreEyes : Parameter::MostEyes);
	}

	// Its hits.

	void FCauldron::AfterHit(FHitRecord& Hit)
	{
		if (!bBroken)
		{
			FCauldronPart::AfterHit(Hit);
		}
		if (HitPoints != 0 && (bBroken || HitPoints == 1 || OpenFramesLeft() <= 0))
		{
			RequestOnce(Close);
		}
	}

	void FCauldron::GaugeBroken()
	{
		FCauldronPart::GaugeBroken();
		if (HitPoints == 0)
		{
			return;
		}
		bBroken = true;
		ObjectFlags[0] |= Object::Sixteen;
		if (BrokenFrom(Parameter::ArmsFrom))
		{
			LetArmsOut();
		}
		if (Objects != nullptr && Objects->Gauges().StandingFor(*this) == nullptr && Eye() != nullptr)
		{
			Eye()->CurrentStatus.MaxHitPoints = static_cast<int32>(static_cast<float>(Eye()->MostHitPoints())
				* Parameters.Float(Parameter::LastStandShare));
		}
	}

	void FCauldron::FlinchAction()
	{
		ObjectFlags[0] |= Object::Twenty;
		FCauldronPart::FlinchAction();
	}

	void FCauldron::DownAction()
	{
		ObjectFlags[0] |= Object::Twenty;
		FCauldronPart::DownAction();
	}

	bool FCauldron::DeathSequence(uint32 Level)
	{
		constexpr int32 FelledPose = 0x9B;
		KeepSpeedAcross(Parameters.Float(Parameter::BreakdownKeeps), 0.0f);
		if (Sequence.Steps()[Level] != 0)
		{
			return false;
		}
		if (Sequence.OnEntry(Level, true))
		{
			WithdrawArms();
			for (int32 Index = 0; Index < TentacleCount; ++Index)
			{
				Withdraw(Tentacle(Index));
			}
			ChangeAnimation(FelledPose);
		}
		switch (Sequence.Ages()[Level])
		{
		case 0x60: ShakeView(QuakeSize, QuakeFades, 0x78); break;
		case 0x128: ShakeView(10.0f, 0.95f, 0xF0); break;
		default: break;
		}
		return false;
	}

	// Its idle.

	bool FCauldron::IdleStep(uint32 /*Level*/)
	{
		switch (Stance)
		{
		case EStance::Sunken:
			ObjectFlags[0] |= Object::Sixteen;
			if (BodySprite.MainTrackTurnedBack() && Eye() != nullptr && Eye()->HitPoints == 0)
			{
				RequestOnce(Rise);
				break;
			}
			SendSunken();
			BringArmsBack();
			break;
		case EStance::Standing:
			ObjectFlags[0] |= Object::Sixteen;
			WalkOn();
			BringArmsBack();
			break;
		case EStance::Open:
		{
			ObjectFlags[0] |= Object::Twenty;
			SendSunken();
			RingStep(false);
			const int32 Left = OpenFramesLeft();
			HealEye(Left);
			if (Left <= 0 && BodySprite.MainTrackTurnedBack())
			{
				RequestOnce(Close);
			}
			break;
		}
		case EStance::LastStand:
			ObjectFlags[0] |= Object::Sixteen;
			AnimationRate = 0.7f;
			WalkOn();
			break;
		}
		return false;
	}

	void FCauldron::WalkOn()
	{
		VelocityX = FacingX * Pace * AnimationRate;
		// Its feet come down as these keys of its pose begin.
		if (BodySprite.Tracks.empty())
		{
			return;
		}
		const Simulation::FSpriteTrack& Track = BodySprite.Tracks.front();
		const bool bBegun = static_cast<int32>(static_cast<float>(Track.Remaining) * 0.001f) == Track.Duration;
		if (bBegun && (Track.Key == 2 || Track.Key == 4 || Track.Key == 6 || Track.Key == 8))
		{
			ShakeView(QuakeSize, QuakeFades, 60);
		}
	}

	// Its actions.

	void FCauldron::ClassAction(uint16 Number)
	{
		switch (Number)
		{
		case Rise: RiseStep(); break;
		case BreakDown: BreakDownStep(); break;
		case Close: CloseStep(); break;
		case BearGreatShot: BearGreatShotStep(); break;
		default: break;
		}
	}

	void FCauldron::RiseStep()
	{
		constexpr int32 RisingPose = 0x2C;
		constexpr uint32 Below = 20;
		ObjectFlags[0] |= Object::Sixteen;
		if (Sequence.Steps()[1] != 0)
		{
			return;
		}
		if (Sequence.OnEntry(1, true))
		{
			FellSunken();
			ChangeAnimation(RisingPose);
		}
		const uint32 Age = Sequence.Ages()[1];
		bSuppliesStageCollision = Below <= Age;
		switch (Age)
		{
		case 10: ShakeView(2.0f, 1.01f, 300); break;
		case 240:
		case 600: ShakeView(QuakeSize, QuakeFades, 60); break;
		case 300:
			if (Eye() != nullptr)
			{
				Eye()->Restore();
			}
			break;
		default: break;
		}
		if (!AnimationEnded())
		{
			return;
		}
		Stance = EStance::Standing;
		BringEyeOut();
		if (BrokenFrom(Parameter::ArmsFrom))
		{
			LetArmsOut();
		}
		TurnArms();
		ReviveArms();
		EndAction(0);
	}

	void FCauldron::BreakDownStep()
	{
		constexpr int32 FallingPose = 0x91, DustEffect = 0x92;
		ObjectFlags[0] |= Object::Twenty;
		KeepSpeedAcross(Parameters.Float(Parameter::BreakdownKeeps), 0.0f);
		if (Sequence.Steps()[1] != 0)
		{
			return;
		}
		if (Sequence.OnEntry(1, true))
		{
			WithdrawArms();
			for (int32 Index = 0; Index < TentacleCount; ++Index)
			{
				Withdraw(Tentacle(Index));
			}
			ChangeAnimation(FallingPose);
			if (FStageEffect* Dust = RaiseOwnEffect(DustEffect))
			{
				Dust->Place = Body.Motion.Position;
			}
			Stance = EStance::Open;
		}
		switch (Sequence.Ages()[1])
		{
		case 0x60: ShakeView(QuakeSize, QuakeFades, 0x78); break;
		case 0x118:
			if (!bCoreShown && Objects != nullptr)
			{
				Objects->RequestObjectFocus(*this, {FacingX * -80.0f, -80.0f}, 0.7f, 40, 60, false);
				bCoreShown = true;
			}
			break;
		case 0x128: ShakeView(10.0f, 0.95f, 0xF0); break;
		default: break;
		}
		if (Sequence.Steps()[2] == 0)
		{
			ObjectFlags[0] |= Object::Sixteen;
			if (CommandWindowOpen())
			{
				Sequence.SetStep(2, 1);
			}
		}
		else if (Sequence.Steps()[2] == 1)
		{
			const bool bEntered = Sequence.OnEntry(2, true);
			if (bEntered)
			{
				CallDrones();
				if (0 < GaugeBreaks)
				{
					CallWizardEyes();
				}
			}
			HealEye(OpenFramesLeft());
			RingStep(bEntered);
		}
		if (AnimationEnded())
		{
			EndAction(0);
		}
	}

	void FCauldron::CloseStep()
	{
		constexpr int32 LastPose = 0x9A, StandingUpPose = 0x95, SinkingPose = 0x27;
		ObjectFlags[0] |= Object::Sixteen | Object::Twenty;
		if (Sequence.Steps()[1] != 0)
		{
			return;
		}
		if (Sequence.OnEntry(1, true))
		{
			ShakeView(QuakeSize, QuakeFades, 0xB4);
			FellSunken();
			int32 Pose = SinkingPose;
			if (HitPoints == 1)
			{
				if (Eye() != nullptr)
				{
					Eye()->HitPoints = 1;
				}
				Pose = LastPose;
			}
			else if (Stance == EStance::Open)
			{
				if (Eye() != nullptr)
				{
					Eye()->Restore();
				}
				Pose = StandingUpPose;
			}
			ChangeAnimation(Pose);
		}
		switch (Sequence.Ages()[1])
		{
		case 0xF0: ShakeView(QuakeSize, QuakeFades, 0xB4); break;
		case 0x168: ShakeView(QuakeSize, QuakeFades, 0x78); break;
		case 0x202:
		case 0x20E:
		case 0x214: ShakeView(QuakeSize, QuakeFades, 0x3C); break;
		default: break;
		}
		if (AnimationEnded())
		{
			EndClosing();
			bBroken = false;
			EndAction(0);
		}
	}

	void FCauldron::EndClosing()
	{
		if (HitPoints == 1)
		{
			if (Eye() != nullptr)
			{
				if (Objects != nullptr)
				{
					Objects->RequestObjectFocus(*Eye(), {0.0f, 0.0f}, 0.7f, 40, 60, false);
				}
				BringEyeOut();
				Eye()->HitPoints = 1;
			}
			Stance = EStance::LastStand;
			return;
		}
		if (Stance != EStance::Open)
		{
			Stance = EStance::Open;
			return;
		}
		BringEyeOut();
		CallDrones();
		if (BrokenFrom(Parameter::TentaclesFrom))
		{
			const bool bEyeStands = EyeStands();
			for (int32 Index = 0; Index < TentacleCount; ++Index)
			{
				if (FCauldronTentacle* Which = Tentacle(Index))
				{
					Which->bKeptIn = false;
					if (bEyeStands)
					{
						Which->RestoreInto(CauldronPartAction::ComeOut);
					}
				}
			}
		}
		if (BrokenFrom(Parameter::EnginesFrom))
		{
			for (int32 Index = 0; Index < EngineCount; ++Index)
			{
				if (Engine(Index) != nullptr)
				{
					Engine(Index)->bMayBurn = true;
				}
			}
		}
		TurnArms();
		ReviveArms();
		Stance = EStance::Standing;
	}

	void FCauldron::BearGreatShotStep()
	{
		ObjectFlags[0] |= Object::Sixteen;
		const uint16 Step = Sequence.Steps()[1];
		if (Step <= 2 && Sequence.OnEntry(1, true))
		{
			ChangeAnimation(20012 + Step);
		}
		// Its eye leads it from step to step.
		if (Step == 2)
		{
			VelocityX = FacingX * Pace;
			if (AnimationEnded())
			{
				EndAction(0);
			}
		}
	}
}
