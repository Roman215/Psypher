#include "Simulation/Enemies/Battleship.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Effects/StageEffects.h"
#include "Simulation/Enemies/BattleshipParameters.h"
#include "Simulation/Enemies/Berserker.h"
#include "Simulation/Math/SingleFloat.h"
#include "Simulation/Math/TableSine.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/RefinedPlayer.h"
#include "Simulation/Shots/RefinedShot.h"
#include "Simulation/StageCamera.h"
#include "Text/GameTables.h"

#include <algorithm>
#include <cmath>

namespace Psypher
{
	using namespace ObjectFlags;
	namespace Parameter = BattleshipParameter;

	namespace
	{
		constexpr float Epsilon = 1.1920929e-07f, RadiansPerDegree = 0.017453292f;
		constexpr int32 MissileHatch = 3;
		/** Its missile's hatch's poses: opening, open, closing. */
		constexpr int32 HatchOpening = 0x1C, HatchOpen = 0x1D, HatchClosing = 0x1E;
		constexpr uint32 HatchBox = 3;
		/** Its attack on whatever stands on it as it lands; its dust as it does. */
		constexpr int32 RiderAttack = 0x20, LandingDust = 0x15F;
		constexpr int32 Wait = ObjectAction::Idle, TurnAbout = ObjectAction::Turn;

		/** A parameter's frames, as the game casts them. */
		uint32 Frames(float Value)
		{
			return static_cast<uint32>(static_cast<int64>(Value));
		}

		/** A speed damped across or down, its sign kept. */
		float Kept(float Speed, float Rate)
		{
			return Speed < 0.0f ? -std::max(0.0f, -Speed * Rate) : std::max(0.0f, Speed * Rate);
		}
	}

	int32 FBattleship::PickOf(Simulation::FMersenneTwister& Random, const Combat::FWeightedChoices& Out)
	{
		int32 Total = 0;
		for (int32 Index = 0; Index < Out.Count; ++Index)
		{
			Total += Out.Weights[Index];
		}
		int32 Left = static_cast<int32>(Random.Next() % static_cast<uint32>(Total != 0 ? Total : 1));
		for (int32 Index = 0; Index < Out.Count; ++Index)
		{
			Left -= Out.Weights[Index];
			if (Left <= 0)
			{
				return Out.Actions[Index];
			}
		}
		return 0;
	}

	bool FBattleship::ChooseAttacking()
	{
		if (Flown())
		{
			return ChooseFlown();
		}
		if (Engaged == nullptr)
		{
			return false;
		}
		const FTargetMeasure Measure = MeasureTarget(*Engaged);
		const bool bBehind = Measure.bBehind;
		const float Gap = Measure.Gap;
		Combat::FWeightedChoices Out;
		int32 IdleTime = 240;
		switch (Phase)
		{
		case EPhase::Begun:
			// It begins by sending out gyro dwarves and dwarves.
			GyroHatch.Send();
			Out.Add(BattleshipAction::SendDwarves, 0xFFFF);
			if (Captain != nullptr)
			{
				Captain->LetBack();
			}
			Phase = EPhase::Afield;
			break;
		case EPhase::Afield:
			// Every fifth time, its launcher still: its lightning or slow press on her aboard it, else its press or bombs.
			if (GyroHatch.State() != 0 || Choices % 5 != 4)
			{
				Out.Add(Wait, 0xFFFF);
			}
			else if (PlayerAboard(false))
			{
				Out.Add(BattleshipAction::Lightning, 0x7FFF);
				Out.Add(BattleshipAction::SlowPress, 0x7FFF);
			}
			else
			{
				Out.Add(BattleshipAction::Press, 0x7FFF);
				Out.Add(BattleshipAction::BombRun, 0x7FFF);
			}
			break;
		case EPhase::CallBerserker:
			Out.Add(BattleshipAction::RaiseShield, 0xFFFF);
			if (Captain != nullptr)
			{
				Captain->FallOverboard();
			}
			Phase = EPhase::Called;
			break;
		case EPhase::Called:
			Cannon.Send();
			if (Flamethrower != nullptr)
			{
				Flamethrower->Drop();
				Flamethrower->KeepDown();
			}
			Phase = EPhase::Shielded;
			Out.Add(Wait, 0xFFFF);
			CallFrames = 300;
			break;
		case EPhase::Shielded:
			if (1000.0f < Gap)
			{
				Out.Add(bBehind ? TurnAbout : BattleshipAction::CloseIn, 0xFFFF);
			}
			else if (bBehind)
			{
				Out.Add(UnfacedFrames < 601 ? Wait : TurnAbout, 0xFFFF);
			}
			else if (Choices % 10 == 5)
			{
				Out.Add(BattleshipAction::BombRun, 0x4CCC);
			}
			else
			{
				Out.Add(BattleshipAction::Missile, 0x9999);
			}
			break;
		case EPhase::Unshielded:
			GyroHatch.Send();
			if (Captain != nullptr)
			{
				Captain->LetBack();
			}
			if (Flamethrower != nullptr)
			{
				Flamethrower->LetUp(60);
			}
			Phase = EPhase::Ragged;
			Out.Add(Wait, 0xFFFF);
			break;
		case EPhase::Ragged:
		{
			const bool bFlamesDown = Flamethrower == nullptr || Flamethrower->Down();
			if (1000.0f < Gap)
			{
				Out.Add(bBehind ? TurnAbout : BattleshipAction::CloseIn, bBehind ? 0xFFFF : 0x9999);
				Out.Add(BattleshipAction::Missile, 0x3333);
				Out.Add(BattleshipAction::BombRun, 0x3333);
			}
			else if (CaptainGone())
			{
				Out.Add(BattleshipAction::Missile, 0x6666);
				Out.Add(Wait, 0x4CCC);
				if (Gap < 500.0f && bFlamesDown)
				{
					Out.Add(BattleshipAction::Lightning, 0x4CCC);
				}
			}
			else if (Choices % 4 == 3)
			{
				Out.Add(BattleshipAction::SlowPress, 0x3333);
				Out.Add(BattleshipAction::Press, 0x3333);
				Out.Add(BattleshipAction::BombRun, 0x3333);
				if (Gap <= 900.0f && bFlamesDown)
				{
					Out.Add(BattleshipAction::Lightning, 0x6666);
				}
			}
			else
			{
				if ((Choices & 1) == 0)
				{
					IdleTime = 60;
					Out.Add(Wait, 0x4CCC);
				}
				if (bFlamesDown)
				{
					Out.Add(BattleshipAction::Missile, 0x4CCC);
					if (Gap < 500.0f)
					{
						Out.Add(BattleshipAction::Lightning, 0x4CCC);
					}
				}
				else
				{
					Out.Add(BattleshipAction::Missile, 0x9999);
				}
			}
			break;
		}
		}
		const int32 Chosen = PickOf(Random, Out);
		if (Chosen == Wait)
		{
			IdleFrames = IdleTime;
		}
		Request(static_cast<uint16>(Chosen));
		++Choices;
		return true;
	}

	void FBattleship::ClassAction(uint16 Number)
	{
		switch (Number)
		{
		case BattleshipAction::BombRun:
			BombRunSteps();
			break;
		case BattleshipAction::RaiseShield:
			RaiseShieldSteps();
			break;
		case BattleshipAction::Lightning:
			LightningSteps();
			break;
		case BattleshipAction::Press:
			PressSteps();
			break;
		case BattleshipAction::SlowPress:
			SlowPressSteps();
			break;
		case BattleshipAction::Missile:
			MissileSteps();
			break;
		case BattleshipAction::SendDwarves:
			SendDwarvesSteps();
			break;
		case BattleshipAction::CloseIn:
			CloseInSteps();
			break;
		case BattleshipAction::ThunderShots:
			ThunderShotsSteps();
			break;
		case BattleshipAction::ShieldRound:
			ShieldRoundSteps();
			break;
		default:
			break;
		}
	}

	void FBattleship::HoldSpeed(float Most)
	{
		float& Down = Body.Ground.VerticalVelocity;
		const float Speed = std::sqrt(VelocityX * VelocityX + Down * Down);
		const float Held = std::min(Most, Speed);
		std::array<float, 2> Way{};
		if (Epsilon <= Speed)
		{
			const float Inverse = 1.0f / Speed;
			Way = {Inverse * VelocityX, Inverse * Down};
		}
		VelocityX = Held * Way[0];
		Down = Held * Way[1];
	}

	void FBattleship::FlyOn()
	{
		ObjectFlags[0] |= Object::PassesCeilings;
		Body.Ground.VerticalVelocity = Kept(Body.Ground.VerticalVelocity, 0.9f);
		VelocityX = Parameters.Float(Parameter::FlyGain) * FacingX + VelocityX;
		HoldSpeed(Parameters.Float(Parameter::FlySpeed));
		bFlyingAway = true;
	}

	bool FBattleship::FlyAway()
	{
		if (Sequence.OnEntry(2, true))
		{
			ChangeAnimation(10000);
		}
		FlyOn();
		if (PlayerAboard(true))
		{
			ObjectFlags[1] |= 1u << 25;
		}
		// Past its target and out of the view, it is gone once the map no longer shows it.
		const uint32 Beside = Contact::LeftOfView | Contact::RightOfView;
		return (Engaged == nullptr || NotFacing(Engaged)) && (Body.Motion.ContactFlags & Beside) != 0 && FadeFromMap();
	}

	bool FBattleship::CaptainOrders(uint16 As, int32 Line)
	{
		if (Sequence.OnEntry(2, true) && (Captain == nullptr || !Captain->Point(As, Line)))
		{
			return true;
		}
		return Frames(Parameters.Float(Parameter::OrderWait)) < Sequence.Ages()[2];
	}

	// Its bomb run.

	void FBattleship::BombRunSteps()
	{
		switch (Sequence.Steps()[1])
		{
		case 0:
			if (CaptainOrders(BattleshipCaptainAction::OrderAhead))
			{
				NextStep();
			}
			break;
		case 1:
			if (FlyAway())
			{
				NextStep();
			}
			else if (static_cast<uint32>(static_cast<int32>(Parameters.Float(Parameter::FlySeconds) * 60.0f))
				< Sequence.Ages()[1])
			{
				// Too long about it, it presses down from where it is.
				Request(Random.Next() % 100u < 50u ? BattleshipAction::Press : BattleshipAction::SlowPress);
				bFromWhereItIs = true;
			}
			break;
		case 2:
		{
			if (Sequence.OnEntry(1, true))
			{
				// Turned about, low over the floor, its hatch opening.
				FacingX = -FacingX;
				Body.Motion.Position[1] = Body.Ground.Contact.Position[1] - Parameters.Float(Parameter::BombHeight);
				if (Sequence.OnEntry(2, true))
				{
					ChangeSprite(MissileHatch, HatchOpening);
				}
			}
			FlyOn();
			// Until it comes into the view.
			if (Objects == nullptr)
			{
				break;
			}
			const float X = Objects->NearerTheView(Body.Motion.Position[0]);
			const bool bBeyond = FacingX <= 0.0f ? Objects->Camera().Right() < X : X < Objects->Camera().Left();
			if (!bBeyond)
			{
				NextStep();
			}
			break;
		}
		case 3:
			if (Sequence.OnEntry(1, true))
			{
				SpeakOf(BattleshipSound::Bombs);
			}
			FlyOn();
			if (Sequence.OnEntry(2, true))
			{
				DropBomb();
			}
			if (Frames(Parameters.Float(Parameter::BombInterval)) < Sequence.Ages()[2])
			{
				Sequence.SetStep(2, static_cast<uint16>(Sequence.Steps()[2] + 1));
				if (Parameters.Int(Parameter::BombCount) < static_cast<int32>(Sequence.Steps()[2]))
				{
					NextStep();
				}
			}
			break;
		case 4:
		{
			DampSpeed(0.9f, 0.0f);
			const float Down = Body.Ground.VerticalVelocity;
			if (std::fabs(std::sqrt(VelocityX * VelocityX + Down * Down)) < Epsilon)
			{
				EndAction(0);
			}
			break;
		}
		default:
			break;
		}
	}

	void FBattleship::DropBomb()
	{
		const float Spread = Parameters.Float(Parameter::BombSpread);
		std::array<float, 2> Place = SpritePlaces[MissileHatch];
		Place[0] = static_cast<float>(Random.Next() & 0x7FFFu) / 32767.0f * Spread + 0.0f + Place[0];
		Place[1] = static_cast<float>(Random.Next() & 0x7FFFu) / 32767.0f * Spread + 0.0f + Place[1];
		FRefinedShot* Bomb = LaunchShot(BattleshipShot::Bomb, Place, {FacingX * 3.0f, 0.0f});
		if (Bomb == nullptr)
		{
			return;
		}
		const float Scale = Parameters.Float(Parameter::BombScale);
		Bomb->Rescale({Scale, Scale});
		Bomb->SetLookGravity(Parameters.Float(Parameter::BombPull));
		Bomb->SetTopSpeed(Parameters.Float(Parameter::BombSpeed));
		const float Turned = Parameters.Float(Parameter::BombTurn);
		Bomb->SetTurn(Combat::RandomBetween(Random, -Turned, Turned) * RadiansPerDegree);
	}

	// Its berserker and its shield.

	void FBattleship::RaiseShieldSteps()
	{
		switch (Sequence.Steps()[1])
		{
		case 0:
			if (Sequence.OnEntry(1, true) && Objects != nullptr)
			{
				constexpr int32 LeapsIn = 3, Rolls = BerserkerAction::RollIn, Potion = 0x17E;
				PlaySound(BattleshipSound::CallsBerserker);
				const float X = Parameters.Float(Parameter::BerserkerAhead) * FacingX + Body.Motion.Position[0];
				const float Y = Body.Motion.Position[1] + -270.0f;
				if (FRefinedObject* Player = Objects->Player())
				{
					if (FRefinedPlayer* Her = Player->AsPlayer())
					{
						Her->Shelter(static_cast<int32>(Parameters.Float(Parameter::BerserkerShelter)));
					}
				}
				// A berserker leaps onto it, a middle boss of its level with a potion to give, watched as it does.
				if (FRefinedEnemy* Berserker = Objects->MakeActor(FBerserker::Type, 0, *this,
					{FacingX * -400.0f + X, Y + -300.0f}, FacingX, EBossRank::Middle))
				{
					Berserker->bPlainGauge = true;
					Berserker->SetEntrance({LeapsIn, {X, Y}, Rolls});
					Berserker->Body.Drops.Items.push_back({Potion, std::min(8, Settings().StageLevel + 1), 1});
					Objects->RequestObjectFocus(*Berserker, {0.0f, Parameters.Float(Parameter::BerserkerFocusDown)},
						Parameters.Float(Parameter::BerserkerFocusZoom), 20,
						static_cast<int32>(Parameters.Float(Parameter::BerserkerFocusTime)), false);
				}
			}
			if (Frames(Parameters.Float(Parameter::BerserkerWait)) < Sequence.Ages()[1])
			{
				NextStep();
			}
			break;
		case 1:
			if (Sequence.OnEntry(1, true))
			{
				RaiseShield();
			}
			if (static_cast<uint32>(static_cast<int32>(Parameters.Float(Parameter::ShieldSign)) + 0x78)
				< Sequence.Ages()[1])
			{
				EndAction(0);
			}
			break;
		default:
			break;
		}
	}

	void FBattleship::RaiseShield()
	{
		const int32 Time = static_cast<int32>(Parameters.Float(Parameter::ShieldSign));
		Shield = LaunchShot(BattleshipShot::Shield, LightningPoint, {0.0f, 0.0f});
		if (Shield != nullptr)
		{
			Shield->DrawRank = 8;
			Shield->SetDelay(Time);
			Shield->ExpireIn(-1);
			Shield->OutlastAnimation();
		}
		RaiseSign(Time);
		if (const std::shared_ptr<FStageEffect> Effect = Sign.lock())
		{
			Effect->Scale = DrawScale;
		}
	}

	void FBattleship::RaiseSign(int32 Time)
	{
		FStageEffect* Effect = RaiseOwnEffect(0xAC);
		if (Effect == nullptr)
		{
			return;
		}
		Effect->Place = LightningPoint;
		Effect->Direction[0] = FacingX;
		Effect->PlayFrames = Time;
		const float Scale = Parameters.Float(Parameter::SignScale);
		Effect->Scale = {Scale, Scale};
		Sign = Effect->weak_from_this();
	}

	// Its lightning.

	void FBattleship::SpeakOf(int32 Sound)
	{
		if (Captain != nullptr && Captain->Action() != BattleshipCaptainAction::Gone)
		{
			PlaySound(Sound);
		}
	}

	void FBattleship::LightningSteps()
	{
		const uint32 SignTime = static_cast<uint32>(static_cast<int32>(Parameters.Float(Parameter::BoltSign)));
		const uint32 Time = static_cast<uint32>(static_cast<int32>(Parameters.Float(Parameter::BoltTime)));
		switch (Sequence.Steps()[1])
		{
		case 0:
			if (CaptainOrders(BattleshipCaptainAction::OrderTwice, BattleshipSound::OrdersLightning))
			{
				NextStep();
			}
			break;
		case 1:
			if (Sequence.OnEntry(1, true))
			{
				RaiseSign(static_cast<int32>(SignTime + 30u + Time));
			}
			if (SignTime < Sequence.Ages()[1])
			{
				NextStep();
			}
			break;
		case 2:
		{
			const uint32 Count = std::min(3u, Frames(Parameters.Float(Parameter::BoltCount)));
			if (Sequence.OnEntry(1, true))
			{
				// Its bolts, spread round.
				float Degrees = 0.0f;
				for (uint32 Index = 0; Index < Count; ++Index)
				{
					FRefinedShot* Bolt = LaunchShot(BattleshipShot::Lightning, LightningPoint, {FacingX, 0.0f});
					if (Bolt != nullptr)
					{
						Bolt->ExpireIn(static_cast<int32>(Time));
						Bolt->SetTurn(Degrees * RadiansPerDegree);
					}
					Bolts[Index] = Bolt;
					Degrees = Degrees + 360.0f / static_cast<float>(Count);
				}
			}
			const uint32 Age = Sequence.Ages()[1];
			if (Frames(Parameters.Float(Parameter::BoltTurnStart)) < Age && Age < Time)
			{
				for (uint32 Index = 0; Index < Count; ++Index)
				{
					if (FRefinedShot* Bolt = Bolts[Index])
					{
						Bolt->SetTurn(Bolt->TurnedBy() - Parameters.Float(Parameter::BoltTurn) * FacingX);
					}
				}
			}
			if (Time + 30u < Age)
			{
				NextStep();
			}
			break;
		}
		case 3:
			EndAction(0);
			break;
		default:
			break;
		}
	}

	// Its presses.

	void FBattleship::StrikeRider()
	{
		FRefinedObject* Player = Objects != nullptr ? Objects->Player() : nullptr;
		if (Player == nullptr || !PlayerAboard(true))
		{
			return;
		}
		Player->TakeBlowOf(*this, RiderAttack);
	}

	void FBattleship::PressLanding()
	{
		ShakeFor(static_cast<int32>(Parameters.Float(Parameter::PressStop)));
		if (Objects != nullptr)
		{
			Objects->Camera().Sequence.Shake.QueuePreset(ECameraShakeAxis::Horizontal, 2);
		}
		if (FStageEffect* Dust = RaiseCommonEffect(LandingDust))
		{
			const float Scale = Parameters.Float(Parameter::PressDustScale);
			Dust->Scale = {Scale, Scale};
		}
		constexpr float Ahead = 110.0f, WaveScale = 1.3f, Step = 320.0f;
		const std::array<float, 2> From{Body.Motion.Position[0] + FacingX * Ahead, Body.Motion.Position[1]};
		if (FRefinedShot* Wave = LaunchShot(BattleshipShot::PressWave, From, {FacingX, 0.0f}))
		{
			Wave->Rescale({WaveScale, WaveScale});
		}
		const int32 Count = static_cast<int32>(Parameters.Float(Parameter::PressWaves));
		const int32 Time = static_cast<int32>(Parameters.Float(Parameter::PressWaveTime));
		const float Apart = Parameters.Float(Parameter::PressWaveApart);
		LaunchGroundRow(BattleshipShot::PressWave, From, Apart, Step, 1.0f, 0.0f, Count, 0, Time, 1);
		LaunchGroundRow(BattleshipShot::PressWave, From, -Apart, Step, 1.0f, 0.0f, Count, 0, Time, 1);
	}

	void FBattleship::PressSteps()
	{
		if (Bounds != 0)
		{
			// Bounding, no one rides it.
			ObjectFlags[1] |= 1u << 24;
		}
		float& Down = Body.Ground.VerticalVelocity;
		const uint32 Age = Sequence.Ages()[1];
		switch (Sequence.Steps()[1])
		{
		case 0:
			if (CaptainOrders(BattleshipCaptainAction::OrderTwice))
			{
				NextStep();
			}
			break;
		case 1:
		{
			const float Seconds = Parameters.Float(Parameter::FlySeconds);
			if (!bFromWhereItIs && Age <= static_cast<uint32>(static_cast<int32>(Seconds * 60.0f)))
			{
				// Out of the view and back, down onto the ground.
				if (FlyAway())
				{
					NextStep();
					FacingX = -FacingX;
					VelocityX = Parameters.Float(Parameter::PressAcross) * FacingX;
					Down = Parameters.Float(Parameter::PressFall);
					Body.Motion.Position[1] =
						Body.Ground.Contact.Position[1] - Parameters.Float(Parameter::PressStartHeight);
				}
				break;
			}
			Down = Parameters.Float(Parameter::PressFall);
			NextStep();
			break;
		}
		case 2:
			if (Bounds != 0)
			{
				ObjectFlags[0] &= ~Object::Floating;
				Gravity = Parameters.Float(Parameter::PressPull);
			}
			if (!Grounded())
			{
				break;
			}
			StrikeRider();
			VelocityX = Parameters.Float(Parameter::PressKeptAcross) * VelocityX;
			NextStep();
			break;
		case 3:
			ObjectFlags[0] |= Object::TwentyFour;
			if (Sequence.OnEntry(1, true))
			{
				if (Bounds < 3)
				{
					const float Turned = Parameters.Float(Parameter::PressTurn) * RadiansPerDegree;
					DrawTurn = Combat::RandomBetween(Random, -Turned, Turned);
				}
				PressLanding();
			}
			if (Age < static_cast<uint32>(static_cast<int32>(Parameters.Float(Parameter::PressStop))))
			{
				break;
			}
			++Bounds;
			if (Bounds <= static_cast<int32>(Parameters.Float(Parameter::PressBounds)))
			{
				// Up again, less each time.
				Sequence.SetStep(1, 2);
				Sequence.StopRepeating = true;
				Down = Bounds == 1 ? Parameters.Float(Parameter::PressBoundUp)
					: -(Parameters.Float(Parameter::PressKeptUp) * Body.Ground.LandingSpeed);
				break;
			}
			NextStep();
			break;
		case 4:
		{
			VelocityX = Kept(VelocityX, Parameters.Float(Parameter::PressSlowing));
			if (std::fabs(VelocityX) < 1.0f)
			{
				VelocityX = 0.0f;
				NextStep();
			}
			const uint32 Every = static_cast<uint32>(Parameters.Int(Parameter::PressDustEvery));
			if (Sequence.Ages()[1] % Every == 0
				&& static_cast<float>(Parameters.Int(Parameter::PressDustSpeed)) < std::fabs(VelocityX))
			{
				if (FStageEffect* Dust = RaiseCommonEffect(LandingDust))
				{
					const float Scale = Parameters.Float(Parameter::PressDustScale);
					Dust->Scale = {Scale, Scale};
				}
			}
			break;
		}
		case 5:
			if (0x50 < Age)
			{
				NextStep();
			}
			break;
		case 6:
			DrawTurn = DrawTurn * 0.9f;
			if (std::fabs(DrawTurn) < 0.01f)
			{
				DrawTurn = 0.0f;
				EndAction(0);
			}
			break;
		default:
			break;
		}
	}

	void FBattleship::SlowPressSteps()
	{
		float& Down = Body.Ground.VerticalVelocity;
		const uint32 Age = Sequence.Ages()[1];
		switch (Sequence.Steps()[1])
		{
		case 0:
			if (CaptainOrders(BattleshipCaptainAction::OrderTwice))
			{
				NextStep();
			}
			break;
		case 1:
		{
			// Out of the view and back, unless its target lies ahead of it.
			bool bFliesOut = true;
			if (Sequence.OnEntry(1, true) && (Engaged == nullptr || !NotFacing(Engaged) || bFromWhereItIs))
			{
				bFliesOut = false;
			}
			const float Seconds = Parameters.Float(Parameter::FlySeconds);
			if (bFliesOut && Age <= static_cast<uint32>(static_cast<int32>(Seconds * 60.0f)))
			{
				if (FlyAway())
				{
					NextStep();
					FacingX = -FacingX;
					VelocityX = Parameters.Float(Parameter::SlowPressAcross) * FacingX;
					Down = 0.0f;
					Body.Motion.Position[1] =
						Body.Ground.Contact.Position[1] - Parameters.Float(Parameter::PressStartHeight);
				}
				break;
			}
			VelocityX = Parameters.Float(Parameter::SlowPressAcross) * FacingX;
			Down = 0.0f;
			NextStep();
			break;
		}
		case 2:
		{
			ObjectFlags[1] |= 1u << 25;
			const auto TurnTo = [this](float Turned, float Most)
			{
				const float Held = Most * RadiansPerDegree;
				DrawTurn = -Held <= Turned ? std::min(Held, Turned) : -Held;
			};
			if (Frames(Parameters.Float(Parameter::SlowPressFallStart)) < Age)
			{
				// Falling, faster and faster, nose down.
				Down = Parameters.Float(Parameter::SlowPressGain) + Down;
				const float Held = std::min(Parameters.Float(Parameter::SlowPressFall), std::fabs(Down));
				Down = Down < 0.0f ? -Held : Held;
				TurnTo(Parameters.Float(Parameter::FallTurn) * RadiansPerDegree * FacingX + DrawTurn,
					Parameters.Float(Parameter::FallTurnMost));
			}
			else if (Frames(Parameters.Float(Parameter::SlowPressSlowStart)) < Age)
			{
				// Its rise slowing, nose up.
				Down = Kept(Down, Parameters.Float(Parameter::SlowPressKept));
				TurnTo(DrawTurn - Parameters.Float(Parameter::RiseTurn) * RadiansPerDegree * FacingX,
					Parameters.Float(Parameter::RiseTurnMost));
			}
			if (!Grounded())
			{
				break;
			}
			DrawTurn = Parameters.Float(Parameter::LandTurn) * RadiansPerDegree * FacingX + DrawTurn;
			StrikeRider();
			NextStep();
			break;
		}
		case 3:
			ObjectFlags[1] |= 1u << 25;
			ObjectFlags[0] |= Object::TwentyFour;
			if (Sequence.OnEntry(1, true))
			{
				PressLanding();
			}
			if (Age < static_cast<uint32>(static_cast<int32>(Parameters.Float(Parameter::SlowPressStop))))
			{
				break;
			}
			++Bounds;
			if (Bounds <= static_cast<int32>(Parameters.Float(Parameter::SlowPressBounds)))
			{
				Sequence.SetStep(1, 2);
				Down = Parameters.Float(Parameter::SlowPressBoundUp);
				Sequence.StopRepeating = true;
				break;
			}
			NextStep();
			break;
		case 4:
			DrawTurn = DrawTurn * 0.9f;
			DampSpeed(0.9f, 0.0f);
			if (std::fabs(DrawTurn) < Epsilon
				&& std::fabs(std::sqrt(VelocityX * VelocityX + Down * Down)) < Epsilon)
			{
				DrawTurn = 0.0f;
				EndAction(0);
			}
			break;
		default:
			break;
		}
	}

	// Its missile, its dwarves, its closing in.

	void FBattleship::MissileSteps()
	{
		const Simulation::FSprite& Hatch = *SpriteAt(MissileHatch);
		const auto Plays = [this](int32 Pose)
		{
			if (Sequence.OnEntry(2, true))
			{
				ChangeSprite(MissileHatch, Pose);
			}
		};
		if (Sequence.OnEntry(0, true))
		{
			SpeakOf(BattleshipSound::Missile);
		}
		switch (Sequence.Steps()[1])
		{
		case 0:
			Plays(HatchOpening);
			if (Hatch.MainTrackTurnedBack())
			{
				NextStep();
			}
			break;
		case 1:
			Plays(HatchOpen);
			if (Bounds == 0)
			{
				if (const std::optional<std::array<float, 2>> Mouth = SpriteCorner(MissileHatch, HatchBox, 0))
				{
					// Flown, it sets off backward, and is harder to strike down.
					Bounds = 1;
					if (FRefinedShot* Missile =
						LaunchShot(BattleshipShot::Missile, *Mouth, {Flown() ? -FacingX : FacingX, 0.0f}))
					{
						Missile->SetDurability(Flown() ? 2.0f : 0.3f);
						Missile->ReflectOffGuards();
					}
				}
			}
			if (0x3C < Sequence.Ages()[1])
			{
				NextStep();
			}
			break;
		case 2:
			Plays(HatchClosing);
			if (Hatch.MainTrackTurnedBack())
			{
				EndAction(0);
			}
			break;
		default:
			break;
		}
	}

	void FBattleship::SendDwarvesSteps()
	{
		switch (Sequence.Steps()[1])
		{
		case 0:
			if (CaptainOrders(BattleshipCaptainAction::Order))
			{
				FrontHatch.Send();
				RearHatch.Send();
				NextStep();
			}
			break;
		case 1:
			if (RearHatch.State() == 0 && FrontHatch.State() == 0)
			{
				EndAction(0);
			}
			break;
		default:
			break;
		}
	}

	void FBattleship::CloseInSteps()
	{
		float& Down = Body.Ground.VerticalVelocity;
		Down = Kept(Down, 0.9f);
		switch (Sequence.Steps()[1])
		{
		case 0:
			if (Engaged != nullptr)
			{
				VelocityX = Parameters.Float(Parameter::CloseInGain) * FacingX + VelocityX;
				HoldSpeed(Parameters.Float(Parameter::CloseInSpeed));
				if (Parameters.Float(Parameter::CloseInReach) <= DistanceAcrossTo(Engaged->Body.Motion.Position[0]))
				{
					break;
				}
			}
			NextStep();
			break;
		case 1:
		{
			VelocityX = Ease(VelocityX, 0.1f);
			if (std::fabs(VelocityX) < 1.0f && 10 < Sequence.Ages()[1])
			{
				// Stopped, its speeds' signs kept.
				const float Speed = std::sqrt(VelocityX * VelocityX + Down * Down);
				const float Inverse = Epsilon <= Speed ? 1.0f / Speed : 0.0f;
				VelocityX = VelocityX * Inverse * 0.0f;
				Down = Down * Inverse * 0.0f;
				EndAction(0);
			}
			break;
		}
		default:
			break;
		}
	}

	// Its ways flown.

	bool FBattleship::ChooseFlown()
	{
		// Missiles until its flamethrower is down; then its thunder, its shield's round and four missiles, over and
		// over.
		Combat::FWeightedChoices Out;
		if (!bOwnWays)
		{
			Out.Add(BattleshipAction::Missile, 0xFFFF);
		}
		else
		{
			switch (FlownChoices % 6)
			{
			case 0:
				Out.Add(BattleshipAction::ThunderShots, 0x4CCC);
				break;
			case 1:
				Out.Add(BattleshipAction::ShieldRound, 0x4CCC);
				break;
			default:
				Out.Add(BattleshipAction::Missile, 0x6666);
				break;
			}
		}
		Request(static_cast<uint16>(PickOf(Random, Out)));
		++FlownChoices;
		return true;
	}

	void FBattleship::FlyToward(float Across, float Down)
	{
		if (Objects == nullptr)
		{
			return;
		}
		const FStageCameraTask& Camera = Objects->Camera();
		const FStageCameraBounds& Stage = Objects->Stage().Bounds;
		const float Left = Camera.Left();
		const float X = NearerX(Body.Motion.Position[0], Left + (Camera.Right() - Left) * Across);
		EaseToward({X, Stage.Top + (Stage.Bottom - Stage.Top) * Down + 200.0f}, 0.1f, 6.0f);
	}

	void FBattleship::ThunderShotsSteps()
	{
		// Held at the view's edge, it shows its sign, then sweeps its thunder to and fro across her a while.
		FlyToward(0.95f, 0.5f);
		const int32 Time = static_cast<int32>(Parameters.Float(Parameter::ThunderTime));
		switch (Sequence.Steps()[1])
		{
		case 0:
			if (Sequence.OnEntry(1, true))
			{
				RaiseSign(Time + 80);
			}
			if (80 < Sequence.Ages()[1])
			{
				NextStep();
			}
			break;
		case 1:
		{
			const uint32 Age = Sequence.Ages()[1];
			if (static_cast<uint32>(Time) < Age)
			{
				Sequence.SetStep(1, 2);
			}
			if (Age % static_cast<uint32>(static_cast<int32>(Parameters.Float(Parameter::ThunderInterval))) != 0)
			{
				break;
			}
			// Its aim swings 60 degrees either side of her and back over each loop.
			const float Loop = std::fmod(static_cast<float>(Age) / Parameters.Float(Parameter::ThunderLoop), 1.0f);
			float Swing = static_cast<float>(std::fmod(static_cast<double>(Loop * 360.0f), 240.0));
			if (120.0f < Swing)
			{
				Swing = 120.0f - (Swing + -120.0f);
			}
			const FRefinedObject* Player = Objects != nullptr ? Objects->Player() : nullptr;
			std::array<float, 2> Way = Player != nullptr ? UnitWayTo(Player->Body.Motion.Position)
				: std::array<float, 2>{};
			Simulation::TurnPoint(GameQuarterSine(), (Swing + -60.0f) * RadiansPerDegree, Way[0], Way[1]);
			if (FRefinedShot* Thunder = LaunchShot(BattleshipShot::ThunderShot, LightningPoint, Way))
			{
				Thunder->SetLookPose(10003, 0x4B);
				const float Speed = Parameters.Float(Parameter::ThunderSpeed);
				Thunder->SetStartSpeed(Speed);
				Thunder->SetTopSpeed(Speed);
				const float Scale = Parameters.Float(Parameter::ThunderScale);
				Thunder->Rescale({Scale, Scale});
				Thunder->SetFade(-300);
			}
			break;
		}
		case 2:
			if (60 < Sequence.Ages()[1])
			{
				EndAction(0);
			}
			break;
		default:
			break;
		}
	}

	void FBattleship::ShieldRoundSteps()
	{
		switch (Sequence.Steps()[1])
		{
		case 0:
			// Its shield raised at the view's edge.
			if (Sequence.OnEntry(1, true))
			{
				RaiseShield();
				if (Shield != nullptr)
				{
					const float Scale = Parameters.Float(Parameter::RoundShieldScale);
					Shield->Rescale({Scale, Scale});
				}
			}
			FlyToward(1.0f, 0.5f);
			if (0x78 < Sequence.Ages()[1])
			{
				NextStep();
			}
			break;
		case 1:
		{
			// Twice round an ellipse about the view.
			const int32 Time = static_cast<int32>(Parameters.Float(Parameter::RoundTime));
			const float Turned =
				static_cast<float>(Sequence.Ages()[1]) / static_cast<float>(Time) * 360.0f * RadiansPerDegree;
			const std::array<float, 2> Way = Simulation::TableWay(GameQuarterSine(), Turned);
			FlyToward((Parameters.Float(Parameter::RoundAcross) * Way[0] + 1.0f) * 0.5f,
				(Parameters.Float(Parameter::RoundDown) * Way[1] + 1.0f) * 0.5f);
			if (static_cast<uint32>(Time * 2) < Sequence.Ages()[1])
			{
				NextStep();
			}
			break;
		}
		case 2:
			// Its shield let go, it slows to a stop.
			if (Sequence.OnEntry(1, true) && Shield != nullptr)
			{
				Shield->ExpireIn(20);
			}
			DampSpeed(0.8f, 0.0f);
			if (std::sqrt(VelocityX * VelocityX + Body.Ground.VerticalVelocity * Body.Ground.VerticalVelocity) < 1.0f)
			{
				VelocityX = 0.0f;
				Body.Ground.VerticalVelocity = 0.0f;
				EndAction(0);
			}
			break;
		default:
			break;
		}
	}

	void FBattleship::ShotLoosed(FRefinedShot& Shot)
	{
		// Flown, its missiles pass through the stage's floors.
		if (Flown() && Shot.Kind() == BattleshipShot::Missile)
		{
			Shot.PassFloors();
		}
	}

	void FBattleship::DressShot(int32 Kind, FShotLook& Look)
	{
		const auto Own = [this, &Look]()
		{
			Look = FShotLook{};
			Look.Animations = &Animations;
		};
		switch (Kind)
		{
		case BattleshipShot::Bomb:
			Own();
			Look.bEndsInCommonEffects = true;
			Look.Poses[3] = 0xC3;
			Look.Poses[4] = 7;
			Look.Poses[7] = 3;
			Look.StruckAttack = Look.LandedAttack = 0x19;
			break;
		case BattleshipShot::StruckBomb:
			Own();
			Look.bEndsInCommonEffects = true;
			Look.Poses[3] = 0xC3;
			Look.Poses[4] = 7;
			Look.Poses[7] = 3;
			break;
		case BattleshipShot::Missile:
			Own();
			Look.bEndsInCommonEffects = true;
			Look.Poses[2] = 0xBD;
			Look.Poses[3] = 0xBE;
			Look.Poses[4] = 7;
			Look.Poses[7] = 3;
			Look.ReflectKind = BattleshipShot::Missile;
			Look.StartSpeed = 0.0f;
			break;
		case BattleshipShot::Shield:
			Own();
			Look.Poses[3] = 0xB6;
			break;
		case BattleshipShot::Lightning:
			Own();
			Look.Poses[1] = 0xB9;
			Look.Poses[3] = 0xBA;
			Look.Poses[8] = 0xBB;
			break;
		case BattleshipShot::CannonBlast:
			Look.Poses[3] = 7;
			break;
		case BattleshipShot::PressWave:
			Look.Poses[3] = 9;
			break;
		default:
			break;
		}
	}
}
