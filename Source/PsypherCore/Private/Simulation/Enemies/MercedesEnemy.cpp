#include "Simulation/Enemies/MercedesEnemy.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Effects/Phozons.h"
#include "Simulation/Effects/StageEffects.h"
#include "Simulation/Enemies/ElfCaster.h"
#include "Simulation/Enemies/ElfHunter.h"
#include "Simulation/Enemies/ElfKnight.h"
#include "Simulation/Enemies/MercedesEnemyParameters.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"

#include <algorithm>
#include <vector>

namespace Psypher
{
	using namespace ObjectFlags;
	namespace Parameter = MercedesEnemyParameter;

	namespace
	{
		/** Her zones about her: where enough phozons start her drawing them in, and where any keep her at it. */
		constexpr std::array<float, 4> Zones[] = {{-600.0f, -600.0f, 600.0f, 600.0f},
			{-1800.0f, -1800.0f, 1800.0f, 1800.0f}};
		/** The common effects' puff of her dash and her kick back, and the first of her flight's four powders. */
		constexpr int32 KickPuff = 0x274, FirstPowder = 0x26E;

		/** One draw among choices by their weights, over their total. */
		template <std::size_t Count>
		int32 Pick(Simulation::FMersenneTwister& Random, const int32 (&Choices)[Count], const int32 (&Weights)[Count])
		{
			uint32 Total = 0;
			for (const int32 Weight : Weights)
			{
				Total += static_cast<uint32>(Weight);
			}
			return Combat::WeightedPick(Random, Choices, Weights, Total);
		}

		/** A pose of hers by whether she flies (-1: none of that form). */
		int32 ByFlight(bool bFlying, int32 Aloft, int32 Ground)
		{
			return bFlying ? Aloft : Ground;
		}
	}

	FMercedesEnemy::FMercedesEnemy(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom)
		: FRefinedEnemy(BodyAnimations, InParameters, InRandom)
	{
		ObjectType = Type;
		// The factory's set-up: her height aloft, within a spread of none.
		Height = Parameters.Float(Parameter::FlightHeight) + Combat::RandomBetween(Random, -0.0f, 0.0f);
	}

	void FMercedesEnemy::ClassSetUp()
	{
		FRefinedEnemy::ClassSetUp();
		if (Objects != nullptr)
		{
			Objects->Phozons().SetDamper(*this);
		}
	}

	int32 FMercedesEnemy::MapAnimation(int32 Request)
	{
		const int32 Current = BodySprite.Animation;
		const bool F = bFlying;
		switch (Request)
		{
		case 10000: return ByFlight(F, 0x5C, 3);
		case 10001: return 0xAC;
		case 10002: return ByFlight(F, 0x68, 0x2C);
		case 10003: return ByFlight(F, 0x67, 0x2B);
		case 10004: return ByFlight(F, 0x69, 0x2D);
		case 10005:
			// Struck: by the pose she was struck in, or (on the ground) how far into her pose she was.
			if (static_cast<uint32>(Current - 0x2B) < 2u)
			{
				return ByFlight(F, 0x6A, 0x2E);
			}
			if (!F && 24.0f < BodySprite.Time)
			{
				return 0x30;
			}
			return ByFlight(F, 0x6B, 0x2F);
		case 10009: return ByFlight(F, 0x5C, -1);
		case 10010: return ByFlight(F, 0x6A, -1);
		case 10013: return ByFlight(F, 0x6C, -1);
		case 10014: return ByFlight(F, 0x6D, -1);
		case 10015: return ByFlight(F, 0x6E, -1);
		case 10016: return Grounded() ? 0x40 : 0x47;
		case 10017: return Current == 0x47 ? 0x48 : 0x43;
		case 10018: return 0x44;
		case 10019: return 0x57;
		case 10020: return Current == 0x85 ? 0x86 : (Current == 0x88 ? 0x89 : 0x45);
		case 10021: return 0xAD;
		case 10022: return 0xAE;
		case 10023: return 0xAF;
		case 10028: return 0xB0;
		case 10029: return 0xB1;
		case 10031: return 0x11;
		case 10032: return 0x12;
		case 10033: return 0x13;
		case 10034: return 0x15;
		case 10042: return 0x49;
		case 10043: return 0x4A;
		case 10044: return 0x4B;
		case 10045: return 0x4C;
		case 10047: return ByFlight(F, 0xA3, 0x98);
		case 10049: return 0xAC;
		case 10050:
		case 10061: return 0xAB;
		case 10052: return 0x85;
		case 10053:
		case 10054: return 0x86;
		case 10055: return 0x88;
		case 10056:
		case 10057: return 0x89;
		case 10058: return 0xD;
		case 10059: return 0xE;
		case 10060: return 0x10;
		case 10062: return 6;
		case 10064: return ByFlight(F, 0x77, 0x19);
		case 10065: return ByFlight(F, 0x78, 0x1A);
		case 10066: return ByFlight(F, 0x79, 0x1B);
		case 10070: return 0xC1;
		case 10071: return 0xC2;
		case 10072: return 0xC3;
		case 10073: return 0xBE;
		case 10074: return 0xBF;
		case 10075: return 0xC0;
		case 10076: return 0xC4;
		case 10077: return 0xC5;
		case 10078: return 0xC6;
		case 10080: return 0xC7;
		case 20000: return 0xB7;
		case 20001: return 0xB9;
		case 20012: return ByFlight(F, 0xD1, 0xCE);
		case 20013: return ByFlight(F, 0xA3, 0x98);
		case 20014: return ByFlight(F, 0xA4, 0x99);
		case 20015: return 0xA5;
		case 20016: return ByFlight(F, 0xA6, 0x9B);
		default: return -1;
		}
	}

	std::array<float, 4> FMercedesEnemy::Ranges() const
	{
		return {Parameters.Float(Parameter::RangeNearest), Parameters.Float(Parameter::RangeShort),
			Parameters.Float(Parameter::RangeMiddle), Parameters.Float(Parameter::RangeLong)};
	}

	FMoveSpeeds FMercedesEnemy::WalkSpeeds() const
	{
		if (bFlying)
		{
			return {Parameters.Float(Parameter::AloftMoveSpeed), Parameters.Float(Parameter::AloftMoveGain),
				Parameters.Float(Parameter::AloftMoveSlowing)};
		}
		return {Parameters.Float(Parameter::MoveSpeed), Parameters.Float(Parameter::MoveGain),
			Parameters.Float(Parameter::MoveSlowing)};
	}

	FMoveSpeeds FMercedesEnemy::RunSpeeds() const
	{
		if (bFlying)
		{
			return {Parameters.Float(Parameter::AloftRunSpeed), Parameters.Float(Parameter::AloftRunGain),
				Parameters.Float(Parameter::AloftRunSlowing)};
		}
		return FRefinedEnemy::RunSpeeds();
	}

	std::array<float, 2> FMercedesEnemy::DashSpeed() const
	{
		return {Parameters.Float(Parameter::DashSpeed), 0.0f};
	}

	std::array<float, 2> FMercedesEnemy::DashSlowing() const
	{
		return {Parameters.Float(Parameter::DashSlowing), 0.0f};
	}

	const std::array<float, 4>* FMercedesEnemy::Zone(int32 Index) const
	{
		return static_cast<uint32>(Index) < 2u ? &Zones[Index] : nullptr;
	}

	int32 FMercedesEnemy::IdleChoiceFrames(uint16) const
	{
		return static_cast<int32>(Parameters.Float(bFlying ? Parameter::AloftIdleFrames : Parameter::IdleFrames));
	}

	float FMercedesEnemy::FriendsFrom() const
	{
		return Parameters.Float(Parameter::CallFrom);
	}

	int32 FMercedesEnemy::FriendsEvery() const
	{
		return static_cast<int32>(Parameters.Float(Parameter::CallEvery));
	}

	int32 FMercedesEnemy::FriendsMost() const
	{
		return static_cast<int32>(Parameters.Float(Parameter::CallMost));
	}

	void FMercedesEnemy::BringInFriends(int32 Count)
	{
		if (Objects == nullptr)
		{
			return;
		}
		// Each an elf soldier (a knight likeliest, a caster least) from either edge of the view at random, made the
		// stage's reach (give or take 60) from the camera and walking in from that edge.
		const FStageCameraPose& Camera = Objects->Camera().Pose();
		const FStageCameraLayout* Layout = StageLayout();
		const float Reach = Layout != nullptr ? Layout->StageReach : 0.0f;
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const float Side = Random.Next() % 100u < 50u ? -1.0f : 1.0f;
			constexpr int32 Kinds[] = {FElfKnight::Type, FElfHunter::Type, FElfCaster::Type};
			constexpr int32 Weights[] = {0x9999, 0x4CCC, 0x1999};
			const int32 Kind = Pick(Random, Kinds, Weights);
			const float Off = Combat::RandomBetween(Random, -60.0f, 60.0f);
			const std::array<float, 2> Place = {Camera.X - Side * (Off + Reach), Camera.Y};
			if (FRefinedEnemy* Friend = Objects->Summon(Kind, 0, *this, Place, Side))
			{
				Friend->EnterFromViewEdge(Side, 2);
			}
		}
	}

	void FMercedesEnemy::ActionChanging(uint16 Next)
	{
		// A dash takes her out of the air (a puff of it as she goes), and so does a down.
		if (Next == ObjectAction::Dash)
		{
			bFlying = false;
			if (FStageEffect* Puff = RaiseCommonEffect(KickPuff))
			{
				Puff->Place = DamageCentre();
				Puff->Direction = {-FacingX, 0.0f};
				Puff->Layer = 2;
			}
		}
		else if (Next == ObjectAction::Down)
		{
			bFlying = false;
		}
	}

	void FMercedesEnemy::AfterStep()
	{
		// Aloft and alive, her wings' powder every few frames of the game's count.
		if (!bFlying || HitPoints == 0 || Objects == nullptr)
		{
			return;
		}
		const uint32 Every = static_cast<uint32>(Parameters.Float(Parameter::PowderEvery));
		if (Objects->FrameCount() % Every != 0)
		{
			return;
		}
		const int32 Look = static_cast<int32>(Random.Next() & 3u);
		if (FStageEffect* Powder = RaiseCommonEffect(FirstPowder + Look))
		{
			Powder->Place = DamageCentre();
			Powder->Direction = {FacingX, 0.0f};
			Powder->Layer = 2;
		}
	}

	void FMercedesEnemy::DressShot(int32 Kind, FShotLook& Look)
	{
		using namespace MercedesEnemyShot;
		// In the common effects; each shot she looses spends its share of her energy (never above 100).
		const auto Common = [this, &Look](int32 Second, int32 Flying, int32 Ending)
		{
			Look = FShotLook{};
			Look.Animations = Objects != nullptr ? Objects->EffectAnimations() : nullptr;
			Look.Poses[2] = Second;
			Look.Poses[3] = Flying;
			Look.Poses[4] = Ending;
			Look.Poses[6] = Ending;
			Look.Poses[7] = Ending;
		};
		std::size_t Cost = 0;
		switch (Kind)
		{
		case Bolt:
			Common(0x248, 0x243, 0x24A);
			Cost = Parameter::BoltEnergy;
			break;
		case PowerBolt:
			Common(0x249, 0x246, 0x24B);
			Cost = Parameter::PowerEnergy;
			break;
		case SpreadBolt:
			Common(0x24E, 0x24C, 0x250);
			Cost = Parameter::SpreadEnergy;
			break;
		case MercedesEnemyShot::Burst:
			Common(0x24F, 0x24D, 0x251);
			Look.Poses[8] = 0x251;
			Cost = Parameter::BurstEnergy;
			break;
		case Hunter:
		case MercedesEnemyShot::BigHunter:
		{
			// Homing on the target she is set on after a while.
			const bool bLarge = Kind == MercedesEnemyShot::BigHunter;
			Common(bLarge ? 0x256 : 0x255, bLarge ? 0x254 : 0x253, bLarge ? 0x258 : 0x257);
			Look.Homing.Target = Engaged;
			Look.Homing.Wait = static_cast<int32>(Parameters.Float(bLarge ? Parameter::BigHunterWait
				: Parameter::HunterWait));
			Look.Homing.Turn = Parameters.Float(bLarge ? Parameter::BigHunterTurn : Parameter::HunterTurn);
			Cost = bLarge ? Parameter::BigHunterEnergy : Parameter::HunterEnergy;
			break;
		}
		case StreamFlame:
		{
			// The stream's first flame, which looses the rest toward the target she is set on.
			Common(-1, -1, -1);
			Look.Poses[3] = static_cast<int32>(Random.Next() & 1u) + 0x261;
			FShotLook::FFlameStream& Stream = Look.Stream;
			Stream.Target = Engaged;
			Stream.Index = 0;
			Stream.Count = static_cast<int32>(Parameters.Float(Parameter::StreamFlames));
			Stream.Every = static_cast<int32>(Parameters.Float(Parameter::StreamEvery));
			Stream.Apart = Parameters.Float(Parameter::StreamApart);
			Stream.Growth = Parameters.Float(Parameter::StreamGrowth);
			Stream.Turn = Parameters.Float(Parameter::StreamTurn);
			Stream.TurnsFrom = static_cast<int32>(Parameters.Float(Parameter::StreamTurnsFrom));
			Cost = Parameter::StreamEnergy;
			break;
		}
		case BlazeFlame:
			Common(-1, -1, -1);
			Look.Poses[3] = static_cast<int32>(Random.Next() & 1u) + 0x263;
			Cost = Parameter::BlazeEnergy;
			break;
		case Laser:
		case BigLaser:
			Common(-1, -1, -1);
			Look.Poses[3] = static_cast<int32>(Random.Next() & 1u) | (Kind == BigLaser ? 0x26A : 0x268);
			Cost = Kind == BigLaser ? Parameter::BigLaserEnergy : Parameter::LaserEnergy;
			break;
		case Grenade:
		case BigGrenade:
		{
			Common(-1, -1, -1);
			Look.Poses[2] = static_cast<int32>(Random.Next() & 1u) | 0x42;
			Look.Poses[3] = static_cast<int32>(Random.Next() & 1u) | 0x44;
			Look.Poses[4] = static_cast<int32>(Random.Next() & 1u) | 0x46;
			Look.Poses[7] = static_cast<int32>(Random.Next() & 1u) | 0x46;
			Cost = Kind == BigGrenade ? Parameter::BigGrenadeEnergy : Parameter::GrenadeEnergy;
			break;
		}
		default:
			return;
		}
		Energy = std::min(100.0f, Parameters.Float(Cost) * -0.01f * 100.0f + Energy);
	}

	int32 FMercedesEnemy::PhozonsAbout(int32 Index) const
	{
		if (Objects == nullptr)
		{
			return 0;
		}
		return Objects->Phozons().CountIn(PlacedZone(Index).value_or(FStrikeBox{}));
	}

	bool FMercedesEnemy::AbsorbDone(uint32) const
	{
		return PhozonsAbout(1) < static_cast<int32>(Parameters.Float(Parameter::AbsorbStayCount));
	}

	bool FMercedesEnemy::ChooseAttacking()
	{
		if (Engaged == nullptr || !Engaged->CanBeTargeted())
		{
			return false;
		}
		const FTargetMeasure Of = MeasureTarget(*Engaged);
		const auto Bounds = Ranges();
		const bool bGrounded = Grounded();
		int32 Chosen = -1;
		if (Energy <= 0.0f)
		{
			// Her crossbow spent: her reload; but near her target, a walk or a dash first (on the ground) or a walk
			// (aloft).
			Chosen = MercedesEnemyAction::Reload;
			if (Of.Gap <= Bounds[0])
			{
				constexpr int32 Walk = ObjectAction::Walk, Dash = ObjectAction::Dash, Reload = MercedesEnemyAction::Reload;
				if (bFlying)
				{
					constexpr int32 Choices[] = {Walk, Reload};
					constexpr int32 Weights[] = {0xB332, 0x4CCC};
					Chosen = Pick(Random, Choices, Weights);
				}
				else
				{
					constexpr int32 Choices[] = {Walk, Dash, Reload};
					constexpr int32 Weights[] = {0x4CCC, 0x4CCC, 0x4CCC};
					Chosen = Pick(Random, Choices, Weights);
				}
			}
		}
		else if (static_cast<int32>(Parameters.Float(Parameter::AbsorbStartCount)) <= PhozonsAbout(0))
		{
			Chosen = EnemyAction::AbsorbPhozons;
		}
		else
		{
			// A skill, else an item, else her moves aloft or on the ground.
			if (MaySpendPhozons())
			{
				Chosen = ChooseSkill(Of, bGrounded);
			}
			if (Chosen < 0 && ItemWait == 0)
			{
				Chosen = ChooseItem(Of, bGrounded);
			}
			if (Chosen < 0)
			{
				Chosen = bFlying ? ChooseAloft(Of) : ChooseOnGround(Of, bGrounded);
			}
		}
		if (Chosen == -1)
		{
			return false;
		}
		if (Chosen == ObjectAction::Walk)
		{
			return WalkChosen(Of);
		}
		Point = Of.Centre;
		Request(static_cast<uint16>(Chosen));
		return true;
	}

	bool FMercedesEnemy::WalkChosen(const FTargetMeasure& Of)
	{
		const auto Bounds = Ranges();
		const float Short = Bounds[1], Middle = Bounds[2], Long = Bounds[3];
		// Aloft, ahead of a target near her and no higher than her height, seven in ten across to her middle range.
		if (!Of.bBehind && bFlying && Of.Gap <= Short && Height <= Of.Height && Random.Next() % 100u <= 69u)
		{
			return OrderMoveTo({Body.Motion.Position[0] + Middle * FacingX, Body.Motion.Position[1]}, true);
		}
		// Near it, away to between her middle and long ranges; else up to her short range, or right up within it.
		float Distance = 0.0f;
		if (Of.Gap <= Short)
		{
			Distance = Combat::RandomBetween(Random, Middle, Long);
		}
		else
		{
			Distance = Middle > Of.Gap ? 0.0f : Short;
		}
		return OrderWalk(Distance, *Engaged, false);
	}

	int32 FMercedesEnemy::ChooseSkill(const FTargetMeasure& Of, bool bGrounded) const
	{
		using namespace MercedesEnemyAction;
		if (!bFlying && !bGrounded)
		{
			return -1;
		}
		const auto Bounds = Ranges();
		const float Nearest = Bounds[0], Short = Bounds[1], Middle = Bounds[2], Long = Bounds[3];
		const float Far = Parameters.Float(Parameter::FarHeight), Limit = Parameters.Float(Parameter::LimitHeight);
		if (Limit < Of.Height || Of.bBehind || Of.Gap < Nearest)
		{
			return -1;
		}
		std::vector<int32> Skills;
		// A small skill or a large one, as she has the phozons.
		const auto Offer = [this, &Skills](int32 Skill)
		{
			const bool bLarge = (Skill & 1) == 0;
			const int32 Needed = static_cast<int32>(Parameters.Float(bLarge ? Parameter::SkillCostLarge
				: Parameter::SkillCostSmall));
			if (-1 < Needed && Needed <= PhozonsTaken)
			{
				Skills.push_back(Skill);
			}
		};
		if (Short <= Of.Gap)
		{
			if (Middle <= Of.Gap)
			{
				if (Long <= Of.Gap)
				{
					return -1;
				}
				Offer(Hunters);
				Offer(BigHunter);
				Offer(FlameStream);
				if (Of.Height < Far)
				{
					Offer(Burst);
				}
			}
			else
			{
				for (const int32 Skill : {Spread, Burst, FlameStream, Blaze, Laser, BigLaser})
				{
					Offer(Skill);
				}
				if (HeightAboveFloor() < Middle && Of.AboveFloor < Short)
				{
					Offer(Grenade);
					Offer(BigGrenade);
				}
			}
		}
		else
		{
			if (Far <= Of.Height)
			{
				return -1;
			}
			Offer(Blaze);
			Offer(Laser);
			Offer(BigLaser);
		}
		if (Skills.empty())
		{
			return -1;
		}
		return Skills[Random.Next() % static_cast<uint32>(Skills.size())];
	}

	int32 FMercedesEnemy::ChooseItem(const FTargetMeasure& Of, bool bGrounded)
	{
		if (!bGrounded)
		{
			return -1;
		}
		const auto Bounds = Ranges();
		// The phozon jar always; badly hurt, now and then three heals; ahead between her short and long ranges, the mist,
		// the smoke and the stones.
		std::vector<int32> Items = {0x18E};
		if (HitPointShare() <= 0.3f && Random.Next() % 100u < 30u)
		{
			Items.push_back(9);
			Items.push_back(0xB);
			Items.push_back(0xD);
		}
		if (!Of.bBehind && Bounds[1] < Of.Gap && Of.Gap < Bounds[3])
		{
			Items.push_back(0x179);
			Items.push_back(0x18A);
			Items.push_back(0x18C);
		}
		ItemToUse = Items[Random.Next() % static_cast<uint32>(Items.size())];
		return EnemyAction::UseItem;
	}

	int32 FMercedesEnemy::ChooseAloft(const FTargetMeasure& Of)
	{
		using namespace MercedesEnemyAction;
		const auto Bounds = Ranges();
		const float Nearest = Bounds[0], Middle = Bounds[2];
		const float Limit = Parameters.Float(Parameter::LimitHeight);
		constexpr int32 Walk = ObjectAction::Walk, Guard = ObjectAction::Guard, Dash = ObjectAction::Dash;
		const bool bBelow = 0.0f < Of.Below;
		// Behind her, a turn; a target below her while she has strayed from her height, her height again.
		if (Of.bBehind)
		{
			return ObjectAction::Turn;
		}
		if (bBelow)
		{
			const float Above = HeightAboveFloor() - Height;
			if (30.0f < std::fabs(Above))
			{
				return EnemyAction::FloatToHeight;
			}
		}
		if (Of.Gap < Nearest)
		{
			const int32 Choices[] = {Walk, Flight, Dash};
			const int32 Weights[] = {0x7FFF, bBelow ? 0x7FFF : 0, bBelow ? 0x4CCC : 0};
			return Pick(Random, Choices, Weights);
		}
		if (Middle <= Of.Gap)
		{
			if (!bBelow)
			{
				return Walk;
			}
			constexpr int32 Choices[] = {Walk, Flight};
			constexpr int32 Weights[] = {0xCCCC, 0x3333};
			return Pick(Random, Choices, Weights);
		}
		if (Of.Height <= Limit)
		{
			constexpr int32 Choices[] = {Bolts, PowerBolt, Walk, Guard};
			constexpr int32 Weights[] = {0x6666, 0x4CCC, 0x3333, 0x3333};
			return Pick(Random, Choices, Weights);
		}
		if (!bBelow)
		{
			constexpr int32 Choices[] = {Walk, Guard};
			constexpr int32 Weights[] = {0xE665, 0x1999};
			return Pick(Random, Choices, Weights);
		}
		constexpr int32 Choices[] = {Walk, Guard, Flight};
		constexpr int32 Weights[] = {0x9999, 0x1999, 0x3333};
		return Pick(Random, Choices, Weights);
	}

	int32 FMercedesEnemy::ChooseOnGround(const FTargetMeasure& Of, bool bGrounded)
	{
		using namespace MercedesEnemyAction;
		if (!bGrounded)
		{
			return -1;
		}
		const auto Bounds = Ranges();
		const float Nearest = Bounds[0], Short = Bounds[1], Middle = Bounds[2], Long = Bounds[3];
		const float Far = Parameters.Float(Parameter::FarHeight), Limit = Parameters.Float(Parameter::LimitHeight);
		constexpr int32 Walk = ObjectAction::Walk, Guard = ObjectAction::Guard, Dash = ObjectAction::Dash,
			Turn = ObjectAction::Turn;
		if (Of.bBehind)
		{
			if (Nearest <= Of.Gap)
			{
				return Turn;
			}
			constexpr int32 Choices[] = {Turn, Dash};
			constexpr int32 Weights[] = {0x9999, 0x6666};
			return Pick(Random, Choices, Weights);
		}
		if (Short <= Of.Gap)
		{
			if (Middle <= Of.Gap)
			{
				if (Long <= Of.Gap)
				{
					constexpr int32 Choices[] = {Walk, Flight};
					constexpr int32 Weights[] = {0xB332, 0x4CCC};
					return Pick(Random, Choices, Weights);
				}
				constexpr int32 Choices[] = {Walk, Guard, Flight};
				constexpr int32 Weights[] = {0x9999, 0x1999, 0x4CCC};
				return Pick(Random, Choices, Weights);
			}
			if (Limit < Of.Height)
			{
				constexpr int32 Choices[] = {Walk, Guard, Flight};
				constexpr int32 Weights[] = {0x6666, 0x4CCC, 0x4CCC};
				return Pick(Random, Choices, Weights);
			}
			if (Of.Height <= Far)
			{
				constexpr int32 Choices[] = {Bolts, PowerBolt, Guard};
				constexpr int32 Weights[] = {0x9999, 0x4CCC, 0x1999};
				return Pick(Random, Choices, Weights);
			}
			constexpr int32 Choices[] = {Bolts, PowerBolt, Guard, Flight};
			constexpr int32 Weights[] = {0x7FFF, 0x4CCC, 0x3333, 0x1999};
			return Pick(Random, Choices, Weights);
		}
		if (Of.Height <= Limit)
		{
			constexpr int32 Choices[] = {Bolts, PowerBolt, Dash, Guard, Slide};
			constexpr int32 Weights[] = {0x4CCC, 0x3333, 0x6666, 0x1999, 0x1999};
			return Pick(Random, Choices, Weights);
		}
		constexpr int32 Choices[] = {Walk, Dash, Guard, Flight};
		constexpr int32 Weights[] = {0x6666, 0x4CCC, 0x3333, 0x3333};
		return Pick(Random, Choices, Weights);
	}
}
