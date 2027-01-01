#include "Simulation/Enemies/RefinedEnemy.h"

#include "Simulation/ArrangementDrops.h"
#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Combat/DownKinds.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Math/TableSine.h"
#include "Simulation/Objects/StagePlaces.h"
#include "Text/GameTables.h"

#include <algorithm>
#include <cmath>

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		namespace Parameter
		{
			/** An enemy's idle before it chooses again; the first idle after its entrance. */
			constexpr std::size_t IdleFrames = 0x9D5, EntranceIdleFrames = 0x9D7;
			/** The frames an enemy holds its guard, by its rank: in the action style, in the ordinary game. */
			constexpr std::size_t ActionGuardTime = 0x9A3, OrdinaryGuardTime = 0x9A7;
			/** The cutting steps between an enemy's expert's cut shots. */
			constexpr std::size_t CutShotInterval = 0x9E3;
		}

		/** An enemy's phozons as it comes into play, and its wait before it may first spend them. */
		constexpr int32 FirstPhozons = 100000, FirstSkillWait = 60;

		/** The frames a raise of its gauges' needs holds before it wears away. */
		constexpr int32 GaugeHoldFrames = 300;

		/** The harder difficulties, on which its gauges' needs rise further and both wear away. */
		bool Harder(EDifficulty Difficulty)
		{
			return Difficulty == EDifficulty::Hard || Difficulty == EDifficulty::Hardest;
		}

		/** Whether a body facing one way has a place ahead of it. */
		bool Ahead(float Facing, float Side)
		{
			return (0.0f < Facing && 0.0f < Side) || (Facing < 0.0f && Side < 0.0f);
		}
	}

	FRefinedEnemy::FRefinedEnemy(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom)
		: FRefinedObject(BodyAnimations, InParameters, InRandom)
	{
		Group = 0;
		Seed = Random.Next();
		// Its scripted mode begins with nothing to follow.
		StartScriptedMode(EnemyAction::FirstScripted);
	}

	void FRefinedEnemy::Enter(float X, float Y, float Facing, int32 Level, EDifficulty Difficulty,
		const FEnemyEntrance& InEntrance)
	{
		Prepare(Level, Difficulty);
		PlaceForEntrance({X, Y}, Facing, InEntrance);
	}

	void FRefinedEnemy::Prepare(int32 Level, EDifficulty Difficulty)
	{
		// Its entrance hands over to the think on its first frame, which gives it the entrance's idle.
		FRefinedObject::Prepare(Level, Difficulty);
		Part = ChoosePart(Settings().StageLevel);
		StanceGuardWait = CombatDifficulty::StanceGuardWait(Settings().Difficulty, Settings().GameMode);
		CounterWait = CombatDifficulty::CounterWait(Settings().Difficulty, Settings().GameMode);
		ItemWait = ItemInterval(0);
		PhozonsTaken = FirstPhozons;
		SkillWait = FirstSkillWait;
	}

	void FRefinedEnemy::PlaceForEntrance(std::array<float, 2> Place, float Facing, const FEnemyEntrance& InEntrance)
	{
		Entrance = InEntrance;
		PlaceAt(Place, Facing);
	}

	void FRefinedEnemy::EnterSummoned(std::array<float, 2> Place, float Facing, int32 Level)
	{
		AwaitLevel(Level, Settings().Difficulty);
		Part = ChoosePart(Settings().StageLevel);
		StanceGuardWait = CombatDifficulty::StanceGuardWait(Settings().Difficulty, Settings().GameMode);
		CounterWait = CombatDifficulty::CounterWait(Settings().Difficulty, Settings().GameMode);
		ItemWait = ItemInterval(0);
		PhozonsTaken = FirstPhozons;
		SkillWait = FirstSkillWait;
		Body.Drops.Table = InitialActorDropTable(ObjectType, Variant, Settings().DropTier);
		Body.Motion.Position = {StagePlaces::WrapX(StageLayout(), Place[0]), Place[1]};
		Body.Motion.Previous = Body.Motion.Position;
		FacingX = Facing;
		Sequence.SetStep(0, ObjectAction::Entrance);
	}

	void FRefinedEnemy::Forget(const FRefinedObject& Gone)
	{
		FRefinedObject::Forget(Gone);
		if (Target == &Gone)
		{
			Target = nullptr;
		}
		if (Engaged == &Gone)
		{
			Engaged = nullptr;
		}
		if (Move.Target == &Gone)
		{
			Move.Target = nullptr;
		}
		if (Maker == &Gone)
		{
			Maker = nullptr;
		}
	}

	FStatusRules FRefinedEnemy::StatusRules() const
	{
		FStatusRules Rules;
		Rules.bEnemy = true;
		// A middle boss or the round's boss takes the bosses' share of hit points.
		Rules.bBoss = EncounterRank != EBossRank::None;
		Rules.bAlternateGrowth = bAlternateGrowth;
		return Rules;
	}

	void FRefinedEnemy::Request(uint16 Next)
	{
		// An item in its hand is let go first, and it stops drawing in phozons; the same action asked again is counted.
		constexpr uint32 NotAbsorbing = 1u << 21;
		DropHeldItem();
		AbsorbingReach = 0;
		if (Objects != nullptr)
		{
			Objects->Phozons().RemoveAbsorber(*this);
		}
		ObjectFlags[1] |= NotAbsorbing;
		Repeats = Action() == Next ? Repeats + 1 : 0;
		if (bGaugesRecover && Action() != Next)
		{
			RaiseGaugeNeeds(Next);
		}
		ObjectRequest(Next);
	}

	void FRefinedEnemy::RaiseGaugeNeeds(uint16 Next)
	{
		const bool bHard = Harder(Settings().Difficulty);
		if (Next == ObjectAction::Down)
		{
			DownNeeded += bHard ? 2000.0f : 100.0f;
			DownHold = GaugeHoldFrames;
		}
		else if (Next == ObjectAction::Flinch)
		{
			StaggerNeeded += bHard ? 2000.0f : 400.0f;
			if (bHard)
			{
				StaggerHold = GaugeHoldFrames;
			}
		}
	}

	void FRefinedEnemy::RecoverGauges(uint16 Number)
	{
		constexpr float Wear = 1.6666666f, LeastStagger = 400.0f, LeastDown = 100.0f;
		if (Number != ObjectAction::Flinch && Number != ObjectAction::Down && Number != ObjectAction::GetUp)
		{
			if (0 < StaggerHold)
			{
				--StaggerHold;
			}
			if (StaggerHold == 0 && 0.0f < StaggerNeeded)
			{
				StaggerNeeded -= Wear;
			}
			if (0 < DownHold)
			{
				--DownHold;
			}
			if (DownHold == 0 && 0.0f < DownNeeded)
			{
				DownNeeded -= Harder(Settings().Difficulty) ? Wear : 0.0f;
			}
		}
		StaggerNeeded = std::max(StaggerThreshold, StaggerNeeded);
		DownNeeded = std::max(DownThreshold, DownNeeded);
		if (StaggerNeeded < LeastStagger)
		{
			StaggerNeeded = LeastStagger;
		}
		DownNeeded = std::max(LeastDown, DownNeeded);
		StaggerRate = StaggerNeeded / (StaggerThreshold == 0.0f ? 1.0f : StaggerThreshold);
		DownRate = DownNeeded / (DownThreshold == 0.0f ? 1.0f : DownThreshold);
	}

	void FRefinedEnemy::EndAction(int32)
	{
		Think();
	}

	bool FRefinedEnemy::MayChooseAfter(uint16 Number) const
	{
		// Idle, walk, fall, 14, guard, dash and turn, and the scripted moves 129-138.
		if (Number <= 20 && ((0x1A4780u >> Number) & 1u) != 0)
		{
			return true;
		}
		return static_cast<uint16>(Number - 129) < 10;
	}

	int32 FRefinedEnemy::IdleChoiceFrames(uint16 /*Ended*/) const
	{
		return Parameters.Int(Parameter::IdleFrames);
	}

	void FRefinedEnemy::Think()
	{
		const uint16 Ended = Action();
		// A walk's end lets go of the place it waited at.
		if (Ended == ObjectAction::Walk)
		{
			WaitX = NoWaitingPlace;
		}
		// It chooses only while its scripted mode has nothing to follow (a mode left that long is set again).
		constexpr uint16 NoMode = EnemyAction::FirstScripted;
		constexpr uint32 ModeLongest = 599;
		if (ScriptSequence.Steps()[0] != NoMode)
		{
			// Its point follows its target meanwhile, for whatever its list asks next.
			if (Target != nullptr && Target->CanBeTargeted())
			{
				Point = Target->Body.Motion.Position;
			}
			IdleAfterThinking(Ended);
			return;
		}
		if (ModeLongest < ScriptSequence.Ages()[0])
		{
			// Its class may hand it another mode (an item to take up): then it idles.
			EndScriptedList();
			if (ScriptSequence.Steps()[0] != NoMode)
			{
				IdleAfterThinking(Ended);
				return;
			}
		}
		// Out of its entrance it idles for the entrance's frames (a round's boss two seconds).
		if (static_cast<uint16>(Ended - 1) < 6 || Ended == ObjectAction::Entrance)
		{
			constexpr int32 RoundBossEntranceIdleFrames = 120;
			IdleFrames = EncounterRank == EBossRank::Round ? RoundBossEntranceIdleFrames
				: Parameters.Int(Parameter::EntranceIdleFrames);
			Request(ObjectAction::Idle);
			return;
		}
		FRefinedObject* Chosen = ThinkTarget();
		if (MayChooseAfter(Ended) && Chosen != nullptr && Chosen->CanBeTargeted())
		{
			// It sets itself on its target as it chooses, knowing the action it ended.
			Engaged = Chosen;
			ChosenAfter = Ended;
			bool bChose = false;
			switch (Aggression)
			{
			case EAggression::Waiting:
				bChose = ChooseWaiting();
				break;
			case EAggression::Attacking:
				bChose = ChooseAttacking();
				break;
			case EAggression::HeldBack:
				bChose = ChooseHeldBack();
				break;
			}
			if (bChose)
			{
				return;
			}
		}
		IdleAfterThinking(Ended);
	}

	void FRefinedEnemy::IdleAfterThinking(uint16 Ended)
	{
		// It idles: what an idle it left early had left, or the class's frames, at least 20.
		IdleFrames = std::max(20, IdleFrames != 0 ? IdleFrames : IdleChoiceFrames(Ended));
		Request(ObjectAction::Idle);
	}

	FRefinedEnemy::FTargetMeasure FRefinedEnemy::MeasureTarget(const FRefinedObject& Of) const
	{
		FTargetMeasure Out;
		const auto& Own = Body.Motion.Position;
		const auto& Theirs = Of.Body.Motion.Position;
		const float X = NearerX(Own[0], Theirs[0]);
		Out.Place = {X, Theirs[1]};
		Out.Centre = Of.DamageCentre();
		Out.Ground = {X, Of.Body.Ground.Contact.Position[1]};
		Out.Side = SideOf(Own[0], X);
		Out.Below = Own[1] <= Theirs[1] ? 1.0f : -1.0f;
		Out.Gap = std::max(0.0f, std::fabs(Own[0] - X) + ScaledWidth() * -0.5f + Of.ScaledWidth() * -0.5f);
		Out.Height = std::fabs(Own[1] - Theirs[1]);
		Out.Straight = std::max(0.0f, std::sqrt((Own[0] - X) * (Own[0] - X) + (Own[1] - Theirs[1]) * (Own[1] - Theirs[1]))
			+ ScaledWidth() * -0.5f + Of.ScaledWidth() * -0.5f);
		const float Floor = Of.Body.Ground.Contact.Position[1];
		Out.AboveFloor = Floor < 100000.0f ? std::fabs(Theirs[1] - Floor) : 100000.0f;
		Out.bBehind = !Ahead(FacingX, SideOf(Own[0], X));
		const auto Bounds = Ranges();
		Out.Range = Out.Gap < Bounds[1] ? 0 : (Out.Gap < Bounds[2] ? 1 : (Out.Gap < Bounds[3] ? 2 : 3));
		return Out;
	}

	int32 FRefinedEnemy::ChooseByTable(std::span<const FEnemyChoiceRow> Ahead, std::span<const FEnemyChoiceRow> Behind,
		bool bBehind, std::array<int32, 3> Columns)
	{
		// Each weight in floats, its percentages a hundredth each, truncated.
		constexpr std::size_t MostRows = 101;
		const std::span<const FEnemyChoiceRow> Rows = bBehind ? Behind : Ahead;
		std::array<int32, MostRows> Weights{};
		const std::size_t Count = std::min(Rows.size(), MostRows);
		uint32 Total = 0;
		for (std::size_t Index = 0; Index < Count; ++Index)
		{
			const FEnemyChoiceRow& Row = Rows[Index];
			float Weight = static_cast<float>(Row.Weight);
			for (std::size_t Column = 0; Column < 3; ++Column)
			{
				Weight *= static_cast<float>(Row.Scales[Column][static_cast<std::size_t>(Columns[Column])]) * 0.01f;
			}
			Weights[Index] = static_cast<int32>(Weight);
			Total += static_cast<uint32>(Weights[Index]);
		}
		if (Count == 0 || Total == 0)
		{
			return -1;
		}
		int32 Remainder = static_cast<int32>(Random.Next() % Total);
		for (std::size_t Index = 0; Index < Count; ++Index)
		{
			if (Remainder < Weights[Index])
			{
				return Rows[Index].Action;
			}
			Remainder -= Weights[Index];
		}
		return -1;
	}

	bool FRefinedEnemy::PlayerAboard(bool bStanding) const
	{
		const FRefinedObject* Player = Objects != nullptr ? Objects->Player() : nullptr;
		return Player != nullptr && (!bStanding || Player->Grounded())
			&& Player->Body.Ground.Contact.Owner == Body.Collider.Owner;
	}

	bool FRefinedEnemy::OrderWalk(float Distance, const FRefinedObject& Of, bool bExact)
	{
		FMoveOrder Order;
		Order.Target = &Of;
		Order.Distance = Distance;
		if (bExact)
		{
			Order.Flags |= FMoveOrder::Exact;
		}
		if ((ObjectFlags[0] & Object::Floating) != 0)
		{
			Order.Height = Height;
		}
		Order.RunFrom = RunFrom();
		return StartMove(Order);
	}

	void FRefinedEnemy::CallForFriends()
	{
		const float From = FriendsFrom();
		const int32 Every = FriendsEvery();
		const int32 Most = FriendsMost();
		if (Action() == ObjectAction::Entrance || HitPoints == 0 || Objects == nullptr || From < HitPointShare())
		{
			return;
		}
		const int32 Friends = Objects->CountBroughtIn(*this);
		if (FriendsWait < 0)
		{
			if (Friends <= FriendsLeast())
			{
				FriendsWait = Every;
			}
			return;
		}
		if (FriendsWait < 1 || --FriendsWait == 0)
		{
			const int32 Count = std::max(0, Most - Friends);
			if (0 < Count)
			{
				BringInFriends(Count);
				FriendsWait = -1;
			}
		}
	}

	bool FRefinedEnemy::OrderMoveTo(std::array<float, 2> Goal, bool bExact)
	{
		FMoveOrder Order;
		Order.bFollows = false;
		Order.Point = Goal;
		if (bExact)
		{
			Order.Flags |= FMoveOrder::Exact;
		}
		Order.RunFrom = RunFrom();
		return StartMove(Order);
	}

	bool FRefinedEnemy::OrderGuardedMove(float Distance, float Speed, float Change, const FRefinedObject& Of,
		uint16 Number)
	{
		FMoveOrder Order;
		Order.Target = &Of;
		Order.Distance = Distance;
		Order.RunFrom = 0.0f;
		Order.FrameLimit = 600;
		Order.Walk = {Speed, Speed, Change};
		Order.Run = {Speed, Speed, Change};
		Order.Flags |= FMoveOrder::NeverRuns | FMoveOrder::Exact | FMoveOrder::KeepsFacing;
		// Its guard's poses: raised as it sets off, its guarded steps, and lowered as it stops.
		const int32 Raise = Grounded() ? 10031 : 10042;
		Order.Poses = {-1, -1, -1, Raise, 10038, 10039, 10040, -1, -1, -1, Raise, 10035, 10036, 10037};
		if (!SetUpMove(Order))
		{
			return false;
		}
		Request(Number);
		return true;
	}

	bool FRefinedEnemy::HoldBack()
	{
		if (Target == nullptr || !Target->CanBeTargeted())
		{
			return false;
		}
		// A floater first evens its height above the floor when it has strayed from it.
		if (EvensHeightHeldBack() && Floats() && 30.0f < std::fabs(HeightAboveFloor() - Height))
		{
			Request(EnemyAction::FloatToHeight);
			return true;
		}
		const FTargetMeasure Measure = MeasureTarget(*Target);
		const auto Bounds = Ranges();
		const float Short = Bounds[1], Long = Bounds[3];
		// Out of its band between its short and long ranges, it walks back into it.
		if (MapAnimation(10004) >= 0)
		{
			const bool bOutside = Short < Long ? Measure.Gap < Short || Long < Measure.Gap
				: Measure.Gap < Long || Short < Measure.Gap;
			if (bOutside && OrderWalk(Combat::RandomBetween(Random, Short, Long), *Target, false))
			{
				return true;
			}
		}
		if (Measure.bBehind)
		{
			Request(ObjectAction::Turn);
			return true;
		}
		if (!GuardsHeldBack() || !HasGuardPose() || HeldBackGuardChance() <= Random.Next() % 100u)
		{
			return false;
		}
		Request(ObjectAction::Guard);
		return true;
	}

	bool FRefinedEnemy::HasGuardPose()
	{
		if (MapAnimation(10032) >= 0)
		{
			return true;
		}
		return !Grounded() && MapAnimation(10043) >= 0;
	}

	bool FRefinedEnemy::LowersGuard(uint32 Frames)
	{
		const FCharacterCombat* Row = FindCharacterCombat(ObjectType, Variant);
		const int32 Rank = Row != nullptr ? Row->Rank() : -1;
		int32 Hold = 0;
		if (0 <= Rank && Rank <= 3)
		{
			const std::size_t First = Settings().GameMode == 0 ? Parameter::OrdinaryGuardTime : Parameter::ActionGuardTime;
			Hold = Parameters.Int(First + static_cast<std::size_t>(Rank));
		}
		return Hold <= static_cast<int32>(Frames);
	}

	int32 FRefinedEnemy::GuardCrushedReaction()
	{
		const int32 Reaction = FRefinedObject::GuardCrushedReaction();
		const FCharacterCombat* Row = FindCharacterCombat(ObjectType, Variant);
		if (Row != nullptr && (Row->Rank() & ~1) == 2)
		{
			return 0 <= MapAnimation(10001) ? ObjectAction::Flinch : -1;
		}
		return Reaction;
	}

	bool FRefinedEnemy::GuardAction()
	{
		Drag = 0.1f;
		ObjectFlags[0] |= Object::Guarding;
		if ((ObjectFlags[0] & Object::Floating) != 0)
		{
			VelocityX = Ease(VelocityX, 1.0f, 0.0f);
			Body.Ground.VerticalVelocity = Ease(Body.Ground.VerticalVelocity, 0.9f, 0.0f);
			Gravity = 0.07f;
		}
		constexpr uint32 Level = 1;
		const auto MappedOr = [this](int32 Wanted, int32 Otherwise)
		{
			const int32 Index = MapAnimation(Wanted);
			return Index == -1 ? MapAnimation(Otherwise) : Index;
		};
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// Raising the guard, unless it already stands in a guarding pose.
			if (Sequence.OnEntry(Level, true))
			{
				const int32 Current = BodySprite.Animation;
				for (const int32 Pose : {10032, 10033, 10043, 10044})
				{
					if (Current == MapAnimation(Pose))
					{
						Sequence.SetStep(Level, 1);
						return false;
					}
				}
				const int32 Ground = MapAnimation(10031), Air = MapAnimation(10042);
				SetAnimation(Air == -1 || Grounded() ? Ground : Air);
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			// Holding it until the class lowers it, or its counter is due.
			if (!LowersGuard(Sequence.Ages()[Level]) && !bCounterDue)
			{
				if (Sequence.OnEntry(Level, true))
				{
					SetAnimation(MappedOr(Grounded() ? 10032 : 10043, 10032));
				}
				return false;
			}
			Sequence.SetStep(Level, 2);
			return false;
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(MappedOr(Grounded() ? 10034 : 10045, 10034));
			}
			return AnimationEnded();
		default:
			return false;
		}
	}

	void FRefinedEnemy::RunActions()
	{
		Sequence.Update([this](ESequencePhase Phase)
		{
			if (Phase == ESequencePhase::Before)
			{
				if (!KeepsAttack())
				{
					AttackId = -1;
				}
				ClassFrameFlags();
				return true;
			}
			if (Phase == ESequencePhase::After)
			{
				Hover();
				ClassAfterSequence();
				return true;
			}
			// The class's own step first, as often as the step is run again within the frame. The action run is the one
			// the step began with, even when the class's step has ended it.
			const uint16 Number = Action();
			ClassBeforeStep();
			if (bGaugesRecover)
			{
				RecoverGauges(Number);
			}
			if (FriendsEvery() != -1)
			{
				CallForFriends();
			}
			if (0 < PopWait)
			{
				--PopWait;
			}
			// A floating class floats, step after step.
			if (Floats())
			{
				ObjectFlags[0] |= Object::Floating;
			}
			switch (Number)
			{
			case ObjectAction::Entrance:
			{
				// Its resources are the stage's own: loaded at once, then it comes in by its mode, its mode's first action
				// asked, and appears (its class's set-up last, which may ask another). Its entrance runs through the
				// stage's pause, and so does the frame after it.
				constexpr uint32 RunsThroughPauseFlag = 1u << 6;
				ObjectFlags[1] |= RunsThroughPauseFlag;
				if (Sequence.Steps()[1] == 0)
				{
					Sequence.SetStep(1, 1);
					break;
				}
				Request(ComeIn());
				Appear();
				break;
			}
			case ObjectAction::Readied:
				// Out of play and weightless this frame; then its entrance ends once its class's readying allows.
				ObjectFlags[0] |= Object::Sixteen;
				ObjectFlags[1] |= Object1::Weightless;
				if (ReadiedStep(1))
				{
					EndEntrance();
				}
				break;
			case EnemyAction::EntryPose:
				EntryPoseAction();
				break;
			case EnemyAction::WalkIn:
				WalkInAction();
				break;
			case EnemyAction::LeapIn:
				LeapInAction();
				break;
			case EnemyAction::DropIn:
				DropInAction();
				break;
			case EnemyAction::ThrownIn:
				ThrownInAction();
				break;
			case ObjectAction::Idle:
				Idle();
				break;
			case ObjectAction::Walk:
				if (WalkStep(1))
				{
					EndAction(0);
				}
				break;
			case ObjectAction::Jump:
				if (JumpAction())
				{
					EndAction(0);
				}
				break;
			case ObjectAction::Fall:
				// The object's fall: its falling pose until it lands, then its landing.
				if (FallToLanding(1))
				{
					EndAction(0);
				}
				break;
			case ObjectAction::Flinch:
				FlinchAction();
				break;
			case ObjectAction::Down:
				DownAction();
				break;
			case ObjectAction::GroundSlide:
				GroundSlideAction();
				break;
			case ObjectAction::GetUp:
				GetUpAction();
				break;
			case ObjectAction::Death:
				DeathAction();
				WhileDying();
				break;
			case ObjectAction::Guard:
				if (GuardAction())
				{
					EndAction(0);
				}
				break;
			case ObjectAction::Counter:
				CounterAction();
				break;
			case ObjectAction::GuardKnockback:
				// Knocked back on its guard, it slides and then guards again (the body asks the guard itself).
				GuardKnockbackAction();
				break;
			case ObjectAction::Stunned:
				StunnedAction();
				break;
			case ObjectAction::Frozen:
				FrozenAction();
				break;
			case ObjectAction::Cursed:
				CursedAction();
				break;
			case ObjectAction::Vanishing:
				VanishAction();
				break;
			case ObjectAction::Held:
				HeldAction();
				break;
			case ObjectAction::HeldFlinch:
				HeldFlinchAction();
				break;
			case ObjectAction::Holding:
				HoldingAction();
				break;
			case ObjectAction::HoldBroken:
				HoldBrokenAction();
				break;
			case ObjectAction::Turn:
				ObjectFlags[0] |= Object::GuardStance;
				if (TurnStep(1))
				{
					EndAction(0);
				}
				break;
			case EnemyAction::WaitForPlayer:
				WaitForPlayerAction();
				break;
			case ObjectAction::Dash:
				BeforeDash();
				ObjectFlags[0] |= Object::NoPush | Object::OwnMotion;
				if (DashAction())
				{
					EndAction(0);
				}
				break;
			case EnemyAction::Hop:
			case EnemyAction::HopBack:
				if (HopAction(Number == EnemyAction::HopBack))
				{
					EndAction(0);
				}
				break;
			case EnemyAction::FloatToHeight:
				if (FloatToHeight(Height, 1, MapAnimation(10000)) && Sequence.Ages()[0] != 0)
				{
					EndAction(0);
				}
				break;
			case EnemyAction::UseItem:
				UseItemAction();
				break;
			case EnemyAction::AbsorbPhozons:
				AbsorbAction();
				break;
			case EnemyAction::RaiseShield:
				RaiseShieldAction();
				break;
			case EnemyAction::LowerShield:
				LowerShieldAction();
				break;
			default:
				if (EnemyAction::ToNearest <= Number && Number <= EnemyAction::ToLong)
				{
					// The walk to the range from the target it is set on sets off at once (or there is nowhere to go).
					const auto Bounds = Ranges();
					if (Engaged == nullptr || !OrderWalk(Bounds[Number - EnemyAction::ToNearest], *Engaged, false))
					{
						EndAction(0);
					}
					break;
				}
				if (EnemyAction::FirstScripted <= Number && Number <= EnemyAction::LastScripted)
				{
					// Handed to its scripted mode, which follows it from its own task.
					StartScriptedMode(Number);
					EndAction(0);
					break;
				}
				ClassAction(Number);
				break;
			}
			// A round's boss out of hit points is out of play.
			if (HitPoints == 0 && EncounterRank == EBossRank::Round)
			{
				ObjectFlags[0] |= Object::Sixteen;
			}
			LooseCutShot();
			AfterStep();
			return true;
		});
	}

	void FRefinedEnemy::BeforeSpriteStep()
	{
		// Its stance guard's wait runs down while it flinches or lies down (or its stop runs); its counter's always; its
		// item's wait but while it uses one.
		const uint16 Number = Action();
		if ((static_cast<uint16>(Number - ObjectAction::Flinch) < 2 || 0 < StopTimer) && 0 < StanceGuardWait)
		{
			--StanceGuardWait;
		}
		if (0 < CounterWait)
		{
			--CounterWait;
		}
		if (Number != EnemyAction::UseItem && 0 < ItemWait)
		{
			--ItemWait;
		}
		if (0 < SkillWait)
		{
			--SkillWait;
		}
	}

	void FRefinedEnemy::LooseCutShot()
	{
		// Alive and cutting on a hard difficulty, it looses the shot off the edge of its attack's box it faces, at the
		// middle of its body's height and sized by it; then not again for an interval of cutting steps.
		if (!CombatDifficulty::Expert(Settings().Difficulty) || HitPoints == 0 || !bCutting)
		{
			return;
		}
		bCutting = false;
		if (CutShotWait != 0)
		{
			if (0 < CutShotWait)
			{
				--CutShotWait;
			}
			return;
		}
		const std::array<float, 2>& Place = Body.Motion.Position;
		const FStrikeBox Blade = LocalBoxes.Kinds[StrikeKind::Attack].At(Place[0], Place[1]);
		if (Blade.Empty())
		{
			return;
		}
		const FStrikeBox Trunk = LocalBoxes.Kinds[StrikeKind::Body].At(Place[0], Place[1]);
		CutShotWait = static_cast<int32>(Parameters.Float(Parameter::CutShotInterval));
		constexpr int32 CutShot = 0x6A, CutShotDelay = 10;
		constexpr float CutShotHeight = 160.0f;
		if (FRefinedShot* Shot = LaunchShot(CutShot, {FacingX < 0.0f ? Blade.X0 : Blade.X1, (Trunk.Y0 + Trunk.Y1) * 0.5f},
			{FacingX, 0.0f}, CutShotDelay))
		{
			const float Scale = (Trunk.Y1 - Trunk.Y0) / CutShotHeight;
			Shot->SetScale({Scale, Scale});
		}
	}

	bool FRefinedEnemy::CanGuard() const
	{
		return !Floats() && StanceGuardWait == 0
			&& CombatDifficulty::StanceGuards(Settings().Difficulty, Settings().GameMode, Random);
	}

	void FRefinedEnemy::GuardCrushed()
	{
		StanceGuardWait = CombatDifficulty::StanceGuardWait(Settings().Difficulty, Settings().GameMode);
	}

	void FRefinedEnemy::SeizedBody()
	{
		Request(ObjectAction::Holding);
	}

	void FRefinedEnemy::HoldingAction()
	{
		// The body stays held while it is held, flinches so or is frozen.
		const FRefinedObject* Taken = HeldBody();
		const uint16 TakenAction = Taken != nullptr ? Taken->Action() : 0;
		if (Taken == nullptr || (TakenAction < 29 && ((0x16000000u >> TakenAction) & 1u) != 0))
		{
			if (HoldStep(1))
			{
				ReleaseHeld(0.0f, DownKinds::Launch(Parameters, 1));
				EndAction(0);
			}
			return;
		}
		ReleaseHeld(0.0f, DownKinds::Launch(Parameters, 1));
		Request(ObjectAction::HoldBroken);
	}

	void FRefinedEnemy::HoldBrokenAction()
	{
		if (Sequence.OnEntry(0, true))
		{
			const int32 Pose = MapAnimation(10049);
			if (Pose < 0)
			{
				EndAction(0);
				return;
			}
			SetAnimation(Pose);
		}
		if (AnimationEnded())
		{
			EndAction(0);
		}
	}

	void FRefinedEnemy::ClassSetUp()
	{
		Home = Body.Motion.Position;
		HomeLift = Lift;
		// On the harder difficulties a boss of its encounter recovers its gauges from the first, its needs its thresholds
		// and both held a while.
		if (Harder(Settings().Difficulty) && BossRank() != EBossRank::None)
		{
			bGaugesRecover = true;
			StaggerNeeded = StaggerThreshold;
			DownNeeded = DownThreshold * DownRate;
			StaggerHold = DownHold = GaugeHoldFrames;
		}
	}

	void FRefinedEnemy::RunOwnTasks()
	{
		if (bTasksHeld)
		{
			return;
		}
		ScriptSequence.Update([this](ESequencePhase Phase)
		{
			if (Phase == ESequencePhase::Step)
			{
				ScriptedModeStep(ScriptSequence.Steps()[0]);
			}
			return true;
		});
	}

	void FRefinedEnemy::StartScriptedMode(uint16 Mode)
	{
		ScriptedCommands.clear();
		ScriptSequence.SetStep(0, Mode);
	}

	void FRefinedEnemy::EndScriptedList()
	{
		ChooseScriptedMode();
	}

	void FRefinedEnemy::ChooseScriptedMode()
	{
		constexpr uint16 NoMode = EnemyAction::FirstScripted;
		StartScriptedMode(NoMode);
	}

	void FRefinedEnemy::ScriptedModeStep(uint16 Mode)
	{
		// Nothing while it is being made, appears or is readied (0-6), struck, down, dying or held (11-15, 25-30): the
		// mode marked struck meanwhile, until its part next runs.
		const uint16 Number = Action();
		constexpr uint32 Held = 0x7E00F800u, Making = 0x7Fu;
		if (Number < 31 && ((Held >> Number) & 1u) != 0)
		{
			bScriptedModeStruck = true;
			return;
		}
		if (Number < 31 && ((Making >> Number) & 1u) != 0)
		{
			return;
		}
		constexpr uint16 FirstList = 140, LastList = 148;
		if (FirstList <= Mode && Mode <= LastList)
		{
			ScriptedList(Mode - FirstList);
		}
		else if (Mode == EnemyAction::TakeUpItem)
		{
			TakeUpItemList();
		}
		else if (Mode == EnemyAction::TakeUpOtherItem)
		{
			// The same but for the blessings.
			if (DrawItem({{0x178, 20}, {0x179, 20}, {0x189, 20}, {0x18A, 20}, {0x18C, 20}, {0, -1}}))
			{
				EndScriptedList();
			}
		}
		bScriptedModeStruck = false;
	}

	void FRefinedEnemy::TakeUpItemList()
	{
		// The fire, the mist, two blessings, the burst, the smoke, the stones; the heal when low.
		if (DrawItem({{0x178, 20}, {0x179, 20}, {0x185, 20}, {0x186, 20}, {0x189, 20}, {0x18A, 20}, {0x18C, 20},
				{0, -1}}))
		{
			EndScriptedList();
		}
	}

	int32 FRefinedEnemy::RunCommands(uint32 Level, std::initializer_list<FScriptedCommand> Commands)
	{
		switch (ScriptSequence.Steps()[Level])
		{
		case 0:
			ScriptedCommands.assign(Commands.begin(), Commands.end());
			ScriptSequence.SetStep(Level, 1);
			return 0;
		case 1:
			return RunNextCommand(Level + 1);
		default:
			return 0;
		}
	}

	int32 FRefinedEnemy::RunCommand(uint32 Level, FScriptedCommand Command)
	{
		if (ScriptSequence.OnEntry(Level, true))
		{
			Request(Command.Action);
		}
		if (Action() != Command.Action)
		{
			return 1;
		}
		return Command.bUntilWindow && (Body.Motion.ContactFlags & Contact::CancelWindow) != 0 ? 3 : 0;
	}

	int32 FRefinedEnemy::RunNextCommand(uint32 Level)
	{
		if (ScriptSequence.Steps()[Level] != 0 || ScriptedCommands.empty())
		{
			return 0;
		}
		const FScriptedCommand Command = ScriptedCommands.front();
		if (ScriptSequence.OnEntry(Level + 1, true))
		{
			Request(Command.Action);
		}
		// It runs while its action does (and, for one over at its window, until that opens).
		if (Action() == Command.Action
			&& (!Command.bUntilWindow || (Body.Motion.ContactFlags & Contact::CancelWindow) == 0))
		{
			return 0;
		}
		ScriptedCommands.pop_front();
		if (!ScriptedCommands.empty())
		{
			ScriptSequence.SetStep(Level, 0);
			return 2;
		}
		return 1;
	}

	bool FRefinedEnemy::Hovers() const
	{
		// Actions 1-8, 13, 17, 20, 23 and 24, and those from 29 on.
		const uint16 Number = Action();
		return 29 <= Number || ((0x19221FEu >> Number) & 1u) != 0;
	}

	void FRefinedEnemy::Hover()
	{
		if (!bAppeared)
		{
			return;
		}
		if (!Floats() || (ObjectFlags[0] & Object::Floating) == 0 || !Hovers())
		{
			HoverPhase = 0.0f;
			return;
		}
		// Up and down at twice the pace it sways to and fro, which it does only as it idles.
		constexpr float Reach = 16.0f;
		const float Step = HoverStep();
		const auto Quarter = GameQuarterSine();
		if (Action() == ObjectAction::Idle)
		{
			const uint16 Angle = Simulation::TableAngle(HoverPhase * 0.017453292f);
			DrawOffset[0] += Simulation::TableSine(Quarter, static_cast<uint16>(Angle + 0x4000)) * Reach;
		}
		DrawOffset[1] += Simulation::TableSine(Quarter, Simulation::TableAngle((HoverPhase + HoverPhase) * 0.017453292f))
			* Reach;
		HoverPhase += Step;
	}

}
