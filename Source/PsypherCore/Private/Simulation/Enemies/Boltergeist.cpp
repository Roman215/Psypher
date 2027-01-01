#include "Simulation/Enemies/Boltergeist.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Enemies/BoltergeistParameters.h"
#include "Simulation/Enemies/Creeps.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"

#include <bit>

namespace Psypher
{
	using namespace ObjectFlags;
	namespace Parameter = BoltergeistParameter;

	namespace
	{
		/** Its poses by the request each answers. */
		struct FPose
		{
			int32 Request, Animation;
		};
		constexpr FPose Poses[] = {
			{10000, 0}, {10001, 5}, {10004, 0}, {10009, 0}, {10021, 6}, {10030, 0x28}, {10050, 3}, {10058, 0xC},
			{10059, 0xD}, {10060, 0xE}, {10061, 3}, {10062, 1}, {10063, 10},
		};

		/** Its tentacles' attacks and wind-ups (the active pose and the recovery follow each), from the lash up on. */
		constexpr int32 TentacleAttacks[] = {0x4A, 0x4B, 0x4C, 0x4D};
		constexpr int32 TentaclePoses[] = {0x10, 0x14, 0x18, 0x1C};
		constexpr std::size_t TentacleFrames[] = {Parameter::UpperTentacleFrames, Parameter::SideTentacleFrames,
			Parameter::LowerTentacleFrames, Parameter::FrontTentacleFrames};
		constexpr int32 MaggotAttack = 0x4E;

		/** The ring's acts the boltergeist chooses close below its target, by the ring's kind. */
		constexpr int32 HighActs[] = {10, 10, 14, 12, 12};
		/** The ghouls a ring of ghouls flings out: their character types (their bodies), and their poses as they fly,
		 * strike and vanish. */
		constexpr int32 GhoulTypes[] = {0x47, 0x48, 0x49};
		constexpr int32 GhoulFlight[] = {0x2D, 0x7D, 0x5E}, GhoulStrike[] = {0x30, 0x80, 0x61},
			GhoulGone[] = {0x31, 0x81, 0x62};
		/** The pace its ghouls, sickles and fireballs play at. */
		constexpr float ShotPace = 2.0f;
		/** How long the cast that sets its ring to an act holds its chant, by the act's kind. */
		constexpr int32 RingActFrames(int32 Act, int32 Kind)
		{
			switch (Act)
			{
			case 0:
			case 3:
			case 5:
				return static_cast<int32>(Parameter::SmallFrames);
			case 1:
			case 4:
			case 6:
				return static_cast<int32>(Parameter::MiddleFrames);
			case 2:
				return static_cast<int32>(Parameter::LargeFrames);
			case 7:
				return static_cast<int32>(static_cast<uint32>(Kind) < 2u ? Parameter::SpecialFramesSmall
					: Parameter::SpecialFramesLarge);
			case 8:
			case 13:
				return static_cast<int32>(Parameter::AnchorFramesSmall);
			default:
				return static_cast<int32>(Parameter::AnchorFramesLarge);
			}
		}
		/** The step each act sets its ring to, and the parameter of its wait before the next act (none for 7). */
		struct FRingAct
		{
			uint16 Step;
			std::size_t Wait;
		};
		constexpr FRingAct RingActs[] = {
			{3, Parameter::SmallActWait}, {4, Parameter::MiddleActWait}, {5, Parameter::LargeActWait},
			{6, Parameter::SmallActWait}, {7, Parameter::MiddleActWait}, {8, Parameter::SmallActWait},
			{9, Parameter::MiddleActWait}, {10, 0}, {11, Parameter::SmallAnchorWait}, {12, Parameter::LargeAnchorWait},
			{13, Parameter::LargeAnchorWait}, {14, Parameter::LargeAnchorWait}, {15, Parameter::LargeAnchorWait},
			{16, Parameter::SmallAnchorWait}, {17, Parameter::LargeAnchorWait},
		};
		/** The kinds' waits before another ring, and their lives. */
		constexpr std::size_t RingIntervals[] = {Parameter::GhoulInterval, Parameter::SickleInterval,
			Parameter::DragonInterval, Parameter::SpearInterval, Parameter::CandleInterval};
		constexpr std::size_t RingLives[] = {Parameter::GhoulLife, Parameter::SickleLife, Parameter::DragonLife,
			Parameter::SpearLife, Parameter::CandleLife};
	}

	FBoltergeist::FBoltergeist(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FRefinedEnemy(BodyAnimations, InParameters, InRandom), Ring(*this)
	{
		ObjectType = Type;
		Variant = InVariant;
		// The factory's set-up: its height within a spread of none.
		Height = Parameters.Float(Parameter::FlyHeight) + Combat::RandomBetween(Random, -0.0f, 0.0f);
	}

	int32 FBoltergeist::MapAnimation(int32 Request)
	{
		for (const FPose& Pose : Poses)
		{
			if (Pose.Request == Request)
			{
				return Pose.Animation;
			}
		}
		return -1;
	}

	std::array<float, 4> FBoltergeist::Ranges() const
	{
		return {Parameters.Float(Parameter::RangeNearest), Parameters.Float(Parameter::RangeShort),
			Parameters.Float(Parameter::RangeMiddle), Parameters.Float(Parameter::RangeLong)};
	}

	FMoveSpeeds FBoltergeist::WalkSpeeds() const
	{
		return {Parameters.Float(Parameter::MoveSpeed), Parameters.Float(Parameter::MoveGain),
			Parameters.Float(Parameter::MoveSlowing)};
	}

	int32 FBoltergeist::IdleChoiceFrames(uint16) const
	{
		return Parameters.Int(Parameter::IdleFrames);
	}

	void FBoltergeist::Forget(const FRefinedObject& Gone)
	{
		FRefinedEnemy::Forget(Gone);
		Ring.Forget(Gone);
	}

	FBoltergeistRing* FBoltergeist::MakeRingThing(int32 RingVariant, int32 Index)
	{
		FBoltergeistRing* Thing = Objects != nullptr
			? static_cast<FBoltergeistRing*>(Objects->MakeActor(FBoltergeistRing::Type, RingVariant, *this,
				Body.Motion.Position, FacingX))
			: nullptr;
		if (Thing != nullptr)
		{
			Thing->Keeper = this;
			Thing->Index = Index;
		}
		return Thing;
	}

	bool FBoltergeist::ChooseAttacking()
	{
		if (Engaged == nullptr || !Engaged->CanBeTargeted())
		{
			return false;
		}
		const FTargetMeasure Of = MeasureTarget(*Engaged);
		int32 Chosen = -1;
		if (Ring.Step() == 0)
		{
			// Without a ring, worn enough and its wait out, it raises one when its target is ahead.
			const bool bRaises = !Of.bBehind && HitPointShare() <= Parameters.Float(Parameter::RingShare)
				&& RingWait == 0;
			Chosen = bRaises ? BoltergeistAction::RaiseRing : Choose(Of);
		}
		else
		{
			Act = -1;
			if (ActWait == 0)
			{
				Act = ChooseAct(Of);
			}
			if (Act == -1)
			{
				Chosen = Choose(Of);
			}
			else
			{
				Chosen = Act == -2 ? BoltergeistAction::Sink : BoltergeistAction::RingAct;
			}
		}
		if (Chosen == -1)
		{
			return false;
		}
		if (Chosen == ObjectAction::Walk)
		{
			// Up to its target from within its middle range: somewhere between its middle and long ranges.
			const auto Bounds = Ranges();
			const float Distance = Combat::RandomBetween(Random, Bounds[2], Bounds[3]);
			return OrderWalk(Bounds[2] < Of.Gap ? 0.0f : Distance, *Engaged, false);
		}
		Request(static_cast<uint16>(Chosen));
		return true;
	}

	int32 FBoltergeist::Choose(const FTargetMeasure& Of)
	{
		const auto Bounds = Ranges();
		const float Short = Bounds[1], Middle = Bounds[2];
		const float Far = Parameters.Float(Parameter::FarHeight), Limit = Parameters.Float(Parameter::LimitHeight);
		if (Of.bBehind)
		{
			// Behind it and close below: a turn, or its tentacles lashing down.
			if (Of.Gap <= Short && Of.Height <= Far)
			{
				constexpr int32 Choices[] = {ObjectAction::Turn, BoltergeistAction::LowerTentacle};
				constexpr int32 Weights[] = {0xB332, 0x4CCC};
				return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
			}
			return ObjectAction::Turn;
		}
		const bool bNoRing = Ring.Step() == 0;
		// Worn without a ring, its target beyond its middle range: sometimes its maggots.
		if (bNoRing && HitPointShare() <= Parameters.Float(Parameter::MaggotShare) && MaggotWait == 0
			&& Middle <= Of.Gap && Random.Next() % 100u < 30u)
		{
			return BoltergeistAction::Maggots;
		}
		// Beyond its middle range, with no ring or half of it gone: sometimes it sinks away to come up beside it.
		if (Middle <= Of.Gap
			&& (bNoRing || static_cast<float>(Ring.Live()) < static_cast<float>(Ring.Count()) * 0.5f))
		{
			const uint32 Chance = Of.Height <= Limit ? 30u : 60u;
			if (Random.Next() % 100u < Chance)
			{
				return BoltergeistAction::Sink;
			}
		}
		if (Of.Gap <= Short)
		{
			if (Of.Height <= Far)
			{
				constexpr int32 Choices[] = {BoltergeistAction::SideTentacle, BoltergeistAction::LowerTentacle,
					BoltergeistAction::FrontTentacle};
				constexpr int32 Weights[] = {0x6666, 0x7FFF, 0x1999};
				return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
			}
			if (Of.Height <= Limit)
			{
				constexpr int32 Choices[] = {BoltergeistAction::UpperTentacle, BoltergeistAction::SideTentacle,
					BoltergeistAction::FrontTentacle};
				constexpr int32 Weights[] = {0x7FFF, 0x4CCC, 0x3333};
				return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
			}
		}
		// Else nothing, or a walk toward it (more often without a ring).
		const int32 Rest = bNoRing ? 0x4CCC : 0xB332, Walk = bNoRing ? 0xB332 : 0x4CCC;
		const int32 Choices[] = {-1, ObjectAction::Walk};
		const int32 Weights[] = {Rest, Walk};
		return Combat::WeightedPick(Random, Choices, Weights, static_cast<uint32>(Rest + Walk));
	}

	int32 FBoltergeist::ChooseAct(const FTargetMeasure& Of)
	{
		const auto Bounds = Ranges();
		const float Middle = Bounds[2], Long = Bounds[3];
		const float Far = Parameters.Float(Parameter::FarHeight), Limit = Parameters.Float(Parameter::LimitHeight);
		const int32 Kind = Ring.Kind();
		const bool bKnown = 0 <= Kind && Kind < 5;
		const int32 Life = bKnown ? Parameters.Int(RingLives[Kind]) : 600;
		const float Count = static_cast<float>(Ring.Count()), Live = static_cast<float>(Ring.Live());
		// Its ring old or worn away: it lets the ring go (half of it gone, it sinks away instead), unless its target is
		// behind it.
		if (Life <= Ring.Age() || Live <= Count * 0.3f)
		{
			if (Live < Count * 0.5f)
			{
				return -2;
			}
			if (!Of.bBehind)
			{
				return 7;
			}
		}
		// Ghouls, sickles and candles may sweep low about its foot.
		const bool bLow = bKnown && ((0x13u >> Kind) & 1u) != 0;
		if (Middle < Of.Gap)
		{
			if (Long < Of.Gap)
			{
				return -1;
			}
			if (Of.Height <= Far)
			{
				if (!bLow)
				{
					constexpr int32 Choices[] = {1, 2};
					constexpr int32 Weights[] = {0x7FFF, 0x7FFF};
					return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
				}
				constexpr int32 Choices[] = {1, 2, 4};
				constexpr int32 Weights[] = {0x4CCC, 0x7FFF, 0x3333};
				return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
			}
			if (Of.Height <= Limit)
			{
				constexpr int32 Choices[] = {1, 2, 6};
				constexpr int32 Weights[] = {0x4CCC, 0x7FFF, 0x3333};
				return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
			}
			return -1;
		}
		if (Far < Of.Height)
		{
			if (Limit < Of.Height)
			{
				return -1;
			}
			if (!Of.bBehind && Random.Next() % 100u < 60u && bKnown)
			{
				return HighActs[Kind];
			}
			constexpr int32 Choices[] = {0, 1, 5, 6};
			constexpr int32 Weights[] = {0x4CCC, 0x4CCC, 0x3333, 0x3333};
			return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
		}
		// Close and level with it: often its tentacles' acts, by the ring's kind.
		if (!Of.bBehind && Random.Next() % 100u < 60u)
		{
			switch (Kind)
			{
			case FBoltergeistCircle::Ghouls:
			case FBoltergeistCircle::Sickles:
			{
				constexpr int32 Choices[] = {8, 10, 14};
				constexpr int32 Weights[] = {0x4CCC, 0x3333, 0x3333};
				return Combat::WeightedPick(Random, Choices, Weights, 0xB332);
			}
			case FBoltergeistCircle::Dragons:
			{
				constexpr int32 Choices[] = {13, 14};
				constexpr int32 Weights[] = {0x3333, 0x3333};
				return Combat::WeightedPick(Random, Choices, Weights, 0x6666);
			}
			case FBoltergeistCircle::Spears:
				return 12;
			case FBoltergeistCircle::Candles:
			{
				constexpr int32 Choices[] = {10, 12};
				constexpr int32 Weights[] = {0x7FFF, 0x7FFF};
				return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
			}
			default:
				break;
			}
		}
		if (!bLow)
		{
			constexpr int32 Choices[] = {0, 1};
			constexpr int32 Weights[] = {0x6666, 0x9999};
			return Combat::WeightedPick(Random, Choices, Weights, 0xFFFF);
		}
		constexpr int32 Choices[] = {0, 1, 3, 4};
		constexpr int32 Weights[] = {0x4CCC, 0x4CCC, 0x3333, 0x3333};
		return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
	}

	int32 FBoltergeist::ChooseKind()
	{
		// Ghouls or sickles; dragons, spears and candles once worn to their shares.
		std::array<int32, 5> Kinds{FBoltergeistCircle::Ghouls, FBoltergeistCircle::Sickles};
		std::size_t Count = 2;
		if (HitPointShare() <= Parameters.Float(Parameter::DragonShare))
		{
			Kinds[Count++] = FBoltergeistCircle::Dragons;
		}
		if (HitPointShare() <= Parameters.Float(Parameter::SpearShare))
		{
			Kinds[Count++] = FBoltergeistCircle::Spears;
		}
		if (HitPointShare() <= Parameters.Float(Parameter::CandleShare))
		{
			Kinds[Count++] = FBoltergeistCircle::Candles;
		}
		return Kinds[Random.Next() % static_cast<uint32>(Count)];
	}

	void FBoltergeist::ClassBeforeStep()
	{
		Gravity = 0.35f;
		ObjectFlags[0] |= Object::OwnMotion;
		ObjectFlags[1] |= Object1::AirAttacking;
		// Its ring closed about it: it neither flinches nor goes down.
		if (Ring.Gathered())
		{
			ObjectFlags[1] |= Object1::RefusesStagger | Object1::RefusesDown;
		}
		// Its waits: another ring's and its maggots' only while it has none (not the maggots' while it spits them),
		// its ring's next act's but while it acts.
		const uint16 Number = Action();
		if (Ring.Step() == 0)
		{
			if (0 < RingWait)
			{
				--RingWait;
			}
			if (Number != BoltergeistAction::Maggots && 0 < MaggotWait)
			{
				--MaggotWait;
			}
		}
		if (Number != BoltergeistAction::RingAct && 0 < ActWait)
		{
			--ActWait;
		}
	}

	void FBoltergeist::ActionChanging(uint16 Next)
	{
		// Knocked down, dying or sinking away, it lets its ring go.
		if (Next == ObjectAction::Down || Next == ObjectAction::Death || Next == BoltergeistAction::Sink)
		{
			Ring.Dismiss();
		}
	}

	void FBoltergeist::RunOwnTasks()
	{
		// Its ring's task is its first.
		if (!bTasksHeld)
		{
			Ring.Tick();
		}
		FRefinedEnemy::RunOwnTasks();
	}

	float FBoltergeist::ClassDamage(float Value, const FHitRecord&)
	{
		return Ring.Gathered() ? Parameters.Float(Parameter::RingDamageRate) * Value : Value;
	}

	void FBoltergeist::HitFlashColour(FFlashColour& Colour) const
	{
		if (Ring.Gathered())
		{
			Colour = FlashColour::Armoured;
		}
	}

	void FBoltergeist::ClassAction(uint16 Action)
	{
		switch (Action)
		{
		case BoltergeistAction::UpperTentacle:
		case BoltergeistAction::SideTentacle:
		case BoltergeistAction::LowerTentacle:
		case BoltergeistAction::FrontTentacle:
		{
			const std::size_t Lash = Action - BoltergeistAction::UpperTentacle;
			AttackId = TentacleAttacks[Lash];
			if (AttackSequence(1.0f, 0.0f, 0.5f, 1, TentaclePoses[Lash], TentaclePoses[Lash] + 1,
				TentaclePoses[Lash] + 2, Parameters.Int(TentacleFrames[Lash]), -1, false))
			{
				EndAction(0);
			}
			return;
		}
		case BoltergeistAction::Maggots:
			MaggotsStep();
			return;
		case BoltergeistAction::Sink:
			// It sinks out of sight, then comes up elsewhere.
			ObjectFlags[0] |= Object::Sixteen | Object::NoPush;
			if (Burrow(1, 9, 0))
			{
				Request(BoltergeistAction::Warp);
			}
			return;
		case BoltergeistAction::Warp:
			WarpStep();
			return;
		case BoltergeistAction::RaiseRing:
			RaiseRingStep();
			return;
		case BoltergeistAction::RingAct:
			RingActStep();
			return;
		default:
			EndAction(0);
			return;
		}
	}

	void FBoltergeist::MaggotsStep()
	{
		if (Sequence.OnEntry(0, true))
		{
			MaggotWait = Parameters.Int(Parameter::MaggotInterval);
		}
		ObjectFlags[1] |= Object1::RefusesStagger | Object1::RefusesDown;
		AttackId = MaggotAttack;
		if (AttackSequence(1.0f, 0.0f, 0.5f, 1, 0x20, 0x21, 0x22, Parameters.Int(Parameter::MaggotFrames), -1, false))
		{
			EndAction(0);
		}
		// Every few frames of the action a maggot from its mouth.
		if (Sequence.Ages()[0] % static_cast<uint32>(Parameters.Int(Parameter::MaggotEvery)) == 0)
		{
			std::array<float, 2> Way{}, Start{};
			if (AimAlongBox(3, 0, 3, Way, Start))
			{
				LaunchShot(BoltergeistShot::Maggot, Start, Way);
			}
		}
	}

	void FBoltergeist::WarpStep()
	{
		if (Sequence.OnEntry(0, true))
		{
			// Up beside a live target, a drawn way off it between its short and long ranges; else where it went down.
			std::array<float, 2> There = Body.Motion.Position;
			if (Engaged != nullptr && Engaged->CanBeTargeted())
			{
				const uint32 Side = Random.Next();
				const auto& Theirs = Engaged->Body.Motion.Position;
				const auto Bounds = Ranges();
				const float Distance = Combat::RandomBetween(Random, Bounds[1], Bounds[3]);
				There = {NearerX(Body.Motion.Position[0], Distance * (Side % 100u < 50u ? 1.0f : -1.0f) + Theirs[0]),
					Theirs[1]};
			}
			Body.Motion.Position = There;
		}
		if (Emerge(1, 10, -1, Parameters.Int(Parameter::WarpWait), true))
		{
			EndAction(0);
		}
	}

	void FBoltergeist::RaiseRingStep()
	{
		if (Sequence.OnEntry(0, true))
		{
			const int32 Kind = ChooseKind();
			Ring.Raise(Kind);
			RingWait = Parameters.Int(RingIntervals[Kind]);
			ActWait = 180;
		}
		if (AttackSequence(1.0f, 0.0f, 0.5f, 1, -1, 0x2F, 0x30, -1, -1, false))
		{
			EndAction(0);
		}
	}

	void FBoltergeist::RingActStep()
	{
		// Its cast: the chant held its act's frames, then the spell that sets the ring going, then its recovery (the
		// tentacles' own poses for the tentacles' acts).
		const int32 Tentacles = Act < 7 ? 0 : 4;
		ObjectFlags[1] |= Object1::Weightless;
		const int32 Frames = Parameters.Int(static_cast<std::size_t>(RingActFrames(Act, Ring.Kind())));
		if (CastSequence(Act, 0x32 + Tentacles, -1, Frames, -1, 0x33 + Tentacles, 0x34 + Tentacles))
		{
			EndAction(0);
		}
	}

	bool FBoltergeist::CastSpell(uint32 Level, int32 Spell)
	{
		if (Action() != BoltergeistAction::RingAct || Spell < 0 || static_cast<int32>(std::size(RingActs)) <= Spell)
		{
			return true;
		}
		const FRingAct& Of = RingActs[Spell];
		if (Sequence.OnEntry(Level, true))
		{
			Ring.SetStep(Of.Step);
			ActWait = Of.Wait != 0 ? Parameters.Int(Of.Wait) : 0;
		}
		return Ring.Ready();
	}

	bool FBoltergeist::DownPhases(uint32 Level)
	{
		if (Sequence.Steps()[Level] != 0)
		{
			return false;
		}
		ObjectFlags[0] |= Object::Sixteen | Object::NoPush;
		if (FloatingDown(Level + 1, MapAnimation(10021), false))
		{
			// It does not get up: it comes up elsewhere.
			Request(BoltergeistAction::Warp);
			return false;
		}
		// As its pose marks it, a seed that grows into creeps where it lands, while the stage holds few enough.
		if (ShotPointPosed())
		{
			std::array<float, 2> Way{}, Start{};
			if (AimAlongBox(3, 0, 3, Way, Start) && Objects != nullptr
				&& Objects->Count(FCreeps::Type, FBoltergeist::CreepsVariant) < Parameters.Int(Parameter::CreepsMost))
			{
				LaunchShot(BoltergeistShot::CreepsSeed, Start, Way);
			}
		}
		return false;
	}

	void FBoltergeist::DressShot(int32 Kind, FShotLook& Look)
	{
		switch (Kind)
		{
		case BoltergeistShot::Maggot:
			Look = FShotLook{};
			Look.Animations = &Animations;
			Look.Poses[3] = 0x23;
			Look.Poses[4] = 0x24;
			Look.Poses[5] = 0x26;
			Look.Poses[6] = 0x24;
			Look.Poses[7] = 0x25;
			Look.Poses[8] = 0x27;
			return;
		case BoltergeistShot::CreepsSeed:
			Look = FShotLook{};
			Look.Animations = &Animations;
			Look.Poses[3] = 7;
			Look.Poses[7] = 8;
			return;
		case BoltergeistShot::Ghoul:
		case BoltergeistShot::Ghoul + 1:
		case BoltergeistShot::LastGhoul:
		{
			// A ghoul of the ring's kind, flying in its own body.
			const std::size_t Of = static_cast<std::size_t>(Kind - BoltergeistShot::Ghoul);
			Look = FShotLook{};
			Look.Animations = Objects != nullptr ? Objects->BodyAnimations(GhoulTypes[Of]) : nullptr;
			Look.Poses[3] = GhoulFlight[Of];
			for (std::size_t Pose = 4; Pose < 8; ++Pose)
			{
				Look.Poses[Pose] = GhoulStrike[Of];
			}
			Look.Poses[8] = GhoulGone[Of];
			Look.Pace = ShotPace;
			return;
		}
		case BoltergeistShot::Sickle:
			Look = FShotLook{};
			Look.Animations = &Animations;
			Look.Poses[3] = 0x44;
			Look.Poses[5] = 0x48;
			Look.Poses[7] = 0x48;
			Look.Poses[8] = 0x49;
			Look.Bounce.bLands = true;
			Look.Bounce.Bounces = Parameters.Int(Parameter::SickleBounces);
			Look.Bounce.Across = Parameters.Float(Parameter::SickleBounceAcross);
			Look.Bounce.Up = Parameters.Float(Parameter::SickleBounceUp);
			Look.Pace = ShotPace;
			return;
		case BoltergeistShot::Fireball:
			Look = FShotLook{};
			Look.Animations = &Animations;
			Look.Poses[3] = 0x4F;
			Look.Poses[5] = 0x52;
			Look.Poses[6] = 0x52;
			Look.Poses[7] = 0x52;
			Look.Poses[8] = 0x53;
			Look.Pace = ShotPace;
			return;
		case BoltergeistShot::CandleFlame:
		case BoltergeistShot::StruckFlame:
			// A flame of the common effects, its looks drawn; struck back, it flies on as the struck flame.
			Look = FShotLook{};
			Look.Animations = Objects != nullptr ? Objects->EffectAnimations() : nullptr;
			Look.Poses[2] = static_cast<int32>(Random.Next() & 1u) | 0x42;
			Look.Poses[3] = static_cast<int32>(Random.Next() & 1u) | 0x44;
			Look.Poses[4] = static_cast<int32>(Random.Next() & 1u) | 0x46;
			Look.Poses[6] = static_cast<int32>(Random.Next() & 1u) | 0x46;
			Look.Poses[7] = static_cast<int32>(Random.Next() & 1u) | 0x46;
			Look.Gravity = std::bit_cast<float>(0x3F0F5C29u);
			if (Kind != BoltergeistShot::StruckFlame)
			{
				Look.ReflectKind = BoltergeistShot::StruckFlame;
			}
			return;
		case BoltergeistShot::Spear:
			Look = FShotLook{};
			Look.Animations = &Animations;
			Look.Poses[3] = 0x59;
			Look.Poses[7] = 0x5B;
			return;
		default:
			return;
		}
	}
}
