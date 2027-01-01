#include "Simulation/Enemies/Cauldron.h"

#include "Simulation/Combat/BossGauge.h"
#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Enemies/CauldronParameters.h"
#include "Simulation/Math/TableSine.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Shots/RefinedShot.h"
#include "Text/GameTables.h"

#include <cmath>

namespace Psypher
{
	using namespace ObjectFlags;
	using namespace CauldronPartAction;
	namespace Parameter = CauldronParameter;

	namespace
	{
		constexpr float FramesPerSecond = 60.0f;
		/** The boxes its beams leave it at, and its light gathers at. */
		constexpr uint32 MuzzleBox = 3, ChargeBox = 5;

		int32 FramesOf(float Seconds)
		{
			return static_cast<int32>(Seconds * FramesPerSecond);
		}
	}

	FCauldronEye::FCauldronEye(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FCauldronLimb(BodyAnimations, InParameters, InRandom, InVariant)
	{
	}

	void FCauldronEye::Forget(const FRefinedObject& Gone)
	{
		FCauldronLimb::Forget(Gone);
		if (static_cast<const FRefinedObject*>(Great) == &Gone)
		{
			Great = nullptr;
		}
		if (static_cast<const FRefinedObject*>(Dead) == &Gone)
		{
			Dead = nullptr;
		}
	}

	int32 FCauldronEye::MapAnimation(int32 Request)
	{
		switch (Request)
		{
		case 10000: return LastStand() ? 0x99 : 3;
		case 10001: return 0x36;
		case 10021: return LastStand() ? 0x3D : 0x36;
		case 10002:
		case 10062: return 0x34;
		case 10028:
		case 10030: return 0x37;
		case 20012: return 0x38;
		case 20013: return 0x40;
		case 20014: return 0x41;
		case 20015: return 0x42;
		default: return -1;
		}
	}

	void FCauldronEye::ClassSetUp()
	{
		FCauldronLimb::ClassSetUp();
		if (Objects != nullptr)
		{
			Objects->Phozons().SetDamper(*this);
			Objects->Gauges().Assign(*this, false, FBossGauges::MiddleBossKind, Settings().StageLevel, Settings().StageMode);
		}
	}

	std::array<float, 4> FCauldronEye::Ranges() const
	{
		return {Parameters.Float(Parameter::Ranges), Parameters.Float(Parameter::Ranges + 1),
			Parameters.Float(Parameter::Ranges + 2), Parameters.Float(Parameter::Ranges + 3)};
	}

	int32 FCauldronEye::IdleChoiceFrames(uint16 /*Ended*/) const
	{
		return Parameters.Int(Parameter::EyeIdle);
	}

	bool FCauldronEye::ChooseAttacking()
	{
		using EStance = FCauldron::EStance;
		if (Target == nullptr || !Target->CanBeTargeted() || Whole == nullptr)
		{
			return false;
		}
		const FTargetMeasure Measure = MeasureTarget(*Target);
		if (Whole->Stance != EStance::Sunken && Whole->Stance != EStance::Standing)
		{
			return false;
		}
		if (Measure.bBehind)
		{
			Request(ObjectAction::Turn);
			return true;
		}
		// The chances in a hundred its mad beams have, and the others' weights.
		const auto Share = [](float Hundredths) { return static_cast<int32>(Hundredths * 65535.0f * 0.01f); };
		const float Mad = Whole->BrokenFrom(Parameter::MadBeamFrom) ? 1.0f : 0.0f;
		const bool bFar = Ranges()[3] <= Measure.Gap;
		Combat::FWeightedChoices Table;
		if (Whole->Stance == EStance::Sunken)
		{
			Table.Add(Beams, bFar ? 0xF5C : 0x170A);
			Table.Add(MadBeams, 0);
			if (bFar)
			{
				Table.Add(Vacuum, 0x51E);
			}
		}
		else if (bFar)
		{
			Table.Add(Beams, 0xCCC);
			Table.Add(MadBeams, Share(Mad * 3.0f));
			Table.Add(Vacuum, 0x51E);
		}
		else if (Whole->Action() == ObjectAction::Idle)
		{
			Table.Add(Beams, 0xCCC);
			Table.Add(MadBeams, Share(Mad));
			Table.Add(GreatShot, Whole->BrokenFrom(Parameter::GreatShotFrom) ? 0xA3D : 0);
		}
		else
		{
			Table.Add(Beams, 0x147A);
			Table.Add(MadBeams, Share(Mad + Mad));
		}
		Request(static_cast<uint16>(Table.Pick(Random)));
		return true;
	}

	void FCauldronEye::DressShot(int32 Kind, FShotLook& Look)
	{
		if (Kind != CauldronShot::Beam && Kind != CauldronShot::GreatShot)
		{
			return;
		}
		Look.Animations = &Animations;
		if (Kind == CauldronShot::Beam)
		{
			Look.Poses[3] = 0x43;
			Look.Poses[4] = 0x44;
			Look.Poses[5] = 0x45;
			Look.Poses[7] = 0x46;
			return;
		}
		constexpr int32 VanishingAttack = 0x96;
		Look.Poses[0] = 0x8C;
		Look.Poses[1] = 0x8D;
		Look.Poses[3] = 0x8E;
		Look.Poses[8] = 0x8F;
		Look.VanishAttack = VanishingAttack;
	}

	// Its fall.

	bool FCauldronEye::DownPhases(uint32 Level)
	{
		if (Sequence.Steps()[Level] != 0)
		{
			return false;
		}
		if (Sequence.OnEntry(Level, true))
		{
			if (Whole != nullptr && Whole->HitPoints == 1)
			{
				RequestOnce(Perish);
				return false;
			}
			if (HitPoints == 0)
			{
				if (Whole != nullptr)
				{
					Whole->WithdrawArms();
					if (Whole->Stance != FCauldron::EStance::Sunken)
					{
						Whole->RequestOnce(CauldronAction::BreakDown);
					}
				}
				Request(Withdrawn);
				return false;
			}
			ChangeAnimation(10001);
		}
		if (AnimationEnded())
		{
			Request(ObjectAction::Idle);
		}
		return false;
	}

	void FCauldronEye::DeathAction()
	{
		if (Sequence.OnEntry(0, true))
		{
			EndGreatShot();
		}
	}

	void FCauldronEye::EndGreatShot()
	{
		if (Great != nullptr)
		{
			Great->Vanish();
		}
	}

	// Its actions.

	void FCauldronEye::ClassAction(uint16 Wanted)
	{
		switch (Wanted)
		{
		case Beams: BeamsStep(); break;
		case MadBeams: MadBeamsStep(); break;
		case GreatShot: GreatShotStep(); break;
		case Vacuum: VacuumStep(); break;
		case ReviveArms:
			if (Whole != nullptr)
			{
				Whole->ReviveArms();
			}
			EndAction(0);
			break;
		case Perish: PerishStep(); break;
		default: FCauldronLimb::ClassAction(Wanted); break;
		}
	}

	void FCauldronEye::WithdrawnStep()
	{
		ObjectFlags[0] |= Object::Sixteen;
		ObjectFlags[2] |= Object2::Darkened;
		if (Sequence.Steps()[1] == 0 && Sequence.OnEntry(1, true))
		{
			ChangeAnimation(10030);
		}
	}

	bool FCauldronEye::ChargeStep(uint32 Level)
	{
		constexpr int32 GatheringEffect = 0x22C;
		constexpr float Size = 0.6f;
		if (Sequence.Steps()[Level] != 0)
		{
			return false;
		}
		const int32 Frames = FramesOf(Parameters.Float(Parameter::ChargeSeconds));
		if (Sequence.OnEntry(Level, true))
		{
			ChangeAnimation(10000);
			BodySprite.Pose();
			Charge.LetGo();
			if (FStageEffect* Light = RaiseCommonEffect(GatheringEffect))
			{
				Charge.Hold(*Light);
				Light->PlayFrames = Frames;
			}
		}
		if (Charge)
		{
			if (const std::optional<std::array<float, 2>> At = BoxCorner(ChargeBox, 0))
			{
				Charge->Place = *At;
			}
			Charge->Scale = {Size, Size};
		}
		return static_cast<uint32>(Frames) <= Sequence.Ages()[Level];
	}

	bool FCauldronEye::ReadyStep()
	{
		constexpr uint32 RingEvery = 32;
		if (Sequence.OnEntry(1, true))
		{
			ChangeAnimation(20013);
		}
		if (Sequence.Ages()[1] % RingEvery == 0)
		{
			if (const std::optional<std::array<float, 2>> At = BoxCorner(MuzzleBox, 0))
			{
				RaiseRing(FLightRing::EWay::Closing, *At);
			}
		}
		return AnimationEnded();
	}

	void FCauldronEye::LooseBeams(bool bMad, float Count, uint16 Next)
	{
		if (Sequence.OnEntry(1, true))
		{
			ChangeAnimation(20014);
			bLoosed = false;
			Loosed = 0;
		}
		if (!bLoosed && (bMad ? LooseMadBeams() : LooseBeam(Loosed)))
		{
			bLoosed = true;
			++Loosed;
		}
		if (!AnimationEnded())
		{
			return;
		}
		if (Count <= static_cast<float>(Loosed))
		{
			Sequence.SetStep(1, Next);
			return;
		}
		bLoosed = false;
		SetAnimation(20014);
	}

	bool FCauldronEye::LooseBeam(int32 Which)
	{
		constexpr int32 Astray = 256;
		constexpr FSpriteColour Blue{0x00, 0x00, 0xFF, 0xFF};
		std::array<float, 2> To = Body.Motion.Position;
		if (Engaged != nullptr && Engaged->CanBeTargeted())
		{
			To = Engaged->Body.Motion.Position;
		}
		else
		{
			const int32 Across = Combat::RandomInt(Random, -Astray, Astray), Down = Combat::RandomInt(Random, -Astray, Astray);
			To = {static_cast<float>(Across) + To[0], static_cast<float>(Down) + To[1]};
		}
		const std::optional<std::array<float, 2>> Muzzle = BoxCorner(MuzzleBox, 0);
		if (!Muzzle)
		{
			return false;
		}
		// One to its target's left, the next to its right.
		To[0] += static_cast<float>((Random.Next() & 0x1Fu) << 3) * ((Which & 1) != 0 ? 1.0f : -1.0f);
		FRefinedShot* Shot = LaunchShot(CauldronShot::Beam, *Muzzle, {To[0] - (*Muzzle)[0], To[1] - (*Muzzle)[1]});
		if (Shot == nullptr)
		{
			return false;
		}
		Shot->ColourBody(Blue);
		RaiseRing(FLightRing::EWay::Spreading, *Muzzle);
		return true;
	}

	bool FCauldronEye::LooseMadBeams()
	{
		constexpr float Apart = 0.2591814f, Right = 1.5707964f, EighthTurn = 0.7853982f, Length = 6.0f;
		const std::optional<std::array<float, 2>> Muzzle = BoxCorner(MuzzleBox, 0);
		if (!Muzzle)
		{
			return false;
		}
		// A fan of them, every one of them downward.
		for (int32 Index = 0; Index < static_cast<int32>(Parameters.Float(Parameter::MadBeamShots)); ++Index)
		{
			const std::array<float, 2> Way = Simulation::TableWay(GameQuarterSine(),
				static_cast<float>(Index) * Apart + MadTurn + Right);
			LaunchShot(CauldronShot::Beam, *Muzzle, {Way[0] * Length, std::fabs(Way[1] * Length)});
		}
		MadTurn += EighthTurn;
		RaiseRing(FLightRing::EWay::Spreading, *Muzzle);
		return true;
	}

	void FCauldronEye::BeamsStep()
	{
		ObjectFlags[1] |= Object1::RefusesStagger | Object1::RefusesDown;
		switch (Sequence.Steps()[1])
		{
		case 0:
			if (ChargeStep(2))
			{
				Sequence.SetStep(1, 1);
			}
			break;
		case 1:
			if (ReadyStep())
			{
				Sequence.SetStep(1, 2);
			}
			break;
		case 2:
			LooseBeams(false, Parameters.Float(Parameter::Beams), 3);
			break;
		case 3:
			ChangeAnimation(20015);
			if (AnimationEnded())
			{
				EndAction(0);
			}
			break;
		default:
			break;
		}
	}

	void FCauldronEye::MadBeamsStep()
	{
		constexpr int32 TurningPose = 0x3B, TurnedPose = 0x3C;
		ObjectFlags[1] |= Object1::RefusesStagger | Object1::RefusesDown;
		const uint16 Step = Sequence.Steps()[1];
		switch (Step)
		{
		case 0:
			if (ChargeStep(2))
			{
				Sequence.SetStep(1, 1);
			}
			break;
		case 1:
		case 2:
			ChangeAnimation(Step == 1 ? TurningPose : TurnedPose);
			if (AnimationEnded())
			{
				Sequence.SetStep(1, static_cast<uint16>(Step + 1));
			}
			break;
		case 3:
			if (ReadyStep())
			{
				Sequence.SetStep(1, 4);
			}
			break;
		case 4:
			LooseBeams(true, Parameters.Float(Parameter::MadBeams), 5);
			break;
		case 5:
			ChangeAnimation(20015);
			if (AnimationEnded())
			{
				EndAction(0);
			}
			break;
		default:
			break;
		}
	}

	void FCauldronEye::GreatShotStep()
	{
		constexpr int32 GatheringPose = 0x48, LoosingPose = 0x49, RecoveringPose = 0x4A;
		ObjectFlags[1] |= Object1::RefusesStagger | Object1::RefusesDown;
		if (Whole == nullptr)
		{
			EndAction(0);
			return;
		}
		const auto Quake = [this](float Across, float Decay, int32 Frames)
		{
			if (Objects != nullptr)
			{
				Objects->Camera().Sequence.Shake.Queue(ECameraShakeAxis::Vertical, {0.0f, 3.0f, Across, Decay, Frames});
			}
		};
		const auto LeadOn = [this](uint16 Step)
		{
			if (Whole->Action() == CauldronAction::BearGreatShot && Whole->Sequence.Steps()[1] != Step)
			{
				Whole->Sequence.SetStep(1, Step);
			}
		};
		switch (Sequence.Steps()[1])
		{
		case 0:
			if (Whole->BodySprite.Animation != Whole->MapAnimation(10000) || Whole->BodySprite.MainTrackTurnedBack())
			{
				Sequence.SetStep(1, 1);
			}
			break;
		case 1:
			if (Sequence.OnEntry(1, true))
			{
				Whole->FellSunken();
				Whole->RequestOnce(CauldronAction::BearGreatShot);
				Quake(4.0f, 1.002f, 600);
				ChangeAnimation(GatheringPose);
			}
			if (static_cast<uint32>(FramesOf(Parameters.Float(Parameter::GreatShotWait))) <= Sequence.Ages()[1]
				&& BodySprite.MainTrackTurnedBack())
			{
				Sequence.SetStep(1, 2);
			}
			break;
		case 2:
			if (Sequence.OnEntry(1, true))
			{
				ChangeAnimation(LoosingPose);
			}
			if (BodySprite.MainTrackTurnedBack())
			{
				Great = LaunchShot(CauldronShot::GreatShot, {Body.Motion.Position[0], Body.Ground.Contact.Position[1]},
					{FacingX, 0.0f});
				Quake(5.0f, 1.005f, 300);
				Sequence.SetStep(1, 3);
			}
			break;
		case 3:
			if (static_cast<uint32>(FramesOf(Parameters.Float(Parameter::GreatShotAfter))) <= Sequence.Ages()[1])
			{
				LeadOn(1);
				Sequence.SetStep(1, 4);
			}
			break;
		case 4:
			if (Sequence.OnEntry(1, true))
			{
				ChangeAnimation(RecoveringPose);
			}
			if (AnimationEnded())
			{
				Quake(5.0f, 1.005f, 300);
				Sequence.SetStep(1, 5);
			}
			break;
		case 5:
			if (Sequence.OnEntry(1, true))
			{
				ChangeAnimation(10000);
				LeadOn(2);
			}
			if (Whole->Action() != CauldronAction::BearGreatShot)
			{
				EndAction(0);
			}
			break;
		default:
			break;
		}
	}

	void FCauldronEye::VacuumStep()
	{
		constexpr int32 DrawingPose = 0x39, EndingPose = 0x3A;
		constexpr uint32 PhozonsEvery = 128;
		const uint16 Step = Sequence.Steps()[1];
		if (Step == 0)
		{
			if (Sequence.OnEntry(1, true))
			{
				ChangeAnimation(DrawingPose);
			}
			if (Sequence.Ages()[1] % PhozonsEvery == 0)
			{
				const std::array<float, 2> Centre = DamageCentre();
				ReleasePhozons(1.0f, 1, 3, &Centre, true);
			}
			if (static_cast<uint32>(FramesOf(Parameters.Float(Parameter::VacuumSeconds))) <= Sequence.Ages()[1])
			{
				Sequence.SetStep(1, 1);
			}
		}
		else if (Step == 1)
		{
			ChangeAnimation(EndingPose);
			if (AnimationEnded())
			{
				EndAction(0);
			}
		}
	}

	void FCauldronEye::PerishStep()
	{
		constexpr int32 ClosingPose = 0x3B, FallingOutPose = 0x3D;
		constexpr uint32 FallsOutAt = 0x45;
		constexpr float Above = 113.0f;
		ObjectFlags[0] |= Object::Sixteen;
		switch (Sequence.Steps()[1])
		{
		case 0:
			EndGreatShot();
			Sequence.SetStep(1, 1);
			break;
		case 1:
			ChangeAnimation(ClosingPose);
			if (AnimationEnded())
			{
				Sequence.SetStep(1, 2);
			}
			break;
		case 2:
			if (Sequence.OnEntry(1, true))
			{
				ChangeAnimation(FallingOutPose);
				if (Whole != nullptr)
				{
					Whole->ObjectFlags[1] |= Object1::RefusesStagger;
					Whole->ObjectFlags[0] &= ~(Object::Sixteen | Object::Twenty);
					Whole->TakeFinalBlow();
				}
			}
			if (Sequence.Ages()[1] == FallsOutAt)
			{
				Dead = Objects != nullptr ? static_cast<FCauldronDeadEye*>(Objects->MakeActor(Type, DeadEyeVariant, *this,
					{Body.Motion.Position[0], Body.Motion.Position[1] - Above}, FacingX)) : nullptr;
				if (Dead != nullptr)
				{
					Dead->SetVelocity({0.0f, Parameters.Float(Parameter::DeadEyeRise)});
				}
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(1, 3);
			}
			break;
		case 3:
			if (Dead == nullptr || Dead->HasFallen())
			{
				Sequence.SetStep(1, 4);
			}
			break;
		default:
			break;
		}
	}

	// The eye, fallen out.

	void FCauldronDeadEye::Request(uint16 Wanted)
	{
		if (Action() != Drop)
		{
			FCauldronPart::Request(Wanted);
		}
	}

	void FCauldronDeadEye::ClassAction(uint16 /*Wanted*/)
	{
		constexpr int32 LyingPose = 0x3F;
		const auto HoldFocus = [this](int32 Frames)
		{
			if (Focus && Objects != nullptr)
			{
				Objects->Camera().Sequence.SetFocusTaskHold(*Focus, Frames);
			}
		};
		ObjectFlags[0] |= Object::NearFallStart;
		const uint16 Step = Sequence.Steps()[1];
		if (Step == 0)
		{
			if (Sequence.OnEntry(1, true))
			{
				ChangeAnimation(FallingPose);
				if (Objects != nullptr)
				{
					Focus = Objects->RequestObjectFocus(*this, {0.0f, 0.0f}, 0.9f, 20, 20, false);
				}
			}
			Gravity = Parameters.Float(Parameter::DeadEyeGravity);
			ObjectFlags[0] |= Object::PassesCeilings;
			HoldFocus(20);
			if (Grounded())
			{
				Sequence.SetStep(1, 1);
			}
		}
		else if (Step == 1)
		{
			if (Sequence.OnEntry(1, true))
			{
				ChangeAnimation(LyingPose);
			}
			HoldFocus(80);
			if (AnimationEnded())
			{
				bFallen = true;
				Sequence.SetStep(1, 2);
			}
		}
	}
}
