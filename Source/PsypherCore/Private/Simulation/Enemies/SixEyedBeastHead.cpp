#include "Simulation/Enemies/SixEyedBeast.h"

#include "Simulation/Combat/BossGauge.h"
#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Enemies/SixEyedBeastParameters.h"
#include "Simulation/Math/LibraryMath.h"
#include "Simulation/Math/TableArctangent.h"
#include "Simulation/Math/TableSine.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Shots/RefinedShot.h"
#include "Text/GameTables.h"

#include <algorithm>
#include <cmath>

namespace Psypher
{
	using namespace ObjectFlags;
	namespace Parameter = BeastParameter;

	namespace
	{
		/** The body's poses a head goes by: standing, reeling, felled, and the first and the last of those it draws its
		 * heads in behind itself in. */
		constexpr int32 BodyStands = 0x3C, BodyReels = 0x2B, BodyFelled = 0x36, BodyDrawsIn = 0x24, BodyDrawnIn = 0x27;
		/** A head's poses as it falls off, the first and the last. */
		constexpr int32 FirstFallPose = 0x38, LastFallPose = 0x3A;
		/** What it is asked to play: hanging still, its mouth opened, breathing, closed, its bite's three, its fall's. */
		constexpr int32 HangRequest = 20012, BiteRequest = 20013, OpenRequest = 20016, BreatheRequest = 20017;
		constexpr int32 CloseRequest = 20018, FallRequest = 20019;
		constexpr uint32 MouthBox = 3;
		constexpr int32 BiteAttack = 0x196;
		/** How far a head turns from the way its neck ends: twenty degrees. */
		constexpr float MostTurned = 0.34906584f;
		constexpr float Pi = 3.1415927f, Tiny = 1.1920929e-07f;
	}

	FBeastHead::FBeastHead(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FBeastPart(BodyAnimations, InParameters, InRandom, InVariant)
		, Breathes(InVariant == IceHeadVariant ? EElement::Ice : InVariant == PoisonHeadVariant ? EElement::Poison
			: EElement::Fire)
	{
		bQuietEnd = true;
	}

	void FBeastHead::Forget(const FRefinedObject& Gone)
	{
		FBeastPart::Forget(Gone);
		const auto LetGo = [&Gone](auto*& Link)
		{
			if (static_cast<const FRefinedObject*>(Link) == &Gone)
			{
				Link = nullptr;
			}
		};
		LetGo(Beast);
		LetGo(Pillar);
		LetGo(Stream);
		LetGo(Splash);
		LetGo(GreatFire);
	}

	bool FBeastHead::RiddenAloft() const
	{
		return Beast != nullptr ? Beast->RiddenAloft() : FBeastPart::RiddenAloft();
	}

	bool FBeastHead::OfLastBattles() const
	{
		return Beast != nullptr && Beast->Variant == LastVariant;
	}

	bool FBeastHead::GaugeStands() const
	{
		const FRefinedObject* Holder = this;
		if (!OfLastBattles() && Beast != nullptr)
		{
			Holder = Beast;
		}
		return Objects != nullptr && Objects->Gauges().StandingFor(*Holder) != nullptr;
	}

	// Its poses.

	int32 FBeastHead::MapAnimation(int32 Request)
	{
		// Each neck's head has its own.
		constexpr int32 Apart = 0xE;
		const int32 Own = Neck * Apart;
		switch (Request)
		{
		case 10000:
		case 10001: return 0x3F + Own;
		case 10030: return Beast != nullptr && Beast->HeadsLeft() != 0 ? FirstFallPose : -1;
		case 10061: return 0x33 + Neck;
		case HangRequest: return 0x3E + Own;
		case BiteRequest:
		case BiteRequest + 1:
		case BiteRequest + 2: return 0x43 + Own + Request - BiteRequest;
		case OpenRequest:
		case BreatheRequest:
		case CloseRequest: return 0x49 + Own + Request - OpenRequest;
		case FallRequest:
		case FallRequest + 1:
		case FallRequest + 2: return FirstFallPose + Request - FallRequest;
		default: return -1;
		}
	}

	void FBeastHead::AnimationSet()
	{
		// Poses with no track of an element's, whose tracks stay as they were; and those with each element's.
		constexpr int32 FirstKept = 0x38, FirstOfElements = 0x3F;
		constexpr uint64 Kept = 0x400100047, OfElements = 0x1C7171C5C71;
		constexpr std::array<std::array<int32, 4>, 3> NotOf{{{3, 4, 8, 9}, {2, 4, 7, 9}, {2, 3, 7, 8}}};
		const auto Among = [this](int32 First, uint64 Poses)
		{
			const int32 Place = BodySprite.Animation - First;
			return 0 <= Place && Place < 64 && (Poses & (uint64{1} << Place)) != 0;
		};
		if (Among(FirstKept, Kept))
		{
			return;
		}
		for (std::size_t Track = 0; Track < BodySprite.Tracks.size(); ++Track)
		{
			BodySprite.ShowTrack(static_cast<int32>(Track), true);
		}
		if (Breathes != EElement::Felled && Among(FirstOfElements, OfElements))
		{
			for (const int32 Track : NotOf[static_cast<std::size_t>(Breathes)])
			{
				BodySprite.ShowTrack(Track, false);
			}
		}
	}

	// On its neck.

	void FBeastHead::HangFromNeck()
	{
		FacingX = Beast->FacingX;
		Body.Motion.Position = NeckEnd;
	}

	float FBeastHead::WithinNeck(float Angle) const
	{
		const float Least = NeckAngle - MostTurned;
		return Least <= Angle ? std::min(NeckAngle + MostTurned, Angle) : Least;
	}

	float FBeastHead::AngleAtTarget() const
	{
		const std::array<float, 2> At = Engaged != nullptr && Engaged->CanBeTargeted()
			? MoveTargetPoint(0.0f, *Engaged, false, 0.0f) : Body.Motion.Position;
		return WithinNeck(Simulation::VectorAngle({At[0] - NeckEnd[0], At[1] - NeckEnd[1]}, FacingX, DrawTurn));
	}

	float FBeastHead::LooksToGround() const
	{
		const float Slope = Simulation::Tanf(FacingX <= 0.0f ? Turned + Pi : Turned);
		const std::array<float, 2>& Own = Body.Motion.Position;
		const bool bLevel = std::fabs(Slope) < Tiny;
		const float Near = bLevel || Beast == nullptr ? 0.0f : (Beast->Body.Motion.Position[1] - Own[1]) / Slope;
		const float Ground = FloorHeightAt({Near + Own[0], Own[1]});
		return (bLevel ? 0.0f : (Ground - Own[1]) / Slope) + Own[0];
	}

	std::optional<FBeastHead::FMouth> FBeastHead::Mouth() const
	{
		FMouth At{Body.Motion.Position, {FacingX, 0.0f}};
		return AimAlongBox(MouthBox, 0, 3, At.Way, At.Place) ? std::optional<FMouth>(At) : std::nullopt;
	}

	// Its frame.

	void FBeastHead::ClassSetUp()
	{
		FBeastPart::ClassSetUp();
		if (Objects != nullptr && OfLastBattles())
		{
			Objects->Gauges().Assign(*this, true, FBossGauges::RoundBossKind, BossGaugeLevel(), Settings().StageMode);
		}
	}

	void FBeastHead::ClassFrameFlags()
	{
		ObjectFlags[0] |= Object::NearFallStart | Object::PassesMovingFloors | Object::NoPush | Object::OwnMotion;
		ObjectFlags[1] |= Object1::NeverSeized | Object1::Weightless | Object1::RefusesStagger | Object1::RefusesDown
			| Object1::Anchored;
		if (!OfLastBattles())
		{
			ObjectFlags[0] |= Object::Twenty;
		}
		if (BodySprite.Animation < FirstFallPose || LastFallPose < BodySprite.Animation)
		{
			ObjectFlags[1] |= Object1::Unshaken;
			ObjectFlags[0] |= Object::Rising | Object::PassesFloors | Object::PassesCeilings;
			Gravity = 0.0f;
		}
		TurnRate = 1.0f;
	}

	void FBeastHead::AfterStep()
	{
		if (Appeared() && Action() != ObjectAction::Death && Beast != nullptr)
		{
			const int32 Bodys = Beast->BodySprite.Animation;
			const int32 Own = BodySprite.Animation;
			if (BodyDrawsIn <= Bodys && Bodys <= BodyDrawnIn)
			{
				ObjectFlags[2] |= Object2::Hidden;
				ObjectFlags[0] |= Object::Sixteen;
			}
			else if (Bodys != BodyStands)
			{
				ChangeAnimation(HangRequest);
			}
			else if (Action() == ObjectAction::Idle || Own == 0x3E || Own == 0x4C || Own == 0x5A)
			{
				ChangeAnimation(10000);
			}
			if (Breathes == EElement::Felled)
			{
				ObjectFlags[2] |= Object2::Hidden;
				ObjectFlags[0] |= Object::Sixteen;
			}
		}
		if (StepAction != BeastHeadAction::PoisonStream)
		{
			LetStreamGo();
		}
	}

	void FBeastHead::ThirdPass()
	{
		DrawTurn = Turned;
		FBeastPart::ThirdPass();
	}

	void FBeastHead::ClassThirdPass()
	{
		constexpr float Share = 0.016f;
		if (!Appeared() || Beast == nullptr || bOff || Tiny <= std::fabs(Gravity))
		{
			return;
		}
		HangFromNeck();
		Turned = WithinNeck(Turned + (TurnsTo - Turned) * Share * TurnRate);
		DrawTurn = Turned;
	}

	void FBeastHead::DrawPass()
	{
		const int32 Bodys = Beast != nullptr ? Beast->BodySprite.Animation : BodyFelled;
		if (Beast != nullptr && 0 < Beast->HeadsLeft() && Bodys != BodyFelled
			&& (Bodys != BodyReels || Breathes == EElement::Felled))
		{
			FBeastPart::DrawPass();
		}
	}

	void FBeastHead::FlashBegun(bool bBlinking)
	{
		if (Beast == nullptr)
		{
			return;
		}
		PassFlash(*Beast, bBlinking, true);
		for (FBeastHead* Other : Beast->Heads)
		{
			if (Other != nullptr && Other != this)
			{
				PassFlash(*Other, bBlinking, true);
			}
		}
	}

	// Struck.

	void FBeastHead::AfterHit(FHitRecord& Hit)
	{
		FBeastPart::AfterHit(Hit);
		if (Beast == nullptr)
		{
			return;
		}
		if (OfLastBattles())
		{
			bOff = bOff || Beast->BodySprite.Animation == BodyFelled;
		}
		else if (Beast->HitPoints != 0)
		{
			// In the story it is the body that is hurt.
			HitPoints = MostHitPoints();
			Beast->ObjectFlags[0] &= ~Object::Sixteen;
			Beast->TakeStatusHurt(Hit.Damage, Hit.Attack);
		}
	}

	void FBeastHead::GaugeBroken()
	{
		FBeastPart::GaugeBroken();
		if (Beast == nullptr)
		{
			return;
		}
		Beast->bGaugeHasBroken = true;
		if (OfLastBattles())
		{
			Beast->Reel(-FacingX);
		}
	}

	bool FBeastHead::BeginsFall()
	{
		constexpr int32 FallEffect = 0x3B, BehindThePlayers = 3;
		if (Beast->HeadsLeft() == 0)
		{
			Beast->ObjectFlags[0] &= ~Object::Sixteen;
			Beast->TakeFinalBlow();
			return false;
		}
		Beast->bMiddleLivesNext = false;
		Breathes = EElement::Felled;
		SetAnimation(FallRequest);
		DrawRank = BehindThePlayers;
		RaiseOwnEffect(FallEffect);
		Beast->Reel(-FacingX);
		bOff = true;
		return true;
	}

	bool FBeastHead::DeathSequence(uint32 Level)
	{
		constexpr float FramesPerSecond = 60.0f;
		constexpr uint32 BlinkFrames = 0x3D;
		if (Beast == nullptr)
		{
			return true;
		}
		if (!OfLastBattles())
		{
			ObjectFlags[2] |= Object2::Hidden;
			return false;
		}
		const uint32 Age = Sequence.Ages()[Level];
		switch (Sequence.Steps()[Level])
		{
		case 0:
			Gravity = Parameters.Float(Parameter::HeadFallGravity);
			if (Sequence.OnEntry(Level, true) && !BeginsFall())
			{
				Sequence.SetStep(Level, 4);
			}
			else if (static_cast<uint32>(static_cast<int32>(Parameters.Float(Parameter::HeadFallWait) * FramesPerSecond)) <= Age
				&& (AnimationEnded() || BodySprite.MainTrackTurnedBack()))
			{
				Sequence.SetStep(Level, 1);
			}
			break;
		case 1:
			Gravity = Parameters.Float(Parameter::HeadFallGravity);
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(FallRequest + 1);
			}
			if (Grounded())
			{
				Sequence.SetStep(Level, 2);
			}
			break;
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(FallRequest + 2);
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(Level, 3);
			}
			break;
		case 3:
			if ((Age & 2) != 0)
			{
				ObjectFlags[2] |= Object2::Hidden;
			}
			if (BlinkFrames <= Age)
			{
				Sequence.SetStep(Level, 4);
			}
			break;
		case 4:
			ObjectFlags[2] |= Object2::Hidden;
			ObjectFlags[0] |= Object::Sixteen;
			break;
		default:
			break;
		}
		return false;
	}

	// What it does.

	std::array<float, 4> FBeastHead::Ranges() const
	{
		return {Parameters.Float(Parameter::HeadRanges), Parameters.Float(Parameter::HeadRanges + 1),
			Parameters.Float(Parameter::HeadRanges + 2), Parameters.Float(Parameter::HeadRanges + 3)};
	}

	int32 FBeastHead::IdleChoiceFrames(uint16 /*Ended*/) const
	{
		return Parameters.Int(Parameter::HeadIdleFrames);
	}

	bool FBeastHead::IdleStep(uint32 Level)
	{
		constexpr uint32 StirsOutOfHundred = 50, LooksEvery = 60;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Beast != nullptr && !Beast->bHoldsHeads && Random.Next() % 100u < StirsOutOfHundred)
			{
				IdleFrames = 0;
				return true;
			}
			Sequence.SetStep(Level, 1);
			break;
		case 1:
			LooksAgain = Random.Next() % LooksEvery;
			Sequence.SetStep(Level, 2);
			break;
		case 2:
			if (LooksAgain <= Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 3);
			}
			break;
		case 3:
			if (Beast != nullptr && Beast->Action() == ObjectAction::Idle)
			{
				TurnsTo = AngleAtTarget();
				Sequence.SetStep(Level, 1);
			}
			break;
		default:
			break;
		}
		return AnimationEnded() || BodySprite.MainTrackTurnedBack();
	}

	int32 FBeastHead::Choose(const FTargetMeasure& Measure)
	{
		using namespace BeastHeadAction;
		constexpr uint32 BitesOutOfHundred = 40;
		constexpr int32 Likely = 0x170A, IdleWeight = 0x28F;
		// Each element's breath, by the neck its head is on.
		constexpr std::array<std::array<int32, HeadCount>, 3> Breaths{{{RingOfFire, GreatFireball, Fireballs},
			{IceBlock, IcePillar, IceMines}, {PoisonStream, PoisonBreath, ObjectAction::Idle}}};
		if (Beast == nullptr || Beast->bHoldsHeads || Beast->Action() != ObjectAction::Idle)
		{
			return ObjectAction::Idle;
		}
		Combat::FWeightedChoices Table;
		if (Measure.Straight < Ranges()[0] && Random.Next() % 100u < BitesOutOfHundred)
		{
			Table.Add(Bite, Likely);
		}
		Table.Add(ObjectAction::Idle, IdleWeight);
		if (Breathes != EElement::Felled)
		{
			const int32 Own = Breaths[static_cast<std::size_t>(Breathes)][static_cast<std::size_t>(Neck)];
			if (Own != ObjectAction::Idle && (Own != GreatFireball || GreatFire == nullptr))
			{
				Table.Add(Own, Likely);
			}
		}
		return Table.Pick(Random);
	}

	bool FBeastHead::ChooseAttacking()
	{
		constexpr uint32 OpenFrames = 30;
		const int32 Chosen = Choose(MeasureTarget(*Engaged));
		if (Chosen == ObjectAction::Idle)
		{
			return false;
		}
		if (Chosen != BeastHeadAction::Bite)
		{
			MouthFrames = 0;
			BreathWait = 0;
			MouthOpen = OpenFrames;
		}
		Request(static_cast<uint16>(Chosen));
		return true;
	}

	void FBeastHead::ClassAction(uint16 Number)
	{
		constexpr uint32 Level = 1, GreatFireFrames = 120;
		bool bOver = false;
		switch (Number)
		{
		case BeastHeadAction::Fireballs:
			bOver = BreathesShot(Level, BeastShot::Fireball, Parameter::SecondFireball);
			break;
		case BeastHeadAction::RingOfFire:
			bOver = BreathesShot(Level, BeastShot::RingOfFire, Parameter::SecondRing);
			break;
		case BeastHeadAction::IceBlock:
			bOver = BreathesShot(Level, BeastShot::IceBlock, Parameter::SecondBlock);
			break;
		case BeastHeadAction::GreatFireball:
			bOver = Breath(Level, GreatFireFrames, -1, [this](const FMouth& From)
			{
				const float Ahead = Parameters.Float(Parameter::GreatFireAhead) * FacingX;
				LaunchGroundShot(BeastShot::GreatFireball, {LooksToGround() + Ahead, From.Place[1]}, {FacingX, 0.0f}, 0, 1.0f,
					100000.0f, 320.0f);
			});
			break;
		case BeastHeadAction::IcePillar:
			bOver = Breath(Level, static_cast<uint32>(Parameters.Int(Parameter::PillarFrames)), -1,
				[this](const FMouth& From) { RaisePillar(From); });
			break;
		case BeastHeadAction::IceMines:
			bOver = Breath(Level, static_cast<uint32>(Parameters.Int(Parameter::MineFrames)), -1,
				[this](const FMouth& From) { LayMines(From); });
			break;
		case BeastHeadAction::PoisonBreath:
			bOver = Breath(Level, static_cast<uint32>(Parameters.Int(Parameter::PoisonBreathFrames)), -1,
				[this](const FMouth& From)
				{
					LaunchGroundShot(BeastShot::PoisonBreath, {LooksToGround(), From.Place[1]}, {FacingX, 0.0f}, 0, 1.0f);
				});
			break;
		case BeastHeadAction::PoisonStream:
			bOver = StreamsPoison(Level);
			break;
		case BeastHeadAction::Bite:
			BiteStep();
			break;
		default:
			break;
		}
		if (bOver)
		{
			EndAction(0);
		}
	}

	bool FBeastHead::DrawsBreath(uint32 Level, uint16 First)
	{
		const uint16 Step = Sequence.Steps()[Level];
		if (Step == First)
		{
			if (BreathWait <= Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, static_cast<uint16>(First + 1));
			}
			return false;
		}
		if (Step != First + 1)
		{
			return true;
		}
		if (Sequence.OnEntry(Level, true))
		{
			SetAnimation(OpenRequest);
		}
		if (MouthOpen <= Sequence.Ages()[Level] && CommandWindowOpen())
		{
			Sequence.SetStep(Level, static_cast<uint16>(First + 2));
		}
		return false;
	}

	bool FBeastHead::ClosesMouth(uint32 Level)
	{
		if (Sequence.OnEntry(Level, true))
		{
			SetAnimation(CloseRequest);
		}
		return AnimationEnded();
	}

	template <typename FLoose>
	bool FBeastHead::Breath(uint32 Level, uint32 Frames, int32 SecondAt, const FLoose& Loose)
	{
		if (!DrawsBreath(Level, 0))
		{
			return false;
		}
		if (Sequence.Steps()[Level] != 2)
		{
			return Sequence.Steps()[Level] == 3 && ClosesMouth(Level);
		}
		if (Sequence.OnEntry(Level, true))
		{
			SetAnimation(BreatheRequest);
		}
		bool bLooses = ShotPointPosed();
		if (0 <= SecondAt && (Body.Motion.ContactFlags & Contact::Eleven) != 0)
		{
			bLooses = bLooses || MouthFrames == SecondAt;
			++MouthFrames;
		}
		if (bLooses)
		{
			const std::optional<FMouth> From = Mouth();
			if (!From)
			{
				return false;
			}
			Loose(*From);
		}
		if (Frames <= Sequence.Ages()[Level] && BodySprite.MainTrackTurnedBack())
		{
			Sequence.SetStep(Level, 3);
		}
		return false;
	}

	bool FBeastHead::BreathesShot(uint32 Level, int32 Kind, std::size_t SecondAt)
	{
		constexpr uint32 LastFrames = 120;
		const bool bStands = GaugeStands();
		return Breath(Level, bStands ? 0 : LastFrames, bStands ? -1 : Parameters.Int(SecondAt), [this, Kind](const FMouth& From)
		{
			if (FRefinedShot* Shot = LaunchShot(Kind, From.Place, {FacingX, 0.0f}))
			{
				Shot->HeadAlong(From.Way);
			}
		});
	}

	void FBeastHead::RaisePillar(const FMouth& From)
	{
		if (Objects == nullptr)
		{
			return;
		}
		const std::array<float, 2> Place{LooksToGround(), From.Place[1]};
		if (Pillar != nullptr && Pillar->HitPoints != 0 && Pillar->Action() != ObjectAction::Death)
		{
			Pillar->TakeFinalBlow();
		}
		// Its pieces from the top down, each standing on the one made after it.
		FBeastIcePillar* Over = nullptr;
		for (int32 Piece = PillarTopVariant; PillarFootVariant <= Piece; --Piece)
		{
			auto* Made = static_cast<FBeastIcePillar*>(Objects->MakeActor(Type, Piece, *this, Place, FacingX));
			if (Over != nullptr)
			{
				Over->StandOn(Made);
			}
			Over = Made;
		}
		if (Over != nullptr)
		{
			Over->StandOn(this);
		}
		Pillar = Over;
	}

	void FBeastHead::LayMines(const FMouth& From)
	{
		std::array<float, 2> Place = From.Place;
		const int32 Count = Parameters.Int(GaugeStands() ? Parameter::Mines : Parameter::LastMines);
		for (int32 Mine = 0, Delay = 0; Mine < Count; ++Mine)
		{
			LaunchGroundShot(BeastShot::IceMine, Place, {FacingX, 0.0f}, Delay, 1.0f, 100000.0f, 320.0f);
			Place[0] = Parameters.Float(Parameter::MinesApart) * FacingX + Place[0];
			Delay += Parameters.Int(Parameter::MineWait);
		}
	}

	void FBeastHead::LetStreamGo()
	{
		for (FRefinedShot* Shot : {Stream, Splash})
		{
			if (Shot != nullptr && Shot->Action() != ShotAction::Vanish)
			{
				Shot->Vanish();
			}
		}
	}

	void FBeastHead::HoldStream(const FMouth& From, std::array<float, 2> Ground)
	{
		// A stream as it is drawn reaches this far.
		constexpr float PerLength = 0.0011904762f;
		Stream->Body.Motion.Position = From.Place;
		Stream->HeadAlong(Simulation::TableWay(GameQuarterSine(), FacingX < 0.0f ? Turned + Pi : Turned));
		TurnRate = Parameters.Float(GaugeStands() ? Parameter::StreamRate : Parameter::LastStreamRate);
		Splash->Body.Motion.Position = Ground;
		const float Across = Ground[0] - From.Place[0], Down = Ground[1] - From.Place[1];
		Stream->SetScale({std::sqrt(Across * Across + Down * Down) * PerLength, Stream->BodyScale()[1]});
	}

	bool FBeastHead::StreamsPoison(uint32 Level)
	{
		// From the far end of its turn to the near one, the ground swept as it goes.
		constexpr float NearlyFar = -0.034906585f, NearlyBack = 0.06981317f, RadiansPerDegree = -0.017453292f;
		const std::optional<FMouth> From = Mouth();
		const float AcrossGround = LooksToGround();
		const std::array<float, 2> Ground{AcrossGround, FloorHeightAt({AcrossGround, Body.Motion.Position[1]})};
		const uint16 Step = Sequence.Steps()[Level];
		const auto Reached = [this](float Short)
		{
			const float To = TurnsTo + FacingX * Short;
			const bool bFar = Short < 0.0f;
			return (0.0f <= FacingX) == bFar ? To <= Turned : Turned <= To;
		};
		switch (Step)
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				TurnsTo = FacingX * MostTurned + NeckAngle;
			}
			if (Reached(NearlyFar))
			{
				Sequence.SetStep(Level, 1);
			}
			break;
		case 1:
		case 2:
			DrawsBreath(Level, 1);
			break;
		case 3:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(BreatheRequest);
			}
			if (ShotPointPosed() && From)
			{
				LetStreamGo();
				Stream = LaunchShot(BeastShot::PoisonStream, From->Place, {FacingX, 0.0f});
				if (Stream != nullptr)
				{
					Stream->HeadAlong(From->Way);
				}
				Splash = LaunchShot(BeastShot::PoisonSplash, Ground, {FacingX, 0.0f});
				Sequence.SetStep(Level, 4);
			}
			break;
		case 4:
			if (Stream == nullptr || Splash == nullptr)
			{
				return true;
			}
			if (static_cast<uint32>(Parameters.Int(GaugeStands() ? Parameter::StreamFrames : Parameter::LastStreamFrames))
				<= Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 5);
			}
			break;
		case 5:
			if (Stream == nullptr || Splash == nullptr)
			{
				return true;
			}
			if (Sequence.OnEntry(Level, true))
			{
				TurnsTo = Parameters.Float(Parameter::StreamTurn) * RadiansPerDegree * FacingX + NeckAngle;
				Splash->TakeFlight();
			}
			if (Reached(NearlyBack) && BodySprite.MainTrackTurnedBack())
			{
				Sequence.SetStep(Level, 6);
			}
			break;
		case 6:
			if (Sequence.OnEntry(Level))
			{
				LetStreamGo();
			}
			if (ClosesMouth(Level))
			{
				return true;
			}
			break;
		default:
			break;
		}
		const uint16 Now = Sequence.Steps()[Level];
		if ((Now == 4 || Now == 5) && Stream != nullptr && Splash != nullptr && From)
		{
			HoldStream(*From, Ground);
		}
		return false;
	}

	void FBeastHead::BiteStep()
	{
		constexpr uint32 Level = 1;
		const uint16 Step = Sequence.Steps()[Level];
		if (2 < Step)
		{
			return;
		}
		if (Sequence.OnEntry(Level, true))
		{
			ChangeAnimation(BiteRequest + Step);
		}
		if (Step == 1)
		{
			AttackId = BiteAttack;
		}
		if (AnimationEnded())
		{
			if (Step == 2)
			{
				EndAction(0);
			}
			else
			{
				Sequence.SetStep(Level, static_cast<uint16>(Step + 1));
			}
		}
	}

	// Its shots.

	void FBeastHead::DressShot(int32 Kind, FShotLook& Look)
	{
		constexpr int32 Behind = 1;
		// A pose it flies in, and one it ends in whatever ends it.
		const auto Wear = [&Look](int32 Flight, int32 End)
		{
			Look.Poses[3] = Flight;
			std::fill(Look.Poses.begin() + 4, Look.Poses.end(), End);
		};
		Look.Animations = &Animations;
		switch (Kind)
		{
		case BeastShot::Fireball: Wear(0x6C, 0x6D); break;
		case BeastShot::GreatFireball: Wear(0x6A, 0x6B); break;
		case BeastShot::RingOfFire: Wear(0x68, 0x69); break;
		case BeastShot::IceBlock:
			Wear(0x70, 0x73);
			Look.DrawRank = Behind;
			break;
		case BeastShot::IceMine: Wear(0x79, 0x7A); break;
		case BeastShot::PoisonStream:
			Wear(0x7D, -1);
			Look.Poses[8] = 0x7E;
			Look.DrawRank = Behind;
			break;
		case BeastShot::PoisonSplash:
			Look.Poses[1] = 0x7F;
			Wear(0x81, -1);
			Look.Poses[8] = 0x80;
			Look.DrawRank = Behind;
			break;
		case BeastShot::PoisonBreath: Wear(0x83, -1); break;
		default: break;
		}
	}

	void FBeastHead::ShotLoosed(FRefinedShot& Shot)
	{
		constexpr float LastLonger = 1.5f;
		if (Shot.Kind() == BeastShot::GreatFireball)
		{
			// One at a time, longer once its gauge is spent.
			GreatFire = &Shot;
			if (!GaugeStands())
			{
				Shot.SetFrames(static_cast<int32>(static_cast<float>(Shot.FramesGiven()) * LastLonger));
			}
		}
		Shot.PassMovingFloors();
	}
}
