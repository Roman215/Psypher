#include "Simulation/Enemies/Odette.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Effects/Phozons.h"
#include "Simulation/Effects/StageEffects.h"
#include "Simulation/Enemies/Creeps.h"
#include "Simulation/Enemies/Geist.h"
#include "Simulation/Enemies/GeistLady.h"
#include "Simulation/Enemies/Ghoul.h"
#include "Simulation/Enemies/Haunt.h"
#include "Simulation/Enemies/OdetteParameters.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/StageCamera.h"

namespace Psypher
{
	using namespace ObjectFlags;
	namespace Parameter = OdetteParameter;

	namespace
	{
		/** Her zones, relative to her body: about her (her phozons to draw in, and those still about her as she draws);
		 * the fish's, birds' and geist ladies' bullets' points; ahead of her low (her spider's hop back). */
		constexpr std::array<float, 4> Zones[] = {
			{-1800.0f, -1800.0f, 1800.0f, 1800.0f},
			{-2400.0f, -1800.0f, 2400.0f, 1800.0f},
			{-300.0f, -400.0f, 600.0f, -200.0f},
			{-300.0f, -500.0f, 600.0f, -400.0f},
			{-300.0f, -400.0f, 600.0f, -300.0f},
			{130.0f, -280.0f, 800.0f, 0.0f},
			{130.0f, -280.0f, 400.0f, 0.0f},
		};
		/** The box her soul bullets leave along (corner 0 to corner 3), on her body or her third sprite. */
		constexpr uint32 SoulBox = 5;
		/** Her soul bullets' glow where they last left as the box goes. */
		constexpr int32 SoulGlow = 0xD;
		/** Her bone hands come this far inside the view's edge. */
		constexpr float HandInside = 150.0f;
		/** The box marking where phozons are drawn as she draws them in. */
		constexpr uint32 AbsorbBox = 0x10;
		/** Her poses her second and third sprites play beside (the second's by her pose; the third's during her idles). */
		constexpr int32 ThirdSpriteIdle = 1;
	}

	FOdette::FOdette(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FRefinedEnemy(BodyAnimations, InParameters, InRandom)
	{
		ObjectType = Type;
		Variant = InVariant;
		SoulWait = Parameters.Int(Parameter::SoulEvery);
		// Her body and two sprites more, drawn before it: her robe's and her soul bullets' box.
		SetSpriteCount(3);
		// Her body is part of the stage: what stands on it is carried.
		bSuppliesStageCollision = true;
		// The factory's set-up: the enemy's height within a spread of none.
		Height = 100.0f + Combat::RandomBetween(Random, -0.0f, 0.0f);
	}

	int32 FOdette::MapAnimation(int32 Request)
	{
		// Her spider form's poses, else her own.
		const auto Either = [this](int32 Own, int32 Spider) { return bSpider ? Spider : Own; };
		switch (Request)
		{
		case 10000: return Either(2, 0x6E);
		case 10001: return bSpider ? 0x8F : (HasEffect(EffectKind::Stun) ? 0x2B : 0x17);
		case 10002: return Either(0x10, 0x71);
		case 10003: return Either(-1, 0x70);
		case 10004: return Either(2, 0x72);
		case 10005: return Either(2, 0x73);
		case 10006: return Either(-1, 0x74);
		case 10007: return Either(0x10, 0x76);
		case 10008: return Either(-1, 0x75);
		case 10009: return Either(2, 0x77);
		case 10010: return Either(2, 0x78);
		case 10011: return Either(-1, 0x79);
		case 10016:
		case 20006: return Either(-1, 0x83);
		case 10017:
		case 10018:
		case 10019:
		case 20007:
		case 20008: return Either(-1, 0x84);
		case 10020:
		case 20009: return Either(-1, 0x85);
		case 10021: return Either(0x18, 0x90);
		case 10029: return Either(0x1A, -1);
		case 10030: return Either(0x1E, 0x91);
		case 10031: return Either(0x1F, -1);
		case 10032: return Either(0x20, -1);
		case 10033: return Either(0x21, -1);
		case 10034: return Either(0x22, -1);
		case 10046: return Either(0x23, -1);
		case 10047: return Either(0x24, -1);
		case 10050:
		case 10061: return Either(0x14, 0x8D);
		case 10058: return Either(0x28, -1);
		case 10059: return Either(0x29, -1);
		case 10060: return Either(0x2A, -1);
		case 10062: return Either(0xE, 0x6F);
		case 10064: return Either(0x5F, -1);
		case 10065: return Either(0x60, -1);
		case 10066: return Either(0x61, -1);
		default: return -1;
		}
	}

	void FOdette::AnimationSet()
	{
		const int32 Pose = BodySprite.Animation;
		// Her third sprite plays its soul bullets' box through her idles.
		const int32 Third = (2 <= Pose && Pose <= 4) || (0x5F <= Pose && Pose <= 0x61) ? ThirdSpriteIdle : -1;
		// Her second (her robe) plays beside her poses by a table, else its own first pose (none in her spider form).
		int32 Second = bSpider ? -1 : 0;
		switch (Pose)
		{
		case 2:
		case 3:
		case 4:
			Second = 0;
			break;
		case 0xE:
			Second = 0xF;
			break;
		case 0x10:
			Second = 0x11;
			break;
		case 0x14:
			Second = 0x16;
			break;
		case 0x18:
		case 0x1E:
			Second = 0x1B;
			break;
		case 0x1A:
			Second = 0x1C;
			break;
		case 0x41:
			Second = 0x42;
			break;
		case 0x43:
			Second = 0x44;
			break;
		case 0x4F:
			Second = 0x50;
			break;
		case 0x19:
		case 0x1F:
		case 0x20:
		case 0x21:
		case 0x22:
		case 0x51:
		case 0x52:
		case 0x54:
		case 0x55:
		case 0x5A:
		case 0x5B:
		case 0x5C:
		case 0x6C:
		case 0x6D:
			Second = -1;
			break;
		default:
			break;
		}
		const auto Play = [this](int32 Index, int32 Animation)
		{
			Simulation::FSprite& Sprite = *SpriteAt(Index);
			if (Sprite.Animation != Animation)
			{
				SetRefinedSpritePose(Sprite, Animation, 0.0f, &ExtraEvents[static_cast<std::size_t>(Index - 1)]);
			}
		};
		Play(2, Third);
		Play(1, Second);
	}

	std::array<float, 2> FOdette::AbsorbPoint(const FPhozon&) const
	{
		// As she draws phozons in, the corner of the drawing box on her third sprite; else nowhere.
		if (Action() == EnemyAction::AbsorbPhozons)
		{
			return BoxCorner(AbsorbBox, 0, 0, 2).value_or(std::array<float, 2>{});
		}
		return {};
	}

	std::array<float, 4> FOdette::Ranges() const
	{
		return {Parameters.Float(Parameter::RangeNearest), Parameters.Float(Parameter::RangeShort),
			Parameters.Float(Parameter::RangeMiddle), Parameters.Float(Parameter::RangeLong)};
	}

	FMoveSpeeds FOdette::WalkSpeeds() const
	{
		return {Parameters.Float(Parameter::MoveSpeed), Parameters.Float(Parameter::MoveGain),
			Parameters.Float(Parameter::MoveSlowing)};
	}

	std::array<float, 2> FOdette::HopBackSpeed() const
	{
		return {Parameters.Float(Parameter::HopAcross), -Parameters.Float(Parameter::HopUp)};
	}

	const std::array<float, 4>* FOdette::Zone(int32 Index) const
	{
		return 0 <= Index && Index < 7 ? &Zones[Index] : nullptr;
	}

	int32 FOdette::IdleChoiceFrames(uint16 /*Ended*/) const
	{
		return Parameters.Int(Parameter::IdleFrames);
	}

	int32 FOdette::ChoosePart(int32 StageLevel) const
	{
		// On the stages of the lowest levels, her lesser part.
		return StageLevel < 2 ? 1 : 0;
	}

	bool FOdette::MayChooseAfter(uint16 Number) const
	{
		// As she stands, never after a walk but always after her shadow moon.
		if (!bSpider)
		{
			if (Number == ObjectAction::Walk)
			{
				return false;
			}
			if (Number == OdetteAction::ShadowMoon)
			{
				return true;
			}
		}
		return FRefinedEnemy::MayChooseAfter(Number);
	}

	int32 FOdette::PhozonsAbout(int32 Index) const
	{
		if (Objects == nullptr)
		{
			return 0;
		}
		return Objects->Phozons().CountIn(PlacedZone(Index).value_or(FStrikeBox{}));
	}

	bool FOdette::WantsPhozons() const
	{
		return Part != 1 && HitPointShare() <= Parameters.Float(Parameter::AbsorbFromShare)
			&& Parameters.Int(Parameter::AbsorbStartCount) <= PhozonsAbout(0);
	}

	bool FOdette::AbsorbDone(uint32) const
	{
		return PhozonsAbout(1) < Parameters.Int(Parameter::AbsorbStayCount);
	}

	std::optional<std::array<float, 2>> FOdette::ShotPoint() const
	{
		constexpr uint32 ShotBox = 3;
		return ShotPointPosed() ? BoxCorner(ShotBox, 0) : std::nullopt;
	}

	void FOdette::ClassBeforeStep()
	{
		using namespace OdetteAction;
		const uint16 Number = Action();
		if (0 < SpiderFrames)
		{
			--SpiderFrames;
		}
		LooseSoulBullets();
		RaiseBoneHand();
		// In her spider form nothing pushes her, and her waits hold.
		if (bSpider)
		{
			ObjectFlags[0] |= Object::NoPush;
			return;
		}
		// Each wait runs but while its own action does.
		if (Number != ShadowMoon && 0 < MoonWait)
		{
			--MoonWait;
		}
		if (Number != Somersault && 0 < SomersaultWait)
		{
			--SomersaultWait;
		}
		if (Number == Ambush || Number == SpiderRun)
		{
			return;
		}
		if (0 < HideWait)
		{
			--HideWait;
		}
		// Her walk glides without drag.
		if (Number == ObjectAction::Walk)
		{
			Drag = 0.0f;
		}
	}

	void FOdette::LooseSoulBullets()
	{
		constexpr int32 ThirdSprite = 2;
		// Their box on her body, else on her third sprite.
		std::array<float, 2> Way{}, Start{};
		const bool bPosed = AimAlongBox(SoulBox, 0, 3, Way, Start) || AimAlongBox(SoulBox, 0, 3, Way, Start, 0,
			ThirdSprite);
		if (!bPosed)
		{
			// Gone: her wait begins again, and a glow where they last left.
			SoulWait = Parameters.Int(Parameter::SoulEvery);
			if (1.1920929e-07f <= SoulStart[0] * SoulStart[0] + SoulStart[1] * SoulStart[1])
			{
				if (FStageEffect* Glow = RaiseOwnEffect(SoulGlow))
				{
					Glow->Place = SoulStart;
				}
			}
		}
		else if (Part != 1)
		{
			// Posed in her whole part: one every so often, along the box across and either way up or down.
			if (0 < SoulWait)
			{
				--SoulWait;
			}
			if (SoulWait == 0)
			{
				const float Up = Random.Next() % 100u < 50u ? -1.0f : 1.0f;
				LaunchShot(OdetteShot::SoulBullet, Start, {Way[0], Up});
				SoulWait = Parameters.Int(Parameter::SoulEvery);
			}
		}
		SoulStart = Start;
	}

	void FOdette::RaiseBoneHand()
	{
		// In her whole part, once weak and with a target to rise about.
		if (Part == 1 || Parameters.Float(Parameter::HandFromShare) < HitPointShare() || Engaged == nullptr
			|| !Engaged->CanBeTargeted())
		{
			return;
		}
		if (0 < HandWait)
		{
			--HandWait;
		}
		if (HandWait != 0)
		{
			return;
		}
		// One of the three by a draw, in from a side of the view by a draw, at a height above her target's floor.
		constexpr int32 Hands[] = {OdetteShot::SoulHand, OdetteShot::PoisonHand, OdetteShot::BurstHand};
		constexpr int32 Weights[] = {0x7FFF, 0x4CCC, 0x3333};
		const int32 Kind = Combat::WeightedPick(Random, Hands, Weights, 0xFFFE);
		const float Side = (Random.Next() & 1u) == 0 ? -1.0f : 1.0f;
		float Edge = 0.0f;
		if (Objects != nullptr)
		{
			Edge = Side <= 0.0f ? Objects->Camera().Right() : Objects->Camera().Left();
		}
		const float Rise = Combat::RandomBetween(Random, Parameters.Float(Parameter::HandLowest),
			Parameters.Float(Parameter::HandHighest));
		const std::array<float, 2> Place{Side * HandInside + Edge, Engaged->Body.Ground.Contact.Position[1] - Rise};
		LaunchShot(Kind, Place, {Side, 0.0f});
		HandWait = Parameters.Int(Parameter::HandWait);
	}

	bool FOdette::ChooseAttacking()
	{
		if (Target == nullptr || !Target->CanBeTargeted())
		{
			return false;
		}
		const FTargetMeasure Measure = MeasureTarget(*Target);
		int32 Chosen = bSpider ? ChooseAsSpider(Measure) : ChooseStanding(Measure);
		const auto Bounds = Ranges();
		switch (Chosen)
		{
		case -1:
			return false;
		case OdetteAction::Summon:
			// The summons she lacks; none to call, a pose instead.
			SummonKind = ChooseSummons(Measure);
			Chosen = SummonKind != -1 ? OdetteAction::Summon : OdetteAction::Pose;
			break;
		case ObjectAction::Walk:
		{
			// As she stands, to between her short and long ranges from it; her spider right up to it when it is
			// beyond her short range, else away to between her middle and long ones.
			float Distance = 0.0f;
			if (!bSpider)
			{
				Distance = Combat::RandomBetween(Random, Bounds[1], Bounds[3]);
			}
			else
			{
				Distance = Combat::RandomBetween(Random, 0.0f, Bounds[0]);
				if (Measure.Gap <= Bounds[1])
				{
					Distance = Combat::RandomBetween(Random, Bounds[2], Bounds[3]);
				}
			}
			return OrderWalk(Distance, *Target, false);
		}
		default:
			break;
		}
		Request(static_cast<uint16>(Chosen));
		return true;
	}

	int32 FOdette::ChooseStanding(const FTargetMeasure& Of)
	{
		using namespace OdetteAction;
		const auto Bounds = Ranges();
		const float Short = Bounds[1], Long = Bounds[3];
		if (Of.bBehind)
		{
			return Of.Gap <= Short ? ObjectAction::Walk : ObjectAction::Turn;
		}
		if (WantsPhozons())
		{
			return EnemyAction::AbsorbPhozons;
		}
		const auto Chance = [this](uint32 Percent) { return Random.Next() % 100u < Percent; };
		if (Part != 1)
		{
			if (HitPointShare() <= Parameters.Float(Parameter::SpiderFromShare) && SpiderFrames == 0 && Of.Gap <= Long)
			{
				return Transform;
			}
			if (HitPointShare() <= Parameters.Float(Parameter::HideFromShare) && HideWait == 0 && Of.Gap <= Long)
			{
				constexpr int32 Choices[] = {Ambush, SpiderRun};
				constexpr int32 Weights[] = {0xB332, 0x4CCC};
				return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
			}
		}
		if (HitPointShare() <= Parameters.Float(Parameter::MoonFromShare) && MoonWait == 0 && Of.Gap <= Short
			&& Chance(30))
		{
			return OdetteAction::ShadowMoon;
		}
		if (HitPointShare() <= Parameters.Float(Parameter::SomersaultFromShare) && SomersaultWait == 0
			&& Of.Gap <= Long && Chance(30))
		{
			return Somersault;
		}
		if (Part != 1 && Parameters.Int(Parameter::BurstPhozons) <= PhozonsTaken && Of.Gap <= Short && Chance(30))
		{
			return OdetteAction::PhozonBurst;
		}
		if (Of.Gap <= Short)
		{
			constexpr int32 Choices[] = {ObjectAction::Walk, Summon, -1};
			constexpr int32 Weights[] = {0x4CCC, 0x4CCC, 0x4CCC};
			return Combat::WeightedPick(Random, Choices, Weights, 0xE664);
		}
		if (Of.Gap <= Long)
		{
			constexpr int32 Choices[] = {Summon, -1};
			constexpr int32 Weights[] = {0x9999, 0x6666};
			return Combat::WeightedPick(Random, Choices, Weights, 0xFFFF);
		}
		return ObjectAction::Walk;
	}

	int32 FOdette::ChooseAsSpider(const FTargetMeasure& Of)
	{
		using namespace OdetteAction;
		if (Of.bBehind)
		{
			return ObjectAction::Turn;
		}
		// Its time out, or her hit points healed back, she leaves it.
		if (SpiderFrames == 0 || Parameters.Float(Parameter::SpiderUntilShare) <= HitPointShare())
		{
			return Transform;
		}
		if (!TargetInZone(Target, 5))
		{
			constexpr int32 Choices[] = {ObjectAction::Walk, SpiderDash, SpiderHeal, -1};
			constexpr int32 Weights[] = {0x9999, 0x6666, 0x4CCC, 0x3333};
			return Combat::WeightedPick(Random, Choices, Weights, 0x17FFE);
		}
		constexpr int32 Choices[] = {ObjectAction::Walk, SpiderDash, SpiderHeal, EnemyAction::HopBack, -1};
		constexpr int32 Weights[] = {0x7FFF, 0x4CCC, 0x4CCC, 0x1999, 0x7FFF};
		return Combat::WeightedPick(Random, Choices, Weights, 0x1B32F);
	}

	int32 FOdette::ChooseSummons(const FTargetMeasure& Of)
	{
		// What is hers still standing, by type: the bodies she has brought in, and her shots too (each carries hit
		// points of its own) unless only her creatures count, toward her most.
		const bool bCreaturesOnly = Settings().Balance.OdetteSummons == EOdetteSummons::CreaturesOnly;
		int32 All = 0, Geists = 0, Ladies = 0, Creeps = 0, Dogs = 0, Fish = 0, Birds = 0, Haunts = 0;
		if (Objects != nullptr)
		{
			for (const FRefinedObject* Other : Objects->Objects())
			{
				if (Other == this || Other->OwnedBy() != this || Other->HitPoints == 0
					|| (bCreaturesOnly && !Other->IsEnemy()))
				{
					continue;
				}
				++All;
				switch (Other->ObjectType)
				{
				case FGeist::Type: ++Geists; break;
				case FGeistLady::Type: ++Ladies; break;
				case FCreeps::Type: ++Creeps; break;
				case FGhoul::DogType: ++Dogs; break;
				case FGhoul::FishType: ++Fish; break;
				case FGhoul::BirdType: ++Birds; break;
				case FHaunt::Type: ++Haunts; break;
				default: break;
				}
			}
		}
		if (Parameters.Int(Parameter::SummonMost) <= All)
		{
			return -1;
		}
		// Those she lacks and may call, by her range from her target and her hit points; one of them by a draw.
		std::vector<int32> Kinds;
		Kinds.reserve(7);
		const float Share = HitPointShare();
		if (Ladies < 1 && Of.Gap <= Ranges()[1] && HitPointShare() <= Parameters.Float(Parameter::LadyFromShare))
		{
			Kinds.push_back(6);
		}
		if (Of.Gap <= Ranges()[2])
		{
			if (Geists < 2 && HitPointShare() <= Parameters.Float(Parameter::GeistFromShare))
			{
				Kinds.push_back(1);
			}
			if (Haunts < 2 && HitPointShare() <= Parameters.Float(Parameter::HauntFromShare))
			{
				Kinds.push_back(2);
			}
			if (Dogs < 2)
			{
				Kinds.push_back(3);
			}
		}
		if (Creeps < 2)
		{
			Kinds.push_back(0);
		}
		if (Fish < 2)
		{
			Kinds.push_back(4);
		}
		if (Birds < 2 && Share <= Parameters.Float(Parameter::BirdFromShare))
		{
			Kinds.push_back(5);
		}
		if (Kinds.empty())
		{
			return -1;
		}
		return Kinds[Random.Next() % static_cast<uint32>(Kinds.size())];
	}

	void FOdette::DressShot(int32 Kind, FShotLook& Look)
	{
		using namespace OdetteShot;
		const auto Own = [this, &Look](int32 Flying)
		{
			Look = FShotLook{};
			Look.Animations = &Animations;
			Look.Poses[3] = Flying;
		};
		const auto Common = [this, &Look]()
		{
			Look = FShotLook{};
			Look.Animations = Objects != nullptr ? Objects->EffectAnimations() : nullptr;
		};
		switch (Kind)
		{
		case Scythe:
			Own(0x4C);
			return;
		case OdetteShot::ShadowMoon:
			Own(0x37);
			Look.Poses[8] = 0x39;
			return;
		case SummonBullet:
			// Homing on the point it is sent to, which its summons gives it.
			Own(0x45);
			Look.Homing.Wait = Parameters.Int(Parameter::SummonBulletWait);
			Look.Homing.Turn = Parameters.Float(Parameter::SummonBulletTurn);
			return;
		case SummonCircle:
			Own(-1);
			return;
		case SoulBullet:
			Common();
			Look.Poses[2] = static_cast<int32>(Random.Next() & 1u) | 0x78;
			Look.Poses[3] = static_cast<int32>(Random.Next() & 1u) | 0x7A;
			Look.Poses[4] = static_cast<int32>(Random.Next() & 1u) | 0x7C;
			Look.Poses[6] = static_cast<int32>(Random.Next() & 1u) | 0x7C;
			Look.Poses[7] = static_cast<int32>(Random.Next() & 1u) | 0x7C;
			Look.Homing.Target = Engaged;
			Look.Homing.Wait = Parameters.Int(Parameter::SoulWait);
			Look.Homing.Turn = Parameters.Float(Parameter::SoulTurn);
			return;
		case OdetteShot::PhozonBurst:
		{
			Common();
			Look.Poses[3] = 0x208;
			const float Scale = Parameters.Float(Parameter::BurstScale);
			Look.Scale = std::array<float, 2>{Scale, Scale};
			return;
		}
		case NearLeg:
			Own(0x56);
			return;
		case MiddleLeg:
			Own(0x57);
			return;
		case FarLeg:
			Own(0x58);
			return;
		case RunningLeg:
			Own(0x5D);
			return;
		case Trample:
			Common();
			Look.Poses[3] = static_cast<int32>(Random.Next() & 1u) + 0x2B;
			Look.Scale = std::array<float, 2>{0.7f, 2.0f};
			return;
		case SoulHand:
		case PoisonHand:
		case BurstHand:
			Own(0x98);
			Look.Poses[1] = 0x97;
			Look.Poses[8] = 0x9B;
			return;
		default:
			return;
		}
	}
}
