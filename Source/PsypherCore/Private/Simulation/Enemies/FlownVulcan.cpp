#include "Simulation/Enemies/Vulcan.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Enemies/Elemental.h"
#include "Simulation/Math/EasedProgress.h"
#include "Simulation/Math/TableSine.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Objects/StagePlaces.h"
#include "Simulation/Shots/RefinedShot.h"
#include "Simulation/StageCameraTask.h"
#include "Text/GameTables.h"

#include <algorithm>
#include <cmath>
#include <string_view>

namespace Psypher
{
	using namespace ObjectFlags;
	using namespace FlownVulcanAction;

	namespace
	{
		/** SHSTAGE.VOLCAN_*: its moves' frames and easings (to its place, to attack, slowly as its battle begins), its
		 * lava's turn and spread downward, the raining lava's count and wait; PLAN.SHOOTING_AUTO_MOVE_X, the scroll
		 * the raining lava allows for. */
		namespace Parameter
		{
			constexpr std::size_t MoveFrames = 0x620, MoveEaseIn = 0x621, MoveEaseOut = 0x622;
			constexpr std::size_t AttackFrames = 0x623, AttackEaseIn = 0x624, AttackEaseOut = 0x625;
			constexpr std::size_t SlowFrames = 0x626, SlowEaseIn = 0x627, SlowEaseOut = 0x628;
			constexpr std::size_t LavaTurn = 0x629, LavaSpread = 0x62A, LavaCount = 0x62B, RainWait = 0x62C;
			constexpr std::size_t AutoScroll = 0x19E2;
		}

		/** Its hand: the box its lava leaves from. */
		constexpr uint32 HandBox = 3;
		/** The paces its weakness gives (above a half, above a quarter, below). */
		constexpr float Paces[] = {1.0f, 1.2f, 1.6f};
		/** Its poses held a while: hovering, roaring, gathering itself. */
		constexpr std::array<int32, 3> Hovering{0x10, 0x12, 0x13}, Roaring{0x28, 0x29, 0x2A}, Gathering{0x43, 0x44, 0x45};
		/** Its charge's and lunge's attacks. */
		constexpr int32 ChargeAttack = 0x57F, LungeAttack = 0x580;
		/** Its aimed curve's handles: far back and out, then in from ahead, each bowed away from the player's height. */
		constexpr float OutBack = -500.0f, OutBow = 250.0f, InAhead = 150.0f, InBow = 360.0f;
		/** The view's columns the lava rains in, and its patterns by weakness: three each, of three to five salvos. */
		constexpr int32 RainColumns = 8;
		using FRainSalvo = std::array<uint8, RainColumns>;
		constexpr FRainSalvo RainFirst[3][3] = {
			{{1, 0, 0, 1, 1, 1, 1, 1}, {1, 0, 0, 1, 1, 1, 1, 1}, {1, 0, 0, 1, 1, 1, 1, 1}},
			{{1, 1, 0, 1, 1, 1, 1, 0}, {1, 1, 0, 1, 1, 1, 1, 0}, {1, 1, 0, 1, 1, 1, 1, 0}},
			{{1, 1, 1, 0, 1, 1, 0, 1}, {1, 1, 0, 0, 1, 1, 0, 1}, {1, 1, 0, 1, 1, 1, 0, 1}}};
		constexpr FRainSalvo RainSecond[3][4] = {
			{{1, 0, 0, 1, 1, 1, 1, 1}, {1, 0, 0, 1, 1, 1, 1, 1}, {1, 0, 0, 1, 1, 1, 1, 1}, {1, 0, 0, 1, 1, 1, 1, 1}},
			{{1, 1, 0, 1, 1, 1, 1, 0}, {1, 1, 0, 1, 1, 1, 1, 0}, {1, 1, 0, 1, 1, 1, 1, 0}, {1, 1, 0, 1, 1, 1, 1, 0}},
			{{1, 1, 1, 0, 1, 1, 0, 1}, {1, 1, 1, 0, 1, 1, 0, 1}, {1, 1, 0, 0, 1, 1, 0, 1}, {1, 1, 0, 1, 1, 1, 0, 1}}};
		constexpr FRainSalvo RainThird[3][5] = {
			{{0, 1, 1, 1, 1, 1, 0, 1}, {0, 1, 1, 1, 1, 1, 0, 1}, {1, 0, 0, 1, 1, 1, 0, 1}, {1, 0, 0, 1, 1, 1, 1, 1},
				{1, 0, 0, 1, 1, 1, 1, 1}},
			{{1, 1, 0, 1, 1, 0, 0, 1}, {1, 1, 0, 1, 1, 0, 0, 1}, {1, 0, 0, 0, 1, 1, 1, 1}, {1, 0, 0, 0, 1, 1, 1, 1},
				{1, 0, 0, 0, 1, 1, 1, 1}},
			{{0, 1, 1, 1, 1, 1, 1, 0}, {0, 1, 1, 1, 1, 1, 1, 0}, {0, 1, 1, 0, 1, 1, 1, 1}, {0, 1, 1, 0, 1, 1, 1, 1},
				{0, 1, 1, 0, 1, 1, 1, 1}}};

		/** A point of a cubic curve between its ends and handles, as the framework weighs them. */
		float CurvePoint(float Start, float First, float Second, float End, float T)
		{
			const float Rest = 1.0f - T, Thrice = T * 3.0f;
			const float A = Rest * (Rest * Rest), B = Rest * (Thrice * Rest), C = Rest * (Thrice * T), D = (T * T) * T;
			return D * End + (C * Second + (A * Start + B * First));
		}

		void TurnWay(std::array<float, 2>& Way, float Degrees)
		{
			Simulation::TurnPoint(GameQuarterSine(), Degrees * 0.017453292f, Way[0], Way[1]);
		}
	}

	FFlownVulcan::FFlownVulcan(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FVulcan(BodyAnimations, InParameters, InRandom, InVariant)
	{
		ObjectType = Type;
	}

	int32 FFlownVulcan::Weakness() const
	{
		const float Share = HitPointShare();
		return Share <= 0.5f ? (Share <= 0.25f ? 2 : 1) : 0;
	}

	float FFlownVulcan::Pace() const
	{
		return Paces[Weakness()];
	}

	void FFlownVulcan::DressShot(int32 Kind, FShotLook& Look)
	{
		switch (Kind)
		{
		case FlownVulcanShot::DownLava:
		case FlownVulcanShot::RainingLava:
			Look = FShotLook{};
			Look.Animations = Objects != nullptr ? Objects->EffectAnimations() : nullptr;
			Look.Poses[3] = 0xB;
			Look.Poses[4] = 0xF;
			Look.Poses[8] = 0xF;
			return;
		case FlownVulcanShot::Lava:
		case FlownVulcanShot::OtherLava:
			Look = FShotLook{};
			Look.Animations = &Animations;
			Look.Poses[3] = 0x56;
			return;
		default:
			return;
		}
	}

	void FFlownVulcan::ClassSetUp()
	{
		FVulcan::ClassSetUp();
		// Its word sends it in with fans of lava or a roar; any other (none too) with its charge.
		const std::string_view Word = Arranged.Word;
		Entrance.NextAction = Word == "APPEAR01" ? LavaPass : Word == "APPEAR02" ? RoarPass : ChargePass;
	}

	void FFlownVulcan::ClassFrameFlags()
	{
		// Floating, unpushed and moving only by itself; anchored, never left behind and through the view's walls.
		ObjectFlags[0] |= Object::Floating | Object::NoPush | Object::Rising | Object::OwnMotion;
		ObjectFlags[1] |= Object1::Anchored | (1u << 0) | Object1::NeverLeftBehind | Object1::PassesViewWalls
			| Object1::NeverFallenAway;
		const uint16 Number = Action();
		// Pinned as it enters, readies, is knocked down and slides; never near a fall's start then, nor dying.
		constexpr uint32 PinnedActions = (1u << ObjectAction::Entrance) | (1u << ObjectAction::Readied) | (1u << 2)
			| (1u << ObjectAction::Down) | (1u << ObjectAction::GroundSlide);
		if (Number <= ObjectAction::Death && ((PinnedActions >> Number) & 1u) != 0)
		{
			ObjectFlags[0] &= ~Object::NearFallStart;
			ObjectFlags[1] |= Object1::Pinned;
		}
		else if (Number == ObjectAction::Death)
		{
			ObjectFlags[0] &= ~Object::NearFallStart;
		}
		else if (Number == Leave || Number == Away)
		{
			ObjectFlags[1] |= Object1::RefusesStagger | Object1::RefusesDown;
			if (Number == Away)
			{
				// Out of sight and unseen.
				ObjectFlags[0] |= Object::OutOfSight | Object::NoPush | Object::Sixteen;
				ObjectFlags[2] |= Object2::Shadowless | Object2::Hidden;
			}
		}
	}

	void FFlownVulcan::ClassBeforeStep()
	{
		// Unseen away, fading as it leaves, else coming into sight.
		const uint16 Number = Action();
		if (Number == Away)
		{
			SetAlpha(0);
		}
		else if (Number == Leave)
		{
			SetAlpha(Alpha() != 0 ? static_cast<uint8>(Alpha() - 1) : 0);
		}
		else
		{
			SetAlpha(static_cast<uint8>(std::min(Alpha() + 8, 0xFF)));
		}
		if (!bBattle || Number == Arrive)
		{
			return;
		}
		// Once its battle is on, a fire elemental called in from past the view's right every while (sooner weaker),
		// to rush at the player (the mode its set-up gives one without a word).
		const int32 Frames = CallFrames++;
		if (Simulation::TruncateToInt32(240.0f / Pace()) < Frames)
		{
			CallFrames = 0;
			const FStageCameraTask& Camera = Objects->Camera();
			const float Right = Camera.Right();
			const float Y = Combat::RandomBetween(Random, Camera.Top(), Camera.Bottom());
			Objects->Summon(FFlownElemental::Type, 0, *this, {Right + 400.0f, Y}, -1.0f);
		}
	}

	void FFlownVulcan::ActionChanging(uint16 Next)
	{
		// Knocked down, it lets its phozons go.
		if (Next == ObjectAction::Down)
		{
			const int32 Count = PhozonCount();
			ReleasePhozons(1.0f, Count, Count, nullptr, true);
		}
	}

	bool FFlownVulcan::DownPhases(uint32 Level)
	{
		if (HitPoints == 0)
		{
			Request(ObjectAction::Death);
			return false;
		}
		return FVulcan::DownPhases(Level);
	}

	bool FFlownVulcan::DeathSequence(uint32 Level)
	{
		ObjectFlags[0] |= Object::OwnMotion;
		switch (Sequence.Steps()[Level])
		{
		case 0:
		case 1:
			ObjectFlags[0] |= Object::TwentyFour;
			if (PlayToEnd(Level + 1, Sequence.Steps()[Level] == 0 ? 0x48 : 0x4B))
			{
				SetVelocity({0.0f, 0.0f});
				Sequence.NextStep(Level);
			}
			return false;
		case 2:
			ObjectFlags[0] &= ~Object::Floating;
			ObjectFlags[1] |= Object1::Pinned;
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x4C);
			}
			if (Grounded())
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 3:
			ObjectFlags[0] &= ~Object::Floating;
			ObjectFlags[1] |= Object1::Pinned;
			return PlayToEnd(Level + 1, 0x4D);
		default:
			return false;
		}
	}

	bool FFlownVulcan::ChooseAttacking()
	{
		// Before its battle it only leaves.
		if (!bBattle)
		{
			Request(Leave);
			return true;
		}
		const FStageCameraTask& Camera = Objects->Camera();
		const float Right = Camera.Right(), Left = Camera.Left();
		if (Camera.Left() + (Right - Left) * 0.66f <= Body.Motion.Position[0])
		{
			// Toward the view's right: lava rain, a lunge, or a charge unless its target lies ahead; not the action
			// just over, its weight shared among the others.
			Combat::FWeightedChoices Choices;
			Choices.Add(LavaRain, 0x4CCC);
			Choices.Add(Lunge, 0x3333);
			if (SideOf(Body.Motion.Position[0], Engaged->Body.Motion.Position[0]) <= 0.0f)
			{
				Choices.Add(FlownVulcanAction::Charge, 0x4CCC);
			}
			Choices.Remove(ChosenAfter);
			Request(static_cast<uint16>(Choices.Pick(Random)));
			return true;
		}
		// Further left: mostly a drift back to the right, else a lunge (not two together).
		if (Combat::RandomInt(Random, 0, 100) < 75)
		{
			Request(Drift);
			return true;
		}
		Request(ChosenAfter == Lunge ? Drift : Lunge);
		return true;
	}

	void FFlownVulcan::ClassAction(uint16 Number)
	{
		switch (Number)
		{
		case LavaPass: LavaPassAction(); break;
		case RoarPass: RoarPassAction(); break;
		case ChargePass: ChargePassAction(); break;
		case Drift: DriftAction(); break;
		case LavaRain: LavaRainAction(); break;
		case Lunge: LungeAction(); break;
		case Leave: LeaveAction(); break;
		case Arrive: ArriveAction(); break;
		case FlownVulcanAction::Charge: ChargeAction(); break;
		default: break;
		}
	}

	void FFlownVulcan::AimCurve(std::array<float, 2> To)
	{
		CurveKind = 0;
		const FRefinedObject* Player = Objects->Player();
		const std::array<float, 2>& Own = Body.Motion.Position;
		const float By = Player != nullptr ? Player->Body.Motion.Position[0] : Own[0];
		CurveStart = {NearerX(By, Own[0]), Own[1]};
		CurveEnd = {NearerX(By, To[0]), To[1]};
		if (Player != nullptr)
		{
			const bool bAbove = Own[1] < Player->Body.Motion.Position[1];
			CurveFirst = {OutBack, bAbove ? -OutBow : OutBow};
			CurveSecond = {InAhead, bAbove ? -InBow : InBow};
		}
	}

	void FFlownVulcan::BowCurve(float Scale, std::array<float, 2> From, std::array<float, 2> To)
	{
		CurveKind = 1;
		const FRefinedObject* Player = Objects->Player();
		const float By = Player != nullptr ? Player->Body.Motion.Position[0] : Body.Motion.Position[0];
		CurveStart = {NearerX(By, From[0]), From[1]};
		CurveEnd = {NearerX(By, To[0]), To[1]};
		if (Player != nullptr)
		{
			const bool bLeftOfPlayer = From[0] < Player->Body.Motion.Position[0];
			const bool bDownward = From[1] < CurveEnd[1];
			CurveFirst = {Scale * (bLeftOfPlayer ? -1.8f : 1.8f), Scale * (bDownward ? -0.6f : -0.4f)};
			CurveSecond = {Scale * (bLeftOfPlayer ? -1.0f : 1.0f), Scale * (bDownward ? -0.4f : -0.6f)};
		}
	}

	void FFlownVulcan::BeginCurve(int32 Frames)
	{
		const float Scroll = Objects->Camera().Sequence.ScrollSpeed;
		CurveStart = Body.Motion.Position;
		CurveEnd[0] = static_cast<float>(Frames) * Scroll + CurveEnd[0];
		switch (CurveKind)
		{
		case 0:
		case 1:
			CurveFirst = {CurveStart[0] + CurveFirst[0], CurveStart[1] + CurveFirst[1]};
			CurveSecond = {CurveEnd[0] + CurveSecond[0], CurveEnd[1] + CurveSecond[1]};
			return;
		case 3:
		{
			const FRefinedObject* Player = Objects->Player();
			if (Player == nullptr)
			{
				return;
			}
			const std::array<float, 2> Centre = Player->DamageCentre();
			CurveEnd = {Scroll * static_cast<float>(Frames) + NearerX(Body.Motion.Position[0], Centre[0]), Centre[1]};
			[[fallthrough]];
		}
		case 2:
		{
			const float Across = CurveEnd[0] - CurveStart[0], Down = CurveEnd[1] - CurveStart[1];
			CurveFirst = {CurveStart[0] + Across * 0.33f, CurveStart[1] + Down * 0.33f};
			CurveSecond = {Across * 0.66f + CurveStart[0], Down * 0.66f + CurveStart[1]};
			return;
		}
		default:
			return;
		}
	}

	void FFlownVulcan::FollowCurve(uint32 Age, int32 Frames, int32 EaseIn, int32 EaseOut)
	{
		const float T = Simulation::EasedProgress(static_cast<float>(Age), 0.0f, static_cast<float>(Frames),
			static_cast<float>(EaseIn), static_cast<float>(EaseOut));
		const std::array<float, 2>& Own = Body.Motion.Position;
		const float X = NearerX(Own[0], CurvePoint(CurveStart[0], CurveFirst[0], CurveSecond[0], CurveEnd[0], T));
		const float Y = CurvePoint(CurveStart[1], CurveFirst[1], CurveSecond[1], CurveEnd[1], T);
		SetVelocity({X - Own[0], Y - Own[1]});
	}

	bool FFlownVulcan::CurveSteps(uint32 Level, int32 Frames, int32 EaseIn, int32 EaseOut, uint32 Hold)
	{
		if (Sequence.Steps()[Level] != 0)
		{
			return false;
		}
		if (Sequence.OnEntry(Level, true))
		{
			BeginCurve(Frames);
		}
		const uint32 Poses = Level + 1;
		switch (Sequence.Steps()[Poses])
		{
		case 0:
			if (Sequence.OnEntry(Poses, true))
			{
				SetVelocity({0.0f, 0.0f});
				if ((CurveEnd[0] - CurveStart[0]) * FacingX <= 0.0f)
				{
					FacingX = -FacingX;
					ChangeAnimation(10002);
				}
				else
				{
					ChangeAnimation(10003);
				}
			}
			if (AnimationEnded())
			{
				Sequence.NextStep(Poses);
			}
			break;
		case 1:
			if (Sequence.OnEntry(Poses, true))
			{
				ChangeAnimation(10004);
			}
			if (static_cast<uint32>(Frames) - Sequence.Ages()[Level] < static_cast<uint32>(EaseOut))
			{
				Sequence.NextStep(Poses);
			}
			break;
		case 2:
			if (Sequence.OnEntry(Poses, true))
			{
				ChangeAnimation(10005);
			}
			if (AnimationEnded())
			{
				Sequence.NextStep(Poses);
			}
			break;
		case 3:
			if (Sequence.OnEntry(Poses, true))
			{
				FacingX = bBattle ? -1.0f : -FacingX;
				ChangeAnimation(0x11);
			}
			if (AnimationEnded())
			{
				Sequence.NextStep(Poses);
			}
			break;
		case 4:
			if (Sequence.OnEntry(Poses, true))
			{
				ChangeAnimation(0x12);
			}
			if (static_cast<uint32>(Frames) < Sequence.Ages()[Level])
			{
				SetVelocity({0.0f, 0.0f});
				if (Hold < Sequence.Ages()[Poses])
				{
					Sequence.NextStep(Poses);
				}
				return false;
			}
			break;
		case 5:
			if (Sequence.OnEntry(Poses, true))
			{
				SetVelocity({0.0f, 0.0f});
				ChangeAnimation(0x13);
			}
			return AnimationEnded();
		default:
			break;
		}
		FollowCurve(Sequence.Ages()[Level], Frames, EaseIn, EaseOut);
		return false;
	}

	bool FFlownVulcan::LavaFanSteps(uint32 Level, int32 Count, uint32 Wait, int32 Kind, bool bOtherWay, bool bDownward)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				if (Wait == 0)
				{
					Sequence.NextStep(Level);
				}
				else
				{
					ChangeAnimation(0x20);
				}
			}
			if (Wait < Sequence.Ages()[Level])
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(Kind * 2 + 0x21);
			}
			if (ShotPointPosed())
			{
				if (const std::optional<std::array<float, 2>> Hand = BoxCorner(HandBox, 0))
				{
					const float Side = bOtherWay ? -1.0f : 1.0f;
					std::array<float, 2> Way{1.0f, 0.0f};
					float Step = 0.0f;
					int32 Shot = FlownVulcanShot::DownLava;
					if (bDownward)
					{
						TurnWay(Way, Parameters.Float(Parameter::LavaTurn));
						Step = Parameters.Float(Parameter::LavaSpread) / static_cast<float>(Count) * Side;
					}
					else
					{
						TurnWay(Way, bOtherWay ? 20.0f : -20.0f);
						Step = 110.0f / static_cast<float>(Count) * Side;
						Shot = bOtherWay ? FlownVulcanShot::OtherLava : FlownVulcanShot::Lava;
					}
					TurnWay(Way, Step * 0.5f);
					for (int32 Index = 0; Index < Count; ++Index)
					{
						LaunchShot(Shot, *Hand, {FacingX * Way[0], Way[1]}, 0);
						TurnWay(Way, Step);
					}
				}
			}
			if (AnimationEnded())
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(Kind * 2 + 0x22);
			}
			return AnimationEnded();
		default:
			return false;
		}
	}

	void FFlownVulcan::RainLava(int32 Pattern, int32 Salvo)
	{
		const FRainSalvo& Columns = RainWeakness == 0 ? RainFirst[Pattern][Salvo]
			: RainWeakness == 1 ? RainSecond[Pattern][Salvo] : RainThird[Pattern][Salvo];
		const FStageCameraTask& Camera = Objects->Camera();
		const float Width = std::fabs(Camera.Right() - Camera.Left());
		const float Column = Width / static_cast<float>(RainColumns);
		const int32 Wait = Parameters.Int(Parameter::RainWait);
		for (int32 Index = 0; Index < RainColumns; ++Index)
		{
			if (Columns[Index] == 0)
			{
				continue;
			}
			// Above the view, a column along, as far ahead as the view scrolls while it waits; each a little astray.
			const float Along = static_cast<float>(Index + 1) * Column + Camera.Left();
			const float Ahead = static_cast<float>(Wait) * Parameters.Float(Parameter::AutoScroll) + Along;
			const float X = Combat::RandomBetween(Random, -40.0f, 40.0f) + Ahead;
			const float Above = Camera.Top() + -200.0f;
			const float Y = Combat::RandomBetween(Random, -40.0f, 40.0f) + Above;
			LaunchShot(FlownVulcanShot::RainingLava, {X, Y}, {0.0f, 1.0f}, Wait);
		}
	}

	bool FFlownVulcan::HoldSteps(uint32 Level, const std::array<int32, 3>& Poses, uint32 Frames, bool& bHolding)
	{
		bHolding = false;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			ChangeAnimation(Poses[0]);
			if (AnimationEnded())
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
			ChangeAnimation(Poses[1]);
			if (Sequence.Ages()[Level] <= Frames)
			{
				bHolding = true;
				return false;
			}
			Sequence.NextStep(Level);
			return false;
		case 2:
			ChangeAnimation(Poses[2]);
			return AnimationEnded();
		default:
			return false;
		}
	}

	bool FFlownVulcan::HoldSteps(uint32 Level, const std::array<int32, 3>& Poses, uint32 Frames)
	{
		bool bHolding = false;
		return HoldSteps(Level, Poses, Frames, bHolding);
	}

	bool FFlownVulcan::RushStep()
	{
		ChangeAnimation(0x1C);
		AttackId = ChargeAttack;
		VelocityX = Gain(VelocityX, 1.0f, 40.0f);
		KeepSpeedDown(0.88f, 0.0f);
		// Until near its target, or past it by a way.
		bool bOver = false;
		if (const FRefinedObject* Aim = ThinkTarget())
		{
			const std::array<float, 2>& Own = Body.Motion.Position;
			const std::array<float, 2>& Theirs = Aim->Body.Motion.Position;
			if (StagePlaces::DistanceSquared(Own, Theirs, StagePlaces::EMeasure::Straight) < 90000.0f
				|| Own[0] < NearerX(Own[0], Theirs[0] + 300.0f))
			{
				Sequence.NextStep(1);
				bOver = true;
			}
		}
		if (180u < Sequence.Ages()[1])
		{
			Sequence.NextStep(1);
			bOver = true;
		}
		return bOver;
	}

	bool FFlownVulcan::BrakeStep()
	{
		KeepSpeedAcross(0.88f, 0.0f);
		KeepSpeedDown(0.5f, 0.0f);
		ChangeAnimation(0x1D);
		AttackId = ChargeAttack;
		if (AnimationEnded())
		{
			Sequence.NextStep(1);
			return true;
		}
		return false;
	}

	bool FFlownVulcan::ReturnStep()
	{
		if (Sequence.OnEntry(1, true))
		{
			MoveFrames = 65;
			MoveEaseIn = 20;
			MoveEaseOut = 20;
			const FStageCameraTask& Camera = Objects->Camera();
			AimCurve({Camera.Right() + -120.0f, Camera.Top() + 320.0f});
			BeginCurve(MoveFrames);
		}
		ChangeAnimation(0x1E);
		if (static_cast<uint32>(MoveFrames) < Sequence.Ages()[1])
		{
			Sequence.NextStep(1);
			return true;
		}
		FollowCurve(Sequence.Ages()[1], MoveFrames, MoveEaseIn, MoveEaseOut);
		return false;
	}

	bool FFlownVulcan::SettleStep()
	{
		if (Sequence.OnEntry(1, true))
		{
			SetVelocity({0.0f, 0.0f});
		}
		ChangeAnimation(0x1F);
		if (AnimationEnded())
		{
			Sequence.NextStep(1);
			return true;
		}
		return false;
	}

	void FFlownVulcan::LavaPassAction()
	{
		switch (Sequence.Steps()[1])
		{
		case 0:
			if (Sequence.OnEntry(1, true))
			{
				const FStageCameraTask& Camera = Objects->Camera();
				AimCurve({Camera.Right() + -230.0f, Camera.Top() + 250.0f});
			}
			if (CurveSteps(2, Parameters.Int(Parameter::MoveFrames), Parameters.Int(Parameter::MoveEaseIn),
				Parameters.Int(Parameter::MoveEaseOut), 170))
			{
				Sequence.NextStep(1);
			}
			return;
		case 1:
		{
			// Four fans ahead, their casts alternating, the first after a wait; then away (its steps 2 and 3, a
			// second move and four fans more, are never reached).
			AnimationRate = 1.6f;
			const uint16 Fan = Sequence.Steps()[2];
			if (3 < Fan)
			{
				return;
			}
			const bool bSecondCast = (Fan & 1u) != 0;
			if (LavaFanSteps(3, bSecondCast ? 3 : 4, Fan == 0 ? 50u : 0u, bSecondCast ? 1 : 0, false, false))
			{
				if (Fan == 3)
				{
					Sequence.SetStep(1, 4);
				}
				else
				{
					Sequence.NextStep(2);
				}
			}
			return;
		}
		case 4:
			Request(Leave);
			return;
		default:
			return;
		}
	}

	void FFlownVulcan::RoarPassAction()
	{
		ObjectFlags[1] |= Object1::RefusesStagger | Object1::RefusesDown;
		switch (Sequence.Steps()[1])
		{
		case 0:
			if (Sequence.OnEntry(1, true))
			{
				const FStageCameraTask& Camera = Objects->Camera();
				AimCurve({Camera.Right() + -200.0f, Camera.Top() + 320.0f});
			}
			if (CurveSteps(2, Parameters.Int(Parameter::MoveFrames), Parameters.Int(Parameter::MoveEaseIn),
				Parameters.Int(Parameter::MoveEaseOut), 60))
			{
				Sequence.NextStep(1);
			}
			return;
		case 1:
			if (Sequence.OnEntry(1, true))
			{
				SetVelocity({0.0f, 0.0f});
			}
			switch (Sequence.Steps()[2])
			{
			case 0:
				if (Sequence.OnEntry(2, true))
				{
					ChangeAnimation(0x3F);
				}
				if (AnimationEnded())
				{
					Sequence.NextStep(2);
				}
				return;
			case 1:
				// The roar shakes the view once, a while in.
				if (Sequence.OnEntry(2, true))
				{
					ChangeAnimation(0x40);
				}
				if (Sequence.Ages()[2] < 59)
				{
					return;
				}
				if (Sequence.Steps()[3] == 0)
				{
					Objects->Camera().Sequence.Shake.QueuePreset(ECameraShakeAxis::Vertical, 2);
					Sequence.NextStep(3);
				}
				if (151 <= Sequence.Ages()[2])
				{
					Sequence.NextStep(2);
				}
				return;
			case 2:
				if (Sequence.OnEntry(2, true))
				{
					ChangeAnimation(0x41);
				}
				if (151 <= Sequence.Ages()[2])
				{
					Sequence.NextStep(2);
				}
				return;
			case 3:
				if (Sequence.OnEntry(2, true))
				{
					ChangeAnimation(0x42);
				}
				if (AnimationEnded())
				{
					Sequence.NextStep(1);
				}
				return;
			default:
				return;
			}
		case 2:
			if (Sequence.OnEntry(1, true))
			{
				Request(Leave);
			}
			return;
		default:
			return;
		}
	}

	void FFlownVulcan::ChargePassAction()
	{
		switch (Sequence.Steps()[1])
		{
		case 0:
			// It rises.
			if (Sequence.OnEntry(1, true))
			{
				Body.Ground.VerticalVelocity = -0.2f;
			}
			ChangeAnimation(0x10);
			if (AnimationEnded())
			{
				Sequence.NextStep(1);
			}
			return;
		case 1:
			// Ever quicker up, until quick enough; then slowing a while.
			ChangeAnimation(0x12);
			if (Sequence.Steps()[2] == 1)
			{
				KeepSpeedDown(0.96f, 0.0f);
			}
			else if (Sequence.Steps()[2] == 0)
			{
				Body.Ground.VerticalVelocity = Body.Ground.VerticalVelocity + -0.15f;
				if (Body.Ground.VerticalVelocity < -4.0f)
				{
					Sequence.SetStep(2, 1);
				}
			}
			if (91 <= Sequence.Ages()[1])
			{
				Sequence.NextStep(1);
			}
			return;
		case 2:
		{
			// Bowed down to its target's height, readying its charge.
			constexpr int32 Frames = 45;
			if (Sequence.OnEntry(1, true))
			{
				std::array<float, 2> To = Body.Motion.Position;
				if (const FRefinedObject* Aim = ThinkTarget())
				{
					To[1] = Aim->Body.Motion.Position[1];
				}
				BowCurve(200.0f, Body.Motion.Position, To);
				BeginCurve(Frames);
			}
			if (static_cast<uint32>(Frames) < Sequence.Ages()[1])
			{
				Sequence.NextStep(1);
				return;
			}
			FollowCurve(Sequence.Ages()[1], Frames, 44, 0);
			switch (Sequence.Steps()[2])
			{
			case 0:
				if (Sequence.OnEntry(2, true))
				{
					ChangeAnimation(0x13);
				}
				if (AnimationEnded())
				{
					Sequence.NextStep(2);
				}
				return;
			case 1:
				if (Sequence.OnEntry(2, true))
				{
					ChangeAnimation(3);
				}
				if (15u < Sequence.Ages()[1])
				{
					Sequence.NextStep(2);
				}
				return;
			case 2:
				if (Sequence.OnEntry(2, true))
				{
					ChangeAnimation(0x19);
				}
				if (AnimationEnded())
				{
					Sequence.NextStep(1);
				}
				return;
			default:
				return;
			}
		}
		case 3:
			RushStep();
			return;
		case 4:
			BrakeStep();
			return;
		case 5:
			ReturnStep();
			return;
		case 6:
			SettleStep();
			return;
		case 7:
			if (HoldSteps(2, Hovering, 168))
			{
				Request(Leave);
			}
			return;
		default:
			return;
		}
	}

	void FFlownVulcan::DriftAction()
	{
		switch (Sequence.Steps()[1])
		{
		case 0:
		{
			if (Sequence.OnEntry(1, true))
			{
				MoveFrames = 70;
				MoveEaseIn = 20;
				MoveEaseOut = 20;
				const FStageCameraTask& Camera = Objects->Camera();
				const float Right = Camera.Right(), Top = Camera.Top(), Bottom = Camera.Bottom();
				const float Y = Combat::RandomBetween(Random, Top + 320.0f, Bottom + -120.0f);
				AimCurve({Right + -120.0f, Y});
				BeginCurve(MoveFrames);
			}
			// Gathering itself, it moves only while it holds (drifting to a stop before).
			bool bHolding = false;
			if (HoldSteps(2, Gathering, static_cast<uint32>(MoveFrames), bHolding))
			{
				Sequence.NextStep(1);
				return;
			}
			if (!bHolding)
			{
				DampSpeed(0.88f, 0.0f);
				return;
			}
			FollowCurve(Sequence.Ages()[2], MoveFrames, MoveEaseIn, MoveEaseOut);
			return;
		}
		case 1:
			if (Sequence.OnEntry(1, true))
			{
				SetVelocity({0.0f, 0.0f});
			}
			if (HoldSteps(2, Hovering, static_cast<uint32>(Simulation::TruncateToInt32(72.0f / Pace()))))
			{
				EndAction(0);
			}
			return;
		default:
			return;
		}
	}

	void FFlownVulcan::LavaRainAction()
	{
		switch (Sequence.Steps()[1])
		{
		case 0:
		{
			// Bowed to the view's right, quicker as it weakens.
			const float Rate = Pace();
			AnimationRate = Rate;
			if (Sequence.OnEntry(1, true))
			{
				MoveFrames = Simulation::TruncateToInt32(static_cast<float>(Parameters.Int(Parameter::AttackFrames)) / Rate);
				MoveEaseIn = Simulation::TruncateToInt32(static_cast<float>(Parameters.Int(Parameter::AttackEaseIn)) / Rate);
				MoveEaseOut = Simulation::TruncateToInt32(static_cast<float>(Parameters.Int(Parameter::AttackEaseOut)) / Rate);
				const FStageCameraTask& Camera = Objects->Camera();
				const float Right = Camera.Right(), Top = Camera.Top(), Bottom = Camera.Bottom();
				BowCurve(150.0f, Body.Motion.Position, {Right + -80.0f, (Bottom + Top) * 0.5f + 120.0f});
			}
			if (CurveSteps(2, MoveFrames, MoveEaseIn, MoveEaseOut, 5))
			{
				Sequence.NextStep(1);
			}
			return;
		}
		case 1:
		{
			// Fans of lava downward, each raining lava from above in a pattern drawn: three salvos, four weaker, five
			// weakest.
			if (Sequence.OnEntry(1, true))
			{
				RainWeakness = Weakness();
			}
			AnimationRate = Pace() * 1.6f;
			const uint16 Salvo = Sequence.Steps()[2];
			if (4 < Salvo)
			{
				return;
			}
			if (!LavaFanSteps(3, Parameters.Int(Parameter::LavaCount), Salvo == 0 ? 30u : 0u, 0, true, true))
			{
				return;
			}
			RainLava(Combat::RandomInt(Random, 0, 3), Salvo);
			if (Salvo == 4 || (Salvo == 2 && RainWeakness < 1) || (Salvo == 3 && RainWeakness <= 1))
			{
				Sequence.NextStep(1);
			}
			else
			{
				Sequence.NextStep(2);
			}
			return;
		}
		case 2:
			if (Sequence.OnEntry(1, true))
			{
				AnimationRate = 1.0f;
			}
			if (HoldSteps(2, Hovering, static_cast<uint32>(Simulation::TruncateToInt32(84.0f / Pace()))))
			{
				EndAction(0);
			}
			return;
		default:
			return;
		}
	}

	void FFlownVulcan::LungeAction()
	{
		switch (Sequence.Steps()[1])
		{
		case 0:
		{
			if (Sequence.OnEntry(1, true))
			{
				if (Objects->Player() == nullptr)
				{
					EndAction(0);
					return;
				}
				// Straight at the player's centre, roaring as it goes; quicker as it weakens.
				const int32 Frames = Simulation::TruncateToInt32(120.0f / Pace());
				MoveFrames = Frames;
				MoveEaseIn = Frames - 20;
				MoveEaseOut = 10;
				CurveKind = 3;
				SetVelocity({0.0f, 0.0f});
				BeginCurve(MoveFrames);
			}
			bool bHolding = false;
			if (HoldSteps(2, Roaring, static_cast<uint32>(MoveFrames), bHolding))
			{
				Sequence.NextStep(1);
			}
			else if (bHolding)
			{
				FollowCurve(Sequence.Ages()[2], MoveFrames, MoveEaseIn, MoveEaseOut);
			}
			else
			{
				DampSpeed(0.88f, 0.0f);
			}
			AttackId = LungeAttack;
			return;
		}
		case 1:
			if (Sequence.OnEntry(1, true))
			{
				SetVelocity({0.0f, 0.0f});
			}
			EndAction(0);
			return;
		default:
			return;
		}
	}

	void FFlownVulcan::LeaveAction()
	{
		// Out past the view's right, fading, and away.
		if (Sequence.OnEntry(1, true))
		{
			const float Right = NearerX(Body.Motion.Position[0], Objects->Camera().Right());
			AimCurve({Right + 800.0f, Body.Motion.Position[1]});
		}
		if (CurveSteps(2, Parameters.Int(Parameter::MoveFrames), Parameters.Int(Parameter::MoveEaseIn),
			Parameters.Int(Parameter::MoveEaseOut), 0))
		{
			Request(Away);
		}
	}

	void FFlownVulcan::ArriveAction()
	{
		switch (Sequence.Steps()[1])
		{
		case 0:
			if (Sequence.OnEntry(1, true))
			{
				// Its battle begins: slowly in to the view's right below its middle.
				bBattle = true;
				const FStageCameraTask& Camera = Objects->Camera();
				const float Right = NearerX(Body.Motion.Position[0], Camera.Right());
				const float Top = Camera.Top(), Bottom = Camera.Bottom();
				AimCurve({Right + -200.0f, (Bottom + Top) * 0.5f + 120.0f});
			}
			if (CurveSteps(2, Parameters.Int(Parameter::SlowFrames), Parameters.Int(Parameter::SlowEaseIn),
				Parameters.Int(Parameter::SlowEaseOut), 10))
			{
				Sequence.NextStep(1);
			}
			return;
		case 1:
			if (Sequence.OnEntry(1, true))
			{
				SetVelocity({0.0f, 0.0f});
			}
			if (HoldSteps(2, Roaring, 30))
			{
				EndAction(0);
			}
			return;
		default:
			return;
		}
	}

	void FFlownVulcan::ChargeAction()
	{
		switch (Sequence.Steps()[1])
		{
		case 0:
		{
			// Bowed down to its target's centre, readying its charge; quicker as it weakens.
			const float Rate = Pace();
			AnimationRate = Rate;
			if (Sequence.OnEntry(1, true))
			{
				const int32 Frames = Simulation::TruncateToInt32(45.0f / Rate);
				MoveFrames = Frames;
				MoveEaseIn = Frames - 1;
				MoveEaseOut = 0;
				std::array<float, 2> To = Body.Motion.Position;
				if (const FRefinedObject* Aim = ThinkTarget())
				{
					To[1] = Aim->DamageCentre()[1];
				}
				BowCurve(200.0f, Body.Motion.Position, To);
				BeginCurve(MoveFrames);
			}
			if (static_cast<uint32>(MoveFrames) < Sequence.Ages()[1])
			{
				Sequence.NextStep(1);
				return;
			}
			FollowCurve(Sequence.Ages()[1], MoveFrames, MoveEaseIn, MoveEaseOut);
			if (Sequence.Steps()[2] == 1)
			{
				ChangeAnimation(0x19);
				if (AnimationEnded())
				{
					Sequence.NextStep(1);
				}
			}
			else if (Sequence.Steps()[2] == 0)
			{
				// Its last 30 frames (none, quick enough that the move is shorter).
				ChangeAnimation(3);
				if (static_cast<uint32>(MoveFrames) - 30u < Sequence.Ages()[1])
				{
					Sequence.NextStep(2);
				}
			}
			return;
		}
		case 1:
			RushStep();
			return;
		case 2:
			BrakeStep();
			return;
		case 3:
			ReturnStep();
			return;
		case 4:
			SettleStep();
			return;
		case 5:
			if (HoldSteps(2, Hovering, static_cast<uint32>(Simulation::TruncateToInt32(60.0f / Pace()))))
			{
				EndAction(0);
			}
			return;
		default:
			return;
		}
	}
}
