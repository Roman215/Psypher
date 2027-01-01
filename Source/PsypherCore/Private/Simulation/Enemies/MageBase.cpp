#include "Simulation/Enemies/MageBase.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Enemies/MageParameters.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"

#include <algorithm>

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		namespace Parameter = MageParameter;

		/** The actions after which a mage that does teleports beside its target: a flinch, 14, its guard, 18, its
		 * counter, 27 and 28. */
		constexpr uint32 TeleportsAfter = 0x18464800u;
		constexpr uint16 LastTeleportsAfter = 28;

		/** Its animations by request (-1: none), on the ground and in the air. */
		struct FPose
		{
			int32 Request, Ground, Flying;
		};
		constexpr FPose Poses[] = {
			{10000, 2, 7}, {10001, 0x24, 0x13}, {10002, -1, 10}, {10003, -1, 9}, {10004, -1, 0xB}, {10005, -1, 0xC},
			{10007, -1, 0xE}, {10008, -1, 0xD}, {10009, -1, 0xF}, {10010, -1, 0x10}, {10012, -1, 10}, {10013, -1, 9},
			{10014, -1, 0xB}, {10015, -1, 0xC}, {10021, 0x25, 0x14}, {10022, 0x26, 0x15}, {10023, 0x27, 0x27},
			{10028, 0x28, 0x28}, {10029, 0x29, 0x29}, {10031, 0x19, -1}, {10032, 0x1B, -1}, {10033, 0x1C, -1},
			{10034, 0x1D, -1}, {10047, 0x1F, -1}, {10048, 0x21, -1}, {10050, 0x22, 0x11}, {10051, 0x23, 0x12},
			{10058, 0x2B, -1}, {10059, 0x2C, -1}, {10060, 0x2D, -1}, {10061, 0x22, 0x11}, {10062, 3, 8}, {10063, 1, 1},
			{20013, 5, 0x17}, {20014, 6, 6}, {20015, 0x18, 0x18}, {20016, 0x35, 0x47}, {20017, 0x36, 0x48},
			{20018, 0x37, 0x49}, {20019, 0x31, 0x43}, {20020, 0x32, 0x44}, {20021, 0x33, 0x45},
		};
		/** Its sinking out of sight, on the ground and in the air, and the poses it sinks from in its own way. */
		constexpr int32 SinkRequest = 20012, Sink = 4, FlyingSink = 0x16, StaggeredSink = 0x2A;
		constexpr int32 SinkFrom[] = {0x27, 0x28, 0x2A};
		/** Its rising into the air, its landing. */
		constexpr int32 RiseRequest = 20014, LandRequest = 20015;

		/** By spell (none past the eighth): the part groups hidden, and whether it casts in its second set of poses. */
		constexpr uint16 SpellHidden[] = {0xFFFE, 0xFFFD, 0xFFFA, 0xFFFB, 0xFFFC, 0xFFFC, 0xFFFC, 0x0000};
		constexpr bool SpellSecondPoses[] = {false, false, false, true, true, true, true, true};
		/** Each spell's glow as it is chanted. */
		constexpr int32 SpellGlow[] = {0xCE, 0xCF, 0xD1, 0xD0, 0xD5, 0xD5, 0xD5, 0xD5};
	}

	FMageBase::FMageBase(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom)
		: FRefinedEnemy(BodyAnimations, InParameters, InRandom)
	{
	}

	int32 FMageBase::MapAnimation(int32 Request)
	{
		if (Request == SinkRequest)
		{
			const int32 Current = BodySprite.Animation;
			if (std::find(std::begin(SinkFrom), std::end(SinkFrom), Current) != std::end(SinkFrom))
			{
				return StaggeredSink;
			}
			return bFlying ? FlyingSink : Sink;
		}
		for (const FPose& Pose : Poses)
		{
			if (Pose.Request == Request)
			{
				return bFlying ? Pose.Flying : Pose.Ground;
			}
		}
		return -1;
	}

	std::array<float, 4> FMageBase::Ranges() const
	{
		return {Parameters.Float(Parameter::RangeNearest), Parameters.Float(Parameter::RangeShort),
			Parameters.Float(Parameter::RangeMiddle), Parameters.Float(Parameter::RangeLong)};
	}

	FMoveSpeeds FMageBase::WalkSpeeds() const
	{
		return {Parameters.Float(Parameter::MoveSpeed), Parameters.Float(Parameter::MoveGain),
			Parameters.Float(Parameter::MoveSlowing)};
	}

	FMoveSpeeds FMageBase::RunSpeeds() const
	{
		return {Parameters.Float(Parameter::DashSpeed), Parameters.Float(Parameter::DashGain),
			Parameters.Float(Parameter::DashSlowing)};
	}

	float FMageBase::RunFrom() const
	{
		return Parameters.Float(Parameter::DashFrom);
	}

	bool FMageBase::MayChooseAfter(uint16 Number) const
	{
		return FRefinedEnemy::MayChooseAfter(Number) || (Number & 0xFFFCu) == 100u;
	}

	void FMageBase::ActionChanging(uint16 /*Next*/)
	{
		// Asked anything once it stands on the ground, it no longer flies.
		if (bFlying && Grounded())
		{
			bFlying = false;
		}
	}

	std::array<float, 2> FMageBase::TeleportPoint(std::array<float, 2> From, bool bIntoAir)
	{
		constexpr float Sides[] = {1.0f, -1.0f};
		const uint32 Draw = Random.Next();
		const auto Bounds = Ranges();
		const float Distance = Combat::RandomBetween(Random, Bounds[2], Bounds[3]);
		const float X = Distance * Sides[Draw & 1u] + From[0];
		const float Floor = FloorHeightAt({X, From[1]});
		if (100000.0f <= Floor)
		{
			return Body.Motion.Position;
		}
		return {X, bFlying || bIntoAir ? Floor - Height : Floor};
	}

	bool FMageBase::ChooseAttacking()
	{
		if (Engaged == nullptr || !Engaged->CanBeTargeted())
		{
			return false;
		}
		const FTargetMeasure Measure = MeasureTarget(*Engaged);
		const uint16 Ended = Action();
		int32 Chosen = -1;
		if (TeleportsAfterStruck() && Ended <= LastTeleportsAfter && ((TeleportsAfter >> Ended) & 1u) != 0)
		{
			// After these actions (of which only a flinch and its guard let it choose at once), it teleports beside its
			// target.
			Point = TeleportPoint(Measure.Ground, false);
			Chosen = MageAction::Teleport;
		}
		else
		{
			Chosen = bFlying ? ChooseFlying(Measure) : ChooseOnGround(Measure, Ended);
		}
		if (Chosen == -1)
		{
			return false;
		}
		if (Chosen != ObjectAction::Walk)
		{
			Request(static_cast<uint16>(Chosen));
			return true;
		}
		if (!bFlying)
		{
			return false;
		}
		// In the air it walks: within its short range or beyond its long one to a drawn distance between its middle and
		// long ranges, else to its short range.
		const auto Bounds = Ranges();
		const float Distance = Measure.Gap <= Bounds[1] || Bounds[3] < Measure.Gap
			? Combat::RandomBetween(Random, Bounds[2], Bounds[3]) : Bounds[1];
		return OrderWalk(Distance, *Engaged, false);
	}

	bool FMageBase::ChooseHeldBack()
	{
		if (Engaged == nullptr || !Engaged->CanBeTargeted())
		{
			return false;
		}
		// In the air it keeps its distance as any enemy held back.
		if (bFlying)
		{
			return HoldBack();
		}
		const FTargetMeasure Measure = MeasureTarget(*Engaged);
		const auto Bounds = Ranges();
		if (MapAnimation(10062) >= 0 && Measure.bBehind)
		{
			Request(ObjectAction::Turn);
			return true;
		}
		// Between its short and long ranges it may guard; else it may teleport away from where it stands.
		if (HasGuardPose())
		{
			const float Low = std::min(Bounds[1], Bounds[3]), High = std::max(Bounds[1], Bounds[3]);
			if (Low <= Measure.Gap && Measure.Gap <= High && Random.Next() % 100u < 30u)
			{
				Request(ObjectAction::Guard);
				return true;
			}
		}
		if (49u < Random.Next() % 100u)
		{
			return false;
		}
		Point = TeleportPoint(Body.Motion.Position, false);
		Request(MageAction::Teleport);
		return true;
	}

	bool FMageBase::DownPhases(uint32 Level)
	{
		if (!FRefinedEnemy::DownPhases(Level))
		{
			return false;
		}
		if (!TeleportsAfterStruck())
		{
			return true;
		}
		// Up again, it teleports away.
		Point = TeleportPoint(Body.Motion.Position, false);
		Request(MageAction::Teleport);
		return false;
	}

	bool FMageBase::FlyUpSteps()
	{
		constexpr uint32 Level = 1;
		if (Sequence.Steps()[Level] != 0)
		{
			return false;
		}
		if (Sequence.OnEntry(Level, true))
		{
			bFlying = true;
		}
		return FloatToHeight(Height, Level + 1, RiseRequest);
	}

	bool FMageBase::LandSteps(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (FloatToHeight(0.0f, Level + 1, 10000))
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(LandRequest);
			}
			if (!AnimationEnded())
			{
				return false;
			}
			SetVelocity({0.0f, 0.0f});
			bFlying = false;
			return true;
		default:
			return false;
		}
	}

	bool FMageBase::PlayTeleport(uint32 Level, bool bChangeFlight)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// Out of play and unpushed, it sinks out of sight (out of the air or into it, when asked).
			ObjectFlags[0] |= Object::Sixteen | Object::NoPush;
			if (Burrow(Level + 1, MapAnimation(SinkRequest), 0))
			{
				if (bChangeFlight)
				{
					bFlying = !bFlying;
				}
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				Body.Motion.Position = Point;
			}
			return Emerge(Level + 1, MapAnimation(20013), -1, 0, !bFlying);
		default:
			return false;
		}
	}

	void FMageBase::ClassAction(uint16 Number)
	{
		using namespace MageAction;
		switch (Number)
		{
		case FlyUp:
			if (FlyUpSteps())
			{
				EndAction(0);
			}
			return;
		case Land:
			if (LandSteps(1))
			{
				EndAction(0);
			}
			return;
		case Teleport:
		case TeleportAcross:
			if (PlayTeleport(1, Number == TeleportAcross))
			{
				EndAction(0);
			}
			return;
		default:
			break;
		}
		if (Number < CastKept || LastSpell < Number)
		{
			return;
		}
		if (FirstSpell <= Number)
		{
			Spell = Number - FirstSpell;
		}
		if (CastAction())
		{
			EndAction(0);
		}
	}

	bool FMageBase::CastAction()
	{
		const auto Index = static_cast<std::size_t>(Spell);
		const bool bListed = Index < std::size(SpellHidden);
		Hidden = bListed ? SpellHidden[Index] : 0;
		const int32 First = bListed && SpellSecondPoses[Index] ? 20019 : 20016;
		return CastSequence(Spell, MapAnimation(First), -1, ChantFrames(Spell), -1, MapAnimation(First + 1),
			MapAnimation(First + 2), {bListed ? SpellGlow[Index] : -1});
	}

	void FMageBase::DressShot(int32 Kind, FShotLook& Look)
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
		case MageShot::Firebolt:
			// The common effects' flames, each of a pair drawn.
			CommonEffects();
			Look.Poses[2] = static_cast<int32>(Random.Next() & 1u) | 0x42;
			Look.Poses[3] = static_cast<int32>(Random.Next() & 1u) | 0x44;
			Look.Poses[4] = static_cast<int32>(Random.Next() & 1u) | 0x46;
			Look.Poses[6] = static_cast<int32>(Random.Next() & 1u) | 0x46;
			Look.Poses[7] = static_cast<int32>(Random.Next() & 1u) | 0x46;
			return;
		case MageShot::Icebolt:
			CommonEffects();
			Look.Poses[2] = static_cast<int32>(Random.Next() & 1u) + 0x53;
			Look.Poses[3] = static_cast<int32>(Random.Next() & 1u) + 0x55;
			Look.Poses[4] = static_cast<int32>(Random.Next() & 1u) + 0x57;
			Look.Poses[6] = static_cast<int32>(Random.Next() & 1u) + 0x57;
			Look.Poses[7] = static_cast<int32>(Random.Next() & 1u) + 0x57;
			return;
		case MageShot::Sword:
			// Its own body's sword; a guard turns it back as a turned blade.
			Own();
			Look.Poses[3] = 0x56;
			Look.ReflectKind = MageShot::TurnedBlade;
			return;
		case MageShot::Blade:
		{
			const uint32 Draw = Random.Next();
			Own();
			Look.Poses[1] = static_cast<int32>(Draw % 3u) + 0x53;
			Look.Poses[3] = static_cast<int32>(Draw % 3u) + 0x4A;
			return;
		}
		case MageShot::FallenBlade:
		{
			const uint32 Draw = Random.Next();
			Own();
			Look.Poses[7] = static_cast<int32>(Draw % 3u) | 0x5C;
			Look.Poses[3] = static_cast<int32>(Draw % 3u) + 0x59;
			Look.ReflectKind = MageShot::TurnedBlade;
			return;
		}
		case MageShot::TurnedBlade:
			Own();
			Look.Poses[3] = static_cast<int32>(Random.Next() % 3u) + 0x4A;
			return;
		case MageShot::FrogCurse:
			CommonEffects();
			Look.Poses[3] = 0xE0;
			return;
		case MageShot::PoisonBlast:
		{
			// The common effects' cloud, at a drawn scale.
			CommonEffects();
			Look.Poses[0] = 0x22;
			Look.Poses[3] = 0x24;
			const float Scale = Combat::RandomBetween(Random, 0.1f, 1.2f);
			Look.Scale = {Scale, Scale};
			return;
		}
		default:
			return;
		}
	}
}
