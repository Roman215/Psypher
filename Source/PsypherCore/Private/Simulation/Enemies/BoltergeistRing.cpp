#include "Simulation/Enemies/Boltergeist.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Effects/StageEffects.h"
#include "Simulation/Enemies/BoltergeistParameters.h"
#include "Simulation/Math/Approach.h"
#include "Simulation/Math/TableArctangent.h"
#include "Simulation/Math/TableSine.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Objects/StagePlaces.h"
#include "Simulation/Sprites/PosedBox.h"
#include "Text/GameTables.h"

#include <cmath>

namespace Psypher
{
	using namespace ObjectFlags;
	namespace Parameter = BoltergeistParameter;

	namespace
	{
		/** The things of each kind, their count's parameter and their variant (a ring of ghouls deals its three kinds
		 * round in turn). */
		struct FRingMake
		{
			std::size_t Count;
			int32 Variant;
		};
		constexpr FRingMake RingMakes[] = {
			{Parameter::GhoulCount, -1}, {Parameter::SickleCount, FBoltergeistRing::Sickle},
			{Parameter::DragonCount, FBoltergeistRing::Dragon}, {Parameter::SpearCount, FBoltergeistRing::Spear},
			{Parameter::CandleCount, FBoltergeistRing::Candle},
		};
		/** The angle a tentacle takes each thing up at as it passes, and its tentacles by the step that sends them. */
		constexpr float TakeAngle = 20.0f;
		constexpr int32 Tentacles[] = {0x60, 0x61, 0x63, 0x62, 0x64, 0x65, 0x66};
		/** The box of a tentacle that carries a thing, and the time a thing must yet wait before it is placed again. */
		constexpr uint32 HoldBox = 5;
		/** A thing nearer the circle's middle than this has closed about its keeper. */
		constexpr float GatherReach = 50.0f;
		/** The flash at a shot as a thing looses it. */
		constexpr int32 ShotFlash = 0x8E;
	}

	FBoltergeistCircle::FBoltergeistCircle(FBoltergeist& InOwner) : Owner(InOwner)
	{
	}

	void FBoltergeistCircle::Tick()
	{
		Sequence.Update([this](ESequencePhase Phase)
		{
			if (Phase == ESequencePhase::Step)
			{
				Run(Sequence.Steps()[0]);
			}
			return true;
		});
	}

	void FBoltergeistCircle::Run(uint16 Step)
	{
		const FRefinedParameters& Parameters = Owner.Parameters;
		const auto Sweep = [this, &Parameters](std::size_t Radius, std::size_t Turn)
		{
			if (SweepSteps(Parameters.Float(Radius), Parameters.Float(Turn), 1, 180))
			{
				SetStep(2);
			}
		};
		switch (Step)
		{
		case 1:
			AppearStep();
			break;
		case 2:
			IdleStep();
			break;
		case 6:
		case 7:
			// About its foot: the circle heads a little above its place.
			if (Sequence.OnEntry(0, true))
			{
				Goal = {Owner.Body.Motion.Position[0], Owner.Body.Motion.Position[1] - 60.0f};
			}
			if (Step == 6)
			{
				Sweep(Parameter::SmallRadius, Parameter::SmallTurn);
			}
			else
			{
				Sweep(Parameter::MiddleRadius, Parameter::MiddleTurn);
			}
			break;
		case 3:
			Sweep(Parameter::SmallRadius, Parameter::SmallTurn);
			break;
		case 4:
			Sweep(Parameter::MiddleRadius, Parameter::MiddleTurn);
			break;
		case 5:
			Sweep(Parameter::LargeRadius, Parameter::LargeTurn);
			break;
		case 8:
		case 9:
			// About its top.
			if (Sequence.OnEntry(0, true))
			{
				Goal = Owner.BodyTopCentre();
			}
			if (Step == 8)
			{
				Sweep(Parameter::SmallRadius, Parameter::SmallTurn);
			}
			else
			{
				Sweep(Parameter::MiddleRadius, Parameter::MiddleTurn);
			}
			break;
		case 10:
			// Its things loose their shots; then the circle is let go.
			if (ShootSteps(1))
			{
				Dismiss();
			}
			break;
		default:
			if (11 <= Step && Step <= 17 && CarrySteps(TakeAngle, 1, Tentacles[Step - 11]))
			{
				SetStep(2);
			}
			break;
		}
		Place();
		if (Step != 0)
		{
			++CircleAge;
		}
	}

	void FBoltergeistCircle::Raise(int32 RingKind)
	{
		if (Owner.HitPoints == 0)
		{
			return;
		}
		Dismiss();
		if (RingKind < 0 || static_cast<int32>(std::size(RingMakes)) <= RingKind)
		{
			return;
		}
		const FRefinedParameters& Parameters = Owner.Parameters;
		const FRingMake& Make = RingMakes[RingKind];
		const int32 Things = Parameters.Int(Make.Count);
		if (Things <= 0)
		{
			return;
		}
		// Each thing made at its keeper, its place in the circle an equal share of the turn on from the last.
		for (int32 Index = 0; Index < Things; ++Index)
		{
			FEntry& Entry = Entries.emplace_back();
			Entry.Thing = Owner.MakeRingThing(Make.Variant < 0 ? Index % 3 : Make.Variant, Index);
			Entry.Angle = static_cast<float>(Index) * (360.0f / static_cast<float>(Things));
			Entry.LastAngle = Entry.Angle;
		}
		CircleKind = RingKind;
		Centre = Owner.DamageCentre();
		Pace = Parameters.Float(Parameter::MoveSpeed);
		Radius = GoalRadius = Parameters.Float(Parameter::IdleRadius);
		RadiusStep = 1.0f;
		Turn = 0.0f;
		TurnStep = 0.01f;
		GoalTurn = Parameters.Float(Parameter::IdleTurn);
		Way = Owner.Facing() < 0.0f ? -1.0f : 1.0f;
		CircleAge = 0;
		SetStep(1);
	}

	void FBoltergeistCircle::Release(FEntry& Entry)
	{
		Entry.Place = {0.0f, 0.0f};
		Entry.Angle = Entry.LastAngle = 0.0f;
		if (Entry.Thing != nullptr)
		{
			Entry.Thing->Ask(BoltergeistRingAction::Vanish);
		}
		if (Entry.Tentacle != nullptr)
		{
			Entry.Tentacle->End();
			Entry.Tentacle.LetGo();
		}
		Entry.Hold = {0.0f, 0.0f};
		Entry.TentacleKind = -1;
	}

	void FBoltergeistCircle::Dismiss()
	{
		for (FEntry& Entry : Entries)
		{
			Release(Entry);
		}
		Entries.clear();
		CircleKind = None;
		SetStep(0);
	}

	void FBoltergeistCircle::Forget(const FRefinedObject& Gone)
	{
		for (FEntry& Entry : Entries)
		{
			if (Entry.Thing == &Gone)
			{
				Entry.Thing = nullptr;
			}
		}
	}

	void FBoltergeistCircle::AskAll(uint16 Action)
	{
		for (FEntry& Entry : Entries)
		{
			if (Entry.Thing != nullptr)
			{
				Entry.Thing->Ask(Action);
			}
		}
	}

	void FBoltergeistCircle::AppearStep()
	{
		const FRefinedParameters& Parameters = Owner.Parameters;
		if (Sequence.OnEntry(0, true))
		{
			// Out of its keeper's place toward its middle, widening from where they came out to its idle radius.
			Centre = Owner.Body.Motion.Position;
			Goal = Owner.DamageCentre();
			Pace = Parameters.Float(Parameter::MoveSpeed);
			Radius = Parameters.Float(Parameter::AppearRadius);
			RadiusStep = 1.2f;
			GoalRadius = Parameters.Float(Parameter::IdleRadius);
			GoalTurn = Parameters.Float(Parameter::IdleTurn);
		}
		// Risen to its keeper's middle, once every thing has come into play, it circles idly.
		if (Centre[1] <= Owner.DamageCentre()[1])
		{
			for (const FEntry& Entry : Entries)
			{
				if (Entry.Thing != nullptr && Entry.Thing->Action() < 2)
				{
					return;
				}
			}
			SetStep(2);
		}
	}

	void FBoltergeistCircle::IdleStep()
	{
		const FRefinedParameters& Parameters = Owner.Parameters;
		if (Sequence.OnEntry(0, true))
		{
			RadiusStep = 1.0f;
			GoalRadius = Parameters.Float(Parameter::IdleRadius);
			GoalTurn = Parameters.Float(Parameter::IdleTurn);
			AskAll(BoltergeistRingAction::Follow);
		}
		Goal = Owner.DamageCentre();
		Pace = Parameters.Float(Parameter::MoveSpeed);
	}

	bool FBoltergeistCircle::SweepSteps(float ToRadius, float ToTurn, uint32 Level, uint32 Frames)
	{
		const FRefinedParameters& Parameters = Owner.Parameters;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// Widened to the sweep's radius at half its pace, its things drifting; held there a second at least.
			if (Sequence.OnEntry(Level, true))
			{
				Pace = Parameters.Float(Parameter::MoveSpeed) * 0.5f;
				GoalRadius = ToRadius;
				RadiusStep = Parameters.Float(Parameter::RadiusStep);
				AskAll(BoltergeistRingAction::Drift);
			}
			if (ToRadius <= Radius && 60 < Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			// Turned up to the sweep's speed, its things circling, for its frames.
			if (Sequence.OnEntry(Level, true))
			{
				TurnStep = 0.5f;
				GoalTurn = ToTurn;
				AskAll(BoltergeistRingAction::Circle);
			}
			if (Frames < Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 2);
			}
			return false;
		case 2:
			// Drawn back in to its idle radius.
			if (Sequence.OnEntry(Level, true))
			{
				GoalRadius = Parameters.Float(Parameter::IdleRadius);
				AskAll(BoltergeistRingAction::Drift);
			}
			return Radius <= Parameters.Float(Parameter::IdleRadius);
		default:
			return false;
		}
	}

	bool FBoltergeistCircle::ShootSteps(uint32 Level)
	{
		const FRefinedParameters& Parameters = Owner.Parameters;
		if (Sequence.Steps()[Level] != 0)
		{
			return false;
		}
		if (Sequence.OnEntry(Level, true))
		{
			// Its turn stopped, each thing turned its keeper's way and loosing its shot.
			GoalRadius = Parameters.Float(Parameter::IdleRadius);
			RadiusStep = Parameters.Float(Parameter::RadiusStep);
			TurnStep = 0.01f;
			GoalTurn = 0.0f;
			for (FEntry& Entry : Entries)
			{
				if (Entry.Thing != nullptr)
				{
					Entry.Thing->FaceWay(Owner.Facing());
					Entry.Thing->Ask(BoltergeistRingAction::Shoot);
				}
			}
		}
		// Done once none still shoots.
		std::size_t Done = 0;
		for (const FEntry& Entry : Entries)
		{
			if (Entry.Thing == nullptr || Entry.Thing->Action() != BoltergeistRingAction::Shoot)
			{
				++Done;
			}
		}
		return Entries.size() <= Done;
	}

	bool FBoltergeistCircle::CarrySteps(float Angle, uint32 Level, int32 Tentacle)
	{
		const FRefinedParameters& Parameters = Owner.Parameters;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// Turned up to a middling speed, a second at least.
			if (Sequence.OnEntry(Level, true))
			{
				TurnStep = 0.5f;
				GoalTurn = Parameters.Float(Parameter::MiddleTurn);
			}
			if (GoalTurn <= Turn && 60 < Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
		{
			if (Sequence.OnEntry(Level, true))
			{
				for (FEntry& Entry : Entries)
				{
					if (Entry.Tentacle != nullptr)
					{
						Entry.Tentacle->End();
						Entry.Tentacle.LetGo();
					}
					Entry.Hold = {0.0f, 0.0f};
					Entry.TentacleKind = -1;
				}
			}
			// Each thing still in the circle taken by a tentacle as it turns past the angle (on its keeper's side).
			std::size_t Done = 0;
			for (FEntry& Entry : Entries)
			{
				if (0 <= Entry.TentacleKind || Entry.Thing == nullptr)
				{
					++Done;
					continue;
				}
				const bool bPasses = 0.0f <= Owner.Facing()
					? Entry.LastAngle < Angle && Angle <= Entry.Angle
					: 180.0f - Angle <= Entry.LastAngle && Entry.Angle < 180.0f - Angle;
				if (!bPasses)
				{
					continue;
				}
				Entry.TentacleKind = Tentacle;
				FStageEffect* Taken = Owner.RaiseOwnEffect(Tentacle);
				Entry.Tentacle.LetGo();
				if (Taken == nullptr)
				{
					continue;
				}
				Entry.Tentacle.Hold(*Taken);
				// The tentacle's own motion carries the thing: it stands at the stage's origin, its hold's box moving.
				Taken->Place = {0.0f, 0.0f};
				Taken->Direction[0] = Owner.Facing();
				Entry.Thing->FaceWay(Owner.Facing());
				Entry.Thing->Ask(BoltergeistRingAction::Carried);
			}
			if (Entries.size() <= Done)
			{
				Sequence.SetStep(Level, 2);
			}
			return false;
		}
		case 2:
		{
			// Each let back into the circle as its tentacle ends; done once all are.
			std::size_t Done = 0;
			for (FEntry& Entry : Entries)
			{
				if (Entry.TentacleKind < 0 || Entry.Thing == nullptr)
				{
					++Done;
				}
				else if (Entry.Tentacle == nullptr)
				{
					Entry.Hold = {0.0f, 0.0f};
					Entry.TentacleKind = -1;
					Entry.Thing->Ask(BoltergeistRingAction::Follow);
					++Done;
				}
			}
			return Entries.size() <= Done;
		}
		default:
			return false;
		}
	}

	void FBoltergeistCircle::Place()
	{
		bGathered = false;
		const FRefinedParameters& Parameters = Owner.Parameters;
		const FStageCameraLayout* Stage = Owner.StageLayout();
		// The circle's middle moves toward its point at its pace at most (the stage's way round).
		const float Across = StagePlaces::NearerX(Stage, Centre[0], Goal[0]) - Centre[0];
		const float Down = Goal[1] - Centre[1];
		const float Length = std::sqrt(Across * Across + Down * Down);
		std::array<float, 2> Step{Across, Down};
		if (Pace < Length)
		{
			Step = {0.0f, 0.0f};
			if (1.1920929e-07f <= Length)
			{
				const float Scale = Pace / Length;
				Step = {Across * Scale, Down * Scale};
			}
		}
		Centre = {Step[0] + Centre[0], Step[1] + Centre[1]};
		Simulation::Approach(GoalRadius, RadiusStep, Radius);
		Simulation::Approach(GoalTurn, TurnStep, Turn);
		if (Entries.empty())
		{
			return;
		}
		const auto Quarter = GameQuarterSine();
		const float Perspective = Parameters.Float(Parameter::Perspective);
		int32 Live = 0;
		bool bCarried = false;
		for (FEntry& Entry : Entries)
		{
			float ThingTurn = 0.0f;
			if (Entry.Tentacle == nullptr)
			{
				// Round the circle: across by the cosine, its lift a tenth of the sine, its height the sine at the
				// perspective's share.
				float Angle = Entry.Angle + Turn * Way;
				while (360.0f <= Angle)
				{
					Angle -= 360.0f;
				}
				while (Angle < 0.0f)
				{
					Angle += 360.0f;
				}
				Entry.LastAngle = Entry.Angle;
				Entry.Angle = Angle;
				const uint16 Units = Simulation::TableAngle(Angle * 0.017453292f);
				const float Sine = Simulation::TableSine(Quarter, Units);
				const float Cosine = Simulation::TableSine(Quarter, static_cast<uint16>(Units + 0x4000));
				Entry.Place = {Centre[0] + Cosine * Radius, Centre[1]};
				Entry.Lift = Owner.Lift + Sine * Radius * 0.1f;
				Entry.Place[1] = Perspective * (Sine * Radius) + Entry.Place[1];
			}
			else if (Entry.Thing != nullptr)
			{
				// Carried: moved as the tentacle's hold moves (in the tentacle's own space), turned along it.
				bCarried = true;
				const Simulation::FSprite& Sprite = Entry.Tentacle->Sprite();
				const std::optional<Simulation::FPosedBox> Hold = Simulation::FindPosedBox(Sprite, HoldBox,
					Simulation::ESpriteSpace::Local);
				if (Hold)
				{
					const std::array<float, 2> First = Hold->Corner(0, Simulation::EMultiplyAdd::Rounded);
					const std::array<float, 2> Second = Hold->Corner(3, Simulation::EMultiplyAdd::Rounded);
					const bool bMirrored = (Sprite.Flags & Simulation::SpriteFlags::MirrorX) != 0;
					ThingTurn = static_cast<float>(Simulation::TableArctangent(-(Second[1] - First[1]),
						Second[0] - First[0])) * -9.58738e-05f;
					if (bMirrored)
					{
						ThingTurn = -ThingTurn;
					}
					float Moved = First[0] - Entry.Hold[0];
					if (bMirrored)
					{
						Moved = -Moved;
					}
					const float Rose = First[1] - Entry.Hold[1];
					Entry.Hold = First;
					Entry.Place = {Moved + Entry.Place[0], Rose + Entry.Place[1]};
				}
			}
			if (Entry.Thing != nullptr)
			{
				Entry.Thing->PlaceAt(Entry.Place, Entry.Lift, ThingTurn);
				++Live;
			}
		}
		LiveCount = Live;
		if (Live < 1)
		{
			// None left: the circle is gone.
			Dismiss();
			return;
		}
		if (!bCarried && Radius <= Parameters.Float(Parameter::IdleRadius)
			&& StagePlaces::Distance(Owner.DamageCentre(), Centre, StagePlaces::EMeasure::Across) < GatherReach)
		{
			bGathered = true;
		}
	}

	// The things of the ring.

	FBoltergeistRing::FBoltergeistRing(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FRefinedEnemy(BodyAnimations, InParameters, InRandom)
	{
		ObjectType = Type;
		Variant = InVariant;
		// The factory's set-up: its height within a spread of none.
		Height = 100.0f + Combat::RandomBetween(Random, -0.0f, 0.0f);
	}

	int32 FBoltergeistRing::MapAnimation(int32 Request)
	{
		// Its poses by kind: as it follows, as it is struck, struck aloft, struck down, and as it goes; a dragon's own
		// as it circles.
		struct FPoses
		{
			int32 Follow, Struck, Strike, Down, Aloft, Gone, Circling;
		};
		constexpr FPoses ByKind[] = {
			{0x2D, -1, 0x30, 0x2E, 0x2C, 0x31, -1}, {0x7D, -1, 0x80, 0x7E, 0x7C, 0x81, -1},
			{0x5E, -1, 0x61, 0x5F, 0x5D, 0x62, -1}, {0x44, 0x47, 0x48, 0x45, 0x43, 0x49, -1},
			{0x4C, 0x51, 0x52, 0x4D, 0x4B, 0x53, 0x4F}, {0x3B, 0x3F, 0x40, 0x3C, 0x3A, 0x41, -1},
			{0x56, 0x5D, 0x5E, 0x57, 0x55, 0x5F, -1},
		};
		if (Variant < 0 || static_cast<int32>(std::size(ByKind)) <= Variant)
		{
			return -1;
		}
		const FPoses& Of = ByKind[Variant];
		switch (Request)
		{
		case 10000:
			return Of.Follow;
		case 10001:
			return Of.Struck;
		case 10030:
			return Of.Strike;
		case 10062:
			return Of.Down;
		case 10063:
			return Of.Aloft;
		case 20013:
			return Of.Gone;
		case 20014:
			return Of.Circling;
		default:
			return -1;
		}
	}

	void FBoltergeistRing::Forget(const FRefinedObject& Gone)
	{
		FRefinedEnemy::Forget(Gone);
		if (Keeper == &Gone)
		{
			Keeper = nullptr;
		}
	}

	void FBoltergeistRing::Ask(uint16 Next)
	{
		if (Action() != ObjectAction::Death)
		{
			Request(Next);
		}
	}

	void FBoltergeistRing::PlaceAt(std::array<float, 2> Place, float InLift, float Turn)
	{
		Body.Motion.Position = Place;
		Lift = InLift;
		DrawTurn = Turn;
	}

	int32 FBoltergeistRing::FollowAttack() const
	{
		constexpr int32 Attacks[] = {0x51, 0x51, 0x51, 0x54, 0x57, 0x5D, 0x5A};
		return Attacks[static_cast<std::size_t>(Variant)];
	}

	int32 FBoltergeistRing::CircleAttack() const
	{
		constexpr int32 Attacks[] = {0x52, 0x52, 0x52, 0x55, 0x58, 0x5E, 0x5B};
		return Attacks[static_cast<std::size_t>(Variant)];
	}

	int32 FBoltergeistRing::CarriedAttack() const
	{
		constexpr int32 Attacks[] = {0x53, 0x53, 0x53, 0x56, 0x59, 0x5F, 0x5C};
		return Attacks[static_cast<std::size_t>(Variant)];
	}

	void FBoltergeistRing::ClassBeforeStep()
	{
		StepAction = Action();
		ObjectFlags[1] |= Object1::Anchored | Object1::Unstoppable | Object1::KeepsFacing | Object1::PassesViewWalls;
		ObjectFlags[0] |= Object::NoPush;
		if (StepAction == BoltergeistRingAction::Carried || StepAction == BoltergeistRingAction::Shoot)
		{
			ObjectFlags[1] |= Object1::RefusesStagger;
		}
	}

	void FBoltergeistRing::AfterStep()
	{
		// Behind its keeper as it follows, it strikes nothing.
		if (StepAction == BoltergeistRingAction::Follow && Lift < 0.0f)
		{
			AttackId = -1;
		}
	}

	void FBoltergeistRing::EndAction(int32)
	{
		// Readied or idle, it idles again; any other action ends into following its ring.
		const uint16 Number = Action();
		if (Number == ObjectAction::Readied || Number == ObjectAction::Idle)
		{
			const int32 Frames = IdleChoiceFrames(Number);
			Request(ObjectAction::Idle);
			IdleFrames = Frames;
			return;
		}
		Request(BoltergeistRingAction::Follow);
	}

	void FBoltergeistRing::ClassAction(uint16 Action)
	{
		switch (Action)
		{
		case BoltergeistRingAction::Vanish:
			ObjectFlags[0] |= Object::Sixteen;
			if (PlayToEnd(1, MapAnimation(20013)))
			{
				EndTask();
			}
			return;
		case BoltergeistRingAction::Follow:
			if (Sequence.OnEntry(0, true))
			{
				ChangeAnimation(MapAnimation(10000));
			}
			AttackId = FollowAttack();
			// Every second it turns to face its keeper's way.
			if (Sequence.Ages()[0] % 60u == 0)
			{
				const FBoltergeist* By = Keeper;
				if (By == nullptr || By->Facing() * FacingX <= 0.0f)
				{
					Request(ObjectAction::Turn);
				}
			}
			return;
		case BoltergeistRingAction::Circle:
		{
			const int32 Circling = MapAnimation(20014);
			if (Sequence.OnEntry(0, true))
			{
				ChangeAnimation(0 <= Circling ? Circling : MapAnimation(10000));
			}
			if (Circling < 0)
			{
				AnimationRate = 1.5f;
			}
			AttackId = CircleAttack();
			return;
		}
		case BoltergeistRingAction::Drift:
			if (Sequence.OnEntry(0, true))
			{
				ChangeAnimation(MapAnimation(10000));
			}
			AnimationRate = 0.5f;
			return;
		case BoltergeistRingAction::Carried:
			if (Sequence.OnEntry(0, true))
			{
				ChangeAnimation(MapAnimation(10000));
			}
			AnimationRate = 1.5f;
			AttackId = CarriedAttack();
			return;
		case BoltergeistRingAction::Shoot:
			ShootStep();
			return;
		default:
			EndAction(0);
			return;
		}
	}

	FRefinedShot* FBoltergeistRing::Loose(int32 Kind, std::array<float, 2> From, std::array<float, 2> Direction,
		bool bFlash, std::optional<float> FlashScale)
	{
		FRefinedShot* Shot = Keeper != nullptr ? Keeper->LooseForRing(Kind, From, Direction) : nullptr;
		if (Shot == nullptr)
		{
			return nullptr;
		}
		// Raised by its lift onto the stage's plane.
		Shot->Body.Motion.Position[1] = Lift + Shot->Body.Motion.Position[1];
		Shot->SetDepth(0.0f);
		if (bFlash)
		{
			if (FStageEffect* Flash = RaiseCommonEffect(ShotFlash))
			{
				Flash->Place = Shot->Body.Motion.Position;
				Flash->Turn = Simulation::VectorAngle(Direction, FacingX, DrawTurn);
				if (FlashScale)
				{
					Flash->Scale = {*FlashScale, *FlashScale};
				}
			}
		}
		return Shot;
	}

	void FBoltergeistRing::ShootStep()
	{
		const FRefinedParameters& P = Parameters;
		const uint16 Step = Sequence.Steps()[1];
		const uint32 Age = Sequence.Ages()[1];
		const auto Wait = [this, &P](std::size_t First, std::size_t Every)
		{
			return P.Float(Every) * static_cast<float>(Index) + P.Float(First);
		};
		switch (Variant)
		{
		case 0:
		case 1:
		case 2:
		case Sickle:
			// A ghoul flung out, or a sickle sent bouncing, its wait by its place in the ring; then it is gone.
			AnimationRate = 2.0f;
			if (Step == 0)
			{
				if (Sequence.OnEntry(1, true))
				{
					ChangeAnimation(MapAnimation(10000));
				}
				Sequence.SetStep(1, 1);
				return;
			}
			if (Step == 1)
			{
				const bool bGhoul = Variant < Sickle;
				const float After = bGhoul ? Wait(Parameter::GhoulShotWait, Parameter::GhoulShotEvery)
					: Wait(Parameter::SickleShotWait, Parameter::SickleShotEvery);
				if (After < static_cast<float>(Age))
				{
					const float Down = bGhoul ? Combat::RandomBetween(Random, -0.3f, -0.6f)
						: Combat::RandomBetween(Random, -2.0f, -2.5f);
					const int32 Kind = bGhoul ? BoltergeistShot::Ghoul + Variant : BoltergeistShot::Sickle;
					Loose(Kind, Body.Motion.Position, {FacingX, Down}, true, std::nullopt);
					EndTask();
				}
			}
			return;
		case Dragon:
			// Its fireball, its wait by its place in the ring; then it is gone.
			if (Step == 0)
			{
				if (PlayToEnd(2, 0x4E))
				{
					Sequence.SetStep(1, 1);
				}
				return;
			}
			if (Step == 1 && Wait(Parameter::DragonShotWait, Parameter::DragonShotEvery) < static_cast<float>(Age))
			{
				const float Down = Combat::RandomBetween(Random, 0.0f, -1.0f);
				Loose(BoltergeistShot::Fireball, Body.Motion.Position, {FacingX, Down}, true, 1.5f);
				EndTask();
			}
			return;
		case Candle:
			// Its flames, every so often for a while; then back to its ring.
			if (Step == 0)
			{
				if (PlayToEnd(2, 0x3D))
				{
					Sequence.SetStep(1, 1);
				}
				return;
			}
			if (Step == 1)
			{
				if (static_cast<uint32>(P.Int(Parameter::CandleShotWait)) < Age)
				{
					Sequence.SetStep(1, 2);
				}
				return;
			}
			if (Sequence.OnEntry(1, true))
			{
				FlameWait = Combat::RandomInt(Random, P.Int(Parameter::CandleShotLeast), P.Int(Parameter::CandleShotMost));
			}
			if (static_cast<uint32>(P.Int(Parameter::CandleShotFrames)) < Age)
			{
				EndAction(0);
				return;
			}
			if (0 < FlameWait)
			{
				--FlameWait;
			}
			if (FlameWait == 0)
			{
				const std::array<float, 2> From = BoxCorner(3, 0).value_or(Body.Motion.Position);
				const float Down = Combat::RandomBetween(Random, -1.0f, -3.0f);
				Loose(BoltergeistShot::CandleFlame, From, {FacingX, Down}, false, std::nullopt);
				FlameWait = Combat::RandomInt(Random, P.Int(Parameter::CandleShotLeast), P.Int(Parameter::CandleShotMost));
			}
			return;
		case Spear:
			// Its spear up out of sight, its wait by its place in the ring; then it is gone.
			if (Step == 0)
			{
				if (PlayToEnd(2, 0x58))
				{
					Sequence.SetStep(1, 1);
				}
				return;
			}
			if (Step == 1 && Wait(Parameter::SpearShotWait, Parameter::SpearShotEvery) < static_cast<float>(Age))
			{
				if (FRefinedShot* Shot = Keeper != nullptr
					? Keeper->LooseForRing(BoltergeistShot::Spear, Body.Motion.Position, {0.0f, -1.0f}) : nullptr)
				{
					Shot->SetDepth(Lift);
				}
				EndTask();
			}
			return;
		default:
			EndAction(0);
			return;
		}
	}
}
