#include "Simulation/Enemies/KingOoze.h"

#include "Simulation/Combat/BossGauge.h"
#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Combat/CombatTables.h"
#include "Simulation/Combat/DownKinds.h"
#include "Simulation/Effects/StageEffects.h"
#include "Simulation/Enemies/KingOozeParameters.h"
#include "Simulation/Enemies/Ooze.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/ObjectGroups.h"
#include "Simulation/Objects/RefinedObjects.h"

#include <algorithm>

namespace Psypher
{
	using namespace ObjectFlags;
	namespace Parameter = KingOozeParameter;

	namespace
	{
		/** Its poses by the request each answers. */
		struct FPose
		{
			int32 Request, Animation;
		};
		constexpr FPose Poses[] = {
			{10000, 1}, {10001, 0x27}, {10002, 4}, {10003, 3}, {10004, 5}, {10005, 6}, {10016, 0xA}, {10017, 0xB},
			{10018, 0xC}, {10019, 0xC}, {10020, 0xD}, {10021, 0x2F}, {10022, 0x2F}, {10023, 0x33}, {10028, 0x36},
			{10029, 0x37}, {10050, 0x28}, {10051, 0x29}, {10058, 0x2A}, {10059, 0x2B}, {10060, 0x2C}, {10061, 0x28},
			{10062, 2},
		};

		/** Its sizes' scales and the rates their animations play at. */
		constexpr float Scales[] = {1.6f, 1.0f, 0.65f};
		constexpr float Paces[] = {0.8f, 1.0f, 1.6f};
		/** The least and most oozes each size splashes out as it goes down. */
		constexpr int32 Splashes[][2] = {{2, 3}, {1, 2}, {0, 1}};

		/** Its zones, facing right: before it, and further before it. */
		constexpr std::array<float, 4> Zones[] = {{0.0f, -250.0f, 220.0f, 0.0f}, {0.0f, -250.0f, 500.0f, 0.0f}};

		/** Its choices' weights. */
		constexpr int32 A = 0x28F, B = 0x51E, C = 0x7AE, D = 0xA3D, E = 0xF5C;
	}

	FKingOoze::FKingOoze(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FRefinedEnemy(BodyAnimations, InParameters, InRandom)
	{
		ObjectType = Type;
		Variant = InVariant;
		// The factory's set-up: its height within a spread of none.
		Height = 100.0f + Combat::RandomBetween(Random, -0.0f, 0.0f);
	}

	int32 FKingOoze::MapAnimation(int32 Request)
	{
		for (const FPose& Pose : Poses)
		{
			if (Pose.Request == Request)
			{
				return Pose.Animation;
			}
		}
		return -1;
	}

	std::array<float, 4> FKingOoze::Ranges() const
	{
		return {Parameters.Float(Parameter::RangeNearest) * DrawScale[0],
			Parameters.Float(Parameter::RangeShort) * DrawScale[0], Parameters.Float(Parameter::RangeMiddle) * DrawScale[0],
			Parameters.Float(Parameter::RangeLong) * DrawScale[0]};
	}

	FMoveSpeeds FKingOoze::WalkSpeeds() const
	{
		FMoveSpeeds Speeds = FRefinedEnemy::WalkSpeeds();
		Speeds.Speed = Parameters.Float(Parameter::MoveSpeed) / DrawScale[0];
		return Speeds;
	}

	float FKingOoze::MoveWidth() const
	{
		// Scaled twice over; none while it draws its oozes in.
		return Action() == KingOozeAction::Absorb ? 0.0f : ScaledWidth() * DrawScale[0];
	}

	const std::array<float, 4>* FKingOoze::Zone(int32 Index) const
	{
		return 0 <= Index && Index < static_cast<int32>(std::size(Zones)) ? &Zones[Index] : nullptr;
	}

	int32 FKingOoze::IdleChoiceFrames(uint16 /*Ended*/) const
	{
		return static_cast<int32>(Parameters.Float(Parameter::IdleFrames + static_cast<std::size_t>(Size)));
	}

	bool FKingOoze::MayChooseAfter(uint16 Action) const
	{
		return Action == KingOozeAction::Absorb || Action == KingOozeAction::Send || FRefinedEnemy::MayChooseAfter(Action);
	}

	void FKingOoze::Forget(const FRefinedObject& Gone)
	{
		FRefinedEnemy::Forget(Gone);
		const auto Is = [&Gone](const FOoze* Ooze) { return static_cast<const FRefinedObject*>(Ooze) == &Gone; };
		std::erase_if(ToAbsorb, Is);
		std::erase_if(ToSend, Is);
	}

	void FKingOoze::DressShot(int32 Kind, FShotLook& Look)
	{
		if (Kind < KingOozeShot::Wave || KingOozeShot::Last < Kind)
		{
			return;
		}
		Look = FShotLook{};
		Look.Animations = Objects != nullptr ? Objects->EffectAnimations() : nullptr;
		Look.Poses[3] = 0x28;
	}

	void FKingOoze::ClassAfterSequence()
	{
		DrawScale = {Scales[Size], Scales[Size]};
		AnimationPace = Paces[Size];
	}

	void FKingOoze::ClassSetUp()
	{
		FRefinedEnemy::ClassSetUp();
		Size = Variant == 1 || Variant == Smallest ? Variant : Largest;
		// Divided from another, it takes on what was left of that one's gauge (the smallest, none).
		if (0 <= DividedReserve)
		{
			if (FBossGauge* Gauge = Objects != nullptr ? Objects->Gauges().StandingFor(*this) : nullptr)
			{
				Gauge->Reserve = Size == Smallest ? 0 : DividedReserve;
				if (Gauge->Reserve < 1)
				{
					Gauge->bActive = false;
				}
			}
			DividedReserve = 0;
		}
		if (DividedBy != -1)
		{
			KnockDown(-FacingX, DividedBy, nullptr);
		}
	}

	// What a hit does to it.

	void FKingOoze::GaugeBroken()
	{
		FRefinedEnemy::GaugeBroken();
		if (Size == Smallest)
		{
			return;
		}
		// A bar broken divides it once its gauge is spent; while that still stands, only the largest, its hit points low.
		const FBossGauge* Gauge = Objects != nullptr ? Objects->Gauges().Of(*this) : nullptr;
		if (Gauge != nullptr && Gauge->bActive
			&& (Parameters.Float(Parameter::DivideShare) <= HitPointShare() || Size != Largest))
		{
			return;
		}
		bDivides = true;
	}

	void FKingOoze::AfterHit(FHitRecord& Hit)
	{
		FRefinedEnemy::AfterHit(Hit);
		if (HitPoints == 0)
		{
			return;
		}
		const uint16 Doing = Action();
		const bool bByFoe = Hit.Attacker != nullptr && ObjectGroups::Hostile(Group, Hit.Attacker->Group);
		const bool bLeaping = Doing == KingOozeAction::Leap || Doing == KingOozeAction::Bounds;
		if (Size == Smallest
			&& (bLeaping || ((Doing == ObjectAction::Down || Doing == KingOozeAction::Rebound) && bByFoe)))
		{
			StartRebound(Hit);
			return;
		}
		// Struck out of a leap (or its bouncing), it is knocked down by that attack's own kind.
		if ((bLeaping || Doing == KingOozeAction::Rebound) && bByFoe && Hit.Record != nullptr)
		{
			DividedBy = Hit.Record->DownKind();
			KnockDown(Hit.KnockbackDirection, DividedBy, nullptr);
		}
	}

	void FKingOoze::StartRebound(const FHitRecord& Hit)
	{
		if (Action() != KingOozeAction::Rebound)
		{
			Bounces = 0;
		}
		Bounces = std::max(0, Bounces);
		MostBounces = static_cast<int32>(Parameters.Float(Parameter::ReboundCount));
		ReboundWay = Hit.KnockbackDirection;
		Request(KingOozeAction::Rebound);
	}

	void FKingOoze::StartReaction(int32 Reaction)
	{
		FRefinedEnemy::StartReaction(Reaction);
		if (Reaction == ObjectAction::Down)
		{
			RaiseOwnEffect(0x2E);
		}
	}

	void FKingOoze::FlinchBegun()
	{
		SplashOozes(1, 2);
	}

	void FKingOoze::DownBegun()
	{
		// Thrown up and on as it goes down, splashing.
		constexpr float Across = 107.0f, Up = -125.0f;
		Body.Motion.Position[0] = (0.0f <= VelocityX ? Across : -Across) * DrawScale[0] + Body.Motion.Position[0];
		Body.Motion.Position[1] = DrawScale[1] * Up + Body.Motion.Position[1];
		SplashOozes(Splashes[Size][0], Splashes[Size][1]);
		if (!std::exchange(bDivides, false) || Size == Smallest || HitPoints == 0 || Objects == nullptr)
		{
			return;
		}
		// It divides: another of the next size down, a middle boss that takes its gauge's reserve on, and itself that
		// size, made anew.
		FRefinedEnemy* const Made = Objects->MakeActor(Type, Size + 1, *this, Body.Motion.Position, FacingX,
			EBossRank::Middle);
		if (Made == nullptr)
		{
			return;
		}
		FKingOoze& Other = static_cast<FKingOoze&>(*Made);
		Other.DividedBy = DividedBy;
		const FBossGauge* Gauge = Objects->Gauges().Of(*this);
		Other.DividedReserve = Gauge != nullptr ? Gauge->Reserve : 0;
		++Size;
		BecomeVariant(Other.Variant);
	}

	void FKingOoze::SplashOozes(int32 Least, int32 Most)
	{
		if (Objects == nullptr)
		{
			return;
		}
		FActorQuery Query;
		Query.Type = FOoze::Type;
		Query.Variant = SplashedOoze;
		Query.Side = EQuerySide::Any;
		Query.Admits = FActorQuery::Dead | FActorQuery::Hidden | FActorQuery::Airborne | FActorQuery::Down
			| FActorQuery::OffView | FActorQuery::Status5 | FActorQuery::Attached | FActorQuery::Status3;
		std::vector<FRefinedObject*> About;
		Objects->Query(Query, &About);
		const int32 Room = static_cast<int32>(Parameters.Float(Parameter::OozesMost)) - static_cast<int32>(About.size());
		if (Room <= 0)
		{
			return;
		}
		const int32 Count = std::min(Combat::RandomInt(Random, Least, Most + 1), Room);
		const std::array<float, 2> Place = Body.Motion.Position;
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const float Back = static_cast<float>(Index) * Parameters.Float(Parameter::SplashStep) * FacingX;
			Objects->MakeActor(FOoze::Type, SplashedOoze, *this, {Place[0] - Back, Place[1]}, FacingX);
		}
	}

	void FKingOoze::TakeIn()
	{
		constexpr int32 Healing = 0xA5;
		bTookOoze = true;
		const float Share = Combat::RandomBetween(Random, 0.8f, 1.0f) * Parameters.Float(Parameter::HealShare);
		TakeStatusHurt(static_cast<int32>(-(Share * static_cast<float>(MostHitPoints()))), Healing);
	}

	// Its choice.

	std::vector<FOoze*> FKingOoze::OozesNotIn(uint16 Action) const
	{
		std::vector<FOoze*> Out;
		if (Objects == nullptr)
		{
			return Out;
		}
		FActorQuery Query;
		Query.Source = this;
		Query.Side = EQuerySide::Friendly;
		Query.Type = FOoze::Type;
		Query.Variant = SplashedOoze;
		Query.Action = Action;
		Query.Admits = FActorQuery::Airborne | FActorQuery::Down | FActorQuery::OffView | FActorQuery::NotAction
			| FActorQuery::Status5 | FActorQuery::Attached | FActorQuery::Status3;
		std::vector<FRefinedObject*> Found;
		Objects->Query(Query, &Found);
		for (FRefinedObject* Near : Found)
		{
			FOoze* const Ooze = static_cast<FOoze*>(Near);
			if (Ooze->Call() == FOoze::ECall::None)
			{
				Out.push_back(Ooze);
			}
		}
		return Out;
	}

	int32 FKingOoze::Choose(const FTargetMeasure& Of)
	{
		using namespace KingOozeAction;
		const auto Reach = Ranges();
		const float Far = Parameters.Float(Parameter::FarHeight), Limit = Parameters.Float(Parameter::LimitHeight);
		// The oozes about: those it may draw in (when hurt), as many as it may at once, and those it may send.
		ToAbsorb = OozesNotIn(OozeAction::Absorbed);
		if (const std::size_t Most = static_cast<std::size_t>(static_cast<int32>(Parameters.Float(Parameter::AbsorbMost)));
			Most < ToAbsorb.size())
		{
			ToAbsorb.resize(Most);
		}
		const bool bAbsorbs = !ToAbsorb.empty() && HitPointShare() < 1.0f;
		ToSend = OozesNotIn(OozeAction::Rush);
		Combat::FWeightedChoices Out;
		const auto Add = [&Out](std::initializer_list<int32> Actions, int32 Weight)
		{
			for (const int32 Action : Actions)
			{
				Out.Add(Action, Weight);
			}
		};
		const auto AddOozes = [&](int32 AbsorbWeight, int32 SendWeight)
		{
			if (bAbsorbs)
			{
				Out.Add(Absorb, AbsorbWeight);
			}
			if (!ToSend.empty())
			{
				Out.Add(Send, SendWeight);
			}
		};
		if (Of.bBehind)
		{
			Out.Add(ObjectAction::Turn, 0x1999);
			AddOozes(C, C);
		}
		else if (Of.Gap < Reach[0])
		{
			if (Size == Largest)
			{
				Out.Add(Stamp, C);
				Out.Add(Punches, D);
				Out.Add(Leap, C);
			}
			else
			{
				Out.Add(Stamp, D);
				Out.Add(Grab, E);
			}
		}
		else if (Of.Gap < Reach[1])
		{
			if (Limit < Of.Height)
			{
				return Leap;
			}
			if (Far < Of.Height)
			{
				Out.Add(HighLunge, E);
				Out.Add(Leap, D);
			}
			else if (Size == Largest)
			{
				Add({Lunge, Leap, Punches, Grab, Slam, Rushes}, A);
			}
			else
			{
				Add({Lunge, Punches, Grab, Slam, Rushes}, A);
			}
		}
		else if (Of.Gap < Reach[2])
		{
			if (Limit < Of.Height)
			{
				if (Size == Largest)
				{
					return ObjectAction::Walk;
				}
				Out.Add(ObjectAction::Walk, B);
				Out.Add(Bounds, 0x147A);
			}
			else if (Far < Of.Height)
			{
				if (Size == Largest)
				{
					return Leap;
				}
				Out.Add(Leap, A);
				Out.Add(Bounds, 0x170A);
			}
			else
			{
				Add({Bite, Leap, Bounds, Slam, Punches, Swallow, Grab, Rushes}, A);
				AddOozes(A, A);
			}
		}
		else if (Size == Largest)
		{
			Out.Add(ObjectAction::Walk, B);
			Out.Add(Bounds, C);
			AddOozes(B, B);
		}
		else
		{
			Out.Add(ObjectAction::Walk, A);
			Out.Add(Bounds, Size == Smallest ? 0x11EB : C);
			AddOozes(Size == Smallest ? A : E, C);
		}
		return Out.Pick(Random);
	}

	bool FKingOoze::ChooseAttacking()
	{
		if (Target == nullptr || !Target->CanBeTargeted())
		{
			return false;
		}
		const FTargetMeasure Measure = MeasureTarget(*Target);
		const int32 Chosen = Choose(Measure);
		const auto Reach = Ranges();
		const std::size_t By = static_cast<std::size_t>(Size);
		switch (Chosen)
		{
		case ObjectAction::Walk:
		{
			// From beyond its short range, up to it (within its middle, right up); from within it, back to its middle.
			const float Distance = Reach[1] < Measure.Gap ? (Measure.Gap < Reach[2] ? 0.0f : Reach[1]) : Reach[2];
			return OrderWalk(Distance, *Target, false);
		}
		case KingOozeAction::Leap:
			Point = Measure.Place;
			break;
		case KingOozeAction::Bounds:
			Point = Measure.Place;
			BoundCount = static_cast<int32>(Parameters.Float(Parameter::BoundCount + By));
			BoundsMade = 0;
			BoundSpeed = {Parameters.Float(Parameter::BoundSpeeds + 2 * By), Parameters.Float(Parameter::BoundSpeeds + 2 * By + 1)};
			break;
		case KingOozeAction::Punches:
		{
			constexpr int32 Counts[] = {2, 3, 5};
			PunchCount = Counts[Size];
			PunchesMade = 0;
			break;
		}
		case KingOozeAction::Absorb:
			if (ToAbsorb.empty())
			{
				return false;
			}
			for (FOoze* Ooze : ToAbsorb)
			{
				Ooze->CallInto(*this);
			}
			break;
		case KingOozeAction::Rushes:
			RushCount = 3;
			RushesMade = 0;
			break;
		case KingOozeAction::Send:
			if (ToSend.empty())
			{
				return false;
			}
			for (FOoze* Ooze : ToSend)
			{
				Ooze->SendToRush();
			}
			break;
		default:
			break;
		}
		Request(static_cast<uint16>(Chosen));
		return true;
	}
}
