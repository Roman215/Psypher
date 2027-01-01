#include "Simulation/Enemies/Wagner.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Combat/CombatTables.h"
#include "Simulation/Effects/StageEffects.h"
#include "Simulation/Enemies/Elemental.h"
#include "Simulation/Enemies/WagnerParameters.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Objects/StagePlaces.h"
#include "Simulation/Shots/RefinedShot.h"
#include "Simulation/Shots/WagnerShots.h"

#include <cmath>

namespace Psypher
{
	using namespace ObjectFlags;
	namespace Parameter = WagnerParameter;

	namespace
	{
		/** Its attacks: its body as it takes off or lands and steps, its bite, its upper, its swing, its skim. */
		constexpr int32 BodyAttack = 0x6FF, BiteAttack = 0x700, UpperAttack = 0x701, SwingAttack = 0x702,
			SkimAttack = 0x703;
		/** The bit its row of tornadoes raises every frame (as the myconid's change does). */
		constexpr uint32 Fourteen = 1u << 14;
		/** The pace its dives play at. */
		constexpr float DivePace = 1.5f;
		/** The drag while it skims the ground. */
		constexpr float SkimDrag = 0.005f;
		/** Below this speed across its skim ends. */
		constexpr float SkimEnds = 10.0f;
		/** Its own effects: its trail of dust as it skims, the fire its mouth spits. */
		constexpr int32 TrailEffect = 0x67, MouthEffect = 0x5E;
		/** The box its mouth is posed as. */
		constexpr uint32 MouthBox = 3;
		/** How far ahead its tornado rises, and the frames it stands before its end. */
		constexpr float TornadoAhead = 200.0f;
		constexpr uint32 TornadoFrames = 180;
		/** Its row's tornadoes stand on a floor within this step of the stage's highest. */
		constexpr float RowFloorStep = 320.0f;
		/** Its fireballs' fall. */
		constexpr float FireballPull = 0.7f;
		/** The elementals it breathes out: how far ahead, how far below its mouth, and their spread up and down. */
		constexpr float BreathElementalAhead = 250.0f, BreathElementalBelow = 90.0f, BreathElementalSpread = 30.0f;
	}

	void FWagner::ClassAction(uint16 Number)
	{
		using namespace WagnerAction;
		switch (Number)
		{
		case TakeOff:
			// Aloft it lands, on the ground it takes off.
			if (Sequence.Steps()[1] == 0)
			{
				Sequence.SetStep(1, bAloft ? 1 : 2);
			}
			else if (Sequence.Steps()[1] == 1 ? LandSteps(2) : (Sequence.Steps()[1] == 2 && TakeOffSteps(2)))
			{
				EndAction(0);
			}
			return;
		case ShortStep:
			if (ShortStepSteps(1))
			{
				EndAction(0);
			}
			return;
		case Bite:
			AttackId = BiteAttack;
			if (AttackSequence(1.0f, Parameters.Float(Parameter::BiteSpeed), 0.5f, 1, bAloft ? 0x2F : 0x34,
					bAloft ? 0x31 : 0x37, bAloft ? 0x32 : 0x38, -1, -1, false))
			{
				EndAction(0);
			}
			return;
		case Upper:
			AttackId = UpperAttack;
			if (AttackSequence(1.0f, Parameters.Float(Parameter::UpperSpeed), Parameters.Float(Parameter::UpperSlowing),
					1, 0x3E, 0x40, 0x41, -1, -1, false))
			{
				EndAction(0);
			}
			return;
		case Combo:
			ComboAction();
			return;
		case DivingTackle:
			// Aloft it dives at once; on the ground it takes off first.
			if (Sequence.Steps()[1] == 0)
			{
				Sequence.SetStep(1, bAloft ? 1 : 2);
				return;
			}
			if (Sequence.Steps()[1] == 2 && Sequence.Steps()[2] == 0)
			{
				if (TakeOffSteps(3))
				{
					Sequence.NextStep(2);
				}
				return;
			}
			if (DiveSteps(Sequence.Steps()[1] == 1 ? 2 : 3))
			{
				EndAction(0);
			}
			return;
		case FireBreath:
			if (BreathSteps(1))
			{
				EndAction(0);
			}
			return;
		case FireRain:
			FireRainAction();
			return;
		case Tornado:
			if (TornadoSteps(1, false))
			{
				EndAction(0);
			}
			return;
		case CirclingTackle:
			if (CirclingSteps(1))
			{
				EndAction(0);
			}
			return;
		case Fireballs:
			FireballsAction();
			return;
		case TornadoRow:
			ObjectFlags[1] |= Object1::RefusesStagger | Object1::RefusesDown;
			ObjectFlags[0] |= Fourteen;
			if (TornadoSteps(1, true))
			{
				EndAction(0);
			}
			return;
		default:
			return;
		}
	}

	bool FWagner::LandSteps(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// Down to the ground, then its landing played.
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(1);
				SetVelocity({0.0f, 3.0f});
			}
			if (Grounded())
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(0x11);
				SetVelocity({0.0f, 0.0f});
			}
			ObjectFlags[0] &= ~Object::Rising;
			AttackId = BodyAttack;
			if (!AnimationEnded())
			{
				return false;
			}
			bAloft = false;
			return true;
		default:
			return false;
		}
	}

	bool FWagner::TakeOffSteps(uint32 Level)
	{
		ObjectFlags[0] |= Object::Rising | Object::OwnMotion;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// Its wings beaten, it rises off the ground partway through, then on up to its height.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x16);
				bAloft = true;
			}
			if (BodySprite.Time <= 38.0f)
			{
				return false;
			}
			Body.Ground.VerticalVelocity = -1.0f;
			Sequence.NextStep(Level);
			return false;
		case 1:
			if (AnimationEnded())
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(10000);
				bAloft = true;
				Body.Ground.VerticalVelocity = -1.0f;
			}
			if (Height < HeightAboveFloor())
			{
				Body.Ground.VerticalVelocity = 0.0f;
				return true;
			}
			return false;
		default:
			return false;
		}
	}

	bool FWagner::ShortStepSteps(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0xC);
			}
			break;
		case 1:
			// A quick step toward its point (or back from it), unpushed and without drag.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0xD);
				const float Way = LiesAhead(Point[0]) ? FacingX : -FacingX;
				VelocityX = Parameters.Float(Parameter::ShortStepSpeed) * Way;
			}
			ObjectFlags[0] |= Object::NoPush;
			AttackId = BodyAttack;
			Drag = 0.0f;
			break;
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				SetVelocity({0.0f, 0.0f});
				SetAnimation(0xE);
			}
			return AnimationEnded();
		default:
			return false;
		}
		if (AnimationEnded())
		{
			Sequence.NextStep(Level);
		}
		return false;
	}

	void FWagner::ComboAction()
	{
		// A bite, an upper and a swing, at its combo's pace.
		AnimationRate = Parameters.Float(Parameter::ComboPace);
		switch (Sequence.Steps()[1])
		{
		case 0:
			AttackId = BiteAttack;
			if (AttackSequence(1.0f, Parameters.Float(Parameter::BiteSpeed), 0.5f, 2, 0x34, 0x37, -1, -1, -1, false))
			{
				Sequence.NextStep(1);
			}
			return;
		case 1:
			AttackId = UpperAttack;
			if (AttackSequence(1.0f, Parameters.Float(Parameter::UpperSpeed), Parameters.Float(Parameter::UpperSlowing),
					2, 0x3F, 0x40, -1, -1, -1, false))
			{
				Sequence.NextStep(1);
			}
			return;
		case 2:
			AttackId = SwingAttack;
			if (AttackSequence(1.0f, Parameters.Float(Parameter::UpperSpeed), Parameters.Float(Parameter::UpperSlowing),
					2, 0x43, 0x44, 0x45, -1, -1, false))
			{
				EndAction(0);
			}
			return;
		default:
			return;
		}
	}

	void FWagner::BeginSkim()
	{
		bAloft = false;
		Trail.LetGo();
		if (FStageEffect* Effect = RaiseOwnEffect(TrailEffect))
		{
			Trail.Hold(*Effect);
			Effect->Attach(*this, true, Action());
		}
	}

	bool FWagner::DiveSteps(uint32 Level)
	{
		ObjectFlags[0] |= Object::OwnMotion | Object::NoPush;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// Drawn back and up, then away down at the ground.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x47);
				SetVelocity({-FacingX, -0.5f});
			}
			AnimationRate = DivePace;
			if (46.0f < BodySprite.Time)
			{
				VelocityX = Gain(VelocityX, 1.0f, 10.0f);
			}
			break;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x51);
			}
			VelocityX = Ease(VelocityX, 0.5f);
			AnimationRate = DivePace;
			if (60.0f < BodySprite.Time)
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				SetVelocity({FacingX, 0.5f});
			}
			AnimationRate = DivePace;
			VelocityX = Gain(VelocityX, 1.0f, 5.0f);
			break;
		case 3:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x52);
				SetVelocity({Parameters.Float(Parameter::TackleStartSpeed) * FacingX, 5.0f});
			}
			AnimationRate = DivePace;
			break;
		case 4:
			// Skimming the ground until it slows, then on along it or up again by a draw.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x53);
				VelocityX = Parameters.Float(Parameter::TackleStaySpeed) * FacingX;
				BeginSkim();
			}
			Drag = SkimDrag;
			AttackId = SkimAttack;
			if (SkimEnds <= std::fabs(VelocityX))
			{
				return false;
			}
			if (Trail != nullptr)
			{
				Trail->PlayFrames = 1;
			}
			Sequence.SetStep(Level, static_cast<uint16>(Random.Next() % 100u < 50u ? 6 : 5));
			return false;
		case 5:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x54);
				if (Trail != nullptr)
				{
					Trail->PlayFrames = 1;
				}
			}
			if (!AnimationEnded())
			{
				return false;
			}
			SetVelocity({0.0f, 0.0f});
			return true;
		case 6:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x55);
			}
			Drag = 0.0f;
			break;
		case 7:
			// Up off the ground at a slant, aloft again.
			if (Sequence.OnEntry(Level, true))
			{
				bAloft = true;
				const float Speed = Parameters.Float(Parameter::TackleStartSpeed);
				const float Length = std::sqrt(FacingX * FacingX + 1.0f);
				SetVelocity(1.1920929e-07f <= Length ? std::array<float, 2>{FacingX * (Speed / Length), -(Speed / Length)}
													 : std::array<float, 2>{0.0f, 0.0f});
				ChangeAnimation(10005);
			}
			EaseSpeeds(Parameters.Float(Parameter::MoveSlowing));
			if (!AnimationEnded())
			{
				return false;
			}
			SetVelocity({0.0f, 0.0f});
			return true;
		default:
			return false;
		}
		if (AnimationEnded())
		{
			Sequence.NextStep(Level);
		}
		return false;
	}

	bool FWagner::BreathSteps(uint32 Level)
	{
		ObjectFlags[0] |= Object::NoPush;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// Drawn back, then held as its breath fills, then on toward its target breathing fire.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x47);
			}
			if (40.0f < BodySprite.Time)
			{
				VelocityX = -FacingX;
			}
			if (AnimationEnded())
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x48);
			}
			if (BodySprite.MainTrackTurnedBack())
			{
				SetVelocity({0.0f, 0.0f});
				Sequence.NextStep(Level);
			}
			return false;
		case 2:
		{
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x49);
				VelocityX = FacingX * 0.1f;
			}
			if (30u < Sequence.Ages()[Level])
			{
				VelocityX = Gain(VelocityX, Parameters.Float(Parameter::BreathGain), Parameters.Float(Parameter::BreathSpeed));
			}
			const int32 Age = static_cast<int32>(Sequence.Ages()[Level]);
			if (static_cast<int32>(Parameters.Float(Parameter::BreathMost)) < Age
				|| (static_cast<int32>(Parameters.Float(Parameter::BreathLeast)) < Age && NotFacing(Engaged)))
			{
				Sequence.NextStep(Level);
			}
			if (const std::optional<std::array<float, 2>> Mouth = BoxCorner(MouthBox, 0))
			{
				// Its flames from its mouth, and now and then an elemental breathed out ahead and below.
				if (Age % static_cast<int32>(Parameters.Float(Parameter::BreathFlameEvery)) == 0)
				{
					LaunchShot(WagnerShot::Flame, *Mouth, {FacingX, 1.0f});
				}
				if (Age % static_cast<int32>(Parameters.Float(Parameter::BreathElementalEvery)) == 0 && Objects != nullptr)
				{
					const float X = (*Mouth)[0] + FacingX * BreathElementalAhead;
					const float Y = (*Mouth)[1] + BreathElementalBelow;
					const float Spread = Combat::RandomBetween(Random, -BreathElementalSpread, BreathElementalSpread);
					Objects->Summon(FElemental::Type, 0, *this, {X, Spread + Y}, FacingX);
				}
			}
			return false;
		}
		case 3:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x4A);
			}
			VelocityX = Ease(VelocityX, 1.0f);
			if (!AnimationEnded())
			{
				return false;
			}
			SetVelocity({0.0f, 0.0f});
			return true;
		default:
			return false;
		}
	}

	void FWagner::MouthFire(std::array<float, 2> Place)
	{
		if (FStageEffect* Fire = RaiseOwnEffect(MouthEffect))
		{
			Fire->Place = Place;
			Fire->Direction[0] = FacingX;
		}
	}

	void FWagner::FireRainAction()
	{
		if (AttackSequence(1.0f, 0.0f, 0.5f, 1, 0x4D, 0x4E, 0x4F, -1, -1, false))
		{
			EndAction(0);
		}
		// Every some frames of the action a drop of fire from its mouth, along its mouth box back from its far corner, at a
		// speed drawn.
		if (Sequence.Ages()[0] % static_cast<uint32>(static_cast<int32>(Parameters.Float(Parameter::FireRainEvery))) != 0)
		{
			return;
		}
		const std::optional<std::array<float, 2>> Mouth = BoxCorner(MouthBox, 0);
		if (!Mouth)
		{
			return;
		}
		MouthFire(*Mouth);
		std::array<float, 2> Way{0.0f, -1.0f};
		std::array<float, 2> Start{};
		if (!AimAlongBox(MouthBox, 1, 0, Way, Start))
		{
			return;
		}
		if (FRefinedShot* Drop = LaunchShot(WagnerShot::FireRain, *Mouth, Way))
		{
			Drop->SetStartSpeed(Combat::RandomBetween(Random, Drop->Speeds()[0], Drop->Speeds()[1]));
		}
	}

	bool FWagner::TornadoSteps(uint32 Level, bool bRow)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x57);
			}
			if (AnimationEnded())
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x58);
			}
			if (BodySprite.MainTrackTurnedBack())
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				const float X = Body.Motion.Position[0] + FacingX * TornadoAhead;
				const float Floor = Body.Ground.Contact.Position[1];
				if (!bRow)
				{
					LaunchShot(WagnerShot::Tornado, {X, Floor}, {FacingX, 0.0f});
				}
				else
				{
					// Pairs either way from ahead of it, each pair further apart, the first two together.
					const int32 Pairs = static_cast<int32>(Parameters.Float(Parameter::RowPairs));
					const auto Rise = [this, Floor](float At)
					{
						// The shot factory makes every tornado of its class.
						if (FRefinedShot* Tornado = LaunchGroundShot(WagnerShot::Tornado, {At, Floor}, {FacingX, 0.0f}, 0,
							1.0f, 100000.0f, RowFloorStep))
						{
							static_cast<FWagnerTornado*>(Tornado)->SetElementalIntervals(
								static_cast<int32>(Parameters.Float(Parameter::RowElementalEvery)), RowSecondEvery());
						}
					};
					float Apart = 0.0f;
					for (int32 Pair = 0; Pair < Pairs; ++Pair)
					{
						Rise(Apart + X);
						Rise(X - Apart);
						Apart = Apart + Parameters.Float(Parameter::RowApart);
					}
				}
			}
			if (TornadoFrames < Sequence.Ages()[Level])
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 3:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x59);
			}
			return AnimationEnded();
		default:
			return false;
		}
	}

	bool FWagner::CirclingSteps(uint32 Level)
	{
		ObjectFlags[0] |= Object::OwnMotion | Object::NoPush;
		const float AroundGain = Parameters.Float(Parameter::CirclingGain);
		const float AroundSpeed = Parameters.Float(Parameter::CirclingSpeed);
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// Aloft first.
			if (bAloft)
			{
				Sequence.SetStep(Level, 2);
				return false;
			}
			break;
		case 1:
			if (!TakeOffSteps(Level + 1))
			{
				return false;
			}
			break;
		case 2:
			// Away along the looping stage (on one that does not loop, straight to its dive).
			if (Sequence.OnEntry(Level, true))
			{
				if (StageLayout() == nullptr || !StageLayout()->Loop)
				{
					Sequence.SetStep(Level, 6);
					return false;
				}
				VelocityX = FacingX;
				SetAnimation(10003);
			}
			VelocityX = Gain(VelocityX, AroundGain, AroundSpeed);
			if (!AnimationEnded())
			{
				return false;
			}
			break;
		case 3:
			// Out to the far side of the loop from its target, then round again or turned about by a draw.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(10004);
				float X = Body.Motion.Position[0];
				Point[1] = Body.Motion.Position[1];
				if (Engaged != nullptr && Engaged->CanBeTargeted())
				{
					X = Engaged->Body.Motion.Position[0];
				}
				Point[0] = StagePlaces::WrapX(StageLayout(), StageLayout()->StageReach * FacingX + X);
			}
			VelocityX = Gain(VelocityX, AroundGain, AroundSpeed);
			if (!WithinReach(Point))
			{
				return false;
			}
			Sequence.SetStep(Level, static_cast<uint16>(Random.Next() % 100u < 40u ? 4 : 5));
			return false;
		case 4:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(10002);
			}
			VelocityX = Ease(VelocityX, Parameters.Float(Parameter::CirclingTurnSlowing));
			if (!AnimationEnded())
			{
				return false;
			}
			FacingX = -FacingX;
			VelocityX = FacingX;
			break;
		case 5:
			// On round until its target lies ahead within its reach, then down at it.
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(10004);
			}
			VelocityX = Gain(VelocityX, AroundGain, AroundSpeed);
			if (Engaged != nullptr && Engaged->CanBeTargeted()
				&& (!LiesAhead(Engaged->Body.Motion.Position[0])
					|| Parameters.Float(Parameter::CirclingDiveFrom) <= DistanceAcrossTo(Engaged->Body.Motion.Position[0])))
			{
				return false;
			}
			break;
		case 6:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x52);
				Body.Ground.VerticalVelocity = 5.0f;
			}
			AnimationRate = DivePace;
			if (!AnimationEnded())
			{
				return false;
			}
			break;
		case 7:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x53);
				BeginSkim();
			}
			Drag = SkimDrag;
			AttackId = SkimAttack;
			ObjectFlags[0] |= Object::NoPush;
			if (SkimEnds <= std::fabs(VelocityX))
			{
				return false;
			}
			break;
		case 8:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x54);
				if (Trail != nullptr)
				{
					Trail->PlayFrames = 1;
				}
			}
			if (!AnimationEnded())
			{
				return false;
			}
			SetVelocity({0.0f, 0.0f});
			return true;
		default:
			return false;
		}
		Sequence.NextStep(Level);
		return false;
	}

	void FWagner::FireballsAction()
	{
		if (AttackSequence(1.0f, 0.0f, 0.5f, 1, 0x5B, 0x5C, 0x5D, -1, -1, false))
		{
			EndAction(0);
		}
		if (!ShotPointPosed())
		{
			return;
		}
		const std::optional<std::array<float, 2>> Mouth = BoxCorner(MouthBox, 0);
		if (!Mouth)
		{
			return;
		}
		// Its fireballs arched from its mouth to fall ahead of it, the first some way off, each next a draw further.
		MouthFire(*Mouth);
		std::array<float, 2> Goal{(*Mouth)[0] + Parameters.Float(Parameter::FireballAhead) * FacingX,
			Body.Motion.Position[1]};
		const FShotRecord* Record = FindShot(WagnerShot::Fireball);
		const float Pace = Record != nullptr ? Record->Speed() : 10.0f;
		for (int32 Index = 0; Index < static_cast<int32>(Parameters.Float(Parameter::FireballCount)); ++Index)
		{
			const std::array<float, 2> Speed = LeapSpeedTo(Pace, FireballPull, *Mouth, Goal);
			if (FRefinedShot* Fireball = LaunchShot(WagnerShot::Fireball, *Mouth, Speed))
			{
				const float Length = std::sqrt(Speed[0] * Speed[0] + Speed[1] * Speed[1]);
				Fireball->SetTopSpeed(Length);
				Fireball->SetStartSpeed(Length);
			}
			const float Apart = Combat::RandomBetween(Random, Parameters.Float(Parameter::FireballLeastApart),
				Parameters.Float(Parameter::FireballMostApart));
			Goal[0] = Apart * FacingX + Goal[0];
		}
	}
}
