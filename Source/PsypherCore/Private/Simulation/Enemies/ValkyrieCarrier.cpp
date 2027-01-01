#include "Simulation/Enemies/ValkyrieCarrier.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Enemies/Brigand.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Shots/RefinedShot.h"

#include <bit>
#include <cmath>

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		namespace Parameter
		{
			constexpr std::size_t IdleFrames = 0x1429, MoveSpeed = 0x142A, MoveGain = 0x142B, MoveSlowing = 0x142C;
			constexpr std::size_t RangeNearest = 0x142D, RangeShort = 0x142E, RangeMiddle = 0x142F, RangeLong = 0x1430;
		}

		/** How far short of its hand-over point it heads, measured along the floor, and how far beside it it walks to
		 * wait. */
		constexpr float ApproachShort = 100.0f;
		constexpr float PotWaitBeside = 100.0f;
		/** Close enough across to hand over. */
		constexpr float HandOverReach = 4.0f;
		/** Its steering as it closes: its top speed, gain and slowing. */
		constexpr FMoveSpeeds ApproachSpeeds{3.0f, 0.4f, 0.2f};
		/** It gives up closing on the brigand after this many frames. */
		constexpr uint32 MostApproachFrames = 600;
		/** It hands over after holding out what it brings this many frames. */
		constexpr uint32 HandOverFrames = 0x3C;
		/** Its glide: its top speed, gain, slowing and the speed it stops at; how it sets off (ahead, up). */
		constexpr float GlideTop = 15.0f, GlideGain = 0.3f, GlideSlowing = 0.3f, GlideStop = 0.5f;
		constexpr float GlideSetOffAcross = 10.0f, GlideSetOffUp = -20.0f;
		/** The way its dropped pot falls. */
		constexpr std::array<float, 2> PotDrop{std::bit_cast<float>(0x4026BF48u), std::bit_cast<float>(0xC16C5825u)};
		/** Taking up arms with no valkyrie made, it fades out by this step a frame. */
		constexpr int32 FadeStep = -8;
		/** Its brigand's actions that stop a shield's hand-over: knocked down, flinching, dying. */
		constexpr uint16 BrigandFlinch = 11, BrigandDown = 12, BrigandDeath = 15;
		/** The pot's poses in its look: its flight and its landing. */
		constexpr int32 PotFlight = 0x34, PotLanded = 0x35;
		constexpr int32 PotBlinkFrames = 60;
	}

	FValkyrieCarrier::FValkyrieCarrier(const FSpriteAnimationSet& BodyAnimations,
		const FRefinedParameters& InParameters, Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FValkyrie(BodyAnimations, InParameters, InRandom, InVariant)
	{
	}

	void FValkyrieCarrier::Serve(FBrigand& By, int32 ShieldIndex)
	{
		Brigand = &By;
		Shield = ShieldIndex;
	}

	void FValkyrieCarrier::Forget(const FRefinedObject& Gone)
	{
		FValkyrie::Forget(Gone);
		if (Brigand == &Gone)
		{
			Brigand = nullptr;
		}
		if (Armed == &Gone)
		{
			Armed = nullptr;
		}
	}

	void FValkyrieCarrier::Request(uint16 Next)
	{
		// Its requests are the enemy's (not the valkyrie's, which turns an idle into taking up arms).
		FRefinedEnemy::Request(Next);
		// Felled before it handed over: its pot dropped, or the shield it brought falling from where it was.
		if (bDelivered || Action() != ObjectAction::Down || HitPoints != 0)
		{
			return;
		}
		if (BringsPot())
		{
			LaunchShot(ValkyrieCarrierShot::Pot, Body.Motion.Position, PotDrop);
			bDelivered = true;
		}
		else if (BringsShield() && Brigand != nullptr)
		{
			bDelivered = true;
			Brigand->DropShield(Body.Motion.Position);
		}
	}

	int32 FValkyrieCarrier::MapAnimation(int32 Request)
	{
		const int32 Now = BodySprite.Animation;
		const bool bStanding = HitPoints != 0;
		if (BringsPot())
		{
			switch (Request)
			{
			case 10000: return 1;
			case 10001: return 0x21;
			case 10002: return 5;
			case 10003: return 4;
			case 10004: return 6;
			case 10005: return 7;
			case 10016: return 8;
			case 10017: return 9;
			case 10018:
			case 10019: return 10;
			case 10020: return 0xB;
			case 10021: return bStanding ? 0x22 : 0x80;
			case 10022: return bStanding ? 0x23 : 0x81;
			case 10023: return bStanding ? 0x24 : 0x82;
			case 10028: return bStanding ? 0x25 : 0x83;
			case 10029: return 0x26;
			case 10050:
			case 10061: return 0x2E;
			case 10051: return 0x2F;
			case 10052: return 0x1B;
			case 10053: return 0x1C;
			case 10054: return 0x1D;
			case 10055: return 0x1E;
			case 10056: return 0x1F;
			case 10057: return 0x20;
			case 10058: return 0x2B;
			case 10059: return 0x2C;
			case 10060: return 0x2D;
			case 10062: return 3;
			// Its glide: setting off from its rise, going on, slowing and turning back.
			case 20012: return Now == 9 ? 0xC : (Now == 0xF || Now == 0x12 ? 0x10 : 0xD);
			case 20013: return Now == 0xD || Now == 0x11 ? 0xE : 0xF;
			case 20014:
			{
				constexpr int32 Turns[] = {0x12, 0x11, 0xD, 0x12};
				return 0xF <= Now && Now < 0x13 ? Turns[Now - 0xF] : 0x11;
			}
			case 20015: return 0x13;
			case 20016: return 0x14;
			default: return -1;
			}
		}
		switch (Request)
		{
		case 10000: return bDelivered ? 0x68 : 0x37;
		case 10001: return 0x57;
		case 10002: return 0x3B;
		case 10003: return 0x3A;
		case 10004: return 0x3C;
		case 10005: return 0x3D;
		case 10016: return 0x3E;
		case 10017: return 0x3F;
		case 10018:
		case 10019: return 0x40;
		case 10020: return 0x41;
		case 10021: return bStanding ? 0x58 : 0x80;
		case 10022: return bStanding ? 0x59 : 0x81;
		case 10023: return bStanding ? 0x5A : 0x82;
		case 10028: return bStanding ? 0x5B : 0x83;
		case 10029: return 0x5C;
		case 10050:
		case 10061: return 0x60;
		case 10051: return 0x61;
		case 10052: return 0x51;
		case 10053: return 0x52;
		case 10054: return 0x54;
		case 10055: return 0x53;
		case 10056: return 0x55;
		case 10057: return 0x56;
		case 10058: return 0x5D;
		case 10059: return 0x5E;
		case 10060: return 0x5F;
		case 10062: return 0x39;
		case 20012: return Now == 0x3F ? 0x42 : (Now == 0x45 || Now == 0x48 ? 0x46 : 0x43);
		case 20013: return (Now | 4) == 0x47 ? 0x44 : 0x45;
		case 20014:
		{
			constexpr int32 Turns[] = {0x48, 0x47, 0x43, 0x48};
			return 0x45 <= Now && Now < 0x49 ? Turns[Now - 0x45] : 0x47;
		}
		case 20015: return 0x49;
		case 20016: return 0x4A;
		default: return -1;
		}
	}

	std::array<float, 4> FValkyrieCarrier::Ranges() const
	{
		return {Parameters.Float(Parameter::RangeNearest), Parameters.Float(Parameter::RangeShort),
			Parameters.Float(Parameter::RangeMiddle), Parameters.Float(Parameter::RangeLong)};
	}

	int32 FValkyrieCarrier::IdleChoiceFrames(uint16 /*Ended*/) const
	{
		return Parameters.Int(Parameter::IdleFrames);
	}

	FMoveSpeeds FValkyrieCarrier::WalkSpeeds() const
	{
		return {Parameters.Float(Parameter::MoveSpeed), Parameters.Float(Parameter::MoveGain),
			Parameters.Float(Parameter::MoveSlowing)};
	}

	void FValkyrieCarrier::ClassBeforeStep()
	{
		ObjectFlags[0] |= Object::NoPush;
	}

	void FValkyrieCarrier::DressShot(int32 Kind, FShotLook& Look)
	{
		if (Kind != ValkyrieCarrierShot::Pot)
		{
			return;
		}
		// Its own pot, blinking a while once it lands.
		Look = FShotLook{};
		Look.Animations = &Animations;
		Look.Poses[3] = PotFlight;
		Look.Poses[7] = PotLanded;
		Look.BlinkFrames = PotBlinkFrames;
	}

	std::array<float, 2> FValkyrieCarrier::HandOverPoint() const
	{
		if (Brigand == nullptr)
		{
			return Body.Motion.Position;
		}
		const std::array<float, 2> Over = Brigand->HandOverPoint(Variant, Shield);
		return {NearerX(Body.Motion.Position[0], Over[0]), Over[1]};
	}

	std::array<float, 2> FValkyrieCarrier::Approach(std::array<float, 2> Over) const
	{
		// A step short of the point, back toward itself (the pot's behind the brigand), the step measured along the
		// floor between the two.
		const float Side = BringsPot() ? Brigand->Facing() : SideOf(Body.Motion.Position[0], Over[0]);
		const float Short = Side * -ApproachShort + Over[0];
		const float From = FloorHeightAt(Over), To = FloorHeightAt({Short, Over[1]});
		const float Across = Short - Over[0];
		const float Length = std::sqrt(Across * Across + (To - From) * (To - From));
		const float Step = 1.1920929e-07f <= Length ? Across * (ApproachShort / Length) : 0.0f;
		return {Over[0] + Step, Over[1]};
	}

	bool FValkyrieCarrier::ChooseAttacking()
	{
		using namespace ValkyrieCarrierAction;
		// Its brigand gone, out of reach or wanting nothing it brings: it takes up arms.
		if (Brigand == nullptr || !Brigand->CanBeTargeted() || !Brigand->Wants(Variant))
		{
			Request(ValkyrieCarrierAction::TakeUpArms);
			return true;
		}
		const auto Bounds = Ranges();
		const float Nearest = Bounds[0], Middle = Bounds[2];
		const std::array<float, 2> Over = HandOverPoint();
		const float Gap = DistanceAcrossTo(Over[0]);
		if (!LiesAhead(Over[0]))
		{
			Request(ObjectAction::Turn);
			return true;
		}
		const float Side = SideOf(Body.Motion.Position[0], Over[0]);
		if (Gap <= Nearest && Brigand->ReadyFor(Variant))
		{
			// At hand and the brigand ready: the hand-over, from its nearest range short of the point.
			Point = {Over[0] - Side * Nearest, Over[1]};
			Request(HandOver);
			return true;
		}
		int32 Chosen = ObjectAction::Walk;
		if (Middle <= Gap)
		{
			constexpr int32 Choices[] = {ValkyrieCarrierAction::Glide, ObjectAction::Walk};
			constexpr int32 Weights[] = {0x4CCC, 0xB332};
			Chosen = Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
		}
		if (Chosen == ValkyrieCarrierAction::Glide)
		{
			// Gliding in to its middle range short of the point.
			Point = {Over[0] - Side * Middle, Over[1]};
			Request(ValkyrieCarrierAction::Glide);
			return true;
		}
		// Walking up beside the point to wait (the pot's behind the brigand; the shields' either side by their
		// places), else to the point itself.
		Point = Over;
		Point[0] += BringsPot() ? Brigand->Facing() * -PotWaitBeside
			: static_cast<float>((Shield & 1) * 2 - 1) * Nearest;
		if (!OrderMoveTo(Point, false))
		{
			return OrderMoveTo(Over, false);
		}
		Request(ObjectAction::Walk);
		return true;
	}

	void FValkyrieCarrier::ClassAction(uint16 Number)
	{
		using namespace ValkyrieCarrierAction;
		constexpr uint32 Level = 1;
		switch (Number)
		{
		case HandOver:
			ObjectFlags[0] |= Object::NoPush;
			if (BringsPot() ? CarryPot(Level) : CarryShield(Level))
			{
				Request(ValkyrieCarrierAction::TakeUpArms);
			}
			return;
		case ValkyrieCarrierAction::TakeUpArms:
			TakeUpArmsAction();
			return;
		case ValkyrieCarrierAction::Glide:
			GlideAction();
			return;
		default:
			return;
		}
	}

	bool FValkyrieCarrier::CarryPot(uint32 Level)
	{
		// Beside its brigand it holds it still, crouched and not to be seized, and is drawn by its rank and before it.
		if (Brigand != nullptr)
		{
			Brigand->HoldStillForHandOver();
			DrawRank = Brigand->CurrentDrawRank();
			SortOffset = -1;
		}
		const auto Close = [this]
		{
			const std::array<float, 2> Over = HandOverPoint();
			const std::array<float, 2> Goal = Approach(Over);
			SteerToward(Goal, ApproachSpeeds, false, false);
			return std::array<float, 2>{Over[0], Goal[0]};
		};
		switch (Sequence.Steps()[Level])
		{
		case 0:
		{
			// Closing on it, turned toward the point first.
			if (Brigand == nullptr || MostApproachFrames <= Sequence.Ages()[1])
			{
				EndAction(0);
				return false;
			}
			const auto [OverX, GoalX] = Close();
			if (Sequence.OnEntry(Level, true))
			{
				if (FacingX == SideOf(Body.Motion.Position[0], OverX))
				{
					Sequence.NextStep(Level);
					return false;
				}
				FacingX = -FacingX;
				SetAnimation(0x14);
			}
			if (AnimationEnded())
			{
				Sequence.NextStep(Level);
			}
			return false;
		}
		case 1:
		{
			if (Brigand == nullptr || MostApproachFrames <= Sequence.Ages()[1])
			{
				EndAction(0);
				return false;
			}
			const auto [OverX, GoalX] = Close();
			if (FacingX != SideOf(Body.Motion.Position[0], OverX))
			{
				Sequence.SetStep(Level, 0);
				return false;
			}
			ChangeAnimation(MapAnimation(10000));
			if (DistanceAcrossTo(GoalX) <= HandOverReach && Brigand->Action() == BrigandAction::AwaitPot)
			{
				Sequence.NextStep(Level);
			}
			return false;
		}
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x27);
			}
			if (AnimationEnded())
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 3:
			// Held out a while; handed over while the brigand waits for it, else it dashes off.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x28);
			}
			ObjectFlags[1] |= Object1::RefusesStagger | Object1::RefusesDown;
			if (Brigand == nullptr || Brigand->Action() != BrigandAction::AwaitPot)
			{
				Request(ObjectAction::Dash);
				return false;
			}
			if (Sequence.Ages()[Level] < HandOverFrames)
			{
				return false;
			}
			Brigand->TakePot();
			Sequence.NextStep(Level);
			return false;
		case 4:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x29);
			}
			return AnimationEnded();
		default:
			return false;
		}
	}

	bool FValkyrieCarrier::CarryShield(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (PlayToEnd(Level + 1, 100))
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
		{
			// Its brigand struck, knocked down or dying, it dashes off; else the shield goes back in its place.
			if (Brigand != nullptr)
			{
				const uint16 Now = Brigand->Action();
				if (Now == BrigandDeath || Now == BrigandFlinch || Now == BrigandDown)
				{
					Request(ObjectAction::Dash);
					return false;
				}
			}
			if (Sequence.OnEntry(Level, true) && Brigand != nullptr)
			{
				Brigand->TakeShield(Shield);
			}
			if (PlayToEnd(Level + 1, 0x65))
			{
				bDelivered = true;
				Sequence.NextStep(Level);
			}
			return false;
		}
		case 2:
			return PlayToEnd(Level + 1, 0x66);
		default:
			return false;
		}
	}

	void FValkyrieCarrier::TakeUpArmsAction()
	{
		if (Sequence.OnEntry(0, true))
		{
			ChangeAnimation(MapAnimation(10000));
		}
		// Out of sight and unpushed meanwhile.
		ObjectFlags[0] |= Object::Sixteen | Object::OutOfSight | Object::NoPush;
		switch (Sequence.Steps()[1])
		{
		case 0:
		{
			// A valkyrie in its place (the pot's carrier the leader), on the stage at once, playing its readying pose
			// first; with none made, it fades out.
			FRefinedEnemy* Made = Objects != nullptr
				? Objects->MakeActor(FValkyrie::Type, BringsShield() ? 0 : FValkyrie::Leader, *this,
					Body.Motion.Position, FacingX)
				: nullptr;
			if (Made != nullptr)
			{
				Armed = Made;
				Made->bToldBefore = true;
				Made->SetEntranceMode(0);
				static_cast<FValkyrie*>(Made)->TakeUpArms();
				Sequence.SetStep(1, 1);
				return;
			}
			if (FadeSprite(FadeStep))
			{
				EndTask();
			}
			return;
		}
		case 1:
			// Once it has appeared, at the carrier's share of its hit points; the carrier goes.
			if (Armed != nullptr && Armed->Appeared())
			{
				Armed->KeepHitPointShare(HitPointShare());
				EndTask();
			}
			return;
		default:
			return;
		}
	}

	void FValkyrieCarrier::GlideAction()
	{
		constexpr uint32 Level = 1;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Glide(Point[0], GlideTop, GlideGain, GlideSlowing, GlideStop, Level + 1,
					{FacingX * GlideSetOffAcross, GlideSetOffUp}))
			{
				Sequence.NextStep(Level);
			}
			return;
		case 1:
			if (FallToLanding(Level + 1, MapAnimation(20015), MapAnimation(20016)))
			{
				EndAction(0);
			}
			return;
		default:
			return;
		}
	}
}
