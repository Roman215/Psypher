#include "Simulation/Enemies/Dwarf.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Combat/CombatTables.h"
#include "Simulation/Math/SingleFloat.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Shots/DwarfShots.h"

#include <cmath>

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		/** DWARF.*: the bombs it scatters as it falls, its throws, its ranges and heights, variant 2's arc. */
		namespace Parameter
		{
			constexpr std::size_t FelledSpeedLeast = 0xED9, FelledSpeedMost = 0xEDA;
			constexpr std::size_t FelledFuseLeast = 0xEDB, FelledFuseMost = 0xEDC;
			constexpr std::size_t LobSpeed = 0xEDD, LobOffset = 0xEDE, LobOffsetCheck = 0xEDF, LobOffsetLeast = 0xEE0;
			constexpr std::size_t ThrowSpeed = 0xEE1;
			constexpr std::size_t RangeNearest = 0xEE2, RangeShort = 0xEE3, RangeMiddle = 0xEE4, RangeLong = 0xEE5;
			constexpr std::size_t FarHeight = 0xEE6;
			constexpr std::size_t ArcFrames = 0xEE8, ArcGravity = 0xEE9;
		}

		/** The box its hand carries, where its bombs and mines leave from. */
		constexpr uint32 HandBox = 3;
		/** The gravity its bombs fall under, unless its variant's arc gives another; the most a bomb is sent up at. */
		constexpr float Pull = 0.7f, LeastRise = -8.0f;
		/** What carries a dwarf it then leaps down from. */
		constexpr int32 CarrierType = 47;

		/** Its animations by request (-1: none); its idle by its drawn word. */
		constexpr int32 Poses[][2] = {
			{10001, 0x26}, {10002, 8}, {10003, 7}, {10004, 9}, {10005, 0xA}, {10016, 0x10}, {10017, 0x11},
			{10018, 0x12}, {10019, 0x15}, {10020, 0x13}, {10021, 0x27}, {10022, 0x28}, {10023, 0x29}, {10028, 0x2A},
			{10029, 0x2C}, {10031, 0xC}, {10032, 0xD}, {10033, 0xE}, {10034, 0xF}, {10050, 0x2F}, {10051, 0x30},
			{10052, 0x16}, {10053, 0x17}, {10054, 0x18}, {10055, 0x19}, {10056, 0x1A}, {10057, 0x1B}, {10058, 0x31},
			{10059, 0x32}, {10060, 0x33}, {10061, 0x2F}, {10062, 0xB}, {10073, 0x38}, {10074, 0x39}, {10075, 0x3A},
			{10080, 0x3B}, {10082, 0x37}, {20000, 0x34}, {20001, 0x35},
		};
	}

	FDwarf::FDwarf(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FRefinedEnemy(BodyAnimations, InParameters, InRandom)
	{
		ObjectType = Type;
		Variant = InVariant;
		// The factory's set-up: its height within a spread of none.
		Height = 100.0f + Combat::RandomBetween(Random, -0.0f, 0.0f);
	}

	int32 FDwarf::MapAnimation(int32 Request)
	{
		if (Request == 10000)
		{
			return static_cast<int32>(Seed & 1u) + 1;
		}
		for (const auto& [Number, Animation] : Poses)
		{
			if (Number == Request)
			{
				return Animation;
			}
		}
		return -1;
	}

	std::array<float, 4> FDwarf::Ranges() const
	{
		return {Parameters.Float(Parameter::RangeNearest), Parameters.Float(Parameter::RangeShort),
			Parameters.Float(Parameter::RangeMiddle), Parameters.Float(Parameter::RangeLong)};
	}

	bool FDwarf::MayChooseAfter(uint16 Number) const
	{
		return FRefinedEnemy::MayChooseAfter(Number) || Number == DwarfAction::Mine;
	}

	void FDwarf::DressShot(int32 Kind, FShotLook& Look)
	{
		if (Kind == DwarfShot::Mine)
		{
			// The mine in its own body.
			Look = FShotLook{};
			Look.Animations = &Animations;
			Look.Poses[3] = 0x2E;
		}
	}

	int32 FDwarf::Choose(const FTargetMeasure& Of)
	{
		Combat::FWeightedChoices Choices;
		// Straight after laying a mine it walks off or leaps back, whatever the measure.
		if (Action() == DwarfAction::Mine)
		{
			Choices.Add(ObjectAction::Walk, 0x9999);
			Choices.Add(ObjectAction::Dash, 0x6666);
			const uint32 Draw = Random.Next() % 0xFFFFu;
			uint32 Remainder = Draw;
			for (int32 Index = 0; Index < Choices.Count; ++Index)
			{
				const uint32 Weight = static_cast<uint32>(Choices.Weights[Index]);
				if (Remainder <= Weight)
				{
					return Choices.Actions[Index];
				}
				Remainder -= Weight;
			}
			return 0;
		}
		const auto Bounds = Ranges();
		const float Short = Bounds[1], Middle = Bounds[2], Long = Bounds[3];
		const float Far = Parameters.Float(Parameter::FarHeight);
		if (Of.bBehind)
		{
			Choices.Add(ObjectAction::Turn, 0xFFFF);
			Choices.Add(ObjectAction::Walk, 0xB332);
		}
		else if (Of.Gap <= Short)
		{
			Choices.Add(ObjectAction::Walk, 0xB332);
			Choices.Add(ObjectAction::Dash, 0x3333);
			Choices.Add(ObjectAction::Guard, 0x1999);
		}
		else if (Of.Gap <= Middle)
		{
			if (Far < Of.Height)
			{
				Choices.Add(DwarfAction::Throw, 0x9999);
				Choices.Add(ObjectAction::Walk, 0x4CCC);
				Choices.Add(DwarfAction::Mine, 0x1999);
			}
			else
			{
				Choices.Add(DwarfAction::Lob, 0xB332);
				Choices.Add(DwarfAction::Mine, 0x1999);
				Choices.Add(ObjectAction::Walk, 0x3333);
			}
		}
		else if (Of.Gap <= Long)
		{
			if (Far < Of.Height)
			{
				Choices.Add(DwarfAction::Throw, 0xCCCC);
				Choices.Add(-1, 0x3333);
			}
			else
			{
				Choices.Add(DwarfAction::Lob, 0xB332);
				Choices.Add(-1, 0x3333);
				Choices.Add(DwarfAction::Mine, 0x1999);
			}
		}
		else
		{
			Choices.Add(ObjectAction::Walk, 0xB332);
			Choices.Add(-1, 0x3333);
			Choices.Add(DwarfAction::Mine, 0x1999);
		}
		// No walk where the floor runs out short of the distance it would keep (on the side away from its target).
		if (Engaged != nullptr)
		{
			const float Distance = (Of.Gap <= Short || Long <= Of.Gap) ? Middle : Long;
			const float Reach = Engaged->ScaledWidth() + Distance;
			const FStageFloorContact& Contact = Body.Ground.Contact;
			const bool bShort = Body.Motion.Position[0] < Engaged->Body.Motion.Position[0]
				? Contact.LeftDistance < Reach
				: Contact.RightDistance < Reach;
			if (bShort)
			{
				Choices.Remove(ObjectAction::Walk);
			}
		}
		return Choices.Pick(Random);
	}

	bool FDwarf::ChooseAttacking()
	{
		// Set down from what carries it, it leaps off.
		if (Grounded() && Body.Ground.Contact.Owner != -1 && Maker != nullptr && Maker->ObjectType == CarrierType)
		{
			Request(DwarfAction::LeapDown);
			return true;
		}
		if (Target == nullptr || !Target->CanBeTargeted())
		{
			return false;
		}
		const FTargetMeasure Measure = MeasureTarget(*Target);
		int32 Chosen;
		if (Variant == 1)
		{
			// Variant 1 only lobs (turning first when its target is behind it).
			Chosen = Measure.bBehind ? ObjectAction::Turn : DwarfAction::Lob;
		}
		else
		{
			Chosen = Choose(Measure);
		}
		const auto Bounds = Ranges();
		switch (Chosen)
		{
		case -1:
			return false;
		case ObjectAction::Walk:
		{
			// Out to its long range from between its short and long ranges, else to its middle range.
			const float Distance = (Measure.Gap <= Bounds[1] || Bounds[3] <= Measure.Gap) ? Bounds[2] : Bounds[3];
			return OrderWalk(Distance, *Target, false);
		}
		case DwarfAction::Lob:
		{
			// Its target's place, no nearer than its least across; well out of reach, short of it by an offset.
			Point = Measure.Place;
			const float Least = Parameters.Float(Parameter::LobOffsetLeast);
			float Across = Point[0] - Body.Motion.Position[0];
			Across = 0.0f <= Across ? Simulation::MaximumOf(Least, Across) : Simulation::MinimumOf(-Least, Across);
			Point[0] = Across + Body.Motion.Position[0];
			if (Parameters.Float(Parameter::LobOffsetCheck) < DistanceAcrossTo(Point[0]))
			{
				Point[0] = Point[0] - Parameters.Float(Parameter::LobOffset) * Measure.Side;
			}
			break;
		}
		case DwarfAction::Throw:
			Point = Measure.Centre;
			break;
		default:
			break;
		}
		Request(static_cast<uint16>(Chosen));
		return true;
	}

	void FDwarf::ClassAction(uint16 Number)
	{
		switch (Number)
		{
		case DwarfAction::Lob:
			ThrowBomb(false);
			return;
		case DwarfAction::Throw:
			ThrowBomb(true);
			return;
		case DwarfAction::Mine:
			LayMine();
			return;
		case DwarfAction::LeapDown:
			LeapDown();
			return;
		default:
			return;
		}
	}

	void FDwarf::ThrowBomb(bool bStraight)
	{
		constexpr uint32 Level = 1;
		if (AttackSequence(1.0f, 0.0f, 0.5f, Level, 0x1C, 0x1D, 0x1E, -1, -1, false))
		{
			EndAction(0);
		}
		if (!ShotPointPosed())
		{
			return;
		}
		const std::optional<std::array<float, 2>> Hand = BoxCorner(HandBox, 0);
		if (!Hand)
		{
			return;
		}
		// In the frames its pace across takes to its point (variant 2: its own long, slow arc).
		const float Pace = Parameters.Float(bStraight ? Parameter::ThrowSpeed : Parameter::LobSpeed);
		const float Across = DistanceAcrossTo(Point[0]);
		float Frames, Fall;
		if (Variant == 2)
		{
			Frames = Parameters.Float(Parameter::ArcFrames);
			Fall = Parameters.Float(Parameter::ArcGravity);
		}
		else
		{
			Frames = Across / Pace;
			Fall = Pull;
		}
		std::array<float, 2> Way = LeapSpeedInFrames(Fall, *Hand, Point,
			static_cast<uint32>(static_cast<int64>(Frames)));
		Way[1] = Simulation::MinimumOf(LeastRise, Way[1]);
		if (FRefinedShot* Shot = LaunchShot(DwarfShot::Bomb, *Hand, Way, 0))
		{
			FDwarfBomb& Bomb = static_cast<FDwarfBomb&>(*Shot);
			Bomb.SetStartSpeed(std::sqrt(Way[0] * Way[0] + Way[1] * Way[1]));
			Bomb.SetLookGravity(Fall);
			if (bStraight)
			{
				// Thrown straight, its fuse burns out a little after it lands.
				Bomb.SetFuse(static_cast<int32>(static_cast<int64>(Frames)) + 5);
			}
		}
	}

	void FDwarf::LayMine()
	{
		constexpr uint32 Level = 1;
		ObjectFlags[1] |= Object1::Weightless;
		if (AttackSequence(1.0f, 0.0f, 0.5f, Level, 0x22, 0x23, 0x24, -1, -1, false))
		{
			EndAction(0);
		}
		if (!ShotPointPosed())
		{
			return;
		}
		if (const std::optional<std::array<float, 2>> Hand = BoxCorner(HandBox, 0))
		{
			LaunchGroundShot(DwarfShot::Mine, *Hand, {FacingX, 0.0f}, 0, 1.0f);
		}
	}

	void FDwarf::LeapDown()
	{
		constexpr uint32 Level = 1;
		ObjectFlags[0] |= Object::PassesMovingFloors | Object::OwnMotion;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// Until it leaves the ground.
			if (!Grounded())
			{
				Sequence.SetStep(Level, 1);
			}
			return;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				// Sent ahead as it falls.
				VelocityX = FacingX * 3.0f + VelocityX;
			}
			if (FallToLanding(Level + 1, MapAnimation(10019), MapAnimation(10020)))
			{
				EndAction(0);
			}
			return;
		default:
			return;
		}
	}

	void FDwarf::AfterStep()
	{
		FRefinedEnemy::AfterStep();
		// On the ground of a stage flown through it stays behind.
		if (Objects != nullptr && Objects->Flown() && Grounded())
		{
			ObjectFlags[1] |= Object1::Pinned;
		}
	}

	void FDwarf::Felled()
	{
		if (Objects != nullptr && Objects->Flown())
		{
			return;
		}
		// Bombs scattered from its centre, each sent off its own way, its fuse its own.
		const std::array<float, 2> Centre = DamageCentre();
		const int32 Count = CombatDifficulty::FelledBombs(Settings().Difficulty);
		for (int32 Index = 0; Index < Count; ++Index)
		{
			std::array<float, 2> From = Centre;
			From[0] = Combat::RandomBetween(Random, -40.0f, 40.0f) + From[0];
			From[1] = Combat::RandomBetween(Random, -60.0f, -80.0f) + From[1];
			const std::array<float, 2> Way = {From[0] - Centre[0], From[1] - Centre[1]};
			if (FRefinedShot* Shot = LaunchShot(DwarfShot::Bomb, From, Way, 0))
			{
				FDwarfBomb& Bomb = static_cast<FDwarfBomb&>(*Shot);
				const float Speed = Combat::RandomBetween(Random, Parameters.Float(Parameter::FelledSpeedLeast),
					Parameters.Float(Parameter::FelledSpeedMost));
				const int32 Fuse = Combat::RandomInt(Random,
					static_cast<int32>(Parameters.Float(Parameter::FelledFuseLeast)),
					static_cast<int32>(Parameters.Float(Parameter::FelledFuseMost)));
				Bomb.SetStartSpeed(Speed);
				Bomb.SetFuse(Fuse);
			}
		}
	}

	void FDwarf::ChooseScriptedMode()
	{
		// While the battle has an item to spare, a mode drawn anew (up to ten draws while it is the mode just over): none
		// 50 of 80, the longer item list 20, the shorter 10; an item's mode takes the item.
		const uint16 Current = ScriptedMode();
		uint16 Mode = EnemyAction::FirstScripted;
		const EDifficulty Difficulty = Settings().Difficulty;
		if (Objects != nullptr && Objects->Battle().ItemSlotFree(Difficulty))
		{
			for (int32 Tries = 1;; ++Tries)
			{
				const uint32 Draw = Random.Next() % 80u;
				Mode = Draw < 50u ? EnemyAction::FirstScripted
					: (Draw < 70u ? EnemyAction::TakeUpItem : EnemyAction::TakeUpOtherItem);
				if (Mode != Current || 10 <= Tries)
				{
					break;
				}
			}
			if (Mode == EnemyAction::TakeUpItem || Mode == EnemyAction::TakeUpOtherItem)
			{
				Objects->Battle().TakeItemSlot(*this, EnemyAction::UseItem, Difficulty);
			}
		}
		StartScriptedMode(Mode);
	}
}
