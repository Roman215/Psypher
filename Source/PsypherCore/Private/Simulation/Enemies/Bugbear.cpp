#include "Simulation/Enemies/Bugbear.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Combat/HitRecord.h"
#include "Simulation/Effects/StageEffects.h"
#include "Simulation/Enemies/Elemental.h"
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
			constexpr std::size_t IdleFrames = 0xFF2, DiveFrames = 0xFF3;
			constexpr std::size_t ElementalWindUp = 0xFF4, ElementalFrames = 0xFF5, ElementalInterval = 0xFF6;
			constexpr std::size_t CircleScale = 0xFF7, DrainHeal = 0xFF8, DrainPull = 0xFF9;
			constexpr std::size_t StretchWindUp = 0xFFC, StretchMoveStart = 0xFFD, StretchMoveSlowest = 0xFFE,
				StretchMoveSpeed = 0x1000, StretchMoveGain = 0x1001, StretchMoveSlowing = 0x1002;
			constexpr std::size_t ScratchWindUp = 0x1005, ScratchMoveStart = 0x1006, ScratchMoveFirstSpeed = 0x1007,
				ScratchMoveLeast = 0x1008, ScratchMoveMost = 0x1009, ScratchMoveSpeed = 0x100A;
			constexpr std::size_t ArmChant = 0x100B, ArmSign = 0x100C;
			constexpr std::size_t RangeNearest = 0x100D, RangeShort = 0x100E, RangeMiddle = 0x100F, RangeLong = 0x1010;
		}

		/** Its poses by the request each answers. */
		struct FPose
		{
			int32 Request, Animation;
		};
		constexpr FPose Poses[] = {
			{10000, 0}, {10001, 0x1F}, {10002, 0xB}, {10003, 0xA}, {10004, 0xC}, {10005, 0xD}, {10030, 0x24},
			{10050, 0x26}, {10058, 0x20}, {10059, 0x21}, {10060, 0x22}, {10061, 0x26}, {10062, 4}, {10063, 7},
		};

		/** Its one zone (a box about its body, turned with it): its circle's pull. */
		constexpr std::array<float, 4> PullZone{-800.0f, -800.0f, 800.0f, 0.0f};

		/** Its attacks: its stretch, its stretch move's run, its two scratches, its scratch move's two sides. The attack of
		 * its drops of life, which heal it. */
		constexpr int32 StretchAttack = 0x83, StretchRunAttack = 0x84, ScratchAttack = 0x85, OtherScratchAttack = 0x86,
			ScratchMoveAttack = 0x87, OtherScratchMoveAttack = 0x88;
		constexpr int32 DrainAttack = 0x8B;
		/** The elementals it calls up: their third variant. */
		constexpr int32 ElementalVariant = 2;
		/** The effect it keeps at its kind-5 box (its own body's). */
		constexpr int32 BreathEffect = 3;
	}

	FBugbear::FBugbear(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FRefinedEnemy(BodyAnimations, InParameters, InRandom)
	{
		ObjectType = Type;
		Variant = InVariant;
		// The factory's set-up: its height within a spread of none.
		Height = 100.0f + Combat::RandomBetween(Random, -0.0f, 0.0f);
	}

	void FBugbear::Forget(const FRefinedObject& Gone)
	{
		FRefinedEnemy::Forget(Gone);
		if (static_cast<const FRefinedObject*>(Circle) == &Gone)
		{
			Circle = nullptr;
		}
		if (static_cast<const FRefinedObject*>(Arm) == &Gone)
		{
			Arm = nullptr;
		}
	}

	int32 FBugbear::MapAnimation(int32 Request)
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

	std::array<float, 4> FBugbear::Ranges() const
	{
		return {Parameters.Float(Parameter::RangeNearest), Parameters.Float(Parameter::RangeShort),
			Parameters.Float(Parameter::RangeMiddle), Parameters.Float(Parameter::RangeLong)};
	}

	const std::array<float, 4>* FBugbear::Zone(int32 Index) const
	{
		return Index == 0 ? &PullZone : nullptr;
	}

	int32 FBugbear::IdleChoiceFrames(uint16) const
	{
		return static_cast<int32>(Parameters.Float(Parameter::IdleFrames));
	}

	bool FBugbear::MayChooseAfter(uint16 Number) const
	{
		// Also straight after its dive and its rising.
		return FRefinedEnemy::MayChooseAfter(Number) || (Number & 0xFFFEu) == BugbearAction::Dive;
	}

	void FBugbear::ClassBeforeStep()
	{
		// Without its breath, one raised at its kind-5 box, facing its way.
		if (Breath != nullptr)
		{
			return;
		}
		const std::optional<std::array<float, 2>> Mouth = BoxCorner(5, 0);
		if (!Mouth)
		{
			return;
		}
		if (FStageEffect* Raised = RaiseOwnEffect(BreathEffect))
		{
			Breath.Hold(*Raised);
			Raised->Place = *Mouth;
			Raised->Direction = {FacingX, 0.0f};
		}
	}

	void FBugbear::ActionChanging(uint16)
	{
		// Whatever it moves on to, its circle goes.
		if (Circle != nullptr)
		{
			Circle->Vanish();
		}
	}

	float FBugbear::ClassDamage(float Value, const FHitRecord& Hit)
	{
		if (Hit.Attack != DrainAttack)
		{
			return Value;
		}
		// Its drops of life heal it a share of its most hit points, give or take a tenth (at least 1).
		const float Heal = Parameters.Float(Parameter::DrainHeal) * static_cast<float>(MostHitPoints());
		const float Healed = Combat::RandomBetween(Random, Heal * -0.1f, Heal * 0.1f) + Heal;
		return Healed < 1.0f ? -1.0f : -Healed;
	}

	int32 FBugbear::Choose(const FTargetMeasure& Of)
	{
		using namespace BugbearAction;
		constexpr int32 Walk = ObjectAction::Walk, Turn = ObjectAction::Turn;
		const auto Bounds = Ranges();
		const float Nearest = Bounds[0], Short = Bounds[1], Middle = Bounds[2], Long = Bounds[3];
		const float Gap = Of.Gap;
		if (Of.bBehind)
		{
			// Its target behind it: beyond its short range a turn (a draw spent all the same), else a turn or a blow.
			if (Short <= Gap)
			{
				Random.Next();
				return Turn;
			}
			constexpr int32 Choices[] = {Turn, Stretch, LandArm, Dive, Drain};
			constexpr int32 Weights[] = {0x9999, 0x1999, 0x1999, 0xCCC, 0xCCC};
			return Combat::WeightedPick(Random, Choices, Weights, 0xE663);
		}
		if (Nearest <= Gap && Short <= Gap && Middle <= Gap)
		{
			if (Long <= Gap)
			{
				constexpr int32 Choices[] = {Walk, Dive};
				constexpr int32 Weights[] = {0x9999, 0x6666};
				return Combat::WeightedPick(Random, Choices, Weights, 0xFFFF);
			}
			constexpr int32 Choices[] = {Walk, LandArm, StretchMove, Dive, Elementals};
			constexpr int32 Weights[] = {0x3333, 0x3333, 0x3333, 0x3333, 0x3333};
			return Combat::WeightedPick(Random, Choices, Weights, 0xFFFF);
		}
		if (Nearest <= Gap && Short <= Gap)
		{
			constexpr int32 Choices[] = {ScratchMove, StretchMove, LandArm, Elementals, Drain};
			constexpr int32 Weights[] = {0x3333, 0x4CCC, 0x3333, 0x3333, 0x1999};
			return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
		}
		if (Nearest <= Gap)
		{
			constexpr int32 Choices[] = {Scratch, OtherScratch, ScratchMove, Drain};
			constexpr int32 Weights[] = {0x4CCC, 0x4CCC, 0x3333, 0x1999};
			return Combat::WeightedPick(Random, Choices, Weights, 0xE664);
		}
		constexpr int32 Choices[] = {Stretch, Scratch, OtherScratch, Drain};
		constexpr int32 Weights[] = {0x4CCC, 0x4CCC, 0x4CCC, 0x1999};
		return Combat::WeightedPick(Random, Choices, Weights, 0xFFFD);
	}

	bool FBugbear::ChooseAttacking()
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
			// Out to its middle range from within its short one; right up from within its middle; else to its short.
			return OrderWalk(Measure.Gap <= Short ? Middle : (Measure.Gap < Middle ? 0.0f : Short), *Target, false);
		case BugbearAction::StretchMove:
			Point = Measure.Place;
			break;
		default:
			break;
		}
		Request(static_cast<uint16>(Chosen));
		return true;
	}

	void FBugbear::ClassAction(uint16 Number)
	{
		using namespace BugbearAction;
		constexpr uint32 Level = 1;
		bool bDone = false;
		switch (Number)
		{
		case Dive:
			if (Burrow(Level, 0x38, static_cast<int32>(Parameters.Float(Parameter::DiveFrames))))
			{
				Request(Rise);
			}
			return;
		case Rise:
			RiseAction();
			return;
		case Elementals:
			if (AttackSequence(1.0f, 0.0f, 0.5f, Level, 0x1C, 0x1D, 0x1E,
					static_cast<int32>(Parameters.Float(Parameter::ElementalWindUp)),
					static_cast<int32>(Parameters.Float(Parameter::ElementalFrames)), false))
			{
				EndAction(0);
			}
			// Every few frames of the action, an elemental at its kind-3 box.
			if (Sequence.Ages()[0] % static_cast<uint32>(static_cast<int32>(Parameters.Float(Parameter::ElementalInterval)))
				== 0)
			{
				if (const std::optional<std::array<float, 2>> Hand = BoxCorner(3, 0))
				{
					// Its way across its own, up or down a little by a draw.
					const float Tilt = Combat::RandomBetween(Random, -0.8f, 0.8f);
					if (Objects != nullptr)
					{
						if (FRefinedEnemy* Made = Objects->Summon(FElemental::Type, ElementalVariant, *this, *Hand, FacingX))
						{
							static_cast<FElemental*>(Made)->SetFacingHeight(Tilt);
						}
					}
				}
			}
			return;
		case Drain:
			DrainAction();
			return;
		case Stretch:
			AttackId = StretchAttack;
			bDone = AttackSequence(1.0f, 0.0f, 0.5f, Level, 0xF, 0x10, 0x11,
				static_cast<int32>(Parameters.Float(Parameter::StretchWindUp)), -1, false);
			break;
		case StretchMove:
		{
			// At its target while it can see it; else, and after the most time, it stops once past its point.
			const auto Least = static_cast<uint32>(static_cast<int64>(Parameters.Float(Parameter::ScratchMoveLeast)));
			const auto Most = static_cast<uint32>(static_cast<int64>(Parameters.Float(Parameter::ScratchMoveMost)));
			bool bStop = false;
			if (Engaged != nullptr && Engaged->CanBeTargeted())
			{
				Point = Engaged->Body.Motion.Position;
			}
			else
			{
				bStop = Least < Sequence.Ages()[0];
			}
			bDone = StretchMoveSteps(Level, Point, Most < Sequence.Ages()[0] || bStop);
			break;
		}
		case Scratch:
			AttackId = ScratchAttack;
			bDone = AttackSequence(1.0f, 0.0f, 0.5f, Level, 0x31, 0x32, 0x33,
				static_cast<int32>(Parameters.Float(Parameter::ScratchWindUp)), -1, false);
			break;
		case OtherScratch:
			AttackId = OtherScratchAttack;
			bDone = AttackSequence(1.0f, 0.0f, 0.5f, Level, 0x35, 0x36, 0x37,
				static_cast<int32>(Parameters.Float(Parameter::ScratchWindUp)), -1, false);
			break;
		case ScratchMove:
		{
			// After its least time it stops once its target is behind it or gone; after its most, at once.
			const auto Least = static_cast<uint32>(static_cast<int64>(Parameters.Float(Parameter::ScratchMoveLeast)));
			const auto Most = static_cast<uint32>(static_cast<int64>(Parameters.Float(Parameter::ScratchMoveMost)));
			bool bStop = false;
			if (Least < Sequence.Ages()[0])
			{
				bStop = Engaged == nullptr || !Engaged->CanBeTargeted() || NotFacing(Engaged);
			}
			bDone = ScratchMoveSteps(Level, Most < Sequence.Ages()[0] || bStop);
			break;
		}
		case LandArm:
			// Its chant, then its arm out of the ground for as long as the arm lasts.
			bDone = CastSequence(0, 0x3B, -1, static_cast<int32>(Parameters.Float(Parameter::ArmChant)), 0x3C, -1, 0x3D);
			break;
		default:
			return;
		}
		if (bDone)
		{
			EndAction(0);
		}
	}

	void FBugbear::RiseAction()
	{
		constexpr uint32 Level = 1;
		if (Sequence.OnEntry(0, true))
		{
			// Beside a live target, its width and a draw up to its long range to one side or the other; without one,
			// where it went down.
			std::array<float, 2> There = Body.Motion.Position;
			if (Engaged != nullptr && Engaged->CanBeTargeted())
			{
				const float Distance = Combat::RandomBetween(Random, 0.0f, Parameters.Float(Parameter::RangeLong));
				const float Width = ScaledWidth();
				const float Side = Random.Next() % 100u < 50u ? -1.0f : 1.0f;
				const auto& Theirs = Engaged->Body.Motion.Position;
				There = {NearerX(Body.Motion.Position[0], (Width + Distance) * Side + Theirs[0]), Theirs[1]};
			}
			Body.Motion.Position = There;
		}
		if (Emerge(Level, 0x39, -1, 0, true))
		{
			EndAction(0);
		}
	}

	void FBugbear::DrainAction()
	{
		constexpr uint32 Level = 1;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (PlayToEnd(Level + 1, 0x27))
			{
				Sequence.SetStep(Level, 1);
			}
			return;
		case 1:
		{
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(0x28);
				// A fresh circle where it stands (the last one sent away).
				if (Circle != nullptr)
				{
					Circle->Vanish();
				}
				Circle = LaunchShot(BugbearShot::DrainCircle, Body.Motion.Position, {FacingX, 0.0f});
			}
			// Its pull toward its kind-3 box over its zone, each frame.
			if (const std::optional<std::array<float, 2>> Mouth = BoxCorner(3, 0); Mouth && Objects != nullptr)
			{
				FForceZone Pull;
				Pull.Point = *Mouth;
				Pull.Power = Parameters.Float(Parameter::DrainPull);
				const std::optional<FStrikeBox> Area = PlacedZone(0);
				Pull.Area = Area ? *Area : FStrikeBox{100000.0f, 100000.0f, -100000.0f, -100000.0f, 0.0f};
				Pull.Owner = this;
				Objects->AddForceZone(Pull);
			}
			// The circle stays on it while it lasts.
			if (Circle != nullptr)
			{
				Circle->Body.Motion.Position = Body.Motion.Position;
				return;
			}
			Sequence.SetStep(Level, 2);
			return;
		}
		case 2:
			if (PlayToEnd(Level + 1, 0x29))
			{
				EndAction(0);
			}
			return;
		default:
			return;
		}
	}

	bool FBugbear::StretchMoveSteps(uint32 Level, std::array<float, 2> To, bool bStop)
	{
		const float Short = Parameters.Float(Parameter::RangeShort);
		const uint32 Age = Sequence.Ages()[Level];
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				VelocityX = FacingX * 0.1f;
				ChangeAnimation(0xF);
			}
			if (static_cast<uint32>(static_cast<int64>(Parameters.Float(Parameter::StretchMoveStart))) < Age)
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(0x13);
			}
			Drag = 0.0f;
			AttackId = StretchAttack;
			ObjectFlags[0] |= Object::NoPush;
			if (AnimationEnded())
			{
				Sequence.SetStep(Level, 2);
			}
			return false;
		case 2:
		{
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(0x15);
			}
			Drag = 0.0f;
			VelocityX = Gain(VelocityX, Parameters.Float(Parameter::StretchMoveGain),
				Parameters.Float(Parameter::StretchMoveSpeed));
			AttackId = StretchRunAttack;
			ObjectFlags[0] |= Object::NoPush;
			// Past its short range of its point: told to stop, it draws back in; else, the point behind it, it turns.
			const float Across = DistanceAcrossTo(To[0]);
			if (Short < Across && bStop)
			{
				Sequence.SetStep(Level, 4);
			}
			else if (Short < Across && !LiesAhead(To[0]))
			{
				Sequence.SetStep(Level, 3);
			}
			return false;
		}
		case 3:
			if (Sequence.OnEntry(Level, true))
			{
				FacingX = -FacingX;
			}
			VelocityX = Ease(VelocityX, Parameters.Float(Parameter::StretchMoveSlowing),
				Parameters.Float(Parameter::StretchMoveSlowest));
			ObjectFlags[0] |= Object::NoPush;
			if (Age < 41)
			{
				return false;
			}
			if (bStop)
			{
				Sequence.SetStep(Level, 4);
				return false;
			}
			// Turned, it runs back at half its speed.
			VelocityX = std::fabs(VelocityX) * 0.5f * FacingX;
			Sequence.SetStep(Level, 2);
			return false;
		case 4:
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(0x17);
			}
			ObjectFlags[0] |= Object::NoPush;
			if (AnimationEnded())
			{
				VelocityX = 0.0f;
				Body.Ground.VerticalVelocity = 0.0f;
				return true;
			}
			return false;
		default:
			return false;
		}
	}

	bool FBugbear::ScratchMoveSteps(uint32 Level, bool bStop)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(0x35);
				VelocityX = Parameters.Float(Parameter::ScratchMoveFirstSpeed) * FacingX;
			}
			Drag = 0.0f;
			if (BodySprite.MainTrackTurnedBack())
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			Drag = 0.0f;
			if (Sequence.Ages()[Level] <= static_cast<uint32>(static_cast<int64>(Parameters.Float(
					Parameter::ScratchMoveStart))))
			{
				return false;
			}
			VelocityX = Parameters.Float(Parameter::ScratchMoveSpeed) * FacingX;
			Sequence.SetStep(Level, 3);
			return false;
		case 2:
			// Its end, by the side it last scratched with.
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(BodySprite.Animation != 0x32 ? 0x37 : 0x33);
			}
			return AnimationEnded();
		default:
		{
			// Scratching on the run, one side then the other (each a step further), until told to stop.
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(BodySprite.Animation == 0x32 ? 0x36 : (BodySprite.Animation != 0x36 ? 0x36 : 0x32));
			}
			Drag = 0.0f;
			AttackId = BodySprite.Animation != 0x32 ? ScratchMoveAttack : OtherScratchMoveAttack;
			ObjectFlags[0] |= Object::NoPush;
			if (!AnimationEnded())
			{
				return false;
			}
			Sequence.SetStep(Level, bStop ? 2 : static_cast<uint16>(Sequence.Steps()[Level] + 1));
			return false;
		}
		}
	}

	bool FBugbear::CastSpell(uint32 Level, int32 Spell)
	{
		return Spell != 0 || LandArmSpell(Level);
	}

	bool FBugbear::LandArmSpell(uint32 Level)
	{
		if (Sequence.OnEntry(Level, true))
		{
			// Under its target's feet, or its short range ahead on the floor without one (the last arm sent away).
			if (Arm != nullptr)
			{
				Arm->Vanish();
			}
			std::array<float, 2> Under = Body.Motion.Position;
			if (Engaged != nullptr && Engaged->CanBeTargeted())
			{
				Under = {Engaged->Body.Motion.Position[0], Engaged->Body.Ground.Contact.Position[1]};
			}
			else
			{
				Under[0] = Parameters.Float(Parameter::RangeShort) * FacingX + Body.Motion.Position[0];
				Under[1] = FloorHeightAt({Under[0], Body.Motion.Position[1]});
			}
			Arm = LaunchShot(BugbearShot::LandArm, Under, {FacingX, 0.0f});
		}
		if (Arm == nullptr)
		{
			return true;
		}
		ObjectFlags[1] |= Object1::RefusesStagger | Object1::RefusesDown;
		return false;
	}

	void FBugbear::DressShot(int32 Kind, FShotLook& Look)
	{
		switch (Kind)
		{
		case BugbearShot::LandArm:
			// Its own arm: rising, reaching and sinking; out for its sign's frames.
			Look = FShotLook{};
			Look.Animations = &Animations;
			Look.Poses[0] = 0x3E;
			Look.Poses[3] = 0x40;
			Look.Poses[8] = 0x41;
			Look.AppearLoops = static_cast<int32>(Parameters.Float(Parameter::ArmSign));
			return;
		case BugbearShot::DrainCircle:
		{
			Look = FShotLook{};
			Look.Animations = Objects != nullptr ? Objects->EffectAnimations() : nullptr;
			Look.Poses[3] = 0xE7;
			const float Scale = Parameters.Float(Parameter::CircleScale);
			Look.Scale = std::array<float, 2>{Scale, Scale};
			return;
		}
		default:
			return;
		}
	}
}
