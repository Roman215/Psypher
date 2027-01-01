#include "Simulation/Enemies/Odin.h"

#include "Simulation/Combat/AttachedEffects.h"
#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Effects/Phozons.h"
#include "Simulation/Enemies/Frog.h"
#include "Simulation/Enemies/Ghoul.h"
#include "Simulation/Enemies/OdinParameters.h"
#include "Simulation/Enemies/Warrior.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Shots/RefinedShot.h"
#include "Simulation/StageCamera.h"

#include <cmath>
#include <initializer_list>

namespace Psypher
{
	using namespace ObjectFlags;
	namespace Parameter = OdinParameter;

	namespace
	{
		/** His zones, relative to his body: ahead of him (what the Balor's wind draws in as he keeps it thrown); about
		 * his hands (where his soul magic flashes as he chants). */
		constexpr std::array<float, 4> Zones[] = {
			{180.0f, -800.0f, 1260.0f, 0.0f},
			{-200.0f, -350.0f, 200.0f, -140.0f},
		};
		/** The sides a draw picks from. */
		constexpr float Sides[] = {-1.0f, 1.0f};
		/** By his part: the share of his hit points from which he brings in friends, and the frames between. */
		constexpr float FriendsFromByPart[] = {1.0f, 0.8f, 0.0f};
		constexpr int32 FriendsEveryByPart[] = {840, 900, 0};
		/** A share of hit points this near nothing is none. */
		constexpr float NoShare = 1.1920929e-07f;
		/** The Balor's shards as it breaks: their first poses (each the next one's pair), and how many fly. */
		constexpr int32 ShardPoses[] = {0x8F, 0x91, 0x93, 0x95, 0x97, 0x99, 0x9B};
		constexpr int32 ShardCount = 5;
		/** The box the Balor's ball leaves from as he lets it fall. */
		constexpr uint32 BalorBox = 0x10;
		/** The weights of 30, 50 and 80 hundredths. */
		constexpr int32 ThreeTenths = 19660, Half = 32767, EightTenths = 52428;
	}

	FOdin::FOdin(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FRefinedEnemy(BodyAnimations, InParameters, InRandom)
	{
		ObjectType = Type;
		Variant = InVariant;
		// His poses move him.
		Body.Motion.ContactFlags |= Contact::MovesByPose;
		// His first friends come only after six seconds.
		FriendsWait = 360;
		// The factory's set-up: the enemy's height within a spread of none.
		Height = 100.0f + Combat::RandomBetween(Random, -0.0f, 0.0f);
	}

	void FOdin::Forget(const FRefinedObject& Gone)
	{
		FRefinedEnemy::Forget(Gone);
		if (BallOut == &Gone)
		{
			BallOut = nullptr;
		}
		if (Wind == &Gone)
		{
			Wind = nullptr;
		}
	}

	int32 FOdin::MapAnimation(int32 Request)
	{
		// The Balor in hand, its poses; else his own.
		const auto Either = [this](int32 Own, int32 Balor) { return bBalor ? Balor : Own; };
		switch (Request)
		{
		case 10000: return Either(0, 0x5B);
		case 10001: return Either(0x20, 0x73);
		case 10002: return Either(3, 0x5E);
		case 10003: return Either(2, 0x5D);
		case 10004: return Either(4, 0x5F);
		case 10005: return Either(5, 0x60);
		case 10006: return Either(6, 0x61);
		case 10016: return Either(0xF, 0x62);
		case 10017: return Either(0x10, 0x63);
		case 10018: return Either(0x11, 0x64);
		case 10019: return Either(0x14, 0x67);
		case 10020: return Either(0x12, 0x65);
		case 10021: return Either(0x24, 0x25);
		case 10022: return 0x26;
		case 10023: return 0x27;
		case 10028: return 0x28;
		case 10029: return 0x23;
		case 10030: return 0x21;
		case 10031: return Either(0x15, 0x68);
		case 10032: return Either(0x16, 0x69);
		case 10033: return Either(0x17, 0x6A);
		case 10034: return Either(0x18, 0x6B);
		case 10046: return 0x29;
		case 10047: return 0x2B;
		case 10048: return 0x2C;
		case 10050: return Either(0x52, 0x89);
		case 10051: return Either(0x53, 0x8A);
		case 10052: return Either(0x1A, 0x6D);
		case 10053: return Either(0x1B, 0x6E);
		case 10054: return Either(0x1C, 0x6F);
		case 10055: return Either(0x1D, 0x70);
		case 10056: return Either(0x1E, 0x71);
		case 10057: return Either(0x1F, 0x72);
		case 10058: return Either(-1, 0xA5);
		case 10059: return Either(0x22, 0xA6);
		case 10060: return Either(0x23, 0xA8);
		case 10061: return Either(0x52, 0x89);
		case 10062: return Either(1, 0x5C);
		case 10073: return 0x4E;
		case 10074: return 0x4F;
		case 10075: return 0x50;
		case 10080: return 0x51;
		case 10082: return 0x4D;
		case 20000: return 0x4A;
		case 20001: return 0x4B;
		default: return -1;
		}
	}

	std::array<float, 4> FOdin::Ranges() const
	{
		return {Parameters.Float(Parameter::RangeNearest), Parameters.Float(Parameter::RangeShort),
			Parameters.Float(Parameter::RangeMiddle), Parameters.Float(Parameter::RangeLong)};
	}

	std::array<float, 2> FOdin::DashSpeed() const
	{
		return {Parameters.Float(Parameter::AvoidSpeed), 0.0f};
	}

	std::array<float, 2> FOdin::DashSlowing() const
	{
		return {Parameters.Float(Parameter::AvoidSlowing), 0.0f};
	}

	const std::array<float, 4>* FOdin::Zone(int32 Index) const
	{
		return 0 <= Index && Index < 2 ? &Zones[Index] : nullptr;
	}

	int32 FOdin::IdleChoiceFrames(uint16 /*Ended*/) const
	{
		if (bBalor)
		{
			return Parameters.Int(Parameter::BalorIdleFrames);
		}
		return Parameters.Int(Part == 2 ? Parameter::BrigandIdleFrames : Parameter::IdleFrames);
	}

	int32 FOdin::ChoosePart(int32 StageLevel) const
	{
		// His third part is his own variant; on the stages above the sixth level, his second.
		if (Variant == 1)
		{
			return 2;
		}
		return 6 < StageLevel ? 1 : 0;
	}

	void FOdin::ClassSetUp()
	{
		FRefinedEnemy::ClassSetUp();
		// In his second part his warriors come at once.
		if (Part == 1)
		{
			FriendsWait = 0;
		}
	}

	bool FOdin::MayChooseAfter(uint16 Number) const
	{
		if (FRefinedEnemy::MayChooseAfter(Number))
		{
			return true;
		}
		// With no hit points left to share, or worn below six tenths after one of his heavier moves, he chooses again
		// at once.
		const float Share = HitPointShare();
		if (std::fabs(Share) < NoShare)
		{
			return true;
		}
		constexpr uint32 Heavier = 0x7DFD;
		const uint32 FromMantle = static_cast<uint32>(Number) - OdinAction::Mantle;
		if (Share < 0.6f && FromMantle < 15 && ((Heavier >> FromMantle) & 1u) != 0)
		{
			return true;
		}
		// Else after a jump, his quick moves, his drop or a pose; or with his target behind him, down or sliding.
		switch (Number)
		{
		case ObjectAction::Jump:
		case OdinAction::QuickMove:
		case OdinAction::QuickMoveBack:
		case OdinAction::Drop:
		case OdinAction::Pose:
			return true;
		default:
			break;
		}
		if (Engaged != nullptr)
		{
			if (NotFacing(Engaged))
			{
				return true;
			}
			const uint16 Theirs = Engaged->Action();
			if (Theirs == ObjectAction::Down || Theirs == ObjectAction::GroundSlide)
			{
				return true;
			}
		}
		return false;
	}

	bool FOdin::CanGuard() const
	{
		// Neither in his third part nor with the Balor in hand.
		return Part != 2 && !bBalor && FRefinedEnemy::CanGuard();
	}

	void FOdin::ClassBeforeStep()
	{
		// The force zones leave him where he is; his waits run down, each but in the action that set it (the Balor's
		// not while he takes it up, puts it away or throws its ball).
		ObjectFlags[1] |= Object1::Anchored;
		const uint16 Number = Action();
		const auto CountDown = [](int32& Wait)
		{
			if (0 < Wait)
			{
				--Wait;
			}
		};
		CountDown(SwingWait);
		if (Number != OdinAction::TakeBalor && Number != OdinAction::PutBalorAway && Number != OdinAction::ThrowBall)
		{
			CountDown(BalorWait);
		}
		if (Number != OdinAction::Magic)
		{
			CountDown(MagicWait);
			CountDown(SummonWait);
		}
		if (Number != OdinAction::JumpPunch)
		{
			CountDown(PunchWait);
		}
		if (Number != EnemyAction::UseItem)
		{
			CountDown(ItemTimer);
		}
		// At his last gauge his poses play quicker, from then on.
		if (std::fabs(HitPointShare()) < NoShare)
		{
			AnimationPace = 1.08f;
		}
	}

	void FOdin::ActionChanging(uint16 /*Next*/)
	{
		// The Balor's wind and his drawing in of phozons end with whatever action set them going.
		if (Wind != nullptr)
		{
			Wind->Vanish();
		}
		if (Objects != nullptr)
		{
			Objects->Phozons().RemoveAbsorber(*this);
		}
	}

	void FOdin::DrawPass()
	{
		// Outside his third part, his body's tracks four to eight are hidden.
		if (Variant != 1)
		{
			for (std::size_t Track = 3; Track < 8 && Track < BodySprite.Tracks.size(); ++Track)
			{
				BodySprite.Tracks[Track].Flags |= Simulation::SpriteTrackFlags::Hidden;
			}
		}
		FRefinedEnemy::DrawPass();
	}

	float FOdin::FriendsFrom() const
	{
		return 0 <= Part && Part < 3 ? FriendsFromByPart[Part] : 0.0f;
	}

	int32 FOdin::FriendsEvery() const
	{
		return 0 <= Part && Part < 3 ? FriendsEveryByPart[Part] : 0;
	}

	int32 FOdin::FriendsMost() const
	{
		// Only against the player: in his second part two warriors; in his first, four ghouls against Oswald or two
		// frogs against Velvet.
		if (Engaged == nullptr || !Engaged->IsPlayer() || Part == 2)
		{
			return 0;
		}
		if (Part == 1)
		{
			return 2;
		}
		if (Part == 0)
		{
			if (Engaged->Variant == 3)
			{
				return 4;
			}
			if (Engaged->Variant == 4)
			{
				return 2;
			}
		}
		return 0;
	}

	void FOdin::BringInFriends(int32 /*Count*/)
	{
		// One at a time, however many are wanted.
		if (Objects == nullptr || Engaged == nullptr || !Engaged->IsPlayer())
		{
			return;
		}
		const float X = Body.Motion.Position[0];
		const float Floor = Body.Ground.Contact.Position[1];
		const auto DrawSide = [this]() { return Sides[Random.Next() & 1u]; };
		if (Part == 1)
		{
			// A warrior walking in from the edge behind the side it faces.
			const float Side = DrawSide();
			const std::array<float, 2> Place = {Combat::RandomBetween(Random, -600.0f, 600.0f) + X, Floor};
			if (FRefinedEnemy* Friend = Objects->Summon(FWarrior::Type, 0, *this, Place, Side))
			{
				Friend->EnterFromViewEdge(-Side, 2);
			}
			return;
		}
		if (Part != 0)
		{
			return;
		}
		if (Engaged->Variant == 3)
		{
			// Against Oswald a ghoul of the three kinds, the fish and birds aloft.
			constexpr int32 Kinds[] = {FGhoul::BirdType, FGhoul::DogType, FGhoul::FishType};
			constexpr int32 Weights[] = {0x547A, 0x547A, 0x547A};
			const int32 Kind = Combat::WeightedPick(Random, Kinds, Weights, 0xFD6E);
			const float Side = DrawSide();
			std::array<float, 2> Place = {Combat::RandomBetween(Random, -800.0f, 800.0f) + X, Floor};
			if (Kind == FGhoul::FishType)
			{
				Place[1] = Floor - (Combat::RandomBetween(Random, -50.0f, 50.0f) + 180.0f);
			}
			else if (Kind == FGhoul::BirdType)
			{
				Place[1] = Floor - (Combat::RandomBetween(Random, -50.0f, 50.0f) + 340.0f);
			}
			if (FRefinedEnemy* Friend = Objects->Summon(Kind, 0, *this, Place, Side))
			{
				Friend->EnterFromViewEdge(0.0f, 1);
			}
		}
		else if (Engaged->Variant == 4)
		{
			// Against Velvet a frog, dropped in.
			const float Side = DrawSide();
			const std::array<float, 2> Place = {Combat::RandomBetween(Random, -700.0f, 700.0f) + X, Floor};
			if (FRefinedEnemy* Friend = Objects->Summon(FFrog::Type, 0, *this, Place, Side))
			{
				Friend->EnterFromViewEdge(0.0f, static_cast<int32>(Random.Next() & 1u) + 4);
			}
		}
	}

	void FOdin::DownBegun()
	{
		DropBalor();
	}

	void FOdin::OnDeath()
	{
		DropBalor();
	}

	void FOdin::DropBalor()
	{
		if (!bBalor)
		{
			return;
		}
		bBalor = false;
		// Its ball rolls off behind him from the Balor's box (else his centre), and five shards fly off his body.
		std::array<float, 2> Start = DamageCentre();
		if (const auto Corner = BoxCorner(BalorBox, 0))
		{
			Start = *Corner;
		}
		if (FRefinedShot* Ball = LaunchShot(OdinShot::Ball, Start, {-FacingX, -1.0f}, 0))
		{
			Ball->SetStartSpeed(Combat::RandomBetween(Random, 5.0f, 10.0f));
		}
		for (int32 Index = 0; Index < ShardCount; ++Index)
		{
			const std::array<float, 2> Centre = DamageCentre();
			const FStrikeBox Box = Boxes().Kinds[StrikeKind::Body].At(Body.Motion.Position[0], Body.Motion.Position[1]);
			const float X = Box.X0 + static_cast<float>(Random.Next() & 31u) * (Box.X1 - Box.X0) / 31.0f;
			const float Y = Combat::RandomBetween(Random, -20.0f, (Box.Y1 - Box.Y0) * 0.5f * 0.8f) + Centre[1];
			const std::array<float, 2> Way = {-(Combat::RandomBetween(Random, 0.1f, 0.5f) * FacingX), -1.0f};
			if (FRefinedShot* Shard = LaunchShot(OdinShot::Shard, {X, Y}, Way, 0))
			{
				const auto Speeds = Shard->Speeds();
				Shard->SetStartSpeed(Combat::RandomBetween(Random, Speeds[0], Speeds[1]));
			}
		}
	}

	bool FOdin::Free() const
	{
		return (Body.Motion.ContactFlags & Contact::OutOfView) == 0;
	}

	float FOdin::Shortened(std::size_t Index) const
	{
		float Frames = Parameters.Float(Index);
		if (std::fabs(HitPointShare()) < NoShare)
		{
			Frames *= Parameters.Float(Parameter::LastGaugeRate);
		}
		if (Engaged != nullptr && 400.0f < std::fabs(Body.Motion.Position[0] - Engaged->Body.Motion.Position[0]))
		{
			Frames *= 0.5f;
		}
		return Frames;
	}

	bool FOdin::ChooseAttacking()
	{
		if (Target == nullptr || !Target->CanBeTargeted())
		{
			return false;
		}
		const FTargetMeasure Measure = MeasureTarget(*Target);
		const int32 Chosen = bBalor ? ChooseWithBalor(Measure)
			: (Part == 2 ? ChooseThirdPart(Measure) : ChooseStanding(Measure));
		const auto Bounds = Ranges();
		const float Short = Bounds[1], Middle = Bounds[2], Long = Bounds[3];
		const std::array<float, 2>& Own = Body.Motion.Position;
		switch (Chosen)
		{
		case -1:
			return false;
		case ObjectAction::Walk:
		{
			// From within his short range out to his middle one; from beyond his middle range in to his short one;
			// else right up to it.
			float Distance = Middle;
			if (Short < Measure.Gap)
			{
				Distance = Measure.Gap < Middle ? 0.0f : Short;
			}
			return OrderWalk(Distance, *Target, false);
		}
		case ObjectAction::Jump:
		{
			// Toward it, or away from it within his middle range.
			float Way = FacingX;
			if (Measure.Gap < Middle)
			{
				Way = -Way;
			}
			return OrderJump({Parameters.Float(Parameter::JumpAcross) * static_cast<float>(static_cast<int32>(Way)),
				-Parameters.Float(Parameter::JumpUp)});
		}
		case OdinAction::QuickMove:
			// Past it to his short range beyond it, or to his middle range short of it; with it behind him, his middle
			// range on ahead.
			Point = Own;
			if (!Measure.bBehind)
			{
				Point[0] = Middle < Measure.Gap ? Measure.Place[0] - FacingX * Short
					: Measure.Place[0] + Middle * FacingX;
			}
			else
			{
				Point[0] = Own[0] + Middle * FacingX;
			}
			break;
		case OdinAction::QuickMoveBack:
			// Back his long range; with it behind him, his middle range on ahead of him, or of it.
			Point = Own;
			if (!Measure.bBehind)
			{
				Point[0] = Own[0] - Long * FacingX;
			}
			else if (Middle < Measure.Gap)
			{
				Point[0] = Own[0] + Middle * FacingX;
			}
			else if (59u < Random.Next() % 100u)
			{
				Point[0] = FacingX * Middle + Own[0];
			}
			else
			{
				Point[0] = Measure.Place[0] - FacingX * Middle;
			}
			break;
		case OdinAction::DashPunch:
			Point = {Measure.Place[0] + Long * FacingX, Measure.Place[1]};
			break;
		case OdinAction::Magic:
			// His beams; in his third part soul bullets, or his summons when their wait is out.
			if (Part == 2)
			{
				if (SummonWait == 0)
				{
					SummonWait = Parameters.Int(Parameter::SummonWait);
					MagicKind = 2;
				}
				else
				{
					MagicKind = 1;
				}
			}
			else
			{
				MagicKind = 0;
			}
			break;
		case OdinAction::ChosenMagic:
			// A volley at a target aloft, likelier straight shots at one on the ground.
			if (Engaged == nullptr)
			{
				MagicKind = 3;
			}
			else if (!Engaged->Grounded())
			{
				constexpr int32 Kinds[] = {4, 3};
				constexpr int32 Weights[] = {0x4CCC, 0xB332};
				MagicKind = Combat::WeightedPick(Random, Kinds, Weights, 0xFFFE);
			}
			else
			{
				constexpr int32 Kinds[] = {4, 3};
				constexpr int32 Weights[] = {0xB332, 0x4CCC};
				MagicKind = Combat::WeightedPick(Random, Kinds, Weights, 0xFFFE);
			}
			break;
		case EnemyAction::UseItem:
			// A cure when poisoned; else a healing item, a better one in his third part.
			ItemTimer = Parameters.Int(Parameter::ItemWait);
			ItemToUse = HasEffect(EffectKind::Poison) ? 0x177 : (Variant == 1 ? 0x194 : 0x179);
			break;
		default:
			break;
		}
		Request(static_cast<uint16>(Chosen));
		return true;
	}

	int32 FOdin::ChooseStanding(const FTargetMeasure& Of)
	{
		using namespace OdinAction;
		using ObjectAction::Dash, ObjectAction::Jump, ObjectAction::Turn, ObjectAction::Walk, OdinAction::QuickMove;
		const auto Bounds = Ranges();
		const float Short = Bounds[1], Middle = Bounds[2], Long = Bounds[3];
		const float Far = Parameters.Float(Parameter::FarHeight), Limit = Parameters.Float(Parameter::LimitHeight);
		const float Share = HitPointShare(), Gap = Of.Gap, High = Of.Height;
		Combat::FWeightedChoices Choices;
		const auto Add = [&Choices](std::initializer_list<Combat::FTableChoice> Rows)
		{
			for (const Combat::FTableChoice& Row : Rows)
			{
				Choices.Add(Row.Choice, Row.Weight);
			}
		};
		if (!Of.bBehind)
		{
			if (BallOut == nullptr && Part != 2 && Share <= Parameters.Float(Parameter::BalorFromShare) && BalorWait == 0
				&& Short < Gap)
			{
				Choices.Add(TakeBalor, 0x2FFFD);
			}
			if (Share <= Parameters.Float(Parameter::PunchFromShare) && PunchWait == 0 && Gap < Long && High < Limit)
			{
				Choices.Add(JumpPunch, ChosenAfter == Smash ? Half : ThreeTenths);
			}
			if (Share <= Parameters.Float(Parameter::ItemFromShare) && ItemTimer == 0)
			{
				Choices.Add(EnemyAction::UseItem, HasEffect(EffectKind::Poison) ? EightTenths : ThreeTenths);
			}
			if (Share <= Parameters.Float(Parameter::MagicFromShare) && MagicWait == 0 && Gap < Middle && High < Limit)
			{
				Choices.Add(Magic, 0x4CCC);
			}
			if (Short <= Gap)
			{
				if (Gap < Middle)
				{
					if (Far <= High)
					{
						if (High < Limit)
						{
							Add({{Uppercut, 0x6666}, {QuickMove, 0x3333}, {Walk, 0x2666}, {ChosenMagic, 0x4CCC}});
						}
						else
						{
							Add({{Uppercut, 0x4CCC}, {QuickMove, 0x1999}, {Walk, 0x6666}, {Jump, 0x3333}});
						}
					}
					else
					{
						Add({{DashPunch, 0x6666}, {Combo, 0x4CCC}, {QuickMove, 0x1999}, {ChosenMagic, 0x4CCC}});
					}
				}
				else if (Gap < Long)
				{
					if (Far <= High)
					{
						Add({{DashPunch, 0x3333}, {Combo, 0xCCC}, {Walk, 0x7332}, {QuickMove, 0x3FFF}, {Drop, 0x1999},
							{ChosenMagic, 0x3333}});
					}
					else
					{
						Add({{DashPunch, 0x6666}, {Combo, 0x3333}, {Walk, 0x4CCC}, {QuickMove, 0xCCC}, {Jump, 0x2666},
							{ChosenMagic, 0x3333}});
					}
				}
				else
				{
					Add({{Walk, 0x7FFF}, {Drop, 0x4CCC}, {QuickMove, 0x3333}});
				}
			}
			else if (Far <= High)
			{
				if (Limit <= High)
				{
					Add({{QuickMoveBack, 0x4CCC}, {QuickMove, 0x1999}, {Dash, 0x4CCC}});
				}
				else
				{
					Add({{Uppercut, 0x6666}, {Smash, 0x3333}, {QuickMoveBack, 0x1999}, {QuickMove, 0x1999}, {Dash, 0x3333},
						{ChosenMagic, 0x3333}});
				}
			}
			else
			{
				Add({{Mantle, 0x3333}, {Uppercut, 0x3333}, {Combo, 0x6666}, {Smash, 0x4CCC}, {Drop, 0x1999},
					{Uppercut, 0x1999}, {Pose, 0x3333}, {DashPunch, 0x3333}, {ChosenMagic, 0x3333}, {QuickMove, 0x1999}});
				if (Free())
				{
					Choices.Add(Dash, 0x3333);
				}
			}
			if (Share < 0.4f)
			{
				Add({{DoubleSmash, 0x1999}, {SmashUppercut, 0x1999}, {Pose, 0x1999}});
			}
		}
		else if (Short <= Gap)
		{
			if (Middle <= Gap)
			{
				Add({{Turn, 0x6666}, {Walk, 0x3333}, {Drop, 0x6666}});
			}
			else
			{
				Add({{Turn, 0x7FFF}, {QuickMoveBack, 0x3333}, {Drop, 0x4CCC}});
			}
		}
		else
		{
			Add({{Turn, 0x3333}, {Mantle, 0x3333}, {Dash, 0x4CCC}, {QuickMove, 0xCCC}, {QuickMoveBack, 0x3333}});
		}
		// Never the action he has just ended.
		Choices.Remove(ChosenAfter);
		return Choices.Pick(Random);
	}

	int32 FOdin::ChooseThirdPart(const FTargetMeasure& Of)
	{
		using namespace OdinAction;
		using ObjectAction::Dash, ObjectAction::Idle, ObjectAction::Turn, ObjectAction::Walk;
		const auto Bounds = Ranges();
		const float Short = Bounds[1], Middle = Bounds[2], Long = Bounds[3];
		const float Far = Parameters.Float(Parameter::FarHeight), Limit = Parameters.Float(Parameter::LimitHeight);
		const float Share = HitPointShare(), Gap = Of.Gap, High = Of.Height;
		const uint16 Last = ChosenAfter;
		// After one of his attacks his drop comes into it; a target jumping or falling counts as aloft.
		const bool bAfterAttack = (Mantle <= Last && Last <= Magic) || (BalorSmash <= Last && Last <= Drop);
		const bool bJumping = Engaged != nullptr
			&& (Engaged->Action() == ObjectAction::Jump || Engaged->Action() == ObjectAction::Fall);
		Combat::FWeightedChoices Choices;
		const auto Add = [&Choices](std::initializer_list<Combat::FTableChoice> Rows)
		{
			for (const Combat::FTableChoice& Row : Rows)
			{
				Choices.Add(Row.Choice, Row.Weight);
			}
		};
		if (!Of.bBehind)
		{
			if (Share <= Parameters.Float(Parameter::PunchFromShare) && PunchWait == 0 && Gap < Long && High < Limit)
			{
				Choices.Add(JumpPunch, Last == Smash ? 0x7FFF : 0x4CCC);
			}
			if (Share <= Parameters.Float(Parameter::MagicFromShare) && MagicWait == 0)
			{
				Choices.Add(Magic, 0x3333);
			}
			if (Share <= Parameters.Float(Parameter::ItemFromShare) && ItemTimer == 0)
			{
				Choices.Add(EnemyAction::UseItem, 0x47AD);
			}
			if (Middle <= Gap)
			{
				Add({{Walk, 0x5999}, {Drop, 0x7FFF}, {DashPunch, 0x2666}});
			}
			else if (Far <= High || bJumping)
			{
				if (High < Limit)
				{
					Add({{Uppercut, 0x7FFF}, {Smash, 0x4CCC}, {DashPunch, 0x1999}});
					if (Free())
					{
						Choices.Add(Dash, 0x1999);
					}
					if (bAfterAttack)
					{
						Choices.Add(Drop, 0x1999);
					}
				}
				else if (bJumping)
				{
					Add({{Uppercut, 0x6666}, {DashPunch, 0x1999}, {Smash, 0x1999}});
					if (Free())
					{
						Choices.Add(Dash, 0x3333);
					}
					if (bAfterAttack)
					{
						Choices.Add(Drop, 0x3333);
					}
				}
				else
				{
					Add({{Dash, 0xCCCC}, {Idle, 0x3333}});
				}
			}
			else
			{
				Add({{Combo, 0x4CCC}, {Smash, 0x4CCC}, {DashPunch, 0x3333}, {Drop, 0x1999}, {Uppercut, 0x1999},
					{Pose, 0x3333}});
				if (Free())
				{
					Choices.Add(Dash, 0x6666);
				}
				if (Gap < Short)
				{
					Choices.Add(Mantle, 0x1999);
				}
			}
			if (Share < 0.4f)
			{
				Add({{DoubleSmash, 0x4CCC}, {SmashUppercut, 0x4CCC}, {Pose, 0x3333}});
			}
		}
		else if (Middle <= Gap || Far <= High)
		{
			Add({{Turn, 0xCCCC}, {Drop, 0x3333}});
		}
		else
		{
			Add({{Turn, 0x7FFF}, {Dash, 0x6666}, {Drop, 0x1999}});
			if (Gap < Short)
			{
				// At his last gauge his mantle leads into his jump punch.
				if (NoShare <= std::fabs(Share))
				{
					Choices.Add(Mantle, 0x4CCC);
				}
				else
				{
					Choices.Add(MantlePunch, 0x9999);
				}
			}
		}
		// After his magic, likeliest his drop.
		if (Last == Magic)
		{
			Choices.Add(Drop, 0x17FFE);
		}
		Choices.Remove(Last);
		return Choices.Pick(Random);
	}

	int32 FOdin::ChooseWithBalor(const FTargetMeasure& Of)
	{
		using namespace OdinAction;
		using ObjectAction::Dash, ObjectAction::Jump, ObjectAction::Turn, ObjectAction::Walk;
		const auto Bounds = Ranges();
		const float Short = Bounds[1], Middle = Bounds[2], Long = Bounds[3];
		const float Far = Parameters.Float(Parameter::FarHeight), Limit = Parameters.Float(Parameter::LimitHeight);
		const float Gap = Of.Gap, High = Of.Height;
		if (Of.bBehind)
		{
			constexpr int32 Kinds[] = {Turn, Drop};
			constexpr int32 Weights[] = {0x7FFF, 0x7FFF};
			return Combat::WeightedPick(Random, Kinds, Weights, 0xFFFE);
		}
		// His time with it out, he puts it away, or likelier throws its ball beyond his short range.
		if (BalorWait == 0)
		{
			if (Short < Gap)
			{
				constexpr int32 Kinds[] = {PutBalorAway, ThrowBall};
				constexpr int32 Weights[] = {0x4CCC, 0xB332};
				return Combat::WeightedPick(Random, Kinds, Weights, 0xFFFE);
			}
			return PutBalorAway;
		}
		const auto Chance = [this](uint32 Percent) { return Random.Next() % 100u < Percent; };
		if (SwingWait == 0)
		{
			if (Gap < Middle && High < Limit && Chance(30))
			{
				return ShortSwing;
			}
			if (Gap < Long && High < Far && Chance(30))
			{
				return LongSwing;
			}
		}
		if (Short <= Gap)
		{
			if (Middle <= Gap)
			{
				if (Gap < Long)
				{
					constexpr int32 Kinds[] = {Walk, Jump, Drop};
					constexpr int32 Weights[] = {0x6666, 0x3333, 0x6666};
					return Combat::WeightedPick(Random, Kinds, Weights, 0xFFFF);
				}
				return Drop;
			}
			if (Far <= High)
			{
				constexpr int32 Kinds[] = {BalorKeep, Walk, Jump, Drop, ThrowBall};
				constexpr int32 Weights[] = {0x4CCC, 0x4CCC, 0x1999, 0x3333, 0x1999};
				return Combat::WeightedPick(Random, Kinds, Weights, 0xFFFD);
			}
			constexpr int32 Kinds[] = {BalorSmash, BalorKeep, BalorThrow, Walk, Jump, Drop, ThrowBall};
			constexpr int32 Weights[] = {0x4CCC, 0x3333, 0x1999, 0x1999, 0x1999, 0x4CCC, 0x1999};
			return Combat::WeightedPick(Random, Kinds, Weights, 0x1332F);
		}
		if (Far <= High)
		{
			constexpr int32 Kinds[] = {BalorSmash, BalorKeep, Dash, ThrowBall};
			constexpr int32 Weights[] = {0x6666, 0x4CCC, 0x4CCC, 0x1999};
			return Combat::WeightedPick(Random, Kinds, Weights, 0x11997);
		}
		constexpr int32 Kinds[] = {BalorSmash, BalorKeep, BalorThrow, Absorb, Dash, Drop, ThrowBall};
		constexpr int32 Weights[] = {0x4CCC, 0x3333, 0x3333, 0x2666, 0x1999, 0x3333, 0x2666};
		return Combat::WeightedPick(Random, Kinds, Weights, 0x14CCA);
	}

	void FOdin::DressShot(int32 Kind, FShotLook& Look)
	{
		using namespace OdinShot;
		const auto Own = [this, &Look]()
		{
			Look = FShotLook{};
			Look.Animations = &Animations;
		};
		const auto Common = [this, &Look]()
		{
			Look = FShotLook{};
			Look.Animations = Objects != nullptr ? Objects->EffectAnimations() : nullptr;
		};
		const auto Scaled = [&Look](float Scale) { Look.Scale = std::array<float, 2>{Scale, Scale}; };
		const auto Frames = [this](std::size_t Index) { return static_cast<int32>(Parameters.Float(Index)); };
		switch (Kind)
		{
		case Beam:
			// Homing on his target a while; then a bolt (its own class's).
			Own();
			Look.Poses[1] = 0x5A;
			Look.Poses[3] = 0x54;
			Look.Poses[4] = 0x55;
			Look.Poses[7] = 0x55;
			Look.Homing.Target = Engaged;
			Look.Homing.Wait = Frames(Parameter::BeamHomingWait);
			Look.Homing.Steer = Frames(Parameter::BeamHomingFrames);
			Look.Homing.Turn = Parameters.Float(Parameter::BeamTurn);
			return;
		case BeamBolt:
			Own();
			Look.Poses[3] = 0x57;
			Look.Poses[4] = 0x58;
			Look.Poses[7] = 0x58;
			return;
		case Volley:
			Own();
			Look.Poses[2] = 0x5A;
			Look.Poses[3] = 0x54;
			Look.Poses[4] = 0x55;
			Look.Poses[7] = 0x55;
			return;
		case Straight:
			Own();
			Look.Poses[2] = 0x5A;
			Look.Poses[3] = 0x57;
			Look.Poses[4] = 0x58;
			Look.Poses[7] = 0x58;
			return;
		case SoulBullet:
			Common();
			Look.Poses[2] = static_cast<int32>(Random.Next() & 1u) | 0x78;
			Look.Poses[3] = static_cast<int32>(Random.Next() & 1u) | 0x7A;
			Look.Poses[4] = static_cast<int32>(Random.Next() & 1u) | 0x7C;
			Look.Poses[6] = static_cast<int32>(Random.Next() & 1u) | 0x7C;
			Look.Poses[7] = static_cast<int32>(Random.Next() & 1u) | 0x7C;
			Look.Homing.Target = Engaged;
			Look.Homing.Wait = Frames(Parameter::SoulHomingWait);
			Look.Homing.Steer = Frames(Parameter::SoulHomingFrames);
			Look.Homing.Turn = Parameters.Float(Parameter::SoulTurn);
			Scaled(Parameters.Float(Parameter::SoulScale));
			return;
		case Ball:
		case StruckBall:
			// Bouncing (struck back, it no longer bounces) until it lands.
			Own();
			Look.Poses[3] = 0x9D;
			Look.Bounce.Bounces = Kind == StruckBall ? 0 : Frames(Parameter::BallBounces);
			Look.Bounce.Across = Parameters.Float(Parameter::BallAcross);
			Look.Bounce.Up = Parameters.Float(Parameter::BallUp);
			Look.Bounce.bLands = true;
			if (Kind == Ball)
			{
				Look.ReflectKind = StruckBall;
			}
			return;
		case Shock:
			Common();
			Look.Poses[3] = static_cast<int32>(Random.Next() & 1u) + 0x2B;
			Scaled(2.5f);
			return;
		case ShockWave:
			Common();
			Look.Poses[3] = static_cast<int32>(Random.Next() & 1u) + 0x37;
			Scaled(1.5f);
			return;
		case UpperWave:
			Common();
			Look.Poses[3] = 0x8E;
			Scaled(Parameters.Float(Parameter::UpperWaveScale));
			return;
		case OdinShot::Wind:
			Common();
			Look.Poses[3] = 0x72;
			Scaled(Parameters.Float(Parameter::KeepWindScale));
			return;
		case Shard:
		{
			// One of seven pieces, each with its pair.
			constexpr int32 Weights[] = {0x1999, 0x1999, 0x1999, 0x1999, 0x1999, 0x1999, 0x1999};
			const int32 Piece = Combat::WeightedPick(Random, ShardPoses, Weights, 0xB32F);
			Own();
			Look.Poses[3] = Piece;
			Look.Poses[7] = Piece + 1;
			return;
		}
		default:
			return;
		}
	}

	void FOdin::ShotLoosed(FRefinedShot& Shot)
	{
		// He keeps hold of the Balor's ball while it rolls.
		if (Shot.Kind() == OdinShot::Ball)
		{
			BallOut = &Shot;
		}
	}

	void FOdin::Shake(float Size, float Decay, int32 Frames)
	{
		if (Objects != nullptr)
		{
			Objects->Camera().Sequence.Shake.Queue(ECameraShakeAxis::Vertical, {0.0f, Size, Size, Decay, Frames});
		}
	}

	bool FOdin::TakeStrikeEvent()
	{
		constexpr uint32 StrikeEvent = 1u << 5;
		if ((BodyEvents.Flags & StrikeEvent) == 0)
		{
			return false;
		}
		BodyEvents.Flags &= ~StrikeEvent;
		return true;
	}

	void FOdin::BalorFrame()
	{
		ObjectFlags[0] |= Object::Twenty;
		ObjectFlags[1] |= Object1::Weightless | Object1::RefusesStagger | Object1::RefusesDown;
	}

	void FOdin::OnStrike()
	{
		if (Action() == OdinAction::Combo)
		{
			Shake(17.5f, 0.7f, 20);
		}
	}

	void FOdin::OnDropLanding()
	{
		Shake(8.0f, 0.9f, 48);
	}
}
