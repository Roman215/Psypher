#include "Simulation/Enemies/Skulldy.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Enemies/MageParameters.h"
#include "Simulation/Enemies/SkulldyParameters.h"
#include "Simulation/Math/TableSine.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Shots/RefinedShot.h"
#include "Simulation/Objects/StagePlaces.h"
#include "Text/GameTables.h"

#include <cmath>

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		namespace Parameter = SkulldyParameter;

		/** The box its hand is; the chant's frames of a spell its class gives none. */
		constexpr uint32 HandBox = 3;
		constexpr int32 OtherChantFrames = 60;
		/** How far either side of its hand its walls rise, and how far on past a wall of its own one is moved. */
		constexpr float WallSide = 250.0f, WallApart = 400.0f;
		/** The ground a wall stands on may lie this far below where it rises from at most. */
		constexpr float WallStep = 320.0f;
		/** A spark sets off from (-1, 0) turned by a draw between these, in degrees. */
		constexpr float SparkLeast = -10.0f, SparkMost = 190.0f;

		/** Its choice tables on the ground: ahead, its teleports and each of the family's spells; behind, a turn or its
		 * teleports. */
		using FChoiceRow = FEnemyChoiceRow;
		constexpr std::array<std::array<int8, 4>, 3> Whole{{{100, 100, 100, 100}, {100, 100, 100, 100},
			{100, 100, 100, 100}}};
		constexpr FChoiceRow Ahead[] = {{MageAction::Teleport, 100, Whole}, {MageAction::TeleportAcross, 100, Whole},
			{105, 10, Whole}, {106, 10, Whole}, {107, 10, Whole}, {108, 10, Whole}, {109, 10, Whole}, {110, 10, Whole},
			{111, 10, Whole}, {112, 10, Whole}, {113, 10, Whole}, {114, 10, Whole}};
		constexpr FChoiceRow Behind[] = {{ObjectAction::Turn, 100, Whole}, {MageAction::Teleport, 100, Whole},
			{MageAction::TeleportAcross, 100, Whole}};
	}

	FSkulldy::FSkulldy(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InType)
		: FMageBase(BodyAnimations, InParameters, InRandom)
	{
		ObjectType = InType;
		Variant = 0;
		// The factory's set-up: the mages' height, within no spread.
		Height = Parameters.Float(MageParameter::FlyHeight) + Combat::RandomBetween(Random, -0.0f, 0.0f);
	}

	int32 FSkulldy::IdleChoiceFrames(uint16 /*Ended*/) const
	{
		return Parameters.Int(Parameter::IdleFrames);
	}

	void FSkulldy::ClassBeforeStep()
	{
		// The force zones never move it.
		ObjectFlags[1] |= Object1::Anchored;
	}

	FMoveSpeeds FSkulldy::WalkSpeeds() const
	{
		return {Parameters.Float(Parameter::MoveSpeed), Parameters.Float(Parameter::MoveGain),
			Parameters.Float(Parameter::MoveSlowing)};
	}

	FMoveSpeeds FSkulldy::RunSpeeds() const
	{
		return {Parameters.Float(Parameter::DashSpeed), Parameters.Float(Parameter::DashGain),
			Parameters.Float(Parameter::DashSlowing)};
	}

	float FSkulldy::RunFrom() const
	{
		return Parameters.Float(Parameter::DashFrom);
	}

	int32 FSkulldy::ChooseOnGround(const FTargetMeasure& Of, uint16 /*Ended*/)
	{
		const int32 Chosen = ChooseByTable(Ahead, Behind, Of.bBehind, {0, 0, 0});
		if (Chosen == MageAction::Teleport || Chosen == MageAction::TeleportAcross)
		{
			Point = TeleportPoint(Of.Place, Chosen == MageAction::TeleportAcross);
		}
		return Chosen;
	}

	int32 FSkulldy::ChooseFlying(const FTargetMeasure& Of)
	{
		using namespace MageAction;
		const auto Bounds = Ranges();
		Combat::FWeightedChoices Choices;
		bool bSpell = false;
		const auto Moves = [&Choices](uint16 Turning)
		{
			Choices.Add(Turning, 0x6666);
			Choices.Add(Teleport, 0x4CCC);
			Choices.Add(TeleportAcross, 0x4CCC);
		};
		if (Of.bBehind)
		{
			Moves(ObjectAction::Turn);
		}
		else if (!(Bounds[1] <= Of.Gap) || Bounds[3] <= Of.Gap)
		{
			// Within its short range or beyond its long one it walks, or teleports.
			Moves(ObjectAction::Walk);
		}
		else if (Bounds[2] <= Of.Gap)
		{
			// Between its middle and long ranges, a spell.
			Choices.Add(MageSpell::Firebolts, 0x6666);
			Choices.Add(MageSpell::Icebolts, 0x4CCC);
			Choices.Add(MageSpell::Spark, 0x3333);
			Choices.Add(MageSpell::Tornado, 0x1999);
			Choices.Add(MageSpell::SwordCircle, 0x4CCC);
			bSpell = true;
		}
		else
		{
			// Between its short and middle ranges, the same with the firebolts likelier.
			Choices.Add(MageSpell::Firebolts, 0x7FFF);
			Choices.Add(MageSpell::Icebolts, 0x3333);
			Choices.Add(MageSpell::Spark, 0x1999);
			Choices.Add(MageSpell::Tornado, 0x1999);
			Choices.Add(MageSpell::SwordCircle, 0x3333);
			bSpell = true;
		}
		const int32 Picked = Choices.Pick(Random);
		if (bSpell)
		{
			Spell = Picked;
			return CastKept;
		}
		if (Picked == Teleport || Picked == TeleportAcross)
		{
			Point = TeleportPoint(Of.Place, Picked == TeleportAcross);
		}
		return Picked;
	}

	int32 FSkulldy::ChantFrames(int32 Number) const
	{
		switch (Number)
		{
		case MageSpell::Firebolts:
			return Parameters.Int(Parameter::FireChant);
		case MageSpell::Icebolts:
			return Parameters.Int(Parameter::IceChant);
		case MageSpell::Spark:
			return Parameters.Int(Parameter::SparkChant);
		case MageSpell::Tornado:
			return Parameters.Int(Parameter::TornadoChant);
		case MageSpell::SwordCircle:
			return Parameters.Int(Parameter::SwordChant);
		case MageSpell::Wall:
			return Parameters.Int(Parameter::WallChant);
		default:
			return OtherChantFrames;
		}
	}

	bool FSkulldy::CastSpell(uint32 Level, int32 Number)
	{
		switch (Number)
		{
		case MageSpell::Firebolts:
			return Bolts(Level, MageShot::Firebolt, Parameters.Int(Parameter::FireFrames),
				Parameters.Int(Parameter::FirePairs), Parameters.Int(Parameter::FireAngle));
		case MageSpell::Icebolts:
			return Bolts(Level, MageShot::Icebolt, Parameters.Int(Parameter::IceFrames),
				Parameters.Int(Parameter::IcePairs), Parameters.Int(Parameter::IceAngle));
		case MageSpell::Spark:
			return Sparks(Level, Parameters.Int(Parameter::SparkFrames));
		case MageSpell::Tornado:
			return Tornadoes(Level, Parameters.Int(Parameter::TornadoFrames));
		case MageSpell::SwordCircle:
			return SwordCircle(Level, Parameters.Int(Parameter::SwordFrames), Parameters.Int(Parameter::SwordWait),
				Parameters.Float(Parameter::SwordSearchRange),
				Parameters.Float(bFlying ? Parameter::CircleRadiusFlying : Parameter::CircleRadius),
				Parameters.Int(Parameter::CircleSwords), Parameters.Int(Parameter::CircleInterval));
		case MageSpell::Wall:
			return Walls(Level, Parameters.Int(Parameter::WallFrames));
		default:
			return FMageBase::CastSpell(Level, Number);
		}
	}

	bool FSkulldy::Sparks(uint32 Level, int32 Frames)
	{
		const uint32 Age = Sequence.Ages()[Level];
		if (static_cast<uint32>(Frames) < Age)
		{
			return true;
		}
		if (static_cast<uint32>(Parameters.Int(Parameter::SparkLoosing)) < Age
			|| Age % static_cast<uint32>(Parameters.Int(Parameter::SparkEvery)) != 0)
		{
			return false;
		}
		const std::optional<std::array<float, 2>> Hand = BoxCorner(HandBox, 0);
		if (!Hand)
		{
			return false;
		}
		std::array<float, 2> Way{-1.0f, 0.0f};
		const float Degrees = Combat::RandomBetween(Random, SparkLeast, SparkMost);
		Simulation::TurnPoint(GameQuarterSine(), Degrees * 0.017453292f, Way[0], Way[1]);
		LaunchShot(SkulldyShot::Spark, *Hand, Way);
		return false;
	}

	bool FSkulldy::Tornadoes(uint32 Level, int32 Frames)
	{
		const uint32 Age = Sequence.Ages()[Level];
		if (static_cast<uint32>(Frames) < Age)
		{
			return true;
		}
		if (static_cast<uint32>(Parameters.Int(Parameter::TornadoLoosing)) < Age
			|| Age % static_cast<uint32>(Parameters.Int(Parameter::TornadoEvery)) != 0)
		{
			return false;
		}
		const std::optional<std::array<float, 2>> Hand = BoxCorner(HandBox, 0);
		if (!Hand)
		{
			return false;
		}
		// One each way from its width beyond its hand: ahead on the floor it stands on, behind at its hand's height.
		LaunchShot(SkulldyShot::Tornado, {(*Hand)[0] + ScaledWidth() * FacingX, Body.Ground.Contact.Position[1]},
			{FacingX, 0.0f});
		LaunchShot(SkulldyShot::Tornado, {(*Hand)[0] - ScaledWidth() * FacingX, (*Hand)[1]}, {-FacingX, 0.0f});
		return false;
	}

	bool FSkulldy::Walls(uint32 Level, int32 Frames)
	{
		const uint32 Age = Sequence.Ages()[Level];
		if (static_cast<uint32>(Frames) < Age)
		{
			return true;
		}
		if (static_cast<uint32>(Parameters.Int(Parameter::WallRaising)) < Age
			|| Age % static_cast<uint32>(Parameters.Int(Parameter::WallEvery)) != 0)
		{
			return false;
		}
		const std::optional<std::array<float, 2>> Hand = BoxCorner(HandBox, 0);
		if (!Hand)
		{
			return false;
		}
		const float Floor = Body.Ground.Contact.Position[1] + 0.0f;
		RaiseWall({(*Hand)[0] + WallSide, Floor});
		RaiseWall({(*Hand)[0] - WallSide, Floor});
		return false;
	}

	void FSkulldy::RaiseWall(std::array<float, 2> Place)
	{
		// Within its distance of a wall of its own already standing, it is moved on past it, away from Skulldy.
		const float Away = Body.Motion.Position[0] <= Place[0] ? WallApart : -WallApart;
		if (Objects != nullptr)
		{
			for (FRefinedObject* Other : Objects->Objects())
			{
				const FRefinedShot* Shot = Other->AsShot();
				if (Shot == nullptr || Shot->Kind() != SkulldyShot::Wall)
				{
					continue;
				}
				const std::array<float, 2>& At = Other->Body.Motion.Position;
				const float Across = StagePlaces::Distance(At, {NearerX(At[0], Place[0]), 0.0f},
					StagePlaces::EMeasure::Across);
				if (Across < WallApart)
				{
					Place[0] = Away + At[0];
				}
			}
		}
		LaunchGroundShot(SkulldyShot::Wall, Place, {FacingX, 0.0f}, 0, 1.0f, 100000.0f, WallStep);
	}

	void FSkulldy::DressShot(int32 Kind, FShotLook& Look)
	{
		const auto CommonEffects = [this, &Look]
		{
			Look = FShotLook{};
			Look.Animations = Objects != nullptr ? Objects->EffectAnimations() : nullptr;
		};
		const auto Own = [this, &Look]
		{
			Look = FShotLook{};
			Look.Animations = &Animations;
		};
		switch (Kind)
		{
		case SkulldyShot::Spark:
			// The common effects' spark, homing on the target it took after its wait.
			CommonEffects();
			Look.Poses[3] = 0x4F;
			Look.Homing.Target = Engaged;
			Look.Homing.Point = {0.0f, 0.0f};
			Look.Homing.Wait = Parameters.Int(Parameter::SparkHomingWait);
			Look.Homing.Steer = Parameters.Int(Parameter::SparkHomingFrames);
			Look.Homing.Turn = Parameters.Float(Parameter::SparkHomingTurn);
			return;
		case SkulldyShot::Tornado:
			CommonEffects();
			Look.Poses[0] = 0x11;
			Look.Poses[3] = 0x12;
			Look.Gravity = Parameters.Float(Parameter::TornadoGravity);
			return;
		case SkulldyShot::Wall:
			// Its own body's wall, at its full size.
			Own();
			Look.Poses[1] = 0x58;
			Look.Poses[3] = 0x5B;
			Look.Poses[5] = 0x5E;
			Look.Poses[7] = 0x5C;
			Look.Poses[8] = 0x5F;
			Look.Scale = {1.0f, 1.0f};
			return;
		case MageShot::FallenBlade:
		{
			// Its own body's blades, one of three drawn.
			const uint32 Draw = Random.Next();
			Own();
			Look.Poses[3] = static_cast<int32>(Draw % 3u) + 0x62;
			Look.Poses[7] = static_cast<int32>(Draw % 3u) + 0x65;
			Look.ReflectKind = MageShot::TurnedBlade;
			return;
		}
		default:
			FMageBase::DressShot(Kind, Look);
			return;
		}
	}
}
