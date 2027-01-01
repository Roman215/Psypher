#include "Simulation/Enemies/ElfCaster.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Enemies/FloatingElfAnimations.h"
#include "Simulation/Math/TableSine.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Shots/RefinedShot.h"
#include "Text/GameTables.h"

#include <cmath>
#include <vector>

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		namespace Parameter
		{
			constexpr std::size_t IdleFrames = 0xC51;
			/** Its walk and run: speed, acceleration and deceleration each; the distance from which it runs. */
			constexpr std::size_t WalkSpeed = 0xC52, RunSpeed = 0xC55, RunFrom = 0xC58;
			/** The height it floats at above the floor, and the spread either way it is given. */
			constexpr std::size_t FloatHeight = 0xC59, FloatSpread = 0xC5A;
			/** The firebolts: the chant's frames, the spell's, how many. */
			constexpr std::size_t FireboltChant = 0xC5B, FireboltFrames = 0xC5C, FireboltCount = 0xC5D;
			/** The ice elements, the spark, the whirlwind, the healing: the chant's frames and the spell's. */
			constexpr std::size_t IceChant = 0xC5E, IceFrames = 0xC5F, SparkChant = 0xC60, SparkFrames = 0xC61;
			constexpr std::size_t WhirlwindChant = 0xC64, WhirlwindFrames = 0xC65, HealChant = 0xC68;
			constexpr std::size_t HealFrames = 0xC69, HealCount = 0xC6A;
			/** The rate its blow's animations play at. */
			constexpr std::size_t BlowRate = 0xC6C;
			/** Its nearest, short, middle and long ranges, and the height it counts as out of reach. */
			constexpr std::size_t RangeNearest = 0xC6D, RangeShort = 0xC6E, RangeMiddle = 0xC6F, RangeLong = 0xC70;
			constexpr std::size_t LimitHeight = 0xC72;
		}

		/** The blow's attack. */
		constexpr int32 BlowAttack = 0x1A1;
		/** The blow's two swings: their wind-up, active and recovery poses. */
		constexpr int32 HighBlow[] = {0x2B, 0x2C, 0x2D}, LowBlow[] = {0x2F, 0x30, 0x31};

		/** Each spell's part groups left undrawn, and whether it takes the second set of poses (else the first). */
		constexpr uint16 SpellHidden[] = {0xFFFE, 0xFFF9, 0xFFFA, 0xFFFD, 0xFFFB};
		constexpr bool SpellSecondPoses[] = {false, true, false, true, true};
		/** Each spell's glow as it is chanted. */
		constexpr int32 SpellGlow[] = {0xCE, 0xCF, 0xD1, 0xD3, 0xD0};
		/** The two sets of the cast's poses: the chant, the cast, the recovery. */
		constexpr int32 FirstPoses[] = {30, 31, 32}, SecondPoses[] = {33, 34, 35};

		/** The angle between two of the ice elements as they are sent off, the first's, and their speed. */
		constexpr float ElementSpread = 60.0f, FirstElement = 90.0f, ElementSpeed = 10.0f;
		constexpr int32 ElementCount = 6;
		/** How far ahead of it the whirlwind rises. */
		constexpr float WhirlwindAhead = 100.0f;

		/** The parameter of a spell's chant frames. */
		std::size_t ChantParameter(ECasterSpell Spell)
		{
			switch (Spell)
			{
			case ECasterSpell::Firebolt:
				return Parameter::FireboltChant;
			case ECasterSpell::IceElements:
				return Parameter::IceChant;
			case ECasterSpell::Spark:
				return Parameter::SparkChant;
			case ECasterSpell::Whirlwind:
				return Parameter::WhirlwindChant;
			case ECasterSpell::Healing:
			default:
				return Parameter::HealChant;
			}
		}
	}

	FElfCaster::FElfCaster(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FRefinedEnemy(BodyAnimations, InParameters, InRandom)
	{
		ObjectType = Type;
		Variant = InVariant;
		// The factory's set-up: its height within its spread.
		const float Spread = Parameters.Float(Parameter::FloatSpread);
		Height = Parameters.Float(Parameter::FloatHeight) + Combat::RandomBetween(Random, -Spread, Spread);
	}

	int32 FElfCaster::MapAnimation(int32 Request)
	{
		return FloatingElfAnimation(Request);
	}

	int32 FElfCaster::ChoosePart(int32 StageLevel) const
	{
		return StageLevel < 3 ? 1 : (StageLevel < 5 ? 2 : 0);
	}

	int32 FElfCaster::IdleChoiceFrames(uint16 /*Ended*/) const
	{
		return Parameters.Int(Parameter::IdleFrames);
	}

	std::array<float, 4> FElfCaster::Ranges() const
	{
		return {Parameters.Float(Parameter::RangeNearest), Parameters.Float(Parameter::RangeShort),
			Parameters.Float(Parameter::RangeMiddle), Parameters.Float(Parameter::RangeLong)};
	}

	float FElfCaster::RunFrom() const
	{
		return Parameters.Float(Parameter::RunFrom);
	}

	FMoveSpeeds FElfCaster::WalkSpeeds() const
	{
		return {Parameters.Float(Parameter::WalkSpeed), Parameters.Float(Parameter::WalkSpeed + 1),
			Parameters.Float(Parameter::WalkSpeed + 2)};
	}

	FMoveSpeeds FElfCaster::RunSpeeds() const
	{
		return {Parameters.Float(Parameter::RunSpeed), Parameters.Float(Parameter::RunSpeed + 1),
			Parameters.Float(Parameter::RunSpeed + 2)};
	}

	const std::array<float, 4>* FElfCaster::Zone(int32 Index) const
	{
		return Index == 0 ? &CasterZone() : nullptr;
	}

	void FElfCaster::Request(uint16 Next)
	{
		// The director counts the casters casting: one more as one begins, one fewer as one leaves its cast.
		if (Objects != nullptr)
		{
			int32& Casting = Objects->Battle().Casting;
			Casting += Next == ElfCasterAction::Cast ? 1 : 0;
			Casting -= Action() == ElfCasterAction::Cast ? 1 : 0;
		}
		FRefinedEnemy::Request(Next);
	}

	int32 FElfCaster::Choose(const FTargetMeasure& Of)
	{
		const auto Bounds = Ranges();
		const float Short = Bounds[1], Long = Bounds[3];
		const float Limit = Parameters.Float(Parameter::LimitHeight);
		// Level with or above its target and ahead of it, a caster strayed from its height floats back to it first.
		if (0.0f < Of.Below && !Of.bBehind && 30.0f < std::fabs(HeightAboveFloor() - Height))
		{
			return EnemyAction::FloatToHeight;
		}
		int32 Chosen = 0;
		if (!Of.bBehind)
		{
			if (TargetInZone(Target, 0) && Random.Next() % 100u < 30u)
			{
				return ElfCasterAction::Blow;
			}
			if (Short <= Of.Gap)
			{
				if (Long <= Of.Gap || Limit <= Of.Height)
				{
					return ObjectAction::Walk;
				}
				constexpr int32 Choices[] = {ElfCasterAction::Cast, ObjectAction::Walk};
				constexpr int32 Weights[] = {0xCCCC, 0x3333};
				Chosen = Combat::WeightedPick(Random, Choices, Weights, 0xFFFF);
			}
			else if (Limit <= Of.Height)
			{
				constexpr int32 Choices[] = {ObjectAction::Dash, ObjectAction::Walk};
				constexpr int32 Weights[] = {0x9999, 0x6666};
				Chosen = Combat::WeightedPick(Random, Choices, Weights, 0xFFFF);
			}
			else
			{
				constexpr int32 Choices[] = {ElfCasterAction::Cast, ObjectAction::Dash, ObjectAction::Walk};
				constexpr int32 Weights[] = {0x7FFF, 0x6666, 0x1999};
				Chosen = Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
			}
		}
		else
		{
			if (Of.Gap < Short)
			{
				return ObjectAction::Turn;
			}
			constexpr int32 Choices[] = {ObjectAction::Turn, ObjectAction::Walk};
			constexpr int32 Weights[] = {0xB332, 0x4CCC};
			Chosen = Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
		}
		// While another caster casts, it idles, leaps back or walks instead.
		if (Chosen == ElfCasterAction::Cast && Objects != nullptr && 0 < Objects->Battle().Casting)
		{
			constexpr int32 Choices[] = {ObjectAction::Idle, ObjectAction::Dash, ObjectAction::Walk};
			constexpr int32 Weights[] = {0x4CCC, 0x4CCC, 0x4CCC};
			Chosen = Combat::WeightedPick(Random, Choices, Weights, 0xE664);
		}
		return Chosen;
	}

	ECasterSpell FElfCaster::ChooseSpell()
	{
		struct FEntry
		{
			ECasterSpell Spell;
			int32 Weight;
			bool bSpent;
		};
		std::vector<FEntry> Spells;
		// A spell already listed takes the further share; else it is added (while fewer than 31 are listed).
		const auto Add = [&Spells](ECasterSpell Spell, int32 Weight)
		{
			for (FEntry& Entry : Spells)
			{
				if (Entry.Spell == Spell)
				{
					Entry.Weight += Weight;
					return;
				}
			}
			if (Spells.size() <= 30)
			{
				Spells.push_back({Spell, Weight, false});
			}
		};
		switch (Variant)
		{
		case 1:
			Spells = {{ECasterSpell::Healing, 0xCCCC, false}, {ECasterSpell::Firebolt, 0x3333, false}};
			break;
		case 2:
			Spells = {{ECasterSpell::IceElements, 0xCCCC, false}, {ECasterSpell::Whirlwind, 0x3333, false}};
			break;
		case 3:
			if (Part != 1)
			{
				Spells = {{ECasterSpell::IceElements, 0xFFFF, false}};
			}
			break;
		default:
			if (Part != 1)
			{
				Spells = {{ECasterSpell::IceElements, 0x7FFF, false}, {ECasterSpell::Spark, 0x7FFF, false}};
				if (static_cast<uint32>(Part - 1) > 1u)
				{
					Add(ECasterSpell::Whirlwind, 0x4CCC);
				}
			}
			Add(ECasterSpell::Firebolt, 0xCCCC);
			break;
		}
		// With three of its elementals about, the ice's share goes to the others in proportion to theirs.
		if (Objects != nullptr && 3 <= Objects->Count(ElementalType, ElementalVariant) && !Spells.empty())
		{
			int32 IceWeight = 0, Others = 0;
			for (const FEntry& Entry : Spells)
			{
				if (Entry.Spell == ECasterSpell::IceElements)
				{
					IceWeight = Entry.Weight;
				}
				else if (!Entry.bSpent)
				{
					Others += Entry.Weight;
				}
			}
			if (IceWeight != 0)
			{
				for (FEntry& Entry : Spells)
				{
					if (Entry.Spell == ECasterSpell::IceElements)
					{
						Entry.Weight = 0;
						Entry.bSpent = true;
					}
					else if (!Entry.bSpent)
					{
						const float Share = static_cast<float>(Entry.Weight) / static_cast<float>(Others);
						Entry.Weight += static_cast<int32>(static_cast<float>(IceWeight) * Share);
					}
				}
			}
		}
		if (Spells.empty())
		{
			return ECasterSpell::Firebolt;
		}
		// One draw, its remainder walked through the weights; a remainder no greater than a weight stops there.
		uint32 Total = 0;
		for (const FEntry& Entry : Spells)
		{
			Total += static_cast<uint32>(Entry.Weight);
		}
		int32 Remainder = static_cast<int32>(Random.Next() % (Total != 0 ? Total : 1u));
		for (const FEntry& Entry : Spells)
		{
			Remainder -= Entry.Weight;
			if (Remainder <= 0)
			{
				return Entry.Spell;
			}
		}
		return ECasterSpell::Firebolt;
	}

	bool FElfCaster::ChooseAttacking()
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
			// Close, it backs away to its middle range; between its short and long ranges it closes to its short;
			// far, to its middle.
			return OrderWalk(Measure.Gap <= Short ? Middle : (Measure.Gap < Long ? Short : Middle), *Target, false);
		case ElfCasterAction::Cast:
			Spell = ChooseSpell();
			break;
		default:
			break;
		}
		Request(static_cast<uint16>(Chosen));
		return true;
	}

	void FElfCaster::ClassAction(uint16 Number)
	{
		bool bDone = false;
		switch (Number)
		{
		case ElfCasterAction::Cast:
			bDone = CastAction();
			break;
		case ElfCasterAction::Blow:
			AttackId = BlowAttack;
			bDone = BlowAction();
			break;
		default:
			return;
		}
		if (bDone)
		{
			EndAction(0);
		}
	}

	bool FElfCaster::CastAction()
	{
		const auto Index = static_cast<std::size_t>(Spell);
		Hidden = SpellHidden[Index];
		const int32* Poses = SpellSecondPoses[Index] ? SecondPoses : FirstPoses;
		return CastSequence(static_cast<int32>(Spell), Poses[0], -1, Parameters.Int(ChantParameter(Spell)), -1, Poses[1],
			Poses[2], {SpellGlow[Index]});
	}

	bool FElfCaster::BlowAction()
	{
		constexpr uint32 Level = 1;
		const auto Swing = [this](const int32 (&Poses)[3])
		{
			return AttackSequence(Parameters.Float(Parameter::BlowRate), 0.0f, 0.5f, Level + 1, Poses[0], Poses[1],
				Poses[2], -1, -1, false);
		};
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// Half the time high, half low.
			Sequence.SetStep(Level, 49u < Random.Next() % 100u ? 2 : 1);
			return false;
		case 1:
			return Swing(HighBlow);
		case 2:
			return Swing(LowBlow);
		default:
			return false;
		}
	}

	std::optional<std::array<float, 2>> FElfCaster::Hand() const
	{
		return BoxCorner(3, 0);
	}

	bool FElfCaster::CastSpell(uint32 Level, int32 Number)
	{
		switch (static_cast<ECasterSpell>(Number))
		{
		case ECasterSpell::Firebolt:
			return Firebolts(Level);
		case ECasterSpell::IceElements:
			return IceElements(Level);
		case ECasterSpell::Spark:
			return SparkSpell(Level);
		case ECasterSpell::Whirlwind:
			return WhirlwindSpell(Level);
		case ECasterSpell::Healing:
			return Healing(Level);
		default:
			return true;
		}
	}

	bool FElfCaster::Firebolts(uint32 Level)
	{
		if (static_cast<uint32>(Parameters.Int(Parameter::FireboltFrames)) < Sequence.Ages()[Level])
		{
			return true;
		}
		const std::optional<std::array<float, 2>> Start = ShotPointPosed() ? Hand() : std::nullopt;
		if (!Start)
		{
			return false;
		}
		// A fan downward ahead of it, each a further share of sixty degrees round toward the level.
		const int32 Count = Parameters.Int(Parameter::FireboltCount);
		const int32 Step = 60 / Count;
		const auto Quarter = GameQuarterSine();
		int32 Degrees = 0;
		for (int32 Index = 0; Index < Count; ++Index, Degrees += Step)
		{
			std::array<float, 2> Way{FacingX, 1.0f};
			Simulation::TurnPoint(Quarter, static_cast<float>(Degrees) * -0.017453292f * FacingX, Way[0], Way[1]);
			LaunchShot(ElfCasterShot::Firebolt, *Start, Way);
		}
		return false;
	}

	bool FElfCaster::IceElements(uint32 Level)
	{
		if (static_cast<uint32>(Parameters.Int(Parameter::IceFrames)) < Sequence.Ages()[Level])
		{
			return true;
		}
		if (!ShotPointPosed() || Objects == nullptr)
		{
			return false;
		}
		const std::optional<std::array<float, 2>> Start = Hand();
		if (!Start)
		{
			return false;
		}
		// A ring of elementals sent off from its hand, each a further sixty degrees round (one not made takes no
		// share of the ring).
		const auto Quarter = GameQuarterSine();
		float Degrees = FirstElement;
		for (int32 Index = 0; Index < ElementCount; ++Index)
		{
			FRefinedEnemy* Element = Objects->Summon(ElementalType, ElementalVariant, *this, *Start, FacingX);
			if (Element == nullptr)
			{
				continue;
			}
			std::array<float, 2> Speed{FacingX * ElementSpeed, 0.0f};
			Simulation::TurnPoint(Quarter, Degrees * 0.017453292f, Speed[0], Speed[1]);
			Element->SetVelocity(Speed);
			Degrees += ElementSpread;
		}
		return false;
	}

	bool FElfCaster::SparkSpell(uint32 Level)
	{
		if (static_cast<uint32>(Parameters.Int(Parameter::SparkFrames)) < Sequence.Ages()[Level])
		{
			return true;
		}
		const std::optional<std::array<float, 2>> Start = ShotPointPosed() ? Hand() : std::nullopt;
		if (Start)
		{
			LaunchShot(ElfCasterShot::Spark, *Start, {FacingX, 1.0f});
		}
		return false;
	}

	bool FElfCaster::WhirlwindSpell(uint32 Level)
	{
		if (static_cast<uint32>(Parameters.Int(Parameter::WhirlwindFrames)) < Sequence.Ages()[Level])
		{
			return true;
		}
		if (ShotPointPosed())
		{
			const auto& Place = Body.Motion.Position;
			LaunchShot(ElfCasterShot::Whirlwind, {Place[0] + FacingX * WhirlwindAhead, Place[1]}, {FacingX, 0.0f});
		}
		return false;
	}

	bool FElfCaster::Healing(uint32 Level)
	{
		if (static_cast<uint32>(Parameters.Int(Parameter::HealFrames)) < Sequence.Ages()[Level])
		{
			return true;
		}
		if (!ShotPointPosed() || Objects == nullptr)
		{
			return false;
		}
		const std::optional<std::array<float, 2>> Start = Hand();
		if (!Start)
		{
			return false;
		}
		// Its allies about (alive, in sight, not shots), the healthiest first, or the most hurt first with the fix.
		FActorQuery Query;
		Query.Source = this;
		Query.Side = EQuerySide::Friendly;
		Query.Admits = FActorQuery::Airborne | FActorQuery::Down | FActorQuery::OffView | FActorQuery::Status5
			| FActorQuery::Attached | FActorQuery::Status3;
		Query.Order = EQueryOrder::MostHurt;
		const FCombatSettings& Options = Settings();
		Query.bMostHurtFirst = Options.CasterHealing == ECasterHealing::MostHurtFirst
			|| (Options.CasterHealing == ECasterHealing::MostHurtFirstOnHard && EDifficulty::Hard <= Options.Difficulty);
		std::vector<FRefinedObject*> Allies;
		Objects->Query(Query, &Allies);
		if (Allies.empty())
		{
			return false;
		}
		// A fan of lights, shared out among them in turn.
		const int32 Count = Parameters.Int(Parameter::HealCount);
		const int32 Step = 60 / Count;
		const auto Quarter = GameQuarterSine();
		for (int32 Index = 0; Index < Count; ++Index)
		{
			std::array<float, 2> Way{FacingX, 1.0f};
			Simulation::TurnPoint(Quarter, static_cast<float>(Index * Step) * -0.017453292f * FacingX, Way[0], Way[1]);
			LightTarget = Allies[static_cast<std::size_t>(Index) % Allies.size()];
			LaunchShot(ElfCasterShot::HealingLight, *Start, Way);
		}
		LightTarget = nullptr;
		return false;
	}

	void FElfCaster::DressShot(int32 Kind, FShotLook& Look)
	{
		const auto Pick = [this](int32 Base) { return static_cast<int32>(Random.Next() & 1u) + Base; };
		switch (Kind)
		{
		case ElfCasterShot::Firebolt:
			Look.Poses[2] = Pick(0x42);
			Look.Poses[3] = Pick(0x44);
			Look.Poses[4] = Pick(0x46);
			Look.Poses[6] = Pick(0x46);
			Look.Poses[7] = Pick(0x46);
			break;
		case ElfCasterShot::Spark:
			Look.Poses[2] = Pick(0x49);
			Look.Poses[3] = Pick(0x4B);
			Look.Poses[4] = Pick(0x4D);
			Look.Poses[6] = Pick(0x4D);
			Look.Poses[7] = Pick(0x4D);
			Look.Homing.Target = Target;
			Look.Scale = {2.0f, 2.0f};
			break;
		case ElfCasterShot::Whirlwind:
			Look.Poses[0] = 0x11;
			Look.Poses[3] = 0x12;
			Look.Gravity = Parameters.Float(0xC66);
			break;
		case ElfCasterShot::HealingLight:
		{
			const int32 Glow = static_cast<int32>(Random.Next() & 1u);
			Look.Poses[2] = Glow + 0xBC;
			Look.Poses[4] = Glow + 0xBF;
			Look.Poses[3] = 0xBE;
			Look.Poses[6] = Glow + 0xBF;
			Look.Poses[7] = Glow + 0xBF;
			Look.Homing.Turn = 6.0f;
			Look.Homing.Wait = 0;
			Look.Homing.Target = LightTarget;
			break;
		}
		default:
			break;
		}
	}
}
