#include "Simulation/Enemies/Gargoyle.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Effects/StageEffects.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Shots/RefinedShot.h"

#include <cmath>

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		namespace Parameter
		{
			constexpr std::size_t FlyHeight = 0xCD2, FlySpread = 0xCD3;
			constexpr std::size_t MoveSpeed = 0xCD4, MoveGain = 0xCD5, MoveSlowing = 0xCD6;
			constexpr std::size_t FireballKickback = 0xCD7;
			constexpr std::size_t TackleKickback = 0xCD8, TackleKickbackMost = 0xCD9, TackleKickbackGain = 0xCDA;
			constexpr std::size_t TackleSpeed = 0xCDB, TackleSlowing = 0xCDC;
			constexpr std::size_t RollSpeed = 0xCDD, RollGain = 0xCDE, RollSlowing = 0xCDF, RollLiftSpeed = 0xCE0;
			constexpr std::size_t RangeNearest = 0xCE1, RangeShort = 0xCE2, RangeMiddle = 0xCE3, RangeLong = 0xCE4;
			constexpr std::size_t FarHeight = 0xCE5, LimitHeight = 0xCE6;
			/** OBJECT.DEPTH_SORTID_INTERVAL_Z: a step of lift. */
			constexpr std::size_t LiftInterval = 0xD1;
		}

		/** Its poses by the request each answers. */
		struct FPose
		{
			int32 Request, Animation;
		};
		constexpr FPose Poses[] = {
			{10000, 9}, {10001, 0x16}, {10002, 0x38}, {10003, 0x37}, {10004, 0x3A}, {10005, 0x3B}, {10007, 0x3D},
			{10008, 0x3C}, {10009, 0x3F}, {10010, 0x40}, {10021, 0x17}, {10022, 0x19}, {10023, 0x1A}, {10028, 0x1B},
			{10029, 0x1D}, {10030, 0x1C}, {10050, 0x14}, {10051, 0x15}, {10061, 0x14}, {10062, 0x35},
		};

		/** Its tackle's attack, its trail and the burst it sets off with. */
		constexpr int32 TackleAttack = 0x205, TackleTrail = 0x22, TackleBurst = 0x8E;
		/** How near the player comes before a statue wakes. */
		constexpr float WakeDistance = 200.0f;

		/** The way down to a height from a place: -1 up, 1 down (or level). */
		float WayDown(float From, float To)
		{
			return To < From ? -1.0f : 1.0f;
		}
	}

	FGargoyle::FGargoyle(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FRefinedEnemy(BodyAnimations, InParameters, InRandom)
	{
		ObjectType = Type;
		Variant = InVariant;
		// The factory's set-up: its height within its spread.
		const float Spread = Parameters.Float(Parameter::FlySpread);
		Height = Parameters.Float(Parameter::FlyHeight) + Combat::RandomBetween(Random, -Spread, Spread);
	}

	FGargoyle::~FGargoyle() = default;

	int32 FGargoyle::MapAnimation(int32 Request)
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

	std::array<float, 4> FGargoyle::Ranges() const
	{
		return {Parameters.Float(Parameter::RangeNearest), Parameters.Float(Parameter::RangeShort),
			Parameters.Float(Parameter::RangeMiddle), Parameters.Float(Parameter::RangeLong)};
	}

	FMoveSpeeds FGargoyle::WalkSpeeds() const
	{
		return {Parameters.Float(Parameter::MoveSpeed), Parameters.Float(Parameter::MoveGain),
			Parameters.Float(Parameter::MoveSlowing)};
	}

	void FGargoyle::DressShot(int32 Kind, FShotLook& Look)
	{
		if (Kind != GargoyleShot::Fireball)
		{
			return;
		}
		Look = FShotLook{};
		Look.Animations = &Animations;
		Look.Poses[3] = 0x32;
		Look.Poses[4] = Look.Poses[6] = Look.Poses[7] = 0x33;
	}

	void FGargoyle::EntranceEnded()
	{
		// Readied, it stands as a statue.
		if (Entrance.Mode == 0)
		{
			Request(GargoyleAction::Statue);
			return;
		}
		FRefinedEnemy::EntranceEnded();
	}

	bool FGargoyle::MayChooseAfter(uint16 Number) const
	{
		return FRefinedEnemy::MayChooseAfter(Number) || Number == GargoyleAction::RollTurn;
	}

	void FGargoyle::ActionChanging(uint16 /*Next*/)
	{
		// Leaving its rolling turns, it is back at its own lift at once.
		if ((Action() & ~1u) == GargoyleAction::RollTurn)
		{
			Lift = HomeLift;
		}
	}

	bool FGargoyle::IdleStep(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// Its idle pose, until past half its frames with the pose run through, or as the pose comes round: then its
			// other idle pose.
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(MapAnimation(10000));
			}
			if ((static_cast<float>(IdleFrames) * 0.5f < static_cast<float>(Sequence.Ages()[Level]) && AnimationEnded())
				|| BodySprite.MainTrackTurnedBack())
			{
				Sequence.SetStep(Level, 1);
			}
			return true;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(MapAnimation(10000) + 1);
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(Level, 0);
			}
			return false;
		default:
			return false;
		}
	}

	int32 FGargoyle::Choose(const FTargetMeasure& Of) const
	{
		const auto Bounds = Ranges();
		const float Short = Bounds[1], Middle = Bounds[2];
		const float Far = Parameters.Float(Parameter::FarHeight), Limit = Parameters.Float(Parameter::LimitHeight);
		// Its target below and ahead, and itself far above its height: back down to it.
		if (0.0f < Of.Below && !Of.bBehind && Height + 300.0f < HeightAboveFloor())
		{
			return EnemyAction::FloatToHeight;
		}
		if (Of.bBehind)
		{
			return Of.Gap <= Short ? ObjectAction::Turn : ObjectAction::Walk;
		}
		if (Short < Of.Gap)
		{
			// Between its short and middle ranges: its fireballs, its tackle and its turns by the height between them
			// (none from its limit height up); beyond, a walk.
			if (Middle < Of.Gap)
			{
				return ObjectAction::Walk;
			}
			if (Far <= Of.Height)
			{
				if (Limit <= Of.Height)
				{
					return ObjectAction::Walk;
				}
				constexpr int32 Choices[] = {GargoyleAction::Fireball, GargoyleAction::Tackle, GargoyleAction::RollTurn,
					GargoyleAction::DoubleRollTurn, ObjectAction::Walk};
				constexpr int32 Weights[] = {0x7FFF, 0x4CCC, 0x4CCC, 0x4CCC, 0x3333};
				return Combat::WeightedPick(Random, Choices, Weights, 0x19996);
			}
			constexpr int32 Choices[] = {GargoyleAction::Fireball, GargoyleAction::Tackle, GargoyleAction::RollTurn,
				GargoyleAction::DoubleRollTurn, ObjectAction::Walk};
			constexpr int32 Weights[] = {0x4CCC, 0x4CCC, 0x4CCC, 0x4CCC, 0x1999};
			return Combat::WeightedPick(Random, Choices, Weights, 0x14CC9);
		}
		// Within its short range: by the height between them.
		if (Far <= Of.Height)
		{
			if (Limit <= Of.Height)
			{
				constexpr int32 Choices[] = {ObjectAction::Walk, GargoyleAction::RollTurn, GargoyleAction::DoubleRollTurn};
				constexpr int32 Weights[] = {0x7FFF, 0x4CCC, 0x3333};
				return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
			}
			constexpr int32 Choices[] = {GargoyleAction::RollTurn, GargoyleAction::DoubleRollTurn, ObjectAction::Walk};
			constexpr int32 Weights[] = {0x6666, 0x4CCC, 0x4CCC};
			return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
		}
		constexpr int32 Choices[] = {GargoyleAction::Fireball, GargoyleAction::Tackle, GargoyleAction::RollTurn,
			GargoyleAction::DoubleRollTurn};
		constexpr int32 Weights[] = {0x7FFF, 0x4CCC, 0x3333, 0x1999};
		return Combat::WeightedPick(Random, Choices, Weights, 0x11997);
	}

	bool FGargoyle::ChooseAttacking()
	{
		if (Target == nullptr || !Target->CanBeTargeted())
		{
			return false;
		}
		const FTargetMeasure Measure = MeasureTarget(*Target);
		const int32 Chosen = Choose(Measure);
		const auto Bounds = Ranges();
		const float Short = Bounds[1], Middle = Bounds[2];
		switch (Chosen)
		{
		case -1:
			return false;
		case ObjectAction::Walk:
			return OrderWalk(Combat::RandomBetween(Random, Short, Middle), *Target, false);
		case GargoyleAction::RollTurn:
		case GargoyleAction::DoubleRollTurn:
			// Its turns go round to its target's place; its fireballs at its centre; its tackle past it.
			Point = Measure.Place;
			break;
		case GargoyleAction::Fireball:
			Point = Measure.Centre;
			break;
		case GargoyleAction::Tackle:
			Point = {Measure.Centre[0] + Middle * Measure.Side, Measure.Centre[1]};
			break;
		default:
			break;
		}
		Request(static_cast<uint16>(Chosen));
		return true;
	}

	void FGargoyle::ClassAction(uint16 Number)
	{
		constexpr uint32 Level = 1;
		bool bDone = false;
		switch (Number)
		{
		case GargoyleAction::Fireball:
			FireballAction();
			return;
		case GargoyleAction::Tackle:
			bDone = TackleStep(Level);
			break;
		case GargoyleAction::RollTurn:
			bDone = RollTurns(Level, 1);
			break;
		case GargoyleAction::DoubleRollTurn:
			bDone = RollTurns(Level, 2);
			break;
		case GargoyleAction::Statue:
			StatueAction();
			return;
		default:
			return;
		}
		if (bDone)
		{
			EndAction(0);
		}
	}

	void FGargoyle::FireballAction()
	{
		constexpr uint32 Level = 1;
		// Its breath's poses by the side of the view it keeps to.
		const bool bBehind = HomeLift <= 0.0f;
		if (AttackSequence(1.0f, 0.0f, 0.5f, Level, -1, bBehind ? 0x30 : 0x28, bBehind ? 0x31 : 0x29, -1, -1, false))
		{
			EndAction(0);
		}
		if (!ShotPointPosed())
		{
			return;
		}
		const std::optional<std::array<float, 2>> Mouth = BoxCorner(3, 0);
		if (!Mouth)
		{
			return;
		}
		LaunchShot(GargoyleShot::Fireball, *Mouth, {FacingX, 0.0f});
		LaunchShot(GargoyleShot::Fireball, *Mouth, {FacingX, 1.0f});
		LaunchShot(GargoyleShot::Fireball, *Mouth, {FacingX, -1.0f});
		VelocityX = -(Parameters.Float(Parameter::FireballKickback) * FacingX);
	}

	bool FGargoyle::TackleStep(uint32 Level)
	{
		ObjectFlags[0] |= Object::NoPush;
		const auto Slow = [this](float Slowing)
		{
			VelocityX = Ease(VelocityX, Slowing);
			Body.Ground.VerticalVelocity = Ease(Body.Ground.VerticalVelocity, Slowing);
			return std::sqrt(VelocityX * VelocityX + Body.Ground.VerticalVelocity * Body.Ground.VerticalVelocity);
		};
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (PlayToEnd(Level + 1, 0x20))
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
		{
			// Its backswing: away from its target's height, slowing to a turn, then gaining toward it.
			const float Most = Parameters.Float(Parameter::TackleKickbackMost);
			const float Gain = Parameters.Float(Parameter::TackleKickbackGain);
			if (Sequence.OnEntry(Level, true))
			{
				MovePoint = {Body.Motion.Position[0], Point[1]};
				ChangeAnimation(0x21);
				const float Kickback = Parameters.Float(Parameter::TackleKickback);
				const float Down = std::fabs(Body.Motion.Position[1] - Point[1]);
				VelocityX = -(Kickback * FacingX);
				const float Frames = static_cast<float>(static_cast<int32>((Kickback + Kickback) / Gain));
				Body.Ground.VerticalVelocity = WayDown(Body.Motion.Position[1], Point[1]) * (Down / Frames);
			}
			VelocityX = VelocityX + Gain * FacingX;
			if ((FacingX < 0.0f && VelocityX < -Most) || (0.0f < FacingX && Most < VelocityX))
			{
				Sequence.SetStep(Level, 2);
			}
			return false;
		}
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				// Straight across at its own height, its trail at its body and a burst at its centre.
				Point[1] = Body.Motion.Position[1];
				VelocityX = Parameters.Float(Parameter::TackleSpeed) * FacingX;
				Body.Ground.VerticalVelocity = 0.0f;
				Trail.reset();
				if (FStageEffect* Streak = RaiseOwnEffect(TackleTrail))
				{
					Trail = Streak->weak_from_this();
					Streak->AttachAtCorner(*this, 5, 0, true, Action());
				}
				if (FStageEffect* Burst = RaiseCommonEffect(TackleBurst))
				{
					Burst->Place = DamageCentre();
					Burst->Direction[0] = FacingX;
				}
			}
			AttackId = TackleAttack;
			if (WithinReach(Point, true) || (Body.Motion.ContactFlags & (Contact::WallLeft | Contact::WallRight)) != 0)
			{
				Sequence.SetStep(Level, 3);
			}
			return false;
		case 3:
			if (Sequence.OnEntry(Level, true))
			{
				if (const std::shared_ptr<FStageEffect> Streak = Trail.lock())
				{
					Streak->PlayFrames = 1;
				}
			}
			if (Slow(Parameters.Float(Parameter::TackleSlowing)) < 1.0f && BodySprite.MainTrackTurnedBack())
			{
				Sequence.SetStep(Level, 4);
			}
			return false;
		case 4:
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(0x24);
			}
			if (Slow(Parameters.Float(Parameter::TackleSlowing)) < 0.1f)
			{
				SetVelocity({0.0f, 0.0f});
				return true;
			}
			return false;
		default:
			return false;
		}
	}

	bool FGargoyle::RollTurns(uint32 Level, int32 Count)
	{
		// Each turn by turns toward the view or away from it, starting toward it from behind its own lift.
		const uint16 Step = Sequence.Steps()[Level];
		const bool bTowardView = ((Step & 1u) != 0) != (0.0f < HomeLift);
		if (!RollTurnStep(Level + 1, bTowardView))
		{
			return false;
		}
		const uint32 Walls = Contact::WallLeft | Contact::WallRight;
		if (Count <= static_cast<int32>(Step) + 1 || (Body.Motion.ContactFlags & Walls) != 0)
		{
			return true;
		}
		Sequence.SetStep(Level, static_cast<uint16>(Step + 1));
		return false;
	}

	bool FGargoyle::RollTurnStep(uint32 Level, bool bTowardView)
	{
		if ((Body.Motion.ContactFlags & (Contact::WallLeft | Contact::WallRight)) != 0)
		{
			return true;
		}
		ObjectFlags[0] |= Object::NoPush;
		// The lift it rolls out to: four steps of it toward the view or away (its own, when that is further).
		const float Interval = Parameters.Float(Parameter::LiftInterval);
		float Bound = HomeLift;
		if (!bTowardView)
		{
			if (!(HomeLift < Interval * -4.0f))
			{
				Bound = Interval * -4.0f;
			}
		}
		else if (!(Interval * 4.0f < HomeLift))
		{
			Bound = Interval * 4.0f;
		}
		bool bRolling = true;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// Setting off, past its target's place by its short range.
			if (Sequence.OnEntry(Level, true))
			{
				const int32 Turning = bTowardView ? 9 : 0xF;
				if (static_cast<uint32>(BodySprite.Animation - Turning) < 2u)
				{
					ChangeAnimation(0xC);
				}
				VelocityX = FacingX * 0.1f;
			}
			if (DistanceAcrossTo(Point[0]) <= Ranges()[1])
			{
				Sequence.SetStep(Level, 1);
			}
			break;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(bTowardView ? 0xF : 9);
			}
			if (DistanceAcrossTo(Point[0]) <= Ranges()[0])
			{
				Sequence.SetStep(Level, 2);
			}
			break;
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(bTowardView ? 0x12 : 6);
			}
			if (!LiesAhead(Point[0]))
			{
				Sequence.SetStep(Level, 3);
			}
			break;
		case 3:
			// Past it, it turns about and rolls on out.
			if (Sequence.OnEntry(Level, true))
			{
				FacingX = -FacingX;
			}
			if (Ranges()[0] <= DistanceAcrossTo(Point[0]))
			{
				Sequence.SetStep(Level, 4);
			}
			break;
		case 4:
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(bTowardView ? 0xF : 9);
			}
			Sequence.SetStep(Level, 5);
			bRolling = false;
			break;
		case 5:
			if (Sequence.OnEntry(Level, true))
			{
				if (bTowardView ? HomeLift <= 0.0f : 0.0f < HomeLift)
				{
					ChangeAnimation(0xC);
				}
			}
			if (std::fabs(VelocityX) < 0.01f)
			{
				SetVelocity({0.0f, 0.0f});
				Lift = HomeLift;
				return true;
			}
			bRolling = false;
			break;
		default:
			bRolling = false;
			break;
		}
		// Rolling, it gains speed and moves out toward its bound; slowing, it comes back to its own lift.
		const float LiftStep = Parameters.Float(Parameter::RollLiftSpeed);
		if (bRolling)
		{
			const float Gain = Parameters.Float(Parameter::RollGain), Top = Parameters.Float(Parameter::RollSpeed);
			VelocityX = VelocityX < 0.0f ? -std::min(Top, Gain - VelocityX) : std::min(Top, VelocityX + Gain);
			Lift = bTowardView ? std::min(Bound, Lift + LiftStep) : std::max(Bound, Lift - LiftStep);
		}
		else
		{
			VelocityX = Ease(VelocityX, Parameters.Float(Parameter::RollSlowing));
			Lift = bTowardView ? std::max(HomeLift, Lift - LiftStep) : std::min(HomeLift, Lift + LiftStep);
		}
		return false;
	}

	void FGargoyle::StatueAction()
	{
		constexpr uint32 Level = 1;
		const bool bBehind = HomeLift <= 0.0f;
		switch (Sequence.Steps()[Level])
		{
		case 0:
		{
			// Still as stone until the player comes within its reach.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(bBehind ? 2 : 1);
			}
			const FRefinedObject* Player = Objects != nullptr ? Objects->Player() : nullptr;
			if (Player != nullptr && DistanceTo(*Player) < WakeDistance)
			{
				Sequence.SetStep(Level, 1);
			}
			return;
		}
		case 1:
		{
			// Waking, it stands where its pose's anchor is posed (its lift taken off) and goes on.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(bBehind ? 4 : 3);
			}
			if (const std::optional<std::array<float, 2>> Anchor = BoxCorner(5, 0))
			{
				Body.Motion.Position = {(*Anchor)[0], (*Anchor)[1] - HomeLift};
				EndAction(0);
			}
			return;
		}
		default:
			return;
		}
	}
}
