#include "Simulation/Enemies/Leventhan.h"

#include "Simulation/Combat/AttachedEffects.h"
#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Enemies/LeventhanParameters.h"
#include "Simulation/Enemies/Salamander.h"
#include "Simulation/Objects/ActorQuery.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Shots/LeventhanShots.h"
#include "Sound/SpriteSoundOwner.h"

#include <cmath>

namespace Psypher
{
	using namespace ObjectFlags;
	namespace Parameter = LeventhanParameter;

	namespace
	{
		/** A pick from one of its choice tables: a draw over the weights' total. */
		template <std::size_t Count>
		int32 Draw(Simulation::FMersenneTwister& Random, const int32 (&Choices)[Count], const int32 (&Weights)[Count])
		{
			uint32 Total = 0;
			for (const int32 Weight : Weights)
			{
				Total += static_cast<uint32>(Weight);
			}
			return Combat::WeightedPick(Random, Choices, Weights, Total);
		}

		/** Its poses by the request each answers, in the air and on the ground (-1: none). */
		struct FPose
		{
			int32 Request, Air, Ground;
		};
		constexpr FPose Poses[] = {
			{10001, 0x17, 0x17}, {10002, 0xA, 0xA}, {10003, 9, 9}, {10004, 0xB, 0xB}, {10005, 0xC, 0xC},
			{10007, 0xE, 0xE}, {10008, 0xD, 0xD}, {10009, 0xF, 0xF}, {10010, 0x10, 0x10}, {10012, 0xA, 0xA},
			{10013, 9, 9}, {10014, 0xB, 0xB}, {10015, 0xC, 0xC}, {10021, 0x18, 0x18}, {10022, 0x19, 0x19},
			{10023, 0x1A, 0x1A}, {10028, 0x1B, 0x1B}, {10029, 0x1C, 0x1D}, {10031, 0x11, 0x75}, {10032, 0x12, 0x76},
			{10033, 0x13, 0x77}, {10034, 0x14, 0x78}, {10042, 0x11, -1}, {10043, 0x12, -1}, {10044, 0x13, -1},
			{10045, 0x14, -1}, {10050, 0x6D, 0x6D}, {10051, 0x6E, 0x6E}, {10052, 0x15, 0x74}, {10053, 0x16, 0x16},
			{10054, 0x16, 0x16}, {10055, 0x15, 0x15}, {10056, 0x16, 0x16}, {10057, 0x16, 0x16}, {10061, 0x6D, 0x6D},
			{10062, 8, 0x73},
		};
		/** Its stance's guard poses, which it has but weakened. */
		constexpr int32 GuardPoses[3] = {0x2B, 0x2C, 0x2D};

		/** The glow about it while berserk, and its colour then. */
		constexpr int32 BerserkGlow = 0x83;
		constexpr uint32 BerserkColour = 0xFFC0C0FFu;
		/** Its egg is thrown back and up from its hand as it is knocked down. */
		constexpr float EggThrowUp = -0.5f;
		/** Its second flags: unshaken by strikes (it keeps its action), and not to be held. */
		constexpr uint32 Unshaken = 1u << 8, Unholdable = 1u << 0;
		/** Raised, it refuses the statuses a held body refuses. */
		constexpr uint32 RefusesHeldStatuses = 1u << 14;
		/** The salamanders it calls: the larger, come in by their entry pose. */
		constexpr int32 SalamanderEntry = 1;
	}

	FLeventhan::FLeventhan(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FRefinedEnemy(BodyAnimations, InParameters, InRandom)
	{
		ObjectType = Type;
		Variant = InVariant;
		// The factory's set-up: its height within a spread of none.
		Height = Parameters.Float(Parameter::FlyHeight) + Combat::RandomBetween(Random, -0.0f, 0.0f);
	}

	void FLeventhan::SetState(EState To, std::size_t Seconds)
	{
		Current = To;
		StateFrames = StateMost = static_cast<int32>(static_cast<float>(Parameters.Int(Seconds)) * 60.0f);
	}

	void FLeventhan::EggCaught()
	{
		if (Current != EState::Normal)
		{
			SetState(EState::Normal, Parameter::NormalSeconds);
		}
		bBerserkAsked = true;
	}

	void FLeventhan::Forget(const FRefinedObject& Gone)
	{
		FRefinedEnemy::Forget(Gone);
		for (FRefinedShot** Held : {&FireballShot, &EggShot})
		{
			if (*Held == &Gone)
			{
				*Held = nullptr;
			}
		}
		if (LaserShot == &Gone)
		{
			LaserShot = nullptr;
		}
	}

	FSpriteSoundOwner FLeventhan::SoundsAs() const
	{
		FSpriteSoundOwner Owner = FRefinedEnemy::SoundsAs();
		Owner.Kind = ESpriteSoundOwner::LeavanthanEgg;
		Owner.EggState = static_cast<int32>(Current);
		return Owner;
	}

	int32 FLeventhan::MapAnimation(int32 Request)
	{
		if (Request == 10000)
		{
			// Aloft, one of its eight idles by a draw.
			return bFlying ? static_cast<int32>(Random.Next() & 7u) : 0x72;
		}
		if (10046 <= Request && Request <= 10048)
		{
			return Current != EState::Weak ? GuardPoses[Request - 10046] : -1;
		}
		for (const FPose& Pose : Poses)
		{
			if (Pose.Request == Request)
			{
				return bFlying ? Pose.Air : Pose.Ground;
			}
		}
		return -1;
	}

	std::array<float, 4> FLeventhan::Ranges() const
	{
		return {Parameters.Float(Parameter::RangeNearest), Parameters.Float(Parameter::RangeShort),
			Parameters.Float(Parameter::RangeMiddle), Parameters.Float(Parameter::RangeLong)};
	}

	int32 FLeventhan::IdleChoiceFrames(uint16 /*Ended*/) const
	{
		switch (Current)
		{
		case EState::Weak:
			return Parameters.Int(Parameter::WeakIdleFrames);
		case EState::Berserk:
			return Parameters.Int(Parameter::BerserkIdleFrames);
		default:
			return Parameters.Int(Parameter::IdleFrames);
		}
	}

	FMoveSpeeds FLeventhan::WalkSpeeds() const
	{
		return {Parameters.Float(Parameter::MoveSpeed), Parameters.Float(Parameter::MoveGain),
			Parameters.Float(Parameter::MoveSlowing)};
	}

	FMoveSpeeds FLeventhan::RunSpeeds() const
	{
		return {Parameters.Float(Parameter::DashSpeed), Parameters.Float(Parameter::DashGain),
			Parameters.Float(Parameter::DashSlowing)};
	}

	std::array<float, 2> FLeventhan::DashSpeed() const
	{
		// Its leap back: straight back aloft; back and up a little from the ground.
		if (bFlying)
		{
			return {Parameters.Float(Parameter::AvoidSpeed), 0.0f};
		}
		return {Parameters.Float(Parameter::AvoidLandSpeed), -Parameters.Float(Parameter::AvoidLandRise)};
	}

	std::array<float, 2> FLeventhan::DashSlowing() const
	{
		return {Parameters.Float(Parameter::AvoidSlowing), 0.0f};
	}

	bool FLeventhan::DashAction()
	{
		ObjectFlags[0] |= Object::Floating;
		if (!FRefinedEnemy::DashAction())
		{
			return false;
		}
		// Done, it stays aloft unless it came down on the ground.
		SetVelocity({0.0f, 0.0f});
		bFlying = !Grounded();
		return true;
	}

	void FLeventhan::ClassBeforeStep()
	{
		ObjectFlags[1] |= Object1::Anchored;
		Hidden = Current == EState::Weak ? 0xFFFFu : 0u;
		// Berserk and alive, it glows red and is neither flinched nor knocked down, nor takes a status.
		uint32 Colour = 0xFFFFFFFFu;
		const bool bBerserk = Current == EState::Berserk && HitPoints != 0;
		if (bBerserk)
		{
			if (Aura == nullptr)
			{
				if (FStageEffect* Glow = RaiseOwnEffect(BerserkGlow))
				{
					Aura.Hold(*Glow);
					Glow->Attach(*this, false, -1);
				}
			}
			ObjectFlags[1] |= Object1::RefusesStagger | Object1::RefusesDown | Unholdable;
			Colour = BerserkColour;
		}
		if (Aura != nullptr && !bBerserk)
		{
			Aura->End();
			Aura.LetGo();
		}
		const FSpriteColour Given{static_cast<uint8>(Colour), static_cast<uint8>(Colour >> 8),
			static_cast<uint8>(Colour >> 16), static_cast<uint8>(Colour >> 24)};
		BodySprite.ColourTargets[0] = Given;
		BodySprite.ColourFades[0] = 0;
		BodySprite.Colours[0] = Given;
		if (0 < StateFrames)
		{
			--StateFrames;
		}
	}

	void FLeventhan::AfterStep()
	{
		// Weakened, or no longer weak, it changes its look's second sprite, and its body plays its pose again where it
		// was, which begins it anew as a change of pose does.
		if ((Current == EState::Weak) != (Stepped == EState::Weak))
		{
			PlayAnimation(BodySprite.Animation, BodySprite.TimeUnlooped, false);
		}
		Stepped = Current;
	}

	void FLeventhan::ActionChanging(uint16 Next)
	{
		// Knocked down it falls; whatever it moves on to, its laser ends.
		if (Next == ObjectAction::Down)
		{
			bFlying = false;
		}
		if (LaserShot != nullptr && LaserShot->Action() != ShotAction::Vanish)
		{
			LaserShot->EndHeld();
		}
		// Its cry waits only through its down and its getting up, and not stunned.
		if ((Next != ObjectAction::Down && Next != ObjectAction::GetUp) || HasEffect(EffectKind::Stun))
		{
			bCries = false;
		}
	}

	void FLeventhan::DressShot(int32 Kind, FShotLook& Look)
	{
		switch (Kind)
		{
		case LeventhanShot::KickWave:
			// One of the common effects' two waves by a draw.
			Look.Poses[3] = static_cast<int32>(Random.Next() & 1u) + 0x2D;
			break;
		case LeventhanShot::Fireball:
			Look.Animations = &Animations;
			Look.Poses[1] = 0x34;
			Look.Poses[3] = 0x35;
			Look.Poses[7] = 0x36;
			break;
		case LeventhanShot::Laser:
			Look.Animations = &Animations;
			Look.Sign = ERadarSign::Mark;
			Look.Poses[3] = 0x40;
			Look.Poses[8] = 0x41;
			Look.EndingPose = -1;
			break;
		case LeventhanShot::LongLaser:
			Look.Animations = &Animations;
			Look.Sign = ERadarSign::Mark;
			Look.Poses[3] = 0x55;
			Look.Poses[8] = 0x56;
			Look.EndingPose = 0x57;
			break;
		case LeventhanShot::Egg:
			Look.Animations = &Animations;
			Look.Poses[3] = 0x1E;
			Look.Poses[7] = 0x1F;
			break;
		default:
			break;
		}
	}

	bool FLeventhan::DownFlight(uint32 Level)
	{
		// Knocked down in its normal state with its time out, it drops its egg from its hand as the pose shows it, then is
		// weakened; it will cry as it gets up.
		if (EggShot == nullptr && Current == EState::Normal && StateFrames == 0 && ShotPointPosed())
		{
			if (const std::optional<std::array<float, 2>> Hand = BoxCorner(3, 0))
			{
				EggShot = LaunchShot(LeventhanShot::Egg, *Hand, {-FacingX, EggThrowUp});
				if (EggShot != nullptr)
				{
					const std::array<float, 2> Speeds = EggShot->Speeds();
					EggShot->SetStartSpeed(Combat::RandomBetween(Random, Speeds[0], Speeds[1]));
					if (Current != EState::Weak)
					{
						SetState(EState::Weak, Parameter::WeakSeconds);
					}
					bCries = true;
				}
			}
		}
		if (HasEffect(EffectKind::Stun))
		{
			bCries = false;
		}
		else if (bCries)
		{
			ObjectFlags[0] |= Object::Sixteen;
		}
		return FRefinedEnemy::DownFlight(Level);
	}

	bool FLeventhan::GetUpStep(uint32 Level)
	{
		return bCries ? CryStep(Level) : FRefinedEnemy::GetUpStep(Level);
	}

	bool FLeventhan::CryStep(uint32 Level)
	{
		// It cries out unshakable, taking no status, calling its salamanders.
		ObjectFlags[1] |= Object1::RefusesStagger | Object1::RefusesDown | Unholdable | Unshaken | Object1::Unstoppable;
		ObjectFlags[0] |= RefusesHeldStatuses;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x1D);
			}
			if (AnimationEnded())
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
		{
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x7F);
			}
			constexpr uint32 StrikeEvent = 1u << 5;
			if ((BodyEvents.Flags & StrikeEvent) != 0)
			{
				Sequence.NextStep(Level);
			}
			return false;
		}
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x80);
			}
			if (BodySprite.MainTrackTurnedBack())
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 3:
			if (Sequence.OnEntry(Level, true))
			{
				CallSalamanders();
			}
			if (static_cast<uint32>(Parameters.Int(Parameter::CryFrames)) < Sequence.Ages()[Level])
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 4:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x81);
			}
			return AnimationEnded();
		default:
			return false;
		}
	}

	void FLeventhan::CallSalamanders()
	{
		if (Objects == nullptr)
		{
			return;
		}
		// Its friends about, of any type, at any distance, whatever their state.
		FActorQuery Query;
		Query.Source = this;
		Query.Side = EQuerySide::Friendly;
		Query.Admits = FActorQuery::Airborne | FActorQuery::Down | FActorQuery::OffView | FActorQuery::Status5
			| FActorQuery::Attached | FActorQuery::Status3;
		std::vector<FRefinedObject*> Found;
		Objects->Query(Query, &Found);
		const int32 About = static_cast<int32>(Found.size());
		const int32 Wanted = static_cast<int32>(Parameters.Float(Parameter::CrySummons));
		if (Wanted <= About)
		{
			return;
		}
		// As many as it lacks, by turns ahead of it and behind, each pair a spacing further out, each on the floor there.
		const float Spacing = Parameters.Float(Parameter::CrySpacing);
		for (int32 Index = 0; Index != Wanted - About; ++Index)
		{
			const float Side = (Index & 1) != 0 ? -FacingX : FacingX;
			const std::array<float, 2> Own = Body.Motion.Position;
			const float X = Own[0] + Side * static_cast<float>(Index / 2 + 1) * Spacing;
			const float Floor = FloorHeightAt({X, Own[1]});
			if (Floor < 100000.0f)
			{
				if (FRefinedEnemy* Made = Objects->MakeActor(FSalamander::Type, FSalamander::Larger, *this, {X, Floor},
					Side))
				{
					Made->SetEntranceMode(SalamanderEntry);
				}
			}
		}
	}

	FRefinedObject* FLeventhan::ThinkTarget()
	{
		// Weakened, its time out, it seeks its egg.
		if (Current == EState::Weak && StateFrames == 0 && EggShot != nullptr)
		{
			return EggShot;
		}
		return Target;
	}

	bool FLeventhan::ChooseAttacking()
	{
		if (bBerserkAsked)
		{
			if (Current != EState::Berserk)
			{
				SetState(EState::Berserk, Parameter::BerserkSeconds);
			}
			bBerserkAsked = false;
		}
		if (Current == EState::Berserk && StateFrames == 0)
		{
			SetState(EState::Normal, Parameter::NormalSeconds);
		}
		if (Engaged == nullptr || !Engaged->CanBeTargeted())
		{
			return false;
		}
		const FTargetMeasure Measure = MeasureTarget(*Engaged);
		int32 Chosen = -1;
		if (bFlying)
		{
			Chosen = ChooseInAir(Measure);
		}
		else
		{
			Chosen = Current == EState::Weak ? ChooseWeakOnGround(Measure) : ChooseOnGround(Measure);
		}
		const auto Bounds = Ranges();
		const float Short = Bounds[1], Middle = Bounds[2], Long = Bounds[3];
		switch (Chosen)
		{
		case -1:
			return false;
		case ObjectAction::Walk:
		{
			// Beyond its short range it closes to it while within its long one; else to its middle range.
			float Distance = Middle;
			if (Short < Measure.Gap)
			{
				Distance = Measure.Gap < Long ? Short : Middle;
			}
			return OrderWalk(Distance, *Engaged, false);
		}
		case LeventhanAction::Roll:
		case LeventhanAction::Tackle:
			Point = Measure.Place;
			break;
		case LeventhanAction::SweptLaser:
			Point = {Measure.Place[0], Body.Motion.Position[1]};
			break;
		case LeventhanAction::Glide:
			// A middle range past its target.
			Point = {Measure.Place[0] + Middle * FacingX, Body.Motion.Position[1]};
			break;
		default:
			break;
		}
		Request(static_cast<uint16>(Chosen));
		return true;
	}

	int32 FLeventhan::ChooseInAir(const FTargetMeasure& Of)
	{
		// Above its height over a target ahead and not above it, it floats back down first.
		if (0.0f < Of.Below && !Of.bBehind && Height < HeightAboveFloor())
		{
			return EnemyAction::FloatToHeight;
		}
		int32 Chosen = -1;
		switch (Current)
		{
		case EState::Berserk:
			Chosen = ChooseInAirBerserk(Of);
			break;
		case EState::Weak:
			Chosen = ChooseInAirWeak(Of);
			break;
		case EState::Normal:
			Chosen = ChooseInAirNormal(Of);
			break;
		}
		if (0 <= Chosen && Chosen != ObjectAction::Idle)
		{
			return Chosen;
		}
		// With nothing to do, strayed from its height it floats back to it.
		return 30.0f < std::fabs(HeightAboveFloor() - Height) ? EnemyAction::FloatToHeight : Chosen;
	}

	int32 FLeventhan::ChooseInAirNormal(const FTargetMeasure& Of)
	{
		using namespace LeventhanAction;
		const auto Bounds = Ranges();
		const float Nearest = Bounds[0], Short = Bounds[1], Long = Bounds[3];
		const float Far = Parameters.Float(Parameter::FarHeight), Limit = Parameters.Float(Parameter::LimitHeight);
		const float Gap = Of.Gap, Up = Of.Height;
		constexpr int32 Walk = ObjectAction::Walk, Guard = ObjectAction::Guard, Dash = ObjectAction::Dash;
		constexpr int32 Turn = ObjectAction::Turn;
		int32 Chosen = -1;
		if (Of.bBehind)
		{
			Chosen = Turn;
			if (Gap < Short)
			{
				Chosen = Draw(Random, {Turn, Dash}, {0xB332, 0x4CCC});
			}
		}
		else if (Of.Below <= 0.0f)
		{
			// A target above it.
			if (Gap < Short)
			{
				if (Up <= Far)
				{
					Chosen = Draw(Random, {Smash, Roll, Dash, Guard}, {0x4CCC, 0x4CCC, 0x4CCC, 0x1999});
				}
				else if (Up <= Limit)
				{
					Chosen = Draw(Random, {-1, Dash, Guard}, {0x4CCC, 0x7FFF, 0x3333});
				}
			}
			else if (Gap < Long)
			{
				if (Far < Up)
				{
					if (Up <= Limit)
					{
						Chosen = Draw(Random, {-1, Dash, Guard}, {0x4CCC, 0x7FFF, 0x3333});
					}
				}
				else
				{
					Chosen = Draw(Random, {Roll, ShortLaser, Guard}, {0x7FFF, 0x6666, 0x1999});
				}
			}
			else if (Up <= Far)
			{
				Chosen = Walk;
			}
		}
		else if (Gap < Nearest)
		{
			if (Up <= Far)
			{
				Chosen = Draw(Random, {TailSwipe, Kick, Fireball, Dash}, {0x4CCC, 0x4CCC, 0x3333, 0x3333});
			}
			else if (Up <= Limit)
			{
				Chosen = Draw(Random, {-1, Dash, Guard}, {0x4CCC, 0x7FFF, 0x3333});
			}
		}
		else if (Gap < Short)
		{
			if (Up <= Far)
			{
				Chosen = Draw(Random, {Roll, Smash, Kick, Fireball, ShortLaser, SweptLaser, Glide},
					{0x4CCC, 0x4CCC, 0x4CCC, 0x3333, 0x1999, 0x1999, 0x1999});
			}
			else if (Up <= Limit)
			{
				Chosen = Draw(Random, {Roll, Kick, Fireball}, {0x4CCC, 0x4CCC, 0x3333});
			}
		}
		else if (Gap < Long)
		{
			if (Far < Up)
			{
				if (Up <= Limit)
				{
					Chosen = Draw(Random, {SweptLaser, Glide, Kick, Fireball}, {0x4CCC, 0x4CCC, 0x4CCC, 0x3333});
				}
			}
			else
			{
				Chosen = Draw(Random, {ShortLaser, SweptLaser, Glide, Kick, Fireball},
					{0x4CCC, 0x4CCC, 0x4CCC, 0x4CCC, 0x3333});
			}
		}
		else if (Up <= Far)
		{
			Chosen = Walk;
		}
		// A test setting of the original's: its fireball whatever the place.
		return Parameters.Int(Parameter::FireballOnly) != 0 ? Fireball : Chosen;
	}

	int32 FLeventhan::ChooseInAirWeak(const FTargetMeasure& Of)
	{
		const auto Bounds = Ranges();
		const float Short = Bounds[1], Middle = Bounds[2];
		const float Gap = Of.Gap;
		constexpr int32 Walk = ObjectAction::Walk, Guard = ObjectAction::Guard, Dash = ObjectAction::Dash;
		constexpr int32 Turn = ObjectAction::Turn, Glide = LeventhanAction::Glide;
		if (Of.bBehind)
		{
			return Turn;
		}
		// Seeking its egg, it glides at it from afar, or leaps back from it.
		if (Engaged == EggShot)
		{
			return Short <= Gap ? Glide : Dash;
		}
		if (Short <= Gap)
		{
			return Gap < Middle ? Draw(Random, {Guard, Glide, -1}, {0x6666, 0x6666, 0x3333}) : Walk;
		}
		return Draw(Random, {Walk, -1, Guard}, {0x6666, 0x6666, 0x3333});
	}

	int32 FLeventhan::ChooseInAirBerserk(const FTargetMeasure& Of)
	{
		using namespace LeventhanAction;
		const auto Bounds = Ranges();
		const float Short = Bounds[1], Long = Bounds[3];
		const float Far = Parameters.Float(Parameter::FarHeight), Limit = Parameters.Float(Parameter::LimitHeight);
		const float Gap = Of.Gap, Up = Of.Height;
		constexpr int32 Walk = ObjectAction::Walk, Dash = ObjectAction::Dash, Turn = ObjectAction::Turn;
		if (Of.bBehind)
		{
			return Gap < Short ? Draw(Random, {Turn, Dash}, {0x4CCC, 0xB332}) : Turn;
		}
		if (Of.Below <= 0.0f)
		{
			if (Gap < Short)
			{
				if (Up <= Far)
				{
					return Draw(Random, {Smash, Roll, ShortLaser, Dash}, {0x4CCC, 0x4CCC, 0x4CCC, 0x1999});
				}
				return Up <= Limit ? Draw(Random, {-1, Dash}, {0x4CCC, 0xB332}) : -1;
			}
			if (Gap < Long)
			{
				if (Far < Up)
				{
					return Up <= Limit ? Draw(Random, {Walk, Dash}, {0x7FFF, 0x7FFF}) : -1;
				}
				return Draw(Random, {LongLaser, ShortLaser, Roll}, {0x6666, 0x6666, 0x3333});
			}
			return Up <= Far ? Walk : -1;
		}
		if (Gap < Short)
		{
			return Up <= Limit ? Draw(Random, {Fireball, SweptLaser, Roll, Kick, Smash, Glide},
				{0x4CCC, 0x4CCC, 0x3333, 0x3333, 0x1999, 0x1999}) : -1;
		}
		if (Gap < Long)
		{
			return Up <= Limit ? Draw(Random, {LongLaser, ShortLaser, SweptLaser, Fireball, Glide, Kick},
				{0x4CCC, 0x4CCC, 0x4CCC, 0x3333, 0x3333, 0x1999}) : -1;
		}
		return Up <= Far ? Walk : -1;
	}

	int32 FLeventhan::ChooseOnGround(const FTargetMeasure& Of)
	{
		using namespace LeventhanAction;
		const auto Bounds = Ranges();
		const float Short = Bounds[1], Long = Bounds[3];
		const float Far = Parameters.Float(Parameter::FarHeight);
		constexpr int32 Guard = ObjectAction::Guard, Dash = ObjectAction::Dash, Turn = ObjectAction::Turn;
		if (Of.bBehind)
		{
			return Draw(Random, {Turn, Dash}, {0xB332, 0x4CCC});
		}
		if (Far < Of.Height)
		{
			return Draw(Random, {LandOrRise, Dash, Guard}, {0x6666, 0x6666, 0x3333});
		}
		if (Of.Gap < Short)
		{
			return Draw(Random, {Somersault, Tackle, Guard, Dash}, {0x7FFF, 0x4CCC, 0x1999, 0x1999});
		}
		if (Long <= Of.Gap)
		{
			return Draw(Random, {-1, Tackle, Dash, LandOrRise}, {0x4CCC, 0x4CCC, 0x3333, 0x3333});
		}
		return Draw(Random, {Tackle, Dash, LandOrRise}, {0x9999, 0x4CCC, 0x1999});
	}

	int32 FLeventhan::ChooseWeakOnGround(const FTargetMeasure& Of)
	{
		constexpr int32 Guard = ObjectAction::Guard, Turn = ObjectAction::Turn;
		constexpr int32 Rise = LeventhanAction::LandOrRise;
		if (Of.bBehind)
		{
			return Turn;
		}
		// Seeking its egg, it tackles into it.
		if (Engaged == EggShot)
		{
			return LeventhanAction::Tackle;
		}
		if (Of.Height <= Parameters.Float(Parameter::FarHeight))
		{
			return Draw(Random, {-1, Guard, Rise}, {0x7FFF, 0x3333, 0x4CCC});
		}
		return Draw(Random, {Rise, Guard}, {0xCCCC, 0x3333});
	}
}
