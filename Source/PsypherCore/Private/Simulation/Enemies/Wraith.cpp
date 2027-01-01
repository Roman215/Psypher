#include "Simulation/Enemies/Wraith.h"

#include "Simulation/Combat/AttachedEffects.h"
#include "Simulation/Combat/BossGauge.h"
#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Effects/StageEffects.h"
#include "Simulation/Enemies/Geist.h"
#include "Simulation/Math/TableSine.h"
#include "Simulation/Objects/ActorQuery.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Shots/RefinedShot.h"
#include "Text/GameTables.h"

#include <bit>
#include <cmath>

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		/** The ground stirring where a wave will rise, for as long as the wave waits, then settling. */
		class FWaveRumble final : public FStageEffect
		{
		public:
			static constexpr int32 Waiting = 0x2C, Settling = 0x2D;

			FWaveRumble(FStageEffects& Manager, int32 Kind, uint16 Serial, const FRefinedShot& InWave)
				: FStageEffect(Manager, Kind, Serial), Wave(&InWave)
			{
			}

			void Forget(const FRefinedObject& Gone) override
			{
				FStageEffect::Forget(Gone);
				if (Wave == &Gone)
				{
					Wave = nullptr;
				}
			}

		protected:
			void ClassStep(uint16) override
			{
				if (Sequence.Steps()[1] == 0)
				{
					if (Wave == nullptr || Wave->Action() != ShotAction::Wait)
					{
						Sequence.SetStep(1, 1);
					}
					return;
				}
				if (Sequence.OnEntry(1, true) && EffectSprite.Animation != Settling)
				{
					SetRefinedSpritePose(EffectSprite, Settling, 0.0f, &Events);
				}
				if ((EffectSprite.Flags & Simulation::SpriteFlags::Marked) != 0)
				{
					End();
				}
			}

		private:
			const FRefinedShot* Wave;
		};

		namespace Parameter
		{
			constexpr std::size_t IdleFrames = 0x145C, PairedIdleFrames = 0x145D;
			constexpr std::size_t MoveSpeed = 0x145E, MoveGain = 0x145F, MoveSlowing = 0x1460, DashSpeed = 0x1461,
				DashGain = 0x1462, DashSlowing = 0x1463, DashFrom = 0x1464, FlyHeight = 0x1465;
			constexpr std::size_t FlightSpeed = 0x146A, FlightGain = 0x146B, FlightSlowing = 0x146C;
			constexpr std::size_t DiveFrames = 0x146D, BounceOutDistance = 0x146E;
			constexpr std::size_t CounterStart = 0x1466, CounterWarpDistance = 0x1467, CounterWarpWait = 0x1468,
				CounterWarpOffset = 0x1469;
			constexpr std::size_t TackleSpeed = 0x146F, TackleSlowing = 0x1470, TackleWindUpRate = 0x1471,
				TackleOver = 0x1472;
			constexpr std::size_t InsectChant = 0x1473, InsectWallChant = 0x1474;
			constexpr std::size_t SoulChant = 0x1475, SoulInterval = 0x1476, SoulFrames = 0x1477, SoulStagger = 0x1478,
				SoulDown = 0x1479, SoulHomingWait = 0x147A, SoulHomingTurn = 0x147B;
			constexpr std::size_t BurstChant = 0x147C, BurstWait = 0x147D, BurstFrames = 0x147E, BurstStagger = 0x147F,
				BurstDown = 0x1480;
			constexpr std::size_t CloudChant = 0x1481, CloudWait = 0x1482, CloudInterval = 0x1483, CloudFrames = 0x1484,
				CloudStagger = 0x1485, CloudDown = 0x1486;
			constexpr std::size_t SmallArmChant = 0x1487, SmallWaves = 0x1488, SmallWaveDelay = 0x1489,
				SmallWaveSpacing = 0x148A, SmallWaveStep = 0x148B;
			constexpr std::size_t LargeArmChant = 0x148C, LargeWaves = 0x148D, LargeWaveDelay = 0x148E,
				LargeWaveSpacing = 0x148F, LargeWaveStep = 0x1490;
			constexpr std::size_t AroundWait = 0x1491, AroundFanatics = 0x1492, AroundRadius = 0x1493;
			constexpr std::size_t LineStartWait = 0x1494, LineWarpWait = 0x1495, LineFanatics = 0x1496,
				LineDelay = 0x1497, LineSpacing = 0x1498, LineDepth = 0x1499, LineShare = 0x149A;
			constexpr std::size_t GeistMost = 0x149B, GeistOffset = 0x149C, GeistFirstWait = 0x149D,
				GeistWait = 0x149E;
			constexpr std::size_t RangeNearest = 0x149F, RangeShort = 0x14A0, RangeMiddle = 0x14A1, RangeLong = 0x14A2,
				LimitHeight = 0x14A4;
		}

		/** Its poses by the request each answers (10030, its rising, by its variant, below). */
		struct FPose
		{
			int32 Request, Animation;
		};
		constexpr FPose Poses[] = {
			{10000, 1}, {10001, 0x14}, {10004, 1}, {10009, 1}, {10014, 1}, {10021, 0x15}, {10029, 0x16}, {10031, 2},
			{10032, 4}, {10033, 5}, {10034, 6}, {10046, 8}, {10047, 9}, {10048, 0xC}, {10050, 0x12}, {10058, 0x1E},
			{10059, 0x1F}, {10060, 0x20}, {10061, 0x12}, {10062, 0x11}, {10063, 0},
		};

		/** Its attacks: its tackle's run, its land arms' casting body, its two slashes. */
		constexpr int32 TackleAttack = 0x719, ArmCastAttack = 0x718, SlashAroundAttack = 0x71B, SlashLineAttack = 0x71C;
		/** The player crouching (her action 16) ducks its tackle and its insects. */
		constexpr uint16 Crouching = 16;
		/** Its light about its kind-0x1D box, on a dark stage. */
		constexpr uint32 LightBox = 0x1D;
		/** The geists it calls up as a round's boss, coming in by their entry pose. */
		constexpr int32 GeistEntry = 1;
		/** Its gravity, every step: it sinks slowly. */
		const float Sinking = std::bit_cast<float>(0x3EB33333u);

		FCameraShakeWave ShakeWave(float Size, float Decay, int32 Frames)
		{
			return {0.0f, Size, Size, Decay, Frames};
		}
	}

	FWraith::FWraith(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FRefinedEnemy(BodyAnimations, InParameters, InRandom)
	{
		ObjectType = Type;
		Variant = InVariant;
		GeistWait = GeistInterval = static_cast<int32>(Parameters.Float(Parameter::GeistFirstWait));
		// The factory's set-up: its height within a spread of none.
		Height = Parameters.Float(Parameter::FlyHeight) + Combat::RandomBetween(Random, -0.0f, 0.0f);
	}

	int32 FWraith::MapAnimation(int32 Request)
	{
		// Its rising after a down: the third variant's own.
		if (Request == 10030)
		{
			return Variant == 2 ? 0x1D : 0x1B;
		}
		// Its turns while guarded take its plain turns.
		if (10042 <= Request && Request <= 10045)
		{
			return MapAnimation(Request - 11);
		}
		for (const FPose& Pose : Poses)
		{
			if (Pose.Request == Request)
			{
				return Pose.Animation;
			}
		}
		return -1;
	}

	std::array<float, 4> FWraith::Ranges() const
	{
		return {Parameters.Float(Parameter::RangeNearest), Parameters.Float(Parameter::RangeShort),
			Parameters.Float(Parameter::RangeMiddle), Parameters.Float(Parameter::RangeLong)};
	}

	float FWraith::RunFrom() const
	{
		return Parameters.Float(Parameter::DashFrom);
	}

	FMoveSpeeds FWraith::WalkSpeeds() const
	{
		return {Parameters.Float(Parameter::MoveSpeed), Parameters.Float(Parameter::MoveGain),
			Parameters.Float(Parameter::MoveSlowing)};
	}

	FMoveSpeeds FWraith::RunSpeeds() const
	{
		return {Parameters.Float(Parameter::DashSpeed), Parameters.Float(Parameter::DashGain),
			Parameters.Float(Parameter::DashSlowing)};
	}

	int32 FWraith::IdleChoiceFrames(uint16) const
	{
		// Longer while two or more wraiths are about.
		int32 Wraiths = 0;
		if (Objects != nullptr)
		{
			for (const FRefinedObject* Object : Objects->Objects())
			{
				Wraiths += Object->ObjectType == Type ? 1 : 0;
			}
		}
		return static_cast<int32>(Parameters.Float(Wraiths < 2 ? Parameter::IdleFrames : Parameter::PairedIdleFrames));
	}

	bool FWraith::MayChooseAfter(uint16 Number) const
	{
		// Also straight after it bounces out of the ground.
		return Number == WraithAction::BounceOut || FRefinedEnemy::MayChooseAfter(Number);
	}

	void FWraith::ClassBeforeStep()
	{
		Gravity = Sinking;
		ObjectFlags[0] |= Object::OwnMotion;
		ObjectFlags[1] |= 1u << 20;
		// On a dark stage its light stands at its kind-0x1D box while it carries one; elsewhere it stays as it was.
		if (!Settings().bDarkStage)
		{
			return;
		}
		const std::optional<std::array<float, 2>> Lamp = LocalBoxCorner(LightBox, 0);
		BodyLight.bOn = Lamp.has_value();
		if (Lamp)
		{
			BodyLight.Offset = {(*Lamp)[0] * FacingX, (*Lamp)[1]};
			BodyLight.Colour = {0, 0, 0xA0, 0x30};
			BodyLight.Radius = 400.0f;
		}
	}

	void FWraith::ClassAfterSequence()
	{
		CallGeists();
	}

	void FWraith::CallGeists()
	{
		if (EncounterRank != EBossRank::Round || HitPoints == 0 || Objects == nullptr)
		{
			return;
		}
		// The geists about, whatever their state; below its most, once its wait is out, as many as it lacks.
		FActorQuery Query;
		Query.Type = FGeist::Type;
		Query.Variant = 0;
		Query.Admits = FActorQuery::Dead | FActorQuery::Hidden | FActorQuery::Airborne | FActorQuery::Down
			| FActorQuery::OffView | FActorQuery::Status5 | FActorQuery::Attached | FActorQuery::Status3;
		std::vector<FRefinedObject*> Found;
		Objects->Query(Query, &Found);
		const int32 About = static_cast<int32>(Found.size());
		const float Most = Parameters.Float(Parameter::GeistMost);
		if (Most <= static_cast<float>(About))
		{
			return;
		}
		if (GeistWait != 0)
		{
			if (0 < GeistWait)
			{
				--GeistWait;
			}
			return;
		}
		// Each to one side of its target and facing it, the sides by turns from a drawn one.
		uint8 Turn = static_cast<uint8>(Random.Next());
		for (int32 Left = static_cast<int32>(Most) - About; 0 < Left; --Left, ++Turn)
		{
			std::array<float, 2> Place = Body.Motion.Position;
			float Facing = FacingX;
			if (Engaged != nullptr)
			{
				const bool bRight = (Turn & 1u) == 0;
				Place[0] = (bRight ? 1.0f : -1.0f) * Parameters.Float(Parameter::GeistOffset)
					+ Engaged->Body.Motion.Position[0];
				Facing = bRight ? -1.0f : 1.0f;
			}
			if (FRefinedEnemy* Geist = Objects->MakeActor(FGeist::Type, 0, *this, Place, Facing))
			{
				Geist->SetEntranceMode(GeistEntry);
			}
		}
		GeistWait = GeistInterval = static_cast<int32>(Parameters.Float(Parameter::GeistWait));
	}

	const FRefinedObject* FWraith::Partner() const
	{
		if (Objects == nullptr)
		{
			return nullptr;
		}
		FActorQuery Query;
		Query.Source = this;
		Query.Side = EQuerySide::Friendly;
		Query.Type = ObjectType;
		Query.Variant = Variant;
		Query.Admits = FActorQuery::Airborne | FActorQuery::Down | FActorQuery::OffView | FActorQuery::Status5
			| FActorQuery::Attached | FActorQuery::Status3;
		return Objects->Query(Query);
	}

	int32 FWraith::Choose(const FTargetMeasure& Of)
	{
		using namespace WraithAction;
		constexpr int32 Walk = ObjectAction::Walk, Guard = ObjectAction::Guard, Turn = ObjectAction::Turn;
		const auto Bounds = Ranges();
		const float Short = Bounds[1], Middle = Bounds[2], Long = Bounds[3];
		const float Limit = Parameters.Float(Parameter::LimitHeight);
		const float Gap = Of.Gap;
		// Its partner's slashes weigh its own down to nothing; while its gauge stands in for it, its partner busy with a
		// slash, a tackle or a cast leaves it nothing to choose (ahead).
		float Slashing = 1.0f;
		bool bPartnerBusy = false;
		if (const FRefinedObject* Other = Partner())
		{
			const uint16 Busy = Other->Action();
			Slashing = (Busy != SlashLine ? 1.0f : 0.0f) * (Busy != SlashAround ? 1.0f : 0.0f);
			const uint32 Offset = static_cast<uint32>(Busy) - TackleOver - 1u;
			bPartnerBusy = Objects->Gauges().StandingFor(*this) != nullptr && Offset < 9u && ((0x1CBu >> Offset) & 1u) != 0;
		}
		const int32 One = static_cast<int32>(Slashing * 65535.0f * 0.01f);
		const int32 Two = static_cast<int32>((Slashing + Slashing) * 65535.0f * 0.01f);
		const int32 Three = static_cast<int32>(Slashing * 3.0f * 65535.0f * 0.01f);
		const auto Total = [](int32 Sum) { return static_cast<uint32>(Sum) != 0 ? static_cast<uint32>(Sum) : 1u; };
		if (Of.bBehind)
		{
			if (Short <= Gap)
			{
				const int32 Choices[] = {Turn, Dive, SlashAround};
				const int32 Weights[] = {0x51E, 0x147A, One};
				return Combat::WeightedPick(Random, Choices, Weights, Total(One + 0x1998));
			}
			const int32 Choices[] = {Turn, Dive, SlashAround};
			const int32 Weights[] = {0xF5C, 0xA3D, Two};
			return Combat::WeightedPick(Random, Choices, Weights, Total(Two + 0x1999));
		}
		if (bPartnerBusy)
		{
			return -1;
		}
		const bool bLow = Of.Height <= Limit;
		if (Short <= Gap)
		{
			if (Middle <= Gap)
			{
				if (Long <= Gap)
				{
					const int32 Choices[] = {Walk, Dive, SlashLine, TackleOver, SoulBullets, PoisonCloud, Insects};
					const int32 Weights[] = {0xA3D, 0x7AE, Two, 0x51E, 0x28F, 0x28F, 0x28F};
					return Combat::WeightedPick(Random, Choices, Weights, Total(Two + 0x1EB6));
				}
				const int32 Choices[] = {Walk, Dive, SlashLine, TackleOver, SoulBullets, PoisonCloud, Insects, InsectWall};
				const int32 Weights[] = {0x28F, 0xA3D, Two, 0x51E, 0x28F, 0x28F, 0x28F, 0x28F};
				return Combat::WeightedPick(Random, Choices, Weights, Total(Two + 0x1C26));
			}
			if (bLow)
			{
				const int32 Choices[] = {Walk, Guard, Dive, SlashLine, LargeArm, SoulBullets, PoisonCloud, Insects,
					InsectWall};
				const int32 Weights[] = {0x28F, 0x28F, 0x28F, Two, 0x7AE, 0x28F, 0x28F, 0x28F, 0x28F};
				return Combat::WeightedPick(Random, Choices, Weights, Total(Two + 0x1997));
			}
			const int32 Choices[] = {Walk, Guard, Dive, SmallArm, SoulBullets, PhozonBurst, PoisonCloud, Insects,
				InsectWall};
			const int32 Weights[] = {0x7AE, 0x7AE, 0x7AE, 0x51E, 0x28F, 0x28F, 0x28F, 0x28F, 0x28F};
			return Combat::WeightedPick(Random, Choices, Weights, 0x28F3u);
		}
		if (bLow)
		{
			const int32 Choices[] = {Guard, SlashAround, SmallArm, LargeArm, SoulBullets, PhozonBurst, InsectWall};
			const int32 Weights[] = {0x51E, Three, 0x28F, 0x51E, 0x28F, 0x28F, 0x28F};
			return Combat::WeightedPick(Random, Choices, Weights, Total(Three + 0x1478));
		}
		const int32 Choices[] = {Walk, Guard, SlashAround, SmallArm, SoulBullets, PhozonBurst, InsectWall};
		const int32 Weights[] = {0x51E, 0xA3D, One, 0x51E, 0x28F, 0x28F, 0x28F};
		return Combat::WeightedPick(Random, Choices, Weights, Total(One + 0x1C26));
	}

	bool FWraith::ChooseAttacking()
	{
		if (Target == nullptr || !Target->CanBeTargeted())
		{
			return false;
		}
		const FTargetMeasure Measure = MeasureTarget(*Target);
		const int32 Chosen = Choose(Measure);
		const auto Bounds = Ranges();
		const float Short = Bounds[1], Middle = Bounds[2], Long = Bounds[3];
		switch (Chosen)
		{
		case -1:
			return false;
		case ObjectAction::Walk:
			// Out to its middle range from within its short one; to its short range from within its middle; else right up.
			return OrderWalk(Measure.Gap <= Short ? Middle : (Middle > Measure.Gap ? Short : 0.0f), *Target, false);
		case WraithAction::TackleOver:
			// Its point past its target: its gap and its middle range on from beyond its short range, else its long range.
			Point = Body.Motion.Position;
			Point[0] = Body.Motion.Position[0] + (Short <= Measure.Gap ? Measure.Gap + Middle : Long) * Measure.Side;
			break;
		default:
			break;
		}
		Request(static_cast<uint16>(Chosen));
		return true;
	}

	void FWraith::ClassAction(uint16 Number)
	{
		using namespace WraithAction;
		constexpr uint32 Level = 1;
		bool bDone = false;
		switch (Number)
		{
		case Dive:
			if (Sequence.OnEntry(0, true) && Objects != nullptr)
			{
				Objects->Camera().Sequence.Shake.Queue(ECameraShakeAxis::Vertical, ShakeWave(6.0f, 0.8f, 20));
			}
			// Down into the ground by its standing or its floating pose.
			if (Burrow(Level, Grounded() ? 0xE : 0xF, static_cast<int32>(Parameters.Float(Parameter::DiveFrames))))
			{
				Request(BounceOut);
			}
			return;
		case BounceOut:
			BounceOutAction();
			return;
		case TackleOver:
			bDone = Tackle(Level, {Parameters.Float(Parameter::TackleOver) * FacingX + Point[0], Point[1]}, false);
			break;
		case Insects:
			bDone = CastSequence(0, 0x62, -1, static_cast<int32>(Parameters.Float(Parameter::InsectChant)), -1, 99, 100);
			break;
		case InsectWall:
			bDone = CastSequence(1, 0x62, -1, static_cast<int32>(Parameters.Float(Parameter::InsectWallChant)), -1, 99,
				100);
			break;
		case SoulBullets:
			StaggerRate = Parameters.Float(Parameter::SoulStagger);
			DownRate = Parameters.Float(Parameter::SoulDown);
			bDone = CastSequence(2, 0x79, 0x7A, static_cast<int32>(Parameters.Float(Parameter::SoulChant)), -1, 0x7A,
				0x7B);
			break;
		case PhozonBurst:
			StaggerRate = Parameters.Float(Parameter::BurstStagger);
			DownRate = Parameters.Float(Parameter::BurstDown);
			bDone = CastSequence(3, 0x79, 0x7A, static_cast<int32>(Parameters.Float(Parameter::BurstChant)), -1, 0x7A,
				0x7B);
			break;
		case PoisonCloud:
			StaggerRate = Parameters.Float(Parameter::CloudStagger);
			DownRate = Parameters.Float(Parameter::CloudDown);
			bDone = CastSequence(4, 0x79, 0x7A, static_cast<int32>(Parameters.Float(Parameter::CloudChant)), -1, 0x7A,
				0x7B, {-1, 0x19F, 3});
			break;
		case SmallArm:
			AttackId = ArmCastAttack;
			bDone = CastSequence(5, 0x25, -1, static_cast<int32>(Parameters.Float(Parameter::SmallArmChant)), -1, 0x26,
				0x27);
			break;
		case LargeArm:
			AttackId = ArmCastAttack;
			bDone = CastSequence(6, 0x25, -1, static_cast<int32>(Parameters.Float(Parameter::LargeArmChant)), -1, 0x26,
				0x27);
			break;
		case SlashAround:
			AttackId = SlashAroundAttack;
			bDone = SlashAroundSteps(Level);
			break;
		case SlashLine:
			AttackId = SlashLineAttack;
			bDone = SlashLineSteps(Level);
			break;
		default:
			return;
		}
		if (bDone)
		{
			EndAction(0);
		}
	}

	void FWraith::BounceOutAction()
	{
		if (Sequence.OnEntry(0, true))
		{
			// Beside a live target, on a drawn side, at its short range or its own distance (another draw); without one,
			// where it went down.
			std::array<float, 2> There = Body.Motion.Position;
			if (Engaged != nullptr && Engaged->CanBeTargeted())
			{
				const float Side = Random.Next() % 100u < 50u ? -1.0f : 1.0f;
				const auto& Theirs = Engaged->Body.Motion.Position;
				const float Distance = Random.Next() % 100u < 50u ? Ranges()[1]
					: Parameters.Float(Parameter::BounceOutDistance);
				There = {NearerX(Body.Motion.Position[0], Theirs[0] - Distance * Side), Theirs[1]};
				FacingX = Side;
			}
			Body.Motion.Position = There;
			if (Objects != nullptr)
			{
				Objects->Camera().Sequence.Shake.Queue(ECameraShakeAxis::Vertical, ShakeWave(8.0f, 0.8f, 30));
			}
		}
		if (Emerge(1, 0xD, -1, 0, true))
		{
			EndAction(0);
		}
	}

	bool FWraith::Tackle(uint32 Level, std::array<float, 2> To, bool bWindUp)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// Its wind-up played first, or straight off.
			if (Sequence.OnEntry(Level, true))
			{
				if (!bWindUp)
				{
					Sequence.SetStep(Level, 1);
					return false;
				}
				SetAnimation(0x35);
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
		{
			ObjectFlags[0] |= 1u << 20;
			ObjectFlags[1] |= Object1::RefusesStagger | Object1::RefusesDown;
			// The player crouching ducks it.
			const FRefinedObject* Player = Objects != nullptr ? Objects->Player() : nullptr;
			const int32 Attack = Player != nullptr && Player->Action() == Crouching ? -1 : TackleAttack;
			return Charge(Parameters.Float(Parameter::TackleSpeed), 0.0f, 0.0f, Parameters.Float(Parameter::TackleSlowing),
				Parameters.Float(Parameter::TackleWindUpRate), Level + 1, bWindUp ? -1 : 0x76, bWindUp ? 0x36 : 0x77, 0x37,
				To, -1, Attack, -1, false, false);
		}
		default:
			return false;
		}
	}

	bool FWraith::SlashAroundSteps(uint32 Level)
	{
		ObjectFlags[1] |= Object1::Weightless;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x32);
			}
			if (!BoxCorner(5, 0))
			{
				return false;
			}
			// A ring of fanatics ahead of it (two more while its gauge no longer stands in for it), but for the third
			// variant.
			if (Variant != 2)
			{
				const bool bStanding = Objects != nullptr && Objects->Gauges().StandingFor(*this) != nullptr;
				const std::array<float, 2> Centre{Body.Motion.Position[0] + FacingX * 130.0f, Body.Motion.Position[1]};
				FanaticRing(Centre, static_cast<int32>(Parameters.Float(Parameter::AroundFanatics)) + (bStanding ? 0 : 2));
			}
			Sequence.SetStep(Level, 1);
			return false;
		case 1:
			if (BodySprite.MainTrackTurnedBack())
			{
				Sequence.SetStep(Level, 1 + 1);
			}
			return false;
		case 2:
		{
			if (Sequence.Ages()[Level] < static_cast<uint32>(static_cast<int64>(Parameters.Float(Parameter::AroundWait))))
			{
				return false;
			}
			// Its slash; or, once its gauge has broken and with a target ahead beyond its long range, a chance of a
			// tackle at it instead.
			uint16 Next = 3;
			if (0 < GaugeBreaks && Engaged != nullptr && Engaged->CanBeTargeted()
				&& LiesAhead(Engaged->Body.Motion.Position[0]))
			{
				const float Across = DistanceAcrossTo(Engaged->Body.Motion.Position[0]);
				const bool bStanding = Objects != nullptr && Objects->Gauges().StandingFor(*this) != nullptr;
				uint32 Chance = bStanding ? 30u : 60u;
				if (Across < Ranges()[3])
				{
					Chance = 0;
				}
				Next = static_cast<uint16>((Random.Next() % 100u < Chance ? 1 : 0) + 3);
			}
			Sequence.SetStep(Level, Next);
			return false;
		}
		case 3:
			if (Sequence.OnEntry(Level, true) && Objects != nullptr)
			{
				Objects->Camera().Sequence.Shake.Queue(ECameraShakeAxis::Vertical, ShakeWave(6.0f, 0.8f, 30));
			}
			return AttackSequence(1.0f, 0.0f, 0.5f, Level + 1, -1, 0x33, 0x34, -1, -1, false);
		case 4:
			if (Sequence.OnEntry(Level, true))
			{
				Point = {Body.Motion.Position[0] + Ranges()[3] * FacingX, Body.Motion.Position[1]};
			}
			return Tackle(Level + 1, Point, true);
		default:
			return false;
		}
	}

	bool FWraith::SlashLineSteps(uint32 Level)
	{
		ObjectFlags[1] |= Object1::Weightless;
		const uint32 Age = Sequence.Ages()[Level];
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x48);
				VelocityX = 0.0f;
			}
			if (Age == 30)
			{
				if (Variant == 2)
				{
					// The third variant warps its middle range ahead.
					WarpPlace = {Ranges()[2] * FacingX + Body.Motion.Position[0], Body.Motion.Position[1]};
					WarpFacing = FacingX;
				}
				else
				{
					// A line of fanatics running back toward it from its target (its own way ahead without one), and
					// its warp to the line's near end.
					const bool bStanding = Objects != nullptr && Objects->Gauges().StandingFor(*this) != nullptr;
					const int32 Count = static_cast<int32>(Parameters.Float(Parameter::LineFanatics)) + (bStanding ? 0 : 2);
					const float Spacing = Parameters.Float(Parameter::LineSpacing);
					float Way = FacingX;
					std::array<float, 2> At{Body.Motion.Position[0] + FacingX * 150.0f, Body.Motion.Position[1]};
					if (Engaged != nullptr && Engaged->CanBeTargeted())
					{
						Way = SideOf(Body.Motion.Position[0], Engaged->Body.Motion.Position[0]);
						At = {Engaged->Body.Motion.Position[0], Engaged->Body.Ground.Contact.Position[1]};
						At[0] = At[0] - Parameters.Float(Parameter::LineShare) * static_cast<float>(Count) * Spacing * Way;
					}
					std::array<float, 2> Start{At[0], 0.0f};
					const float Floor = FloorHeightAt(At);
					if (100000.0f <= Floor)
					{
						Start = {Body.Motion.Position[0], Body.Ground.Contact.Position[1]};
					}
					else
					{
						Start[1] = Floor;
					}
					WarpPlace = {Start[0] - Way * ScaledWidth(), Start[1]};
					WarpFacing = Way;
					FanaticLine(Way, Start, Count);
				}
			}
			if (Age < static_cast<uint32>(static_cast<int64>(Parameters.Float(Parameter::LineStartWait))) || Age < 38)
			{
				return false;
			}
			Sequence.SetStep(Level, 1);
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x49);
				VelocityX = FacingX * 3.0f;
			}
			if (Age < static_cast<uint32>(static_cast<int64>(Parameters.Float(Parameter::LineWarpWait))) || !AnimationEnded())
			{
				return false;
			}
			Body.Motion.Position = WarpPlace;
			FacingX = WarpFacing;
			Sequence.SetStep(Level, 2);
			return false;
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				if (Objects != nullptr)
				{
					Objects->Camera().Sequence.Shake.Queue(ECameraShakeAxis::Vertical, ShakeWave(6.0f, 0.8f, 30));
				}
				Body.Motion.Position[1] = FloorHeightAt(Body.Motion.Position);
				SettleOnFloor();
			}
			return AttackSequence(1.0f, 3.0f, 0.0f, Level + 1, -1, 0x4A, 0x4B, -1, -1, false);
		default:
			return false;
		}
	}

	void FWraith::FanaticRing(std::array<float, 2> Centre, int32 Count)
	{
		const float Radius = Parameters.Float(Parameter::AroundRadius);
		const auto Quarter = GameQuarterSine();
		const float Start = FacingX < 0.0f ? -180.0f : 0.0f;
		for (int32 Index = 0; Index < Count; ++Index)
		{
			// About the ring from ahead of it: across by the sine, its depth a tenth of the cosine. Those to either side
			// stand tall, those ahead low and those behind level.
			const float Radians = (static_cast<float>(Index) * FacingX * (360.0f / static_cast<float>(Count)) + Start)
				* 0.017453292f;
			const uint16 Angle = Simulation::TableAngle(Radians);
			const float Across = Simulation::TableSine(Quarter, Angle) * Radius;
			const float Depth = Simulation::TableSine(Quarter, static_cast<uint16>(Angle + 0x4000)) * Radius * 0.1f;
			const float X = Across + Centre[0];
			int32 Kind = WraithShot::FanaticHigh;
			if (std::fabs(Across) <= Radius * 0.8f)
			{
				Kind = 0.0f < Depth ? WraithShot::FanaticLevel : WraithShot::FanaticLow;
			}
			const float Floor = FloorHeightAt({X, Centre[1] + 0.0f});
			if (100000.0f <= Floor)
			{
				continue;
			}
			// Each turned toward the ring's middle.
			const float Way = X < Centre[0] ? 1.0f : -1.0f;
			if (FRefinedShot* Fanatic = LaunchShot(Kind, {X, Floor}, {Way, 0.0f}))
			{
				Fanatic->SetDepth(Depth);
			}
		}
	}

	void FWraith::FanaticLine(float Way, std::array<float, 2> Start, int32 Count)
	{
		const auto Delay = static_cast<int32>(Parameters.Float(Parameter::LineDelay));
		const float Spacing = Parameters.Float(Parameter::LineSpacing);
		const float Depth = Parameters.Float(Parameter::LineDepth);
		int32 Wait = 0;
		for (int32 Index = 0; Index < Count; ++Index)
		{
			// A far one a little beyond each near one, both facing back along the line; it ends where a floor does.
			const float Near = static_cast<float>(Index) * Way * Spacing + Start[0];
			const float Far = Near + Way * 60.0f;
			const float FarFloor = FloorHeightAt({Far, Start[1]});
			if (100000.0f <= FarFloor)
			{
				return;
			}
			FRefinedShot* Behind = LaunchShot(WraithShot::FanaticFar, {Far, FarFloor}, {-Way, 0.0f}, Wait);
			if (Behind == nullptr)
			{
				return;
			}
			Behind->SetDepth(-Depth);
			const float NearFloor = FloorHeightAt({Near, Start[1]});
			if (100000.0f <= NearFloor)
			{
				return;
			}
			FRefinedShot* Before = LaunchShot(WraithShot::FanaticNear, {Near, NearFloor}, {-Way, 0.0f}, Wait);
			if (Before == nullptr)
			{
				return;
			}
			Wait += Delay;
			Before->SetDepth(Depth);
		}
	}

	bool FWraith::CastSpell(uint32 Level, int32 Spell)
	{
		switch (Spell)
		{
		case 0:
			return InsectSpell(WraithShot::Insect);
		case 1:
			return InsectSpell(WraithShot::InsectWall);
		case 2:
			return SoulBulletSpell(Level);
		case 3:
			return PhozonBurstSpell(Level);
		case 4:
			return PoisonCloudSpell(Level);
		case 5:
			return ArmSpell(WraithShot::SmallArm, WraithShot::SmallArmWave, Parameter::SmallWaves,
				Parameter::SmallWaveDelay, Parameter::SmallWaveSpacing, Parameter::SmallWaveStep);
		case 6:
			return ArmSpell(WraithShot::LargeArm, WraithShot::LargeArmWave, Parameter::LargeWaves,
				Parameter::LargeWaveDelay, Parameter::LargeWaveSpacing, Parameter::LargeWaveStep);
		default:
			return true;
		}
	}

	bool FWraith::InsectSpell(int32 Kind)
	{
		// Loosed from its kind-3 box as its pose first carries one, until its cast is played.
		if (AnimationEnded())
		{
			return true;
		}
		if (ShotPointPosed())
		{
			if (const std::optional<std::array<float, 2>> Hand = BoxCorner(3, 0))
			{
				LaunchShot(Kind, *Hand, {FacingX, 0.0f});
			}
		}
		return false;
	}

	bool FWraith::SoulBulletSpell(uint32 Level)
	{
		// A bullet every few frames from its kind-3 box, set off a drawn way, until its frames are out.
		const uint32 Age = Sequence.Ages()[Level];
		if (static_cast<uint32>(static_cast<int64>(Parameters.Float(Parameter::SoulFrames))) < Age)
		{
			return true;
		}
		if (Age % static_cast<uint32>(static_cast<int32>(Parameters.Float(Parameter::SoulInterval))) != 0)
		{
			return false;
		}
		if (const std::optional<std::array<float, 2>> Hand = BoxCorner(3, 0))
		{
			const float X = Combat::RandomBetween(Random, -1.0f, 1.0f);
			const float Y = Combat::RandomBetween(Random, -1.0f, 1.0f);
			LaunchShot(WraithShot::SoulBullet, *Hand, {X, Y});
		}
		return false;
	}

	bool FWraith::PhozonBurstSpell(uint32 Level)
	{
		const uint32 Age = Sequence.Ages()[Level];
		switch (Sequence.Steps()[Level])
		{
		case 0:
		{
			// Its gathering, a glow at its kind-3 box three times over its wait; then the burst.
			const auto Wait = static_cast<uint32>(Parameters.Float(Parameter::BurstWait));
			if (4u < Wait + 2u && static_cast<int32>(Age) % (static_cast<int32>(Wait) / 3) == 0 && Objects != nullptr)
			{
				if (const std::optional<std::array<float, 2>> Hand = BoxCorner(3, 0))
				{
					FStageEffect& Glow = Objects->Effects().MakeCommon(StageEffectKind::Plain, 0x19E, *Hand);
					Glow.Layer = 4;
				}
			}
			if (Wait < Age)
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		}
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				if (const std::optional<std::array<float, 2>> Hand = BoxCorner(3, 0))
				{
					LaunchShot(WraithShot::PhozonBurst, *Hand, {FacingX, 0.0f});
				}
			}
			return static_cast<uint32>(static_cast<int64>(Parameters.Float(Parameter::BurstFrames))) < Age;
		default:
			return false;
		}
	}

	bool FWraith::PoisonCloudSpell(uint32 Level)
	{
		const uint32 Age = Sequence.Ages()[Level];
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (static_cast<uint32>(static_cast<int64>(Parameters.Float(Parameter::CloudWait))) < Age)
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			// A cloud every few frames from its kind-3 box, ahead and drifting a drawn way down, until its frames are out.
			if (Age % static_cast<uint32>(static_cast<int32>(Parameters.Float(Parameter::CloudInterval))) == 0)
			{
				if (const std::optional<std::array<float, 2>> Hand = BoxCorner(3, 0))
				{
					const float Down = Combat::RandomBetween(Random, 0.0f, 0.5f);
					LaunchShot(WraithShot::PoisonCloud, *Hand, {FacingX, Down});
				}
			}
			return static_cast<uint32>(static_cast<int64>(Parameters.Float(Parameter::CloudFrames))) < Age;
		default:
			return false;
		}
	}

	bool FWraith::ArmSpell(int32 Arm, int32 Wave, std::size_t Count, std::size_t Delay, std::size_t Spacing,
		std::size_t Step)
	{
		// As its pose first carries its kind-3 box: an arm out of the ground there and a row of waves along the floor
		// ahead, each smaller than the last.
		if (ShotPointPosed())
		{
			if (const std::optional<std::array<float, 2>> Hand = BoxCorner(3, 0))
			{
				LaunchShot(Arm, *Hand, {FacingX, 0.0f});
				LaunchGroundRow(Wave, *Hand, Parameters.Float(Spacing) * FacingX, Parameters.Float(Step), 0.5f, -0.05f,
					static_cast<int32>(Parameters.Float(Count)), 0, static_cast<int32>(Parameters.Float(Delay)), 1);
			}
		}
		return AnimationEnded();
	}

	bool FWraith::DownPhases(uint32 Level)
	{
		// It does not fall: held out of play, it shows its knocked pose, then flies to one side of its target and turns.
		ObjectFlags[0] |= Object::Floating | Object::NoPush | Object::Sixteen;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				if (HitPoints == 0)
				{
					Request(ObjectAction::Death);
					return false;
				}
				if (HasEffect(EffectKind::Stun))
				{
					Request(ObjectAction::Stunned);
					return false;
				}
				ChangeAnimation(10021);
				SetVelocity({0.0f, 0.0f});
			}
			if (BodySprite.MainTrackTurnedBack())
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				// Its long range to a drawn side of its target, on the floor there (without one, where it is).
				Point = Body.Motion.Position;
				if (Engaged != nullptr && Engaged->CanBeTargeted())
				{
					Point = Engaged->Body.Motion.Position;
					const float Side = Random.Next() % 100u < 50u ? -1.0f : 1.0f;
					Point[0] = Ranges()[3] * Side + Point[0];
					const float Floor = FloorHeightAt(Point);
					if (100000.0f <= Floor)
					{
						Point = Body.Motion.Position;
					}
					else
					{
						Point[1] = Floor;
					}
				}
			}
			return FlyToPoint(Level + 1, Point);
		default:
			return false;
		}
	}

	bool FWraith::FlyToPoint(uint32 Level, std::array<float, 2> To)
	{
		ObjectFlags[0] |= Object::Floating;
		const auto Placed = [this]
		{
			if (const std::optional<std::array<float, 2>> Corner = BoxCorner(5, 0))
			{
				Body.Motion.Position = *Corner;
			}
		};
		bool bSlowing = true;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// Off from its kind-5 box toward the point, until there or stopped by a wall.
			if (Sequence.OnEntry(Level, true))
			{
				Placed();
				ChangeAnimation(0x17);
			}
			if (WithinReach(To) || (Body.Motion.ContactFlags & (Contact::WallLeft | Contact::WallRight)) != 0)
			{
				Sequence.SetStep(Level, 1);
			}
			bSlowing = false;
			break;
		case 1:
		{
			// Slowed to a stop: then turned toward a live target it does not face, else straight on.
			const float Speed = std::sqrt(VelocityX * VelocityX + Body.Ground.VerticalVelocity * Body.Ground.VerticalVelocity);
			if (Speed < Parameters.Float(Parameter::MoveSlowing))
			{
				uint16 Next = 3;
				if (Engaged != nullptr && Engaged->CanBeTargeted())
				{
					Next = NotFacing(Engaged) ? 2 : 3;
				}
				Sequence.SetStep(Level, Next);
			}
			break;
		}
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				FacingX = -FacingX;
			}
			if (1u < Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 3);
			}
			break;
		case 3:
			// Back from its kind-5 box into its body.
			if (Sequence.OnEntry(Level, true))
			{
				Placed();
				SetAnimation(0x16);
			}
			if (AnimationEnded())
			{
				return true;
			}
			break;
		default:
			break;
		}
		SteerToward(To, {Parameters.Float(Parameter::FlightSpeed), Parameters.Float(Parameter::FlightGain),
			Parameters.Float(Parameter::FlightSlowing)}, true, bSlowing);
		return false;
	}

	bool FWraith::DeathSequence(uint32 Level)
	{
		// The pair's and the third variant's death is the object's.
		if (static_cast<uint32>(Variant - 1) < 2u)
		{
			return FRefinedEnemy::DeathSequence(Level);
		}
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x19);
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			// It sinks at a steady speed to the floor.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x1A);
				SetVelocity({0.0f, 3.0f});
			}
			Gravity = 0.0f;
			ObjectFlags[0] &= ~Object::Floating;
			if (BodySprite.MainTrackTurnedBack() && Grounded())
			{
				Sequence.SetStep(Level, 2);
			}
			return false;
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x1B);
			}
			return AnimationEnded();
		default:
			return false;
		}
	}

	void FWraith::DressShot(int32 Kind, FShotLook& Look)
	{
		// Its own sprite's look at its poses: appearing, flying, its strike and going.
		const auto Own = [this, &Look](int32 Appearing, int32 Flying, int32 Striking, int32 Going)
		{
			Look = FShotLook{};
			Look.Animations = &Animations;
			Look.Poses[1] = Appearing;
			Look.Poses[3] = Flying;
			Look.Poses[4] = Striking;
			Look.Poses[8] = Going;
		};
		const auto Shaking = [this](float Size, float Decay)
		{
			if (Objects != nullptr)
			{
				Objects->Camera().Sequence.Shake.Queue(ECameraShakeAxis::Vertical, ShakeWave(Size, Decay, 30));
			}
		};
		switch (Kind)
		{
		case WraithShot::SmallArm:
			Own(-1, 0x28, -1, -1);
			Look.Scale = std::array<float, 2>{0.7f, 0.7f};
			return;
		case WraithShot::SmallArmWave:
			// Each wave shakes the view as it rises.
			Own(-1, 0x2A, -1, -1);
			Shaking(3.0f, 0.8f);
			return;
		case WraithShot::LargeArm:
			Own(-1, 0x2B, -1, -1);
			Look.Scale = std::array<float, 2>{1.5f, 1.5f};
			return;
		case WraithShot::LargeArmWave:
			Own(-1, 0x2A, -1, -1);
			Shaking(6.0f, 0.8f);
			return;
		case WraithShot::Insect:
			Own(0x65, 0x66, -1, -1);
			return;
		case WraithShot::InsectWall:
			Own(0x6C, 0x6D, 0x70, 0x70);
			return;
		case WraithShot::FanaticLow:
			Own(0x3A, 0x3B, 0x3C, 0x3D);
			return;
		case WraithShot::FanaticHigh:
			Own(0x3E, 0x3F, 0x40, 0x41);
			return;
		case WraithShot::FanaticLevel:
			Own(0x42, 0x43, 0x44, 0x45);
			return;
		case WraithShot::FanaticFar:
		case WraithShot::FanaticNear:
		{
			// Each rises in one of four ways (a draw).
			constexpr int32 Far[] = {0x50, 0x54, 0x55, 0x56}, Near[] = {0x57, 0x5B, 0x5C, 0x5D};
			const uint32 Drawn = Random.Next() & 3u;
			if (Kind == WraithShot::FanaticFar)
			{
				Own(Far[Drawn], 0x51, 0x52, 0x53);
			}
			else
			{
				Own(Near[Drawn], 0x58, 0x59, 0x5A);
			}
			return;
		}
		case WraithShot::SoulBullet:
		{
			// In the common effects, each of its looks one of a pair (five draws); it homes on its target.
			Look = FShotLook{};
			Look.Animations = Objects != nullptr ? Objects->EffectAnimations() : nullptr;
			Look.Poses[2] = static_cast<int32>(Random.Next() & 1u) | 0x78;
			Look.Poses[3] = static_cast<int32>(Random.Next() & 1u) | 0x7A;
			Look.Poses[4] = static_cast<int32>(Random.Next() & 1u) | 0x7C;
			Look.Poses[6] = static_cast<int32>(Random.Next() & 1u) | 0x7C;
			Look.Poses[7] = static_cast<int32>(Random.Next() & 1u) | 0x7C;
			Look.Homing.Target = Engaged;
			Look.Homing.Wait = static_cast<int32>(Parameters.Float(Parameter::SoulHomingWait));
			Look.Homing.Turn = Parameters.Float(Parameter::SoulHomingTurn);
			return;
		}
		case WraithShot::PhozonBurst:
			Look = FShotLook{};
			Look.Animations = Objects != nullptr ? Objects->EffectAnimations() : nullptr;
			Look.Poses[3] = 0x208;
			Shaking(9.0f, 0.9f);
			return;
		case WraithShot::PoisonCloud:
			Look = FShotLook{};
			Look.Animations = Objects != nullptr ? Objects->EffectAnimations() : nullptr;
			Look.Poses[2] = 0x74;
			Look.Poses[3] = 0x75;
			Look.Poses[4] = 0x76;
			Look.Poses[6] = 0x76;
			Look.Poses[7] = 0x76;
			Look.Gravity = std::bit_cast<float>(0x3E570A3Eu);
			return;
		default:
			return;
		}
	}

	void FWraith::ShotLoosed(FRefinedShot& Shot)
	{
		if (Objects != nullptr && (Shot.Kind() == WraithShot::SmallArmWave || Shot.Kind() == WraithShot::LargeArmWave))
		{
			// Numbered among the plain ones.
			FWaveRumble& Rumble = Objects->Effects().MakeOf<FWaveRumble>(StageEffectKind::Plain, Shot);
			Rumble.SetAnimation(Animations, FWaveRumble::Waiting);
			Rumble.Place = Shot.Body.Motion.Position;
		}
	}

	bool FWraith::CounterStep(uint32 Level)
	{
		const auto Waited = [this, Level](std::size_t Frames)
		{
			return static_cast<uint32>(Parameters.Float(Frames)) <= Sequence.Ages()[Level];
		};
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				const float Across = Engaged != nullptr ? DistanceAcross(*Engaged, false) : 0.0f;
				if (Parameters.Float(Parameter::CounterWarpDistance) < Across)
				{
					Sequence.SetStep(Level, 2);
					return false;
				}
				SetAnimation(8);
			}
			if (Waited(Parameter::CounterStart))
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			AttackId = CounterAttack();
			if (PlayToEnd(Level + 1, 9))
			{
				Request(WraithAction::BounceOut);
			}
			return false;
		case 2:
			ObjectFlags[0] |= Object::KeepsToFloor;
			if (PlayToEnd(Level + 1, 0xE))
			{
				Sequence.SetStep(Level, 3);
			}
			return false;
		case 3:
			ObjectFlags[0] |= Object::KeepsToFloor;
			if (Sequence.OnEntry(Level, true))
			{
				std::array<float, 2> There = Body.Motion.Position;
				if (Engaged != nullptr && Engaged->CanBeTargeted())
				{
					const float Side = Random.Next() % 100u < 50u ? -1.0f : 1.0f;
					const auto& Theirs = Engaged->Body.Motion.Position;
					There = {NearerX(Body.Motion.Position[0], Theirs[0] - Parameters.Float(Parameter::CounterWarpOffset) * Side),
						Theirs[1]};
					FacingX = Side;
				}
				Body.Motion.Position = There;
				ChangeAnimation(0xB);
			}
			if (Waited(Parameter::CounterWarpWait))
			{
				Sequence.SetStep(Level, 4);
			}
			return false;
		case 4:
			ObjectFlags[0] |= Object::KeepsToFloor;
			AttackId = CounterAttack();
			return Emerge(Level + 1, 0xC, -1, 0, true);
		default:
			return false;
		}
	}
}
