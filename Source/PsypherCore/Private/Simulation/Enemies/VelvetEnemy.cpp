#include "Simulation/Enemies/VelvetEnemy.h"

#include "Simulation/Combat/BossGauge.h"
#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Effects/Phozons.h"
#include "Simulation/Effects/StageEffects.h"
#include "Simulation/Enemies/VelvetEnemyParameters.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"

#include <vector>

namespace Psypher
{
	using namespace ObjectFlags;
	namespace Parameter = VelvetEnemyParameter;

	namespace
	{
		/** Her poses by the request each answers (those that hang on her pose or her place are her map's own). */
		struct FPose
		{
			int32 Request, Animation;
		};
		constexpr FPose Poses[] = {
			{10000, 3}, {10001, 0x9A}, {10002, 0x17}, {10003, 0x16}, {10004, 0x18}, {10017, 0x31}, {10018, 0x32},
			{10019, 0x3F}, {10021, 0x9B}, {10022, 0x9C}, {10023, 0x9D}, {10028, 0x9E}, {10029, 0xA0}, {10032, 0x11},
			{10033, 0x13}, {10042, 0x46}, {10043, 0x47}, {10044, 0x48}, {10045, 0x49}, {10047, 0x58}, {10049, 0x9A},
			{10050, 0xA7}, {10051, 0xA8}, {10052, 0x20}, {10053, 0x21}, {10054, 0x23}, {10055, 0x24}, {10056, 0x25},
			{10057, 0x27}, {10058, 0xA2}, {10059, 0xA3}, {10060, 0xA5}, {10061, 0xA7}, {10062, 0x1C}, {10064, 0xC5},
			{10065, 0xC6}, {10066, 0xC7}, {10070, 0xB6}, {10071, 0xB7}, {10072, 0xB8}, {10073, 0xB9}, {10074, 0xBA},
			{10075, 0xBB}, {10076, 0xBC}, {10077, 0xBD}, {10078, 0xBE}, {10080, 0xB5}, {20000, 0xAC}, {20001, 0xAE},
		};
		/** Her zones about her: where enough phozons start her drawing them in, and where any keep her at it. */
		constexpr std::array<float, 4> Zones[] = {{-600.0f, -600.0f, 600.0f, 600.0f},
			{-1800.0f, -1800.0f, 1800.0f, 1800.0f}};
		/** Her own effect on a body her chain seizes. */
		constexpr int32 SeizedEffect = 0xFF;

		/** One draw among choices by their weights, over their total, as her tables draw. */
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
	}

	FVelvetEnemy::FVelvetEnemy(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom)
		: FRefinedEnemy(BodyAnimations, InParameters, InRandom)
	{
		ObjectType = Type;
		// Her gauges recover from her flinches and downs, on any difficulty.
		bGaugesRecover = true;
		// The factory's set-up: her height within a spread of none.
		Height = 100.0f + Combat::RandomBetween(Random, -0.0f, 0.0f);
	}

	void FVelvetEnemy::ClassSetUp()
	{
		FRefinedEnemy::ClassSetUp();
		if (Objects != nullptr)
		{
			Objects->Phozons().SetDamper(*this);
		}
	}

	int32 FVelvetEnemy::MapAnimation(int32 Request)
	{
		const int32 Current = BodySprite.Animation;
		switch (Request)
		{
		case 10005:
			// Struck: by the pose she was struck in, or how far into her pose she was.
			if ((Current & ~1) == 0x16)
			{
				return 0x19;
			}
			return BodySprite.Time <= 24.0f ? 0x1A : 0x1B;
		case 10016:
			return Grounded() ? 0x2E : 0x35;
		case 10020:
			return Current == 0x20 ? 0x21 : (Current == 0x24 ? 0x25 : 0x33);
		case 10031:
		{
			constexpr int32 FromRun[] = {0x12, 0x12, 0x10, 0x12};
			return static_cast<uint32>(Current - 0x10) < 4u ? FromRun[Current - 0x10] : 0x10;
		}
		case 10034:
			return static_cast<uint32>(Current - 0x46) < 3u ? 0x4A : 0x14;
		default:
			break;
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

	std::array<float, 4> FVelvetEnemy::Ranges() const
	{
		return {Parameters.Float(Parameter::RangeNearest), Parameters.Float(Parameter::RangeShort),
			Parameters.Float(Parameter::RangeMiddle), Parameters.Float(Parameter::RangeLong)};
	}

	FMoveSpeeds FVelvetEnemy::WalkSpeeds() const
	{
		return {Parameters.Float(Parameter::MoveSpeed), Parameters.Float(Parameter::MoveGain),
			Parameters.Float(Parameter::MoveSlowing)};
	}

	std::array<float, 2> FVelvetEnemy::DashSpeed() const
	{
		return {Parameters.Float(Parameter::DashSpeed), 0.0f};
	}

	std::array<float, 2> FVelvetEnemy::DashSlowing() const
	{
		return {Parameters.Float(Parameter::DashSlowing), 0.0f};
	}

	void FVelvetEnemy::BeforeDash()
	{
		FacingX = Body.Motion.Position[0] <= Point[0] ? 1.0f : -1.0f;
	}

	const std::array<float, 4>* FVelvetEnemy::Zone(int32 Index) const
	{
		return static_cast<uint32>(Index) < 2u ? &Zones[Index] : nullptr;
	}

	int32 FVelvetEnemy::IdleChoiceFrames(uint16 Ended) const
	{
		// After her hold, her strikes, her chain's cast and her skills, the longer idle.
		const bool bLong = Ended == ObjectAction::Holding
			|| (static_cast<uint32>(Ended - 101) < 14u && ((0x3FD1u >> (Ended - 101)) & 1u) != 0);
		return static_cast<int32>(Parameters.Float(bLong ? Parameter::LongIdleFrames : Parameter::IdleFrames));
	}

	bool FVelvetEnemy::MayChooseAfter(uint16 Action) const
	{
		return FRefinedEnemy::MayChooseAfter(Action) || Action == ObjectAction::Flinch
			|| Action == VelvetEnemyAction::ChainJump || Action == VelvetEnemyAction::Upper;
	}

	void FVelvetEnemy::ClassBeforeStep()
	{
		if (Action() != VelvetEnemyAction::ChainJump && 0 < ChainJumpWait)
		{
			--ChainJumpWait;
		}
	}

	void FVelvetEnemy::DressShot(int32 Kind, FShotLook& Look)
	{
		const auto Own = [this, &Look](int32 Flying)
		{
			Look = FShotLook{};
			Look.Animations = &Animations;
			Look.Poses[3] = Flying;
		};
		switch (Kind)
		{
		case 0x20A:
			Own(0xF4);
			return;
		case 0x20B:
			Own(0xF6);
			return;
		case 0x20C:
			Own(0xFB);
			return;
		case VelvetEnemyShot::HeldChain:
			// At her slam's pace.
			Own(0xFD);
			Look.Pace = Parameters.Float(Parameter::HoldPace);
			return;
		case VelvetEnemyShot::SlamBurst:
		{
			// The common effects' burst, a splash of one of two looks where the body she slams lies in water.
			constexpr int32 Water = 8;
			Look = FShotLook{};
			Look.Animations = Objects != nullptr ? Objects->EffectAnimations() : nullptr;
			Look.Poses[3] = 0x28;
			const FRefinedObject* Held = HeldBody();
			if (Held != nullptr && Held->Body.Ground.Contact.Material == Water)
			{
				Look.Poses[3] = 0x32 - static_cast<int32>(Random.Next() & 1u);
			}
			return;
		}
		case VelvetEnemyShot::Tornado:
		case VelvetEnemyShot::Tornado + 1:
		case VelvetEnemyShot::AirTornado:
		case VelvetEnemyShot::AirTornado + 1:
			Own(0xDB);
			Look.Gravity = 0.35f;
			return;
		case VelvetEnemyShot::FlameRoad:
			Own(0xDE);
			return;
		case VelvetEnemyShot::FlamePillar:
			Own(0xE5);
			return;
		case VelvetEnemyShot::LostArts:
			Own(0xE8);
			return;
		case VelvetEnemyShot::GroundChain:
			Own(0x14E);
			return;
		default:
			return;
		}
	}

	void FVelvetEnemy::SeizedBody()
	{
		// Her own effect on the body her chain seized, at its centre, its facing taken; then her hold.
		if (FRefinedObject* Held = HeldBody())
		{
			if (FStageEffect* Effect = RaiseOwnEffect(SeizedEffect))
			{
				Effect->Layer = 6;
				Effect->AttachAtCentre(*Held, true, -1);
			}
		}
		Request(ObjectAction::Holding);
	}

	int32 FVelvetEnemy::PhozonsAbout(int32 Index) const
	{
		if (Objects == nullptr)
		{
			return 0;
		}
		return Objects->Phozons().CountIn(PlacedZone(Index).value_or(FStrikeBox{}));
	}

	bool FVelvetEnemy::AbsorbDone(uint32) const
	{
		return PhozonsAbout(1) < static_cast<int32>(Parameters.Float(Parameter::AbsorbStayCount));
	}

	bool FVelvetEnemy::ChooseAttacking()
	{
		if (Engaged == nullptr || !Engaged->CanBeTargeted())
		{
			return false;
		}
		const FTargetMeasure Of = MeasureTarget(*Engaged);
		const auto Bounds = Ranges();
		Point = Of.Place;
		// Flinched or up again: her scripted mode's next.
		if (ChosenAfter == ObjectAction::Flinch || ChosenAfter == ObjectAction::GetUp)
		{
			ChooseScriptedMode();
			return true;
		}
		int32 Chosen = EnemyAction::AbsorbPhozons;
		if (PhozonsAbout(0) < static_cast<int32>(Parameters.Float(Parameter::AbsorbStartCount)))
		{
			// A skill, else an item, else her moves.
			Chosen = -1;
			if (MaySpendPhozons())
			{
				Chosen = ChooseSkill(Of);
			}
			if (Chosen < 0 && ItemWait == 0 && !Of.bBehind)
			{
				Chosen = ChooseItem(Of);
			}
			if (Chosen < 0)
			{
				Chosen = Grounded() ? ChooseOnGround(Of) : ChooseInAir(Of);
			}
			if (Chosen == -1)
			{
				return false;
			}
			if (Chosen == VelvetEnemyAction::ChainJump)
			{
				if (Of.bBehind)
				{
					FacingX = -FacingX;
				}
			}
			else if (Chosen == ObjectAction::Walk)
			{
				// To her short range when between it and her long; else right up.
				const float Distance = Bounds[1] < Of.Gap && Of.Gap < Bounds[3] ? Bounds[1] : 0.0f;
				return OrderWalk(Distance, *Engaged, false);
			}
		}
		Request(static_cast<uint16>(Chosen));
		return true;
	}

	int32 FVelvetEnemy::ChooseSkill(const FTargetMeasure& Of)
	{
		using namespace VelvetEnemyAction;
		if (Parameters.Float(Parameter::SkillShare) < HitPointShare())
		{
			return -1;
		}
		const auto Bounds = Ranges();
		const float Short = Bounds[1], Middle = Bounds[2];
		const float Far = Parameters.Float(Parameter::FarHeight), Limit = Parameters.Float(Parameter::LimitHeight);
		std::vector<int32> Skills;
		// A skill she has the phozons for.
		const auto Offer = [this, &Skills](int32 Skill, std::size_t Cost)
		{
			const int32 Needed = static_cast<int32>(Parameters.Float(Cost));
			if (-1 < Needed && Needed <= PhozonsTaken)
			{
				Skills.push_back(Skill);
			}
		};
		if (!Grounded())
		{
			if (Of.Height < Limit && Of.Gap < Middle)
			{
				Offer(Tornado, Parameter::TornadoCost);
				if (Of.Height < Far && !Of.bBehind)
				{
					Offer(DrillChain, Parameter::DrillCost);
				}
			}
		}
		else if (Of.Height < Limit)
		{
			if (Of.Gap < Short)
			{
				Offer(SmallCircleChain, Parameter::CircleSmallCost);
			}
			if (Of.Gap < Middle)
			{
				Offer(Tornado, Parameter::TornadoCost);
				if (Of.Height < Far)
				{
					Offer(FlameRoad, Parameter::RoadCost);
				}
				if (!Of.bBehind)
				{
					if (Of.Height < Far)
					{
						Offer(DrillChain, Parameter::DrillCost);
					}
					Offer(FlamePillars, Parameter::PillarCost);
				}
			}
		}
		if (Skills.empty())
		{
			return -1;
		}
		return Skills[Random.Next() % static_cast<uint32>(Skills.size())];
	}

	int32 FVelvetEnemy::ChooseItem(const FTargetMeasure& Of)
	{
		if (!Grounded() || Parameters.Float(Parameter::ItemShare) < HitPointShare())
		{
			return -1;
		}
		const auto Bounds = Ranges();
		std::vector<int32> Items;
		// The mist, the smoke and the burst, between her short and long ranges.
		if (!Of.bBehind && Bounds[1] < Of.Gap && Of.Gap < Bounds[3])
		{
			Items.push_back(0x179);
			Items.push_back(0x18A);
			Items.push_back(0x189);
		}
		// Phozons short of a tornado: the phozon jar.
		if (PhozonsTaken < static_cast<int32>(Parameters.Float(Parameter::TornadoCost)))
		{
			Items.push_back(0x18E);
		}
		// Hurt, as her gauge shows it: a heal.
		const FBossGauge* Gauge = Objects != nullptr ? Objects->Gauges().Of(*this) : nullptr;
		const int32 Shown = Gauge != nullptr ? Gauge->Bar : HitPoints;
		const int32 Most = Gauge != nullptr ? Gauge->BarMost : MostHitPoints();
		if (static_cast<float>(Shown) < static_cast<float>(Most) * 0.95f)
		{
			Items.push_back(0x17E);
		}
		if (Items.empty())
		{
			return -1;
		}
		ItemToUse = Items[Random.Next() % static_cast<uint32>(Items.size())];
		return EnemyAction::UseItem;
	}

	int32 FVelvetEnemy::ChooseOnGround(const FTargetMeasure& Of)
	{
		using namespace VelvetEnemyAction;
		const auto Bounds = Ranges();
		const float Nearest = Bounds[0], Short = Bounds[1], Middle = Bounds[2], Long = Bounds[3];
		const float Far = Parameters.Float(Parameter::FarHeight), Limit = Parameters.Float(Parameter::LimitHeight);
		constexpr int32 Walk = ObjectAction::Walk, Guard = ObjectAction::Guard, Dash = ObjectAction::Dash,
			Turn = ObjectAction::Turn;
		// Worn, her wait out, not just after a chain jump: sometimes a chain jump, likelier at her short range.
		if (ChainJumpWait == 0 && ChosenAfter != ChainJump && !Of.bBehind
			&& HitPointShare() <= Parameters.Float(Parameter::ChainJumpShare))
		{
			uint32 Chance = 20;
			if (Short <= Of.Gap)
			{
				Chance = 40;
				if (Middle <= Of.Gap)
				{
					Chance = Of.Gap < Long ? 30 : 20;
				}
			}
			if (Random.Next() % 100u < Chance)
			{
				return ChainJump;
			}
		}
		if (Of.bBehind)
		{
			if (Nearest <= Of.Gap)
			{
				constexpr int32 Choices[] = {Turn, Walk};
				constexpr int32 Weights[] = {0x9999, 0x6666};
				return Pick(Random, Choices, Weights);
			}
			constexpr int32 Choices[] = {Turn, Dash};
			constexpr int32 Weights[] = {0x9999, 0x6666};
			return Pick(Random, Choices, Weights);
		}
		if (Short <= Of.Gap)
		{
			if (Middle <= Of.Gap)
			{
				return Walk;
			}
			if (Far <= Of.Height)
			{
				constexpr int32 Choices[] = {Walk, Guard};
				constexpr int32 Weights[] = {0xB332, 0x4CCC};
				return Pick(Random, Choices, Weights);
			}
			constexpr int32 Choices[] = {ChargedStrike, HoldChain, Walk, Guard};
			constexpr int32 Weights[] = {0x6666, 0x4CCC, 0x3333, 0x1999};
			return Pick(Random, Choices, Weights);
		}
		if (Far <= Of.Height)
		{
			if (Limit <= Of.Height)
			{
				constexpr int32 Choices[] = {Walk, Guard};
				constexpr int32 Weights[] = {0xCCCC, 0x3333};
				return Pick(Random, Choices, Weights);
			}
			constexpr int32 Choices[] = {Upper, Walk, Guard};
			constexpr int32 Weights[] = {0x9999, 0x4CCC, 0x1999};
			return Pick(Random, Choices, Weights);
		}
		constexpr int32 Choices[] = {Strikes, Upper, HoldChain, ChargedStrike};
		constexpr int32 Weights[] = {0x7FFF, 0x3333, 0x1999, 0x4CCC};
		return Pick(Random, Choices, Weights);
	}

	int32 FVelvetEnemy::ChooseInAir(const FTargetMeasure& Of)
	{
		using namespace VelvetEnemyAction;
		const auto Bounds = Ranges();
		const float Nearest = Bounds[0], Short = Bounds[1], Middle = Bounds[2];
		constexpr int32 Dash = ObjectAction::Dash;
		if (ChosenAfter == ChainJump)
		{
			// After a chain jump that struck nothing, another, up to her most (a draw that always takes it).
			if ((Body.Motion.ContactFlags & Contact::Struck) == 0)
			{
				constexpr uint32 Chance = 100;
				const int32 Most = static_cast<int32>(Parameters.Float(Parameter::ChainJumpMost)) - 1;
				if (Repeats < Most && Random.Next() % 100u < Chance)
				{
					return ChainJump;
				}
			}
		}
		else if (ChainJumpWait == 0 && !Of.bBehind && HitPointShare() <= Parameters.Float(Parameter::ChainJumpShare))
		{
			uint32 Chance = 20;
			if (Short <= Of.Gap)
			{
				Chance = Middle <= Of.Gap ? 10 : 40;
			}
			if (Random.Next() % 100u < Chance)
			{
				return ChainJump;
			}
		}
		if (Of.bBehind)
		{
			if (Of.Gap < Nearest)
			{
				constexpr int32 Choices[] = {Dash, -1};
				constexpr int32 Weights[] = {0x4CCC, 0xB332};
				return Pick(Random, Choices, Weights);
			}
			return -1;
		}
		if (Middle <= Of.Gap)
		{
			constexpr int32 Choices[] = {-1, Dash};
			constexpr int32 Weights[] = {0xCCCC, 0x3333};
			return Pick(Random, Choices, Weights);
		}
		constexpr int32 Choices[] = {Strikes, DashStrike, Dash, -1};
		constexpr int32 Weights[] = {0x9999, 0x3333, 0x1999, 0x1999};
		return Pick(Random, Choices, Weights);
	}

	void FVelvetEnemy::ChooseScriptedMode()
	{
		// Her gauge just broken, nothing at once (the mark taken). Else nothing, her three lists, an item of either
		// kind; drawn again while it is the mode just over (ten draws at most).
		if (bGaugeBroken)
		{
			bGaugeBroken = false;
			StartScriptedMode(EnemyAction::FirstScripted);
			return;
		}
		constexpr Combat::FTableChoice Modes[] = {{EnemyAction::FirstScripted, 50}, {140, 50}, {141, 50}, {142, 50},
			{EnemyAction::TakeUpItem, 20}, {EnemyAction::TakeUpOtherItem, 50}};
		const uint16 Current = ScriptedMode();
		int32 Mode = -1;
		for (int32 Tries = 0; Tries < 10; ++Tries)
		{
			Mode = Combat::TablePick(Random, Modes);
			if (Mode != Current)
			{
				break;
			}
		}
		StartScriptedMode(static_cast<uint16>(Mode));
	}

	void FVelvetEnemy::ScriptedList(int32 Index)
	{
		using namespace VelvetEnemyAction;
		constexpr uint16 Dash = ObjectAction::Dash;
		switch (Index)
		{
		case 0:
			// A dash.
			if (RunCommands(1, {{Dash, true}}) == 1)
			{
				ChooseScriptedMode();
			}
			return;
		case 1:
			// Two dashes and a chain jump.
			if (RunCommands(1, {{Dash, true}, {Dash, true}, {ChainJump, true}}) == 1)
			{
				ChooseScriptedMode();
			}
			return;
		case 2:
		{
			// Two dashes and a skill drawn among all of hers.
			if (ScriptedListBegins())
			{
				constexpr Combat::FTableChoice Skills[] = {{Tornado, 10}, {DrillChain, 10}, {FlameRoad, 10},
					{FlamePillars, 10}, {SmallCircleChain, 10}, {LargeCircleChain, 10}, {LostArts, 10},
					{GroundChain, 10}};
				ListSkill = static_cast<uint16>(Combat::TablePick(Random, Skills));
			}
			if (RunCommands(1, {{Dash, true}, {Dash, true}, {ListSkill, false}}) == 1)
			{
				ChooseScriptedMode();
			}
			return;
		}
		default:
			return;
		}
	}
}
