#include "Simulation/Enemies/OswaldEnemy.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Effects/Phozons.h"
#include "Simulation/Enemies/ElfCaster.h"
#include "Simulation/Enemies/ElfHunter.h"
#include "Simulation/Enemies/ElfKnight.h"
#include "Simulation/Enemies/OswaldEnemyParameters.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/OswaldPoses.h"
#include "Simulation/Shots/OswaldShots.h"

namespace Psypher
{
	using namespace ObjectFlags;
	namespace Parameter = OswaldEnemyParameter;

	namespace
	{
		/** His zones about him: where enough phozons start him drawing them in, where any keep him at it, the reach of
		 * his draw rise's pull, and where a target below him draws his thrust fall. */
		constexpr std::array<float, 4> Zones[] = {{-600.0f, -600.0f, 600.0f, 600.0f},
			{-1800.0f, -1800.0f, 1800.0f, 1800.0f}, {-250.0f, -500.0f, 250.0f, 0.0f}, {-30.0f, -30.0f, 60.0f, 300.0f}};
		/** No strike shakes him this frame (in berserk). */
		constexpr uint32 Unshaken = 1u << 8;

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
	}

	FOswaldEnemy::FOswaldEnemy(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom)
		: FRefinedEnemy(BodyAnimations, InParameters, InRandom)
	{
		ObjectType = Type;
		// The factory's set-up: a height of 100, within a spread of none.
		Height = 100.0f + Combat::RandomBetween(Random, -0.0f, 0.0f);
	}

	void FOswaldEnemy::ClassSetUp()
	{
		FRefinedEnemy::ClassSetUp();
		if (Objects != nullptr)
		{
			Objects->Phozons().SetDamper(*this);
		}
	}

	void FOswaldEnemy::Forget(const FRefinedObject& Gone)
	{
		FRefinedEnemy::Forget(Gone);
		if (ThrownKnife != nullptr && static_cast<const FRefinedObject*>(ThrownKnife) == &Gone)
		{
			ThrownKnife = nullptr;
		}
	}

	bool FOswaldEnemy::StrikeJoltsCamera() const
	{
		// His class answers the question of a power-up with his berserk, so in it every strike of his jolts the camera.
		return bBerserk;
	}

	float FOswaldEnemy::BerserkRate() const
	{
		return bBerserk ? Parameters.Float(Parameter::BerserkRate) : 1.0f;
	}

	int32 FOswaldEnemy::Frames(std::size_t Which) const
	{
		return static_cast<int32>(Parameters.Float(Which));
	}

	int32 FOswaldEnemy::MapAnimation(int32 Request)
	{
		const int32 Current = BodySprite.Animation;
		switch (Request)
		{
		case 10000: return 0;
		case 10001: return 0x35;
		case 10002: return 0xB;
		case 10003: return 10;
		case 10004: return 0xC;
		case 10005:
			// Struck: from his standing poses one way, else by how far into his pose he was.
			if ((Current & ~1) == 10)
			{
				return 0xD;
			}
			return BodySprite.Time <= 24.0f ? 0xE : 0xF;
		case 10016:
		{
			// His crouch: in the air between his jumps his air jump's; from his dash, landing or seizing poses the
			// one that runs on; else on the ground or in the air.
			if (JumpCount != 0)
			{
				return 0x17;
			}
			const bool bRunning = (static_cast<uint32>(Current - 6) < 4u) || (static_cast<uint32>(Current - 0xD9) < 4u)
				|| Current == 0x6A || Current == 0x122;
			if (bRunning)
			{
				return 0x11;
			}
			return Grounded() ? 0x10 : 0x12;
		}
		case 10017: return JumpCount != 0 ? 0x18 : 0x13;
		case 10018: return JumpCount != 0 ? 0x19 : 0x14;
		case 10019: return 0x1F;
		case 10020: return Current == 0x2D ? 0x2E : (Current == 0x31 ? 0x32 : 0x15);
		case 10021: return 0x36;
		case 10022: return 0x37;
		case 10023: return 0x38;
		case 10028: return 0x3A;
		case 10029: return 0x3C;
		case 10031:
		{
			// His turn: from each of his turning poses, the one that follows it.
			constexpr int32 Turns[] = {0x23, 0x23, 0x21, 0x21, 0x21, 0x23};
			const uint32 Offset = static_cast<uint32>(Current - 0x21);
			return Offset < 6u ? Turns[Offset] : 0x21;
		}
		case 10032: return 0x22;
		case 10033: return 0x26;
		case 10034: return 0x27;
		case 10042: return 0x28;
		case 10043: return 0x29;
		case 10044: return 0x2A;
		case 10045: return 0x2B;
		case 10047: return 0x57;
		case 10049: return 0x35;
		case 10050: return 0xCF;
		case 10051: return 0xD0;
		case 10052: return 0x2D;
		case 10053: return 0x2E;
		case 10054: return 0x30;
		case 10055: return 0x31;
		case 10056: return 0x32;
		case 10057: return 0x34;
		case 10058: return 0xCA;
		case 10059: return 0xCB;
		case 10060: return 0xCD;
		case 10061: return 0xCF;
		case 10062: return 1;
		case 10064: return 0xA5;
		case 10065: return 0xA6;
		case 10066: return 0xA7;
		case 10070: return 0x45;
		case 10071: return 0x46;
		case 10072: return 0x47;
		case 10073: return 0x48;
		case 10074: return 0x49;
		case 10075: return 0x4A;
		case 10076: return 0x4C;
		case 10077: return 0x4D;
		case 10078: return 0x4E;
		case 10080: return 0x4F;
		case 20000: return 0x3D;
		case 20001: return 0x3F;
		default: return -1;
		}
	}

	int32 FOswaldEnemy::RemapPose(int32 Index) const
	{
		// In berserk each pose is its berserk twin; slain, three of those twins give way to their dying poses.
		if (!bBerserk)
		{
			return Index;
		}
		const int32 Pose = OswaldBerserkPose(Index);
		constexpr int32 Dying[] = {0x111, 0x38, 0x3A};
		const uint32 Offset = static_cast<uint32>(Pose - 0x10D);
		return HitPoints == 0 && Offset < 3u ? Dying[Offset] : Pose;
	}

	std::array<float, 4> FOswaldEnemy::Ranges() const
	{
		const float Rate = BerserkRate();
		return {Parameters.Float(Parameter::RangeNearest) * Rate, Parameters.Float(Parameter::RangeShort) * Rate,
			Parameters.Float(Parameter::RangeMiddle) * Rate, Parameters.Float(Parameter::RangeLong) * Rate};
	}

	FMoveSpeeds FOswaldEnemy::WalkSpeeds() const
	{
		const float Rate = BerserkRate();
		return {Parameters.Float(Parameter::MoveSpeed) * Rate, Parameters.Float(Parameter::MoveGain) * Rate,
			Parameters.Float(Parameter::MoveSlowing) * Rate};
	}

	std::array<float, 2> FOswaldEnemy::DashSpeed() const
	{
		return {Parameters.Float(Parameter::DashSpeed) * BerserkRate(), 0.0f};
	}

	std::array<float, 2> FOswaldEnemy::DashSlowing() const
	{
		return {Parameters.Float(Parameter::DashSlowing) * BerserkRate(), 0.0f};
	}

	const std::array<float, 4>* FOswaldEnemy::Zone(int32 Index) const
	{
		return static_cast<uint32>(Index) < 4u ? &Zones[Index] : nullptr;
	}

	int32 FOswaldEnemy::IdleChoiceFrames(uint16 Ended) const
	{
		// He waits longer after his hold, his strikes and his heavier moves.
		using namespace OswaldEnemyAction;
		switch (Ended)
		{
		case ObjectAction::Holding:
		case Strikes:
		case Rush:
		case KickFall:
		case DrawRise:
		case FireWave:
		case ThrowHold:
		case FireBurst:
			return Frames(Parameter::LongIdleFrames);
		default:
			return Frames(Parameter::IdleFrames);
		}
	}

	bool FOswaldEnemy::MayChooseAfter(uint16 Action) const
	{
		using namespace OswaldEnemyAction;
		switch (Action)
		{
		case Appeal:
		case Jumps:
		case SlashUpper:
		case KickUpper:
		case Rocket:
		case BerserkOn:
		case BerserkOff:
		case OneJump:
		case TwoJumps:
		case WarpJumps:
			return true;
		default:
			return FRefinedEnemy::MayChooseAfter(Action);
		}
	}

	void FOswaldEnemy::ActionChanging(uint16 Next)
	{
		using namespace OswaldEnemyAction;
		// His power skills set their wait as they begin. His fire wave's wait is written into his phozon reach instead
		// (which he has let go of by then), so his fire wave never waits again once its first wait is out; the fix sets
		// the wait meant.
		if ((Next >= Rush && Next <= DrawRise) || Next == ThrowHold)
		{
			PowerWait = Frames(Parameter::PowerSkillWait);
		}
		else if (Next == FireWave && Settings().Balance.OswaldFireWave == EOswaldFireWave::Waits)
		{
			FireWaveWait = Frames(Parameter::PhozonSkillWait);
		}
		else if (Next == FireWave)
		{
			AbsorbingReach = Frames(Parameter::PhozonSkillWait);
		}
	}

	void FOswaldEnemy::ClassAfterSequence()
	{
		using namespace OswaldEnemyAction;
		// In berserk nothing knocks him about.
		if (bBerserk)
		{
			ObjectFlags[1] |= Object1::Weightless | Unshaken | Object1::Unstoppable;
		}
		constexpr uint32 BladeBox = 0xD;
		if (const std::optional<std::array<float, 2>> Blade = BoxCorner(BladeBox, 0); !Blade)
		{
			BladeTrail.End();
		}
		else if (Objects != nullptr)
		{
			Objects->LeadTrail(BladeTrail.In(Objects->Trails()), *Blade, (Sequence.Ages()[0] & 2u) == 0);
		}
		// Back on the ground out of his jumps, his count of them is let go.
		const uint16 Now = Action();
		const bool bJumping = Now == Jumps || Now == OneJump || Now == TwoJumps || Now == WarpJumps;
		if (!bJumping && 0 <= JumpCount && Grounded())
		{
			JumpCount = -1;
		}
		if (0 < PowerWait)
		{
			--PowerWait;
		}
		if (0 < FireWaveWait)
		{
			--FireWaveWait;
		}
	}

	float FOswaldEnemy::FriendsFrom() const
	{
		return Parameters.Float(Parameter::CallFrom);
	}

	int32 FOswaldEnemy::FriendsEvery() const
	{
		return Frames(Parameter::CallEvery);
	}

	int32 FOswaldEnemy::FriendsMost() const
	{
		return Frames(Parameter::CallMost);
	}

	void FOswaldEnemy::BringInFriends(int32 Count)
	{
		if (Objects == nullptr)
		{
			return;
		}
		// Each an elf soldier (a hunter likeliest, a knight least) from either edge of the view at random, made the
		// stage's reach (give or take 60) from the camera and walking in from that edge.
		const FStageCameraPose& Camera = Objects->Camera().Pose();
		const FStageCameraLayout* Layout = StageLayout();
		const float Reach = Layout != nullptr ? Layout->StageReach : 0.0f;
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const float Side = Random.Next() % 100u < 50u ? -1.0f : 1.0f;
			constexpr int32 Kinds[] = {FElfKnight::Type, FElfHunter::Type, FElfCaster::Type};
			constexpr int32 Weights[] = {0x1999, 0x4CCC, 0x3333};
			const int32 Kind = Pick(Random, Kinds, Weights);
			const float Off = Combat::RandomBetween(Random, -60.0f, 60.0f);
			const std::array<float, 2> Place = {Camera.X - Side * (Off + Reach), Camera.Y};
			if (FRefinedEnemy* Friend = Objects->Summon(Kind, 0, *this, Place, Side))
			{
				Friend->EnterFromViewEdge(Side, 2);
			}
		}
	}

	void FOswaldEnemy::DressShot(int32 Kind, FShotLook& Look)
	{
		using namespace OswaldEnemyShot;
		// His own body's animations, but for his thrust fall's quake (the common effects').
		const auto Own = [this, &Look](int32 Flying)
		{
			Look = FShotLook{};
			Look.Animations = &Animations;
			Look.Poses[3] = Flying;
		};
		switch (Kind)
		{
		case FireWave:
		{
			constexpr int32 Waves[] = {0x184, 0x186, 0x188};
			constexpr int32 Weights[] = {0x4CCC, 0x4CCC, 0x4CCC};
			const int32 Wave = Pick(Random, Waves, Weights);
			Own(Wave);
			Look.Row.Index = 0;
			Look.Row.Count = Frames(Parameter::FireWaveCount);
			Look.Row.Every = Frames(Parameter::FireWaveEvery);
			return;
		}
		case DrainFire:
		{
			// One of five flames, drawn behind or before bodies by which.
			const uint32 Flame = Random.Next() % 5u;
			Own(0x7B + static_cast<int32>(Flame));
			Look.DrawLayer = 2 < Flame ? 4 : 2;
			return;
		}
		case DrawRise:
			Own(400);
			return;
		case FireBurst:
			Own(0x18D);
			return;
		case ThrustQuake:
		{
			const uint32 Quake = Random.Next() & 1u;
			Look = FShotLook{};
			Look.Animations = Objects != nullptr ? Objects->EffectAnimations() : nullptr;
			Look.Poses[3] = 0x2B + static_cast<int32>(Quake);
			return;
		}
		case Knife:
			Own(0x9D);
			return;
		default:
			return;
		}
	}

	void FOswaldEnemy::ShotLoosed(FRefinedShot& Shot)
	{
		// His knife waits only while he plays his drawn knife (none of his counted ones).
		if (Shot.Kind() == OswaldEnemyShot::Knife)
		{
			auto& Thrown = static_cast<FOswaldKnife&>(Shot);
			Thrown.Follow(OswaldEnemyAction::Knife);
			ThrownKnife = &Thrown;
		}
	}

	int32 FOswaldEnemy::PhozonsAbout(int32 Index) const
	{
		if (Objects == nullptr)
		{
			return 0;
		}
		return Objects->Phozons().CountIn(PlacedZone(Index).value_or(FStrikeBox{}));
	}

	bool FOswaldEnemy::AbsorbDone(uint32) const
	{
		return PhozonsAbout(1) < Frames(Parameter::AbsorbStayCount);
	}

	bool FOswaldEnemy::ChooseAttacking()
	{
		using namespace OswaldEnemyAction;
		if (Engaged == nullptr || !Engaged->CanBeTargeted())
		{
			return false;
		}
		const FTargetMeasure Of = MeasureTarget(*Engaged);
		const auto Bounds = Ranges();
		const float Short = Bounds[1], Middle = Bounds[2], Long = Bounds[3];
		const int32 Chosen = Grounded() ? ChooseGrounded(Of, ChosenAfter) : ChooseAloft(Of, ChosenAfter);
		switch (Chosen)
		{
		case -1:
			return false;
		case ObjectAction::Walk:
			// Between his short and long ranges, up to his short range; else right up to his target.
			return OrderWalk(Short < Of.Gap && Of.Gap <= Long ? Short : 0.0f, *Engaged, false);
		case AbsorbHold:
		case ThrowHold:
			// His seizing dash runs to his middle range past his target.
			Point = {Of.Place[0] + Middle * Of.Side, Of.Place[1]};
			break;
		case DrawRise:
		case FireWave:
			Point = Of.Centre;
			break;
		case ThrustFall:
			Point = Of.Place;
			break;
		default:
			break;
		}
		Request(static_cast<uint16>(Chosen));
		return true;
	}

	int32 FOswaldEnemy::ChooseGrounded(const FTargetMeasure& Of, uint16 Ended)
	{
		using namespace OswaldEnemyAction;
		constexpr int32 Walk = ObjectAction::Walk, Guard = ObjectAction::Guard, Dash = ObjectAction::Dash,
			Turn = ObjectAction::Turn;
		const auto Bounds = Ranges();
		const float Short = Bounds[1], Middle = Bounds[2], Long = Bounds[3];
		const float Boundary = Parameters.Float(Parameter::BoundaryHeight);
		const float Limit = Parameters.Float(Parameter::LimitHeight);
		const bool bPower = PowerWait == 0, bFireWave = FireWaveWait == 0;
		const float Gap = Of.Gap, High = Of.Height;
		// His berserk taken up, or let go.
		const int32 Berserk = bBerserk ? BerserkOff : BerserkOn;
		Combat::FWeightedChoices Table;
		if (Of.bBehind)
		{
			Table.Add(Turn, 0x147A);
			Table.Add(Berserk, 0x28F);
			if (Short < Gap)
			{
				if (Ended != SecondAppeal && !bBerserk && Gap <= Middle)
				{
					Table.Add(SecondAppeal, 0xA3D);
				}
			}
			else
			{
				Table.Add(Dash, 0xCCC);
				Table.Add(Jumps, 0x51E);
				if (bPower && bBerserk)
				{
					Table.Add(DrawRise, 0x51E);
				}
			}
		}
		else
		{
			if (PhozonsAbout(0) < Frames(Parameter::AbsorbStartCount))
			{
				Table.Add(Berserk, 0x7AE);
			}
			else
			{
				Table.Add(EnemyAction::AbsorbPhozons, 0xF5C);
			}
			if (Short < Gap && Gap <= Middle)
			{
				if (Ended != Appeal && !bBerserk)
				{
					Table.Add(Appeal, 0x51E);
				}
				if (Boundary < High && High <= Limit)
				{
					Table.Add(SlashUpper, 0xA3D);
					Table.Add(Knife, 0x51E);
					Table.Add(Jumps, 0x51E);
					Table.Add(Dash, 0x51E);
					if (bPower)
					{
						Table.Add(KickUpper, 0x7AE);
						if (bBerserk)
						{
							Table.Add(FireBurst, 0x51E);
						}
					}
					if (bFireWave)
					{
						Table.Add(FireWave, 0x28F);
					}
					if (bBerserk)
					{
						Table.Add(Rocket, 0xCCC);
					}
				}
				else if (Limit < High)
				{
					Table.Add(Knife, 0x51E);
					Table.Add(Dash, 0xA3D);
					Table.Add(Jumps, 0x51E);
				}
				else
				{
					Table.Add(Strikes, 0xA3D);
					Table.Add(Slide, 0x51E);
					Table.Add(Knife, 0x51E);
					Table.Add(Jumps, 0x51E);
					Table.Add(Dash, 0x28F);
					if (bPower)
					{
						Table.Add(ThrowHold, 0x51E);
						Table.Add(Rush, 0x51E);
						Table.Add(KickUpper, 0x51E);
					}
					if (bFireWave)
					{
						Table.Add(FireWave, 0x51E);
					}
					if (!bBerserk)
					{
						Table.Add(AbsorbHold, 0x7AE);
					}
					else
					{
						Table.Add(Rocket, 0x51E);
					}
				}
				Table.Add(Guard, 0x51E);
				Table.Add(DashesList, 0xCCC);
				Table.Add(GuardedList, 0x51E);
				Table.Add(SlideList, 0x7AE);
			}
			else if (Long < Gap)
			{
				Table.Add(Knife, 0x51E);
				Table.Add(Walk, 0xA3D);
				Table.Add(Jumps, 0x1999);
			}
			else if (Middle < Gap)
			{
				if (Ended != Appeal && !bBerserk)
				{
					Table.Add(Appeal, 0xCCC);
				}
				Table.Add(Walk, 0xA3D);
				if (Boundary < High)
				{
					if (bBerserk)
					{
						Table.Add(Rocket, 0xF5C);
					}
				}
				else
				{
					Table.Add(Knife, 0x51E);
					Table.Add(Jumps, 0x51E);
					if (bPower)
					{
						Table.Add(Rush, 0x28F);
						Table.Add(ThrowHold, 0x51E);
					}
					if (bFireWave)
					{
						Table.Add(FireWave, 0x7AE);
					}
					if (!bBerserk)
					{
						Table.Add(AbsorbHold, 0x7AE);
					}
					else
					{
						Table.Add(Rocket, 0x51E);
					}
				}
				Table.Add(DashesList, 0xCCC);
				Table.Add(GuardedList, 0x51E);
				Table.Add(SlideList, 0x7AE);
			}
			else
			{
				if (Boundary < High && High <= Limit)
				{
					Table.Add(SlashUpper, 0xA3D);
					Table.Add(Knife, 0x51E);
					Table.Add(Jumps, 0x28F);
					Table.Add(Dash, 0x7AE);
					if (bPower)
					{
						Table.Add(KickUpper, 0x7AE);
					}
				}
				else if (Limit < High)
				{
					Table.Add(Dash, 0xA3D);
					Table.Add(Jumps, 0x51E);
				}
				else
				{
					Table.Add(Strikes, 0xA3D);
					Table.Add(SlashUpper, 0x7AE);
					Table.Add(Slide, 0x7AE);
					Table.Add(Knife, 0x51E);
					Table.Add(Jumps, 0x28F);
					Table.Add(Dash, 0xA3D);
					if (bPower)
					{
						Table.Add(Rush, 0x51E);
						Table.Add(KickUpper, 0x51E);
						Table.Add(DrawRise, 0x7AE);
					}
					if (bFireWave)
					{
						Table.Add(FireWave, 0x51E);
					}
					if (bBerserk)
					{
						Table.Add(Rocket, 0x51E);
					}
				}
				Table.Add(Guard, 0x7AE);
			}
		}
		return Table.Count == 0 ? -1 : Table.Pick(Random);
	}

	int32 FOswaldEnemy::ChooseAloft(const FTargetMeasure& Of, uint16 Ended)
	{
		using namespace OswaldEnemyAction;
		constexpr int32 Dash = ObjectAction::Dash;
		// A kick upper is followed by its kick fall; a target close below draws a thrust fall three times in ten.
		if (Ended == KickUpper)
		{
			return KickFall;
		}
		if (TargetInZone(Engaged, 3) && Random.Next() % 100u < 30u)
		{
			return ThrustFall;
		}
		const float Middle = Ranges()[2];
		const float Boundary = Parameters.Float(Parameter::BoundaryHeight);
		const float Limit = Parameters.Float(Parameter::LimitHeight);
		const bool bPower = PowerWait == 0;
		Combat::FWeightedChoices Table;
		if (Of.bBehind)
		{
			Table.Add(Dash, 0xCCC);
			Table.Add(Jumps, 0xCCC);
		}
		else if (Middle < Of.Gap)
		{
			Table.Add(Knife, 0x51E);
			Table.Add(Jumps, 0xF5C);
		}
		else if (Of.Height <= Boundary)
		{
			Table.Add(Dash, 0x28F);
			Table.Add(Strikes, 0x7AE);
			Table.Add(SlashDash, 0x51E);
			Table.Add(ThrustFall, 0x51E);
			Table.Add(Knife, 0x51E);
			Table.Add(Jumps, 0x51E);
			if (bPower)
			{
				Table.Add(Rush, 0x51E);
				Table.Add(KickFall, 0xF5C);
			}
		}
		else if (Of.Height <= Limit)
		{
			Table.Add(Dash, 0x28F);
			Table.Add(Knife, 0x51E);
			Table.Add(Jumps, 0x51E);
			Table.Add(ThrustFall, 0x7AE);
			Table.Add(Strikes, 0x51E);
			Table.Add(SlashDash, 0x51E);
			if (bPower)
			{
				Table.Add(KickFall, 0x11EB);
			}
			if (bBerserk)
			{
				Table.Add(Rocket, 0xA3D);
			}
		}
		else
		{
			Table.Add(Dash, 0x28F);
			Table.Add(Strikes, 0x51E);
			Table.Add(SlashDash, 0x51E);
			if (bBerserk)
			{
				Table.Add(Rocket, 0x51E);
			}
		}
		return Table.Count == 0 ? -1 : Table.Pick(Random);
	}

	void FOswaldEnemy::ScriptedList(int32 Index)
	{
		using namespace OswaldEnemyAction;
		constexpr uint16 Dash = ObjectAction::Dash, Guard = ObjectAction::Guard;
		int32 Result = 0;
		switch (Index)
		{
		case 0:
			// Two dashes, his warping jumps, his strikes and a kick fall.
			Result = RunCommands(1, {{Dash, true}, {Dash, true}, {WarpJumps, false}, {Strikes, false},
				{KickFall, false}});
			break;
		case 1:
			// Guarding between one strike, two, and all four.
			Result = RunCommands(1, {{Guard, false}, {OneStrike, false}, {Guard, false}, {TwoStrikes, false},
				{Guard, false}, {Strikes, false}});
			break;
		case 2:
			// A dash, a jump, a slide.
			Result = RunCommands(1, {{Dash, true}, {OneJump, true}, {Slide, false}});
			break;
		default:
			return;
		}
		if (Result == 1)
		{
			ChooseScriptedMode();
		}
	}
}
