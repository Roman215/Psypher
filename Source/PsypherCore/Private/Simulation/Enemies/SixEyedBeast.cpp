#include "Simulation/Enemies/SixEyedBeast.h"

#include "Simulation/Combat/AttachedEffects.h"
#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Combat/StrikeBoxes.h"
#include "Simulation/Enemies/SixEyedBeastParameters.h"
#include "Simulation/Math/TableArctangent.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Shots/RefinedShot.h"

#include <algorithm>

namespace Psypher
{
	using namespace ObjectFlags;
	namespace Parameter = BeastParameter;

	namespace
	{
		using EElement = FBeastHead::EElement;

		/** The body's poses: standing, reeling as a head is lost, and felled. */
		constexpr int32 StandPose = 0x3C, ReelPose = 0x2B, FelledPose = 0x36;
		/** The boxes its necks end in, and those its hands strike the ground by. */
		constexpr uint32 NeckBox = 0x10, HandBox = 3;
		/** The neck on its breast, and the one in the middle, whose heads' elements its blows take. */
		constexpr int32 MiddleNeck = 1, BreastNeck = 2;
		constexpr int32 LeftHandAttack = 0x182, RightHandAttack = 0x183, PoisonHandAttack = 0x184, NeedlesAttack = 0x19A;
		/** The view shaken as it strikes the ground, and as it only sets a foot down. */
		constexpr float StrikeShake = 8.0f, FootShake = 6.0f;
		constexpr int32 StrikeShakeFrames = 120, FootShakeFrames = 60;
	}

	// What it is made of.

	FBeastPart::FBeastPart(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FRefinedEnemy(BodyAnimations, InParameters, InRandom)
	{
		ObjectType = Type;
		Variant = InVariant;
		bKeepsColoursFallen = true;
		Height = 100.0f + Combat::RandomBetween(Random, -0.0f, 0.0f);
	}

	FSixEyedBeast::FSixEyedBeast(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FBeastPart(BodyAnimations, InParameters, InRandom, InVariant)
	{
		bQuietEnd = true;
		// In the last battles its heads have the gauges.
		bAsksNoGauge = InVariant == LastVariant;
		BlowWait = Parameters.Int(Parameter::BlowWait);
		LeapWait = Parameters.Int(Parameter::LeapWait);
	}

	void FSixEyedBeast::Forget(const FRefinedObject& Gone)
	{
		FBeastPart::Forget(Gone);
		const auto LetGo = [&Gone](auto*& Link)
		{
			if (static_cast<const FRefinedObject*>(Link) == &Gone)
			{
				Link = nullptr;
			}
		};
		std::for_each(Heads.begin(), Heads.end(), LetGo);
		std::for_each(Made.begin(), Made.end(), LetGo);
		std::for_each(Spikes.begin(), Spikes.end(), LetGo);
	}

	int32 FSixEyedBeast::HeadsLeft() const
	{
		return static_cast<int32>(std::count_if(Heads.begin(), Heads.end(),
			[](const FBeastHead* On) { return On != nullptr && On->HitPoints != 0; }));
	}

	std::array<float, 2> FSixEyedBeast::DamageCentre() const
	{
		const FStrikeBox& Box = LocalBoxes.Kinds[StrikeKind::Bounds];
		if (Box.Empty())
		{
			return Body.Motion.Position;
		}
		const FStrikeBox Placed = Box.At(Body.Motion.Position[0], Body.Motion.Position[1]);
		return {(Placed.X0 + Placed.X1) * 0.5f, (Placed.Y0 + Placed.Y1) * 0.5f};
	}

	bool FSixEyedBeast::Breathes(int32 Neck, EElement Element) const
	{
		return Head(Neck) != nullptr && Head(Neck)->Element() == Element;
	}

	void FSixEyedBeast::ShakeView(float Size, int32 Frames)
	{
		constexpr float Decay = 0.9f;
		if (Objects != nullptr)
		{
			Objects->Camera().Sequence.Shake.Queue(ECameraShakeAxis::Vertical, {0.0f, Size, Size, Decay, Frames});
		}
	}

	// Its poses, and its heads in them.

	int32 FSixEyedBeast::MapAnimation(int32 Request)
	{
		switch (Request)
		{
		case 10000: return StandPose;
		case 10001: return ReelPose;
		case 10016: return 2;
		case 10017: return 3;
		case 10018:
		case 10019: return 4;
		case 10020: return 5;
		case 10030: return FelledPose;
		case 10062: return 0;
		case 20002:
		case 20003:
		case 20004:
		case 20005: return 2 + Request - 20002;
		case 20006:
		case 20007:
		case 20008:
		case 20009: return 0xB + Request - 20006;
		default: return -1;
		}
	}

	void FSixEyedBeast::AnimationSet()
	{
		PlaceHeads();
		if (BodySprite.Animation == StandPose)
		{
			HangHeads();
		}
	}

	void FSixEyedBeast::ShowNecks()
	{
		// The poses its necks are drawn in, each with a track for every element; its breast's own with poison on it.
		constexpr uint64 NeckedPoses = 0x45C9FE7878783D;
		constexpr int32 BreastTrack = 2, StumpTracks = 3, ElementTracks = 9, Elements = 3;
		for (std::size_t Track = 0; Track < BodySprite.Tracks.size(); ++Track)
		{
			BodySprite.ShowTrack(static_cast<int32>(Track), true);
		}
		const int32 Pose = BodySprite.Animation;
		const bool bNecked = 0 <= Pose && Pose < StandPose && (NeckedPoses & (uint64{1} << Pose)) != 0;
		if (!bNecked && Pose != StandPose)
		{
			return;
		}
		BodySprite.ShowTrack(BreastTrack, Breathes(BreastNeck, EElement::Poison));
		for (int32 Neck = 0; bNecked && Neck < HeadCount; ++Neck)
		{
			if (Head(Neck) == nullptr)
			{
				continue;
			}
			for (int32 Element = 0; Element < Elements; ++Element)
			{
				if (!Breathes(Neck, static_cast<EElement>(Element)))
				{
					BodySprite.ShowTrack(ElementTracks + Neck * Elements + Element, false);
				}
			}
			if (Breathes(Neck, EElement::Felled))
			{
				BodySprite.ShowTrack(StumpTracks + Neck, false);
			}
		}
	}

	void FSixEyedBeast::PlaceHeads()
	{
		ShowNecks();
		// Its necks' ends follow it a frame behind: they are measured where its sprite was last placed.
		MirrorSprite();
		BodySprite.Pose();
		for (int32 Neck = 0; Neck < HeadCount; ++Neck)
		{
			FBeastHead* On = Heads[static_cast<std::size_t>(Neck)];
			if (On == nullptr || On->Breathes == EElement::Felled)
			{
				continue;
			}
			const std::optional<std::array<float, 2>> End = BoxCorner(NeckBox, 0, static_cast<uint32>(Neck));
			const std::optional<std::array<float, 2>> Along = BoxCorner(NeckBox, 3, static_cast<uint32>(Neck));
			if (End && Along)
			{
				const float Angle = static_cast<float>(Simulation::TableArctangent((*Along)[1] - (*End)[1],
					(*Along)[0] - (*End)[0])) * 9.58738e-05f;
				On->NeckEnd = *End;
				On->NeckAngle = FacingX < 0.0f ? -(-Angle + 3.1415927f) : Angle;
			}
		}
	}

	void FSixEyedBeast::HangHeads()
	{
		for (FBeastHead* On : Heads)
		{
			if (On != nullptr && !On->bOff)
			{
				On->HangFromNeck();
				On->TurnsTo = On->Turned = On->DrawTurn = On->NeckAngle;
			}
		}
	}

	void FSixEyedBeast::IdleHeads()
	{
		for (FBeastHead* On : Heads)
		{
			if (On == nullptr || !On->Appeared() || On->Action() == ObjectAction::Readied
				|| On->Action() == ObjectAction::Idle || On->Action() == ObjectAction::Death)
			{
				continue;
			}
			const int32 Frames = On->IdleFrames;
			On->Request(ObjectAction::Idle);
			On->IdleFrames = Frames;
		}
	}

	bool FSixEyedBeast::HeadsAtRest() const
	{
		return std::all_of(Heads.begin(), Heads.end(), [](const FBeastHead* On)
		{
			return On == nullptr || On->HitPoints == 0 || On->Action() == ObjectAction::Idle
				|| On->Action() == ObjectAction::Frozen;
		});
	}

	void FSixEyedBeast::OrderHeads()
	{
		for (int32 Neck = 0; Neck < HeadCount; ++Neck)
		{
			if (FBeastHead* On = Heads[static_cast<std::size_t>(Neck)])
			{
				On->SortOffset = Neck - HeadCount;
			}
		}
	}

	void FSixEyedBeast::ChangeNecks(bool bMiddleLives)
	{
		// The head each neck takes, by the order they were made in.
		constexpr std::array<std::array<uint8, HeadCount>, 6> Orders{
			{{1, 2, 0}, {2, 0, 1}, {0, 1, 2}, {0, 2, 1}, {1, 0, 2}, {2, 1, 0}}};
		if (HeadsLeft() == 0)
		{
			return;
		}
		do
		{
			for (std::size_t Neck = 0; Neck < Heads.size(); ++Neck)
			{
				Heads[Neck] = Made[Orders[Order][Neck]];
				if (Heads[Neck] != nullptr)
				{
					Heads[Neck]->Neck = static_cast<int32>(Neck);
				}
			}
			Order = (Order + 1) % Orders.size();
		}
		while (bMiddleLives && Breathes(MiddleNeck, EElement::Felled));
		OrderHeads();
	}

	// Its frame.

	void FSixEyedBeast::ClassSetUp()
	{
		FBeastPart::ClassSetUp();
		constexpr std::array<int32, HeadCount> LastHeads{IceHeadVariant, FireHeadVariant, PoisonHeadVariant};
		for (std::size_t Index = 0; Index < Made.size() && Objects != nullptr; ++Index)
		{
			auto* Grown = static_cast<FBeastHead*>(Objects->MakeActor(Type,
				Variant == LastVariant ? LastHeads[Index] : StoryHeadVariant, *this, Body.Motion.Position, FacingX));
			Made[Index] = Heads[Index] = Grown;
			if (Grown != nullptr)
			{
				Grown->Beast = this;
				Grown->Neck = static_cast<int32>(Index);
			}
		}
		OrderHeads();
	}

	void FSixEyedBeast::ClassFrameFlags()
	{
		ObjectFlags[0] |= Object::PassesCeilings | Object::PassesMovingFloors | Object::Sixteen;
		ObjectFlags[1] |= Object1::NeverSeized | Object1::RefusesStagger | Object1::RefusesDown | Object1::Unshaken
			| Object1::Numberless | Object1::Anchored | Object1::KeepsFacing | Object1::KeepsFacingDown;
	}

	void FSixEyedBeast::ClassBeforeStep()
	{
		// Its hop back shakes the ground as it leaves it and as it lands.
		const int32 Pose = BodySprite.Animation;
		if (Action() == EnemyAction::HopBack && (Pose == 4 || Pose == 0xD) && Grounded())
		{
			ShakeView(FootShake, FootShakeFrames);
		}
	}

	void FSixEyedBeast::ThirdPass()
	{
		// A strike on any of them stops them all.
		int32 Longest = StopTimer;
		for (const FBeastHead* On : Heads)
		{
			Longest = On != nullptr ? std::max(Longest, On->StopTimer) : Longest;
		}
		if (0 < Longest)
		{
			StopTimer = Longest;
			for (FBeastHead* On : Heads)
			{
				if (On != nullptr)
				{
					On->StopTimer = Longest;
				}
			}
		}
		FBeastPart::ThirdPass();
	}

	void FSixEyedBeast::ClassThirdPass()
	{
		if (!Appeared())
		{
			return;
		}
		if (0 < BlowWait)
		{
			--BlowWait;
		}
		if (bGaugeHasBroken && 0 < LeapWait)
		{
			--LeapWait;
		}
		PlaceHeads();
	}

	void FSixEyedBeast::ActionChanging(uint16 Next)
	{
		if (Next == ObjectAction::Idle)
		{
			HangHeads();
			return;
		}
		for (FBeastHead* On : Heads)
		{
			FAttachedEffect* Ice = On != nullptr ? On->FindEffect(EffectKind::Freeze) : nullptr;
			if (Ice != nullptr)
			{
				Ice->End();
			}
		}
	}

	void FSixEyedBeast::FlinchBegun()
	{
		IdleHeads();
		for (FBeastHead* On : Made)
		{
			if (On != nullptr)
			{
				On->Stagger = On->DownGauge = 0.0f;
			}
		}
	}

	void FSixEyedBeast::FlinchAction()
	{
		ObjectFlags[1] |= Object1::RefusesStagger;
		FBeastPart::FlinchAction();
	}

	void FSixEyedBeast::Reel(float Facing)
	{
		ObjectFlags[1] &= ~Object1::RefusesStagger;
		SetAnimation(10001);
		Flinch(Facing, 1);
	}

	void FSixEyedBeast::GaugeBroken()
	{
		FBeastPart::GaugeBroken();
		ObjectFlags[1] &= ~Object1::RefusesStagger;
		bGaugeHasBroken = true;
	}

	bool FSixEyedBeast::TurnStep(uint32 Level)
	{
		constexpr uint32 FirstStride = 0x18, LastStride = 0x20, SetsDown = 0x29;
		constexpr float Stride = 16.0f;
		const bool bTurned = FBeastPart::TurnStep(Level);
		const uint32 Age = Sequence.Ages()[0];
		if (FirstStride <= Age && Age <= LastStride)
		{
			VelocityX = FacingX * Stride;
		}
		else if (Age == SetsDown)
		{
			ShakeView(FootShake, FootShakeFrames);
		}
		return bTurned;
	}

	// What it does.

	std::array<float, 4> FSixEyedBeast::Ranges() const
	{
		return {Parameters.Float(Parameter::Ranges), Parameters.Float(Parameter::Ranges + 1),
			Parameters.Float(Parameter::Ranges + 2), Parameters.Float(Parameter::Ranges + 3)};
	}

	int32 FSixEyedBeast::IdleChoiceFrames(uint16 /*Ended*/) const
	{
		return Parameters.Int(Parameter::IdleFrames);
	}

	bool FSixEyedBeast::MayChooseAfter(uint16 Ended) const
	{
		return Ended == BeastAction::Roar || FBeastPart::MayChooseAfter(Ended);
	}

	bool FSixEyedBeast::TargetOverhead() const
	{
		constexpr float Behind = 30.0f, Ahead = 650.0f;
		if (Engaged == nullptr)
		{
			return false;
		}
		const std::array<float, 2>& Own = Body.Motion.Position;
		const std::array<float, 2>& Its = Engaged->Body.Motion.Position;
		const bool bRight = 0.0f <= FacingX;
		const float Across = NearerX(Own[0], Its[0]);
		return Own[0] - (bRight ? Behind : Ahead) <= Across && Across <= Own[0] + (bRight ? Ahead : Behind)
			&& Its[1] - Own[1] <= -Parameters.Float(Parameter::OverHeads);
	}

	bool FSixEyedBeast::CorneliusHangs() const
	{
		constexpr int32 Cornelius = 1;
		constexpr uint16 Hangs = 0x6E;
		return Engaged != nullptr && Engaged->CanBeTargeted() && Engaged->IsPlayer() && Engaged->Variant == Cornelius
			&& Engaged->Action() == Hangs;
	}

	bool FSixEyedBeast::IdleStep(uint32 Level)
	{
		const uint16 Step = Sequence.Steps()[Level];
		if (Step == 0)
		{
			if (IdleFrames == 0 || TargetOverhead() || CorneliusHangs())
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		}
		if (Step != 1)
		{
			return false;
		}
		if (Sequence.OnEntry(Level, true) || TargetOverhead() || CorneliusHangs())
		{
			bHoldsHeads = true;
		}
		return HeadsAtRest();
	}

	int32 FSixEyedBeast::Choose(const FTargetMeasure& Measure)
	{
		using namespace BeastAction;
		const std::array<float, 4> Reach = Ranges();
		const bool bMayLeap = LeapWait == 0;
		int32 BlowWeight = 0x51E;
		Combat::FWeightedChoices Table;
		if (CorneliusHangs())
		{
			Table.Add(EnemyAction::HopBack, 0x7AE);
			Table.Add(EnemyAction::Hop, 0x28F);
			Table.Add(Leap, 0x51E);
			Table.Add(Needles, 0x1EB8);
		}
		else if (Measure.bBehind && Measure.Gap < Reach[0])
		{
			Table.Add(RightHand, 0xF5C);
			Table.Add(Needles, 0x28F);
			Table.Add(ObjectAction::Turn, 0x7AE);
			Table.Add(EnemyAction::HopBack, 0xCCC);
			BlowWeight = 0x7AE;
		}
		else if (Measure.bBehind)
		{
			Table.Add(ObjectAction::Turn, 0x147A);
			Table.Add(EnemyAction::HopBack, 0x51E);
			BlowWeight = 0;
		}
		else if (Measure.Gap < Reach[1])
		{
			Table.Add(Needles, 0x28F);
			Table.Add(EnemyAction::HopBack, 0x28F);
			Table.Add(LeftHand, 0x51E);
			Table.Add(RightHand, 0x51E);
			Table.Add(ObjectAction::Idle, 0xA3D);
			BlowWeight = 0x7AE;
		}
		else if (Measure.Gap < Reach[2])
		{
			Table.Add(EnemyAction::Hop, 0x28F);
			Table.Add(LeftHand, 0x28F);
			Table.Add(RightHand, 0x28F);
			Table.Add(Roar, 0x28F);
			Table.Add(ObjectAction::Idle, 0xA3D);
			if (bMayLeap)
			{
				Table.Add(Leap, 0x51E);
			}
		}
		else if (Measure.Gap < Reach[3])
		{
			Table.Add(EnemyAction::Hop, 0x7AE);
			Table.Add(Roar, 0x28F);
			Table.Add(ObjectAction::Idle, 0xA3D);
			if (bMayLeap)
			{
				Table.Add(Leap, 0x51E);
			}
		}
		else
		{
			Table.Add(EnemyAction::Hop, 0xA3D);
			Table.Add(ObjectAction::Idle, 0xA3D);
			if (bMayLeap)
			{
				Table.Add(Leap, 0x7AE);
			}
		}
		if (BlowWait == 0 && BlowWeight != 0)
		{
			Table.Add(GreatBlow, BlowWeight);
		}
		const int32 Chosen = Table.Pick(Random);
		// Idling, or drawn to the same again, it lets its heads breathe; else they are to rest before it strikes.
		const bool bAgain = (Chosen == ObjectAction::Turn || Chosen == Leap || Chosen == GreatBlow) && Chosen == ChosenAfter;
		if (Chosen == ObjectAction::Idle || bAgain)
		{
			bHoldsHeads = false;
			return ObjectAction::Idle;
		}
		if (!HeadsAtRest())
		{
			bHoldsHeads = true;
			return ObjectAction::Idle;
		}
		return Chosen;
	}

	bool FSixEyedBeast::ChooseAttacking()
	{
		const int32 Chosen = Choose(MeasureTarget(*Engaged));
		if (Chosen == ObjectAction::Idle)
		{
			return false;
		}
		Request(static_cast<uint16>(Chosen));
		return true;
	}

	void FSixEyedBeast::ClassAction(uint16 Number)
	{
		constexpr int32 RoarPose = 0x1B;
		switch (Number)
		{
		case BeastAction::Roar:
			if (PlayToEnd(2, RoarPose))
			{
				EndAction(0);
			}
			break;
		case BeastAction::Leap: LeapStep(); break;
		case BeastAction::LeftHand: LeftHandStep(); break;
		case BeastAction::RightHand: RightHandStep(); break;
		case BeastAction::GreatBlow: GreatBlowStep(); break;
		case BeastAction::Needles: NeedlesStep(); break;
		default: break;
		}
	}

	FRefinedShot* FSixEyedBeast::RaiseFromGround(int32 Kind, std::array<float, 2> Place, int32 Delay)
	{
		constexpr float FromHeight = 100000.0f, Step = 320.0f;
		return LaunchGroundShot(Kind, Place, {FacingX, 0.0f}, Delay, 1.0f, FromHeight, Step);
	}

	void FSixEyedBeast::StrikeGround(int32 Kind, std::array<float, 2> Place)
	{
		RaiseFromGround(Kind, Place);
		if (FRefinedShot* Dust = RaiseFromGround(BeastShot::ImpactDust, Place, Parameters.Int(Parameter::DustWait)))
		{
			Dust->SetScale({Parameters.Float(Parameter::DustWidth), Dust->BodyScale()[1]});
		}
	}

	void FSixEyedBeast::LeapStep()
	{
		constexpr uint32 Level = 1;
		constexpr int32 CrouchPose = 2, CrouchBackPose = 0xB, RisePose = 0x14, FallPose = 0x15, LandPose = 0x16;
		constexpr float Short = -400.0f;
		const float OwnGravity = Parameters.Float(Parameter::LeapGravity);
		ObjectFlags[0] = (ObjectFlags[0] & ~Object::Floating) | Object::OwnMotion;
		Gravity = OwnGravity;
		const bool bTargeted = Engaged != nullptr && Engaged->CanBeTargeted();
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (PlayToEnd(2, bTargeted && NotFacing(Engaged) ? CrouchBackPose : CrouchPose))
			{
				const std::array<float, 2>& From = Body.Motion.Position;
				const std::array<float, 2>& To = bTargeted ? Engaged->Body.Motion.Position : From;
				SetVelocity(LeapSpeedInFrames(OwnGravity, From, {To[0] + FacingX * Short, To[1]},
					static_cast<uint32>(Parameters.Int(Parameter::LeapFrames))));
				Sequence.SetStep(Level, 1);
			}
			break;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(RisePose);
			}
			if (0.0f <= Body.Ground.VerticalVelocity)
			{
				Sequence.SetStep(Level, 2);
			}
			break;
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(FallPose);
			}
			if (Grounded())
			{
				Sequence.SetStep(Level, 3);
			}
			break;
		case 3:
			if (Sequence.OnEntry(Level, true))
			{
				ShakeView(StrikeShake, StrikeShakeFrames);
				SetVelocity({0.0f, 0.0f});
			}
			if (ShotPointPosed())
			{
				for (const uint32 Hand : {1u, 0u})
				{
					if (const std::optional<std::array<float, 2>> Place = BoxCorner(HandBox, 0, Hand))
					{
						StrikeGround(BeastShot::LeapImpact, *Place);
					}
				}
				if (Breathes(BreastNeck, EElement::Poison))
				{
					RaiseFromGround(BeastShot::LeapPoison, Body.Motion.Position);
				}
			}
			ObjectFlags[1] |= Object1::Weightless;
			if (PlayToEnd(2, LandPose))
			{
				LeapWait = Parameters.Int(Parameter::LeapWait);
				EndAction(0);
			}
			break;
		default:
			break;
		}
	}

	void FSixEyedBeast::LeftHandStep()
	{
		constexpr uint32 Level = 1;
		AttackId = LeftHandAttack;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			AnimationRate = Parameters.Float(Parameter::LeftHandPace);
			if (PlayToEnd(2, 0x1C))
			{
				Sequence.SetStep(Level, 1);
			}
			break;
		case 1:
			if (ShotPointPosed())
			{
				if (const std::optional<std::array<float, 2>> Place = BoxCorner(HandBox, 0, 1))
				{
					StrikeGround(BeastShot::HandImpact, *Place);
					ShakeView(StrikeShake, StrikeShakeFrames);
				}
			}
			if (PlayToEnd(2, 0x1D))
			{
				Sequence.SetStep(Level, 2);
			}
			break;
		case 2:
			if (PlayToEnd(2, 0x1E))
			{
				EndAction(0);
			}
			break;
		default:
			break;
		}
	}

	void FSixEyedBeast::RightHandStep()
	{
		constexpr uint32 Level = 1, WhirlsAt = 0x16;
		constexpr int32 SweepEffect = 0x82;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			AnimationRate = Parameters.Float(Parameter::RightHandPace);
			if (PlayToEnd(2, 0x21))
			{
				Sequence.SetStep(Level, 1);
			}
			break;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				RaiseOwnEffect(SweepEffect);
			}
			AttackId = Breathes(BreastNeck, EElement::Poison) ? PoisonHandAttack : RightHandAttack;
			if (Sequence.Ages()[Level] == WhirlsAt)
			{
				const std::array<float, 2>& Own = Body.Motion.Position;
				const float Ahead = Parameters.Float(Parameter::WhirlwindAhead) * FacingX;
				if (FRefinedShot* Whirl = RaiseFromGround(BeastShot::Whirlwind, {Ahead + Own[0], Own[1]}))
				{
					Whirl->SetScale({Whirl->BodyScale()[0], Parameters.Float(Parameter::WhirlwindHeight)});
				}
			}
			if (PlayToEnd(2, 0x22))
			{
				Sequence.SetStep(Level, 2);
			}
			break;
		case 2:
			if (PlayToEnd(2, 0x23))
			{
				EndAction(0);
			}
			break;
		default:
			break;
		}
	}

	void FSixEyedBeast::GreatBlowStep()
	{
		constexpr uint32 Level = 1;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (PlayToEnd(2, 0x24))
			{
				Sequence.SetStep(Level, Variant == LastVariant ? 1 : 2);
			}
			break;
		case 1:
			// Behind its body its heads change places.
			if (PlayToEnd(2, 0x25))
			{
				ChangeNecks(bMiddleLivesNext);
				bMiddleLivesNext = !bMiddleLivesNext;
				Sequence.SetStep(Level, 2);
			}
			break;
		case 2:
			if (PlayToEnd(2, 0x26))
			{
				Sequence.SetStep(Level, 3);
			}
			break;
		case 3:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x27);
			}
			if (ShotPointPosed())
			{
				if (const std::optional<std::array<float, 2>> Place = BoxCorner(HandBox, 0))
				{
					RaiseFromGround(BeastShot::BlowFirst, *Place);
					RaiseFromGround(BeastShot::BlowSecond, *Place);
					if (Breathes(MiddleNeck, EElement::Poison))
					{
						RaiseFromGround(BeastShot::BlowPoison, Body.Motion.Position);
					}
				}
				Sequence.SetStep(Level, 4);
			}
			break;
		case 4:
		{
			const auto Frame = static_cast<float>(static_cast<int32>(BodySprite.TimeUnlooped));
			if (Parameters.Float(Parameter::BlowShakesAt) == Frame)
			{
				ShakeView(StrikeShake, StrikeShakeFrames);
			}
			if (Parameters.Float(Parameter::BlowEndsAt) == Frame)
			{
				EndGreatBlow();
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(Level, 5);
			}
			break;
		}
		case 5:
			if (PlayToEnd(2, 0x28))
			{
				BlowWait = Parameters.Int(Parameter::BlowWait);
				EndAction(0);
			}
			break;
		default:
			break;
		}
	}

	void FSixEyedBeast::EndGreatBlow()
	{
		const std::array<float, 2>& Own = Body.Motion.Position;
		if (Breathes(MiddleNeck, EElement::Poison))
		{
			LaunchShot(BeastShot::BlowMist, {Own[0], Own[1] - Parameters.Float(Parameter::MistHeight)}, {1.0f, 0.0f});
		}
		else if (Breathes(MiddleNeck, EElement::Ice))
		{
			RaiseFromGround(BeastShot::BlowIce, Own);
		}
		else if (Breathes(MiddleNeck, EElement::Fire))
		{
			RaiseFromGround(BeastShot::BlowFire, Own);
		}
		if (Variant == LastVariant)
		{
			BringSpikes();
		}
	}

	void FSixEyedBeast::BringSpikes()
	{
		constexpr std::array<float, SpikeCount> Places{1000.0f, 2500.0f, 4000.0f, 5500.0f};
		for (std::size_t Index = 0; Index < Spikes.size(); ++Index)
		{
			if (Spikes[Index] != nullptr)
			{
				Spikes[Index]->Grow();
			}
			else if (Objects != nullptr)
			{
				Spikes[Index] = static_cast<FBeastSpike*>(Objects->MakeActor(Type, SpikeVariant, *this,
					{Places[Index], Body.Motion.Position[1]}, FacingX));
			}
		}
	}

	void FSixEyedBeast::NeedlesStep()
	{
		constexpr uint32 Level = 1;
		constexpr std::array<int32, 3> Poses{0x2E, 0x2F, 0x30};
		const uint16 Step = Sequence.Steps()[Level];
		if (Poses.size() <= Step)
		{
			return;
		}
		if (Step == 1)
		{
			AttackId = NeedlesAttack;
		}
		if (Sequence.OnEntry(Level, true))
		{
			ChangeAnimation(Poses[Step]);
		}
		const bool bOver = Step == 0 ? static_cast<uint32>(Parameters.Int(Parameter::NeedlesWait)) <= Sequence.Ages()[Level]
			: AnimationEnded();
		if (bOver && Step == 2)
		{
			EndAction(0);
		}
		else if (bOver)
		{
			Sequence.SetStep(Level, static_cast<uint16>(Step + 1));
		}
	}

	// Its shots.

	void FSixEyedBeast::DressShot(int32 Kind, FShotLook& Look)
	{
		constexpr int32 BehindTheLane = 2;
		// A pose it flies in, and one it ends in whatever ends it.
		const auto Wear = [this, &Look](int32 Flight, int32 End)
		{
			Look.Animations = &Animations;
			Look.Poses[3] = Flight;
			std::fill(Look.Poses.begin() + 4, Look.Poses.end(), End);
		};
		switch (Kind)
		{
		case BeastShot::LeapImpact:
		case BeastShot::HandImpact: Wear(0x1F, 0x1F); break;
		case BeastShot::LeapPoison:
		case BeastShot::BlowPoison: Wear(0x86, -1); break;
		case BeastShot::BlowFirst: Wear(0x29, 0x29); break;
		case BeastShot::BlowSecond: Wear(0x2A, 0x2A); break;
		case BeastShot::BlowFire: Wear(0x6E, 0x6F); break;
		case BeastShot::BlowIce:
			Wear(0x7B, 0x7C);
			Look.DrawLayer = BehindTheLane;
			break;
		case BeastShot::BlowMist:
			Wear(0x84, -1);
			Look.Poses[8] = 0x85;
			break;
		// The stage's common effects.
		case BeastShot::ImpactDust: Look.Poses[3] = 0x28; break;
		case BeastShot::Whirlwind: Look.Poses[3] = 0x12; break;
		default: break;
		}
	}

	void FSixEyedBeast::ShotLoosed(FRefinedShot& Shot)
	{
		Shot.PassMovingFloors();
	}
}
