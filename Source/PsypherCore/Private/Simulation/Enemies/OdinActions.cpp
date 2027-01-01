#include "Simulation/Enemies/Odin.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Effects/Phozons.h"
#include "Simulation/Effects/StageEffects.h"
#include "Simulation/Enemies/Creeps.h"
#include "Simulation/Enemies/Geist.h"
#include "Simulation/Enemies/Haunt.h"
#include "Simulation/Enemies/OdinParameters.h"
#include "Simulation/Math/TableSine.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Objects/StagePlaces.h"
#include "Simulation/Player/RefinedPlayer.h"
#include "Simulation/Shots/RefinedShot.h"
#include "Simulation/StageCamera.h"
#include "Text/GameTables.h"

#include <cmath>

namespace Psypher
{
	using namespace ObjectFlags;
	namespace Parameter = OdinParameter;

	namespace
	{
		/** His attacks: his mantle's swing, his jump punch falling and landed, his uppercut, his combination's three
		 * blows, his smash, his dash punch; the Balor's smash, its short and long swings, its throw and its throw kept. */
		constexpr int32 MantleAttack = 0x43B, PunchAttack = 0x43C, UpperAttack = 0x43D, SmashAttack = 0x43E,
			DashAttack = 0x43F, ComboAttacks[] = {0x440, 0x441, 0x442}, BalorSmashAttack = 0x447,
			ShortSwingAttack = 0x448, LongSwingAttack = 0x449, ThrowAttack = 0x44A, KeepAttack = 0x44B;
		/** His jump punch's after-images' colour. */
		constexpr uint32 PunchImageColour = 0xC0FF2020u;
		/** The box his blows and shots come from; the box the Balor's wind rides. */
		constexpr uint32 ShotBox = 3, BalorBox = 0x10;
		/** The pose event of his strikes. */
		constexpr uint32 StrikeEvent = 1u << 5;
		/** His soul magic's flash about his hands as he chants. */
		constexpr int32 SoulFlash = 0x77;
		/** How far his phozons are drawn from, and the player near enough to give them up as he draws. */
		constexpr int32 DrawingReach = 2500;
		constexpr float EmitWithin = 650.0f;
		/** The frame's mark that he is not drawing phozons in, which his request raises. */
		constexpr uint32 NotAbsorbing = 1u << 21;
		/** A share of hit points this near nothing is none. */
		constexpr float NoShare = 1.1920929e-07f;
	}

	void FOdin::ClassAction(uint16 Number)
	{
		constexpr uint32 Level = 1;
		const auto Frames = [this](std::size_t Index) { return static_cast<int32>(Parameters.Float(Index)); };
		switch (Number)
		{
		case OdinAction::QuickMove:
		case OdinAction::QuickMoveBack:
		{
			const bool bBack = Number == OdinAction::QuickMoveBack;
			if (QuickMove(Parameters.Float(Parameter::QuickSpeed), Level, bBack ? 0xB : 7, bBack ? 0xC : 8,
				bBack ? 0xD : 9, bBack ? 0xE : 10, Point, Frames(Parameter::QuickImageEvery),
				Frames(Parameter::QuickImageFrames), Frames(Parameter::QuickImageFade), bBack))
			{
				EndAction(0);
			}
			return;
		}
		case OdinAction::Mantle:
			MantleAction(false);
			return;
		case OdinAction::MantlePunch:
			MantleAction(true);
			return;
		case OdinAction::JumpPunch:
		{
			if (Sequence.OnEntry(0, true))
			{
				PunchWait = Frames(Parameter::PunchWait);
			}
			const int32 Hang = static_cast<int32>(Shortened(Parameter::PunchHang));
			if (JumpPunchSteps(Level, 1.5f, static_cast<uint32>(Hang)))
			{
				EndAction(0);
			}
			if (ShotPointPosed())
			{
				if (const auto Corner = BoxCorner(ShotBox, 0))
				{
					LandingWaves(*Corner, Frames(Parameter::PunchWaves));
				}
			}
			return;
		}
		case OdinAction::Uppercut:
			if (UppercutSteps(Level, 1.0f, static_cast<int32>(Shortened(Parameter::UpperWindUp))))
			{
				EndAction(0);
			}
			return;
		case OdinAction::Combo:
			ComboAction();
			return;
		case OdinAction::Smash:
			if (SmashSteps(Level, 1.0f, static_cast<int32>(Shortened(Parameter::SmashWindUp)), true))
			{
				EndAction(0);
			}
			return;
		case OdinAction::DashPunch:
			DashPunchAction();
			return;
		case OdinAction::Magic:
			MagicAction(false);
			return;
		case OdinAction::ChosenMagic:
			MagicAction(true);
			return;
		case OdinAction::Absorb:
			DrawInPhozons();
			return;
		case OdinAction::TakeBalor:
			TakeBalorAction(true);
			return;
		case OdinAction::PutBalorAway:
			TakeBalorAction(false);
			return;
		case OdinAction::BalorSmash:
			AttackId = BalorSmashAttack;
			if (BalorSmashSteps(Level))
			{
				EndAction(0);
			}
			return;
		case OdinAction::LongSwing:
		case OdinAction::ShortSwing:
		{
			const bool bLong = Number == OdinAction::LongSwing;
			if (Sequence.OnEntry(0, true))
			{
				SwingWait = Frames(bLong ? Parameter::LongSwingWait : Parameter::ShortSwingWait);
			}
			const bool bDone = bLong
				? SwingSteps(Level, Parameters.Float(Parameter::LongSwingPull), 0x7A, Frames(Parameter::LongSwingLeast),
					Frames(Parameter::LongSwingMost), LongSwingAttack)
				: SwingSteps(Level, Parameters.Float(Parameter::ShortSwingPull), 0x77, Frames(Parameter::ShortSwingLeast),
					Frames(Parameter::ShortSwingMost), ShortSwingAttack);
			if (bDone)
			{
				EndAction(0);
			}
			return;
		}
		case OdinAction::BalorThrow:
			BalorThrowAction();
			return;
		case OdinAction::BalorKeep:
			BalorKeepAction();
			return;
		case OdinAction::ThrowBall:
			ThrowBallAction();
			return;
		case OdinAction::Drop:
			DropAction();
			return;
		case OdinAction::DoubleSmash:
			TwoStrikes(false);
			return;
		case OdinAction::SmashUppercut:
			TwoStrikes(true);
			return;
		case OdinAction::Pose:
			PoseAction();
			return;
		default:
			return;
		}
	}

	void FOdin::MantleAction(bool bThenPunch)
	{
		constexpr uint32 Level = 1, Inner = 2;
		// His mantle swung ahead, or (his target behind him) about first; then, as he follows with his jump punch, that
		// once it has struck.
		int32 WindUp = 0x29;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (!bThenPunch)
			{
				Sequence.SetStep(Level, Engaged != nullptr && NotFacing(Engaged) ? 1 : 2);
				return;
			}
			if (Sequence.OnEntry(Level, true) && Engaged != nullptr && NotFacing(Engaged))
			{
				Sequence.SetStep(Level, 1);
				return;
			}
			break;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				FacingX = -FacingX;
			}
			WindUp = 0x2A;
			break;
		case 2:
			if (!bThenPunch)
			{
				break;
			}
			if (JumpPunchSteps(Inner, 1.8f, 7))
			{
				EndAction(0);
			}
			if (ShotPointPosed())
			{
				if (const auto Corner = BoxCorner(ShotBox, 0))
				{
					LandingWaves(*Corner, static_cast<int32>(Parameters.Float(Parameter::PunchWaves)));
				}
			}
			return;
		default:
			return;
		}
		AttackId = MantleAttack;
		if (!AttackSequence(Parameters.Float(Parameter::MantleRate), Parameters.Float(Parameter::MantleSpeed), 0.5f,
			Inner, WindUp, 0x2B, 0x2C, -1, static_cast<int32>(Parameters.Float(Parameter::MantleFrames)), false))
		{
			return;
		}
		if (bThenPunch && (Body.Motion.ContactFlags & Contact::Struck) != 0)
		{
			Sequence.SetStep(Level, 2);
			return;
		}
		EndAction(0);
	}

	bool FOdin::JumpPunchSteps(uint32 Level, float Rate, uint32 HangFrames)
	{
		ObjectFlags[0] |= Object::OwnMotion;
		const auto Next = [this, Level]
		{
			Sequence.SetStep(Level, static_cast<uint16>(Sequence.Steps()[Level] + 1));
		};
		const auto Strikes = [this] { return (BodyEvents.Flags & StrikeEvent) != 0; };
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// Crouched, at its pace, until it springs.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x32);
			}
			ObjectFlags[0] |= Object::NoPush;
			AnimationRate = Rate;
			if (Strikes())
			{
				Next();
			}
			return false;
		case 1:
			// Up and ahead, slowing, until he stops rising.
			if (Sequence.OnEntry(Level, true))
			{
				VelocityX = Parameters.Float(Parameter::PunchAcross) * FacingX;
				Body.Ground.VerticalVelocity = -Parameters.Float(Parameter::PunchUp);
			}
			ObjectFlags[0] |= Object::NoPush;
			VelocityX = Ease(VelocityX, Parameters.Float(Parameter::PunchSlowingX), Parameters.Float(Parameter::PunchLeastX));
			Body.Ground.VerticalVelocity = Ease(Body.Ground.VerticalVelocity, Parameters.Float(Parameter::PunchSlowingY));
			if (!(Body.Ground.VerticalVelocity < 0.0f))
			{
				Next();
			}
			return false;
		case 2:
			// Hung in the air a while.
			ObjectFlags[0] |= Object::NoPush | Object::TwentyFour;
			if (HangFrames < Sequence.Ages()[Level])
			{
				Next();
			}
			return false;
		case 3:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x33);
			}
			ObjectFlags[0] |= Object::NoPush;
			VelocityX = Ease(VelocityX, Parameters.Float(Parameter::PunchSlowingX));
			Body.Ground.VerticalVelocity = Ease(Body.Ground.VerticalVelocity, Parameters.Float(Parameter::PunchSlowingY));
			if (Strikes())
			{
				Next();
			}
			return false;
		case 4:
			// Down ahead at his fall's speed, leaving after-images, until he lands.
			if (Sequence.OnEntry(Level, true))
			{
				const float Across = FacingX * 1.5f;
				const float Length = std::sqrt(Across * Across + 1.0f);
				if (NoShare <= Length)
				{
					const float Down = Parameters.Float(Parameter::PunchFall) / Length;
					VelocityX = Across * Down;
					Body.Ground.VerticalVelocity = Down;
				}
				else
				{
					VelocityX = 0.0f;
					Body.Ground.VerticalVelocity = 0.0f;
				}
			}
			ObjectFlags[0] |= Object::NoPush;
			AttackId = PunchAttack;
			RaiseAfterImage(Sequence.Ages()[Level], static_cast<int32>(Parameters.Float(Parameter::PunchImageEvery)),
				static_cast<int32>(Parameters.Float(Parameter::PunchImageFrames)),
				static_cast<int32>(Parameters.Float(Parameter::PunchImageFade)), PunchImageColour);
			if (Grounded())
			{
				Next();
			}
			return false;
		case 5:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x34);
				VelocityX = 0.0f;
				Body.Ground.VerticalVelocity = 0.0f;
				if (Objects != nullptr)
				{
					Objects->Camera().Sequence.Shake.QueuePreset(ECameraShakeAxis::Vertical, 2);
				}
			}
			AttackId = PunchAttack;
			if (AnimationEnded())
			{
				Next();
			}
			return false;
		case 6:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x35);
			}
			return AnimationEnded();
		default:
			return false;
		}
	}

	void FOdin::LandingWaves(std::array<float, 2> Place, int32 Count)
	{
		// The shock where he lands, and waves either way, each further and later.
		LaunchGroundShot(OdinShot::Shock, Place, {FacingX, 0.0f}, 0, 1.0f, Place[1], 320.0f);
		if (0 < Count)
		{
			const int32 Every = Parameters.Int(Parameter::WaveEvery);
			const float Apart = static_cast<float>(Parameters.Int(Parameter::WaveApart));
			const float Step = Parameters.Float(Parameter::WaveStep);
			LaunchGroundRow(OdinShot::ShockWave, Place, Apart, Step, 1.0f, 0.0f, Count, 0, Every, 1);
			LaunchGroundRow(OdinShot::ShockWave, Place, -Apart, Step, 1.0f, 0.0f, Count, 0, Every, 1);
		}
	}

	bool FOdin::UppercutSteps(uint32 Level, float Rate, int32 WindUpFrames)
	{
		AttackId = UpperAttack;
		if (AttackSequence(Rate, Parameters.Float(Parameter::UpperSpeed), 0.5f, Level, 0x2D, 0x36, 0x37, WindUpFrames, -1,
			true))
		{
			return true;
		}
		if (!ShotPointPosed())
		{
			return false;
		}
		const auto Corner = BoxCorner(ShotBox, 0);
		if (!Corner)
		{
			return false;
		}
		// Waves up ahead along his rising fist, each further and later.
		std::array<float, 2> Way = {FacingX, -1.75f};
		const float Length = std::sqrt(FacingX * FacingX + 3.0625f);
		if (NoShare <= Length)
		{
			const float Apart = Parameters.Float(Parameter::UpperWaveApart) / Length;
			Way = {FacingX * Apart, Apart * -1.75f};
		}
		else
		{
			Way = {0.0f, 0.0f};
		}
		const int32 Count = static_cast<int32>(Parameters.Float(Parameter::UpperWaves));
		const int32 Every = static_cast<int32>(Parameters.Float(Parameter::UpperWaveEvery));
		int32 Delay = 0;
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const float At = static_cast<float>(Index);
			const std::array<float, 2> Place = {At * Way[0] + (*Corner)[0] + FacingX * -60.0f, At * Way[1] + (*Corner)[1]};
			LaunchShot(OdinShot::UpperWave, Place, Way, Delay);
			Delay += Every;
		}
		Shake(17.5f, 0.7f, 35);
		return false;
	}

	void FOdin::ComboAction()
	{
		constexpr uint32 Level = 1, Inner = 2;
		const uint16 Step = Sequence.Steps()[Level];
		bool bDone = false;
		switch (Step)
		{
		case 0:
			AttackId = ComboAttacks[0];
			bDone = AttackSequence(1.0f, Parameters.Float(Parameter::Combo1Speed), 0.5f, Inner, 0x2D, 0x39, -1,
				static_cast<int32>(Shortened(Parameter::ComboWindUp)), -1, false);
			break;
		case 1:
			AttackId = ComboAttacks[1];
			bDone = AttackSequence(1.0f, Parameters.Float(Parameter::Combo2Speed), 0.5f, Inner, -1, 0x3A, -1, -1, -1,
				false);
			break;
		case 2:
			AttackId = ComboAttacks[2];
			if (AttackSequence(1.0f, Parameters.Float(Parameter::Combo3Speed), 0.5f, Inner, -1, 0x3B, 0x3C, -1, -1, false))
			{
				EndAction(0);
			}
			return;
		default:
			return;
		}
		if (bDone)
		{
			Sequence.SetStep(Level, static_cast<uint16>(Step + 1));
		}
	}

	bool FOdin::SmashSteps(uint32 Level, float Rate, int32 WindUpFrames, bool bRecovery)
	{
		AttackId = SmashAttack;
		if (AttackSequence(Rate, Parameters.Float(Parameter::DoubleSmashSpeed), 0.5f, Level, 0x3D, 0x3E,
			bRecovery ? 0x3F : -1, WindUpFrames, -1, true))
		{
			return true;
		}
		if (ShotPointPosed())
		{
			if (const auto Corner = BoxCorner(ShotBox, 0))
			{
				SmashWaves(*Corner, static_cast<int32>(Parameters.Float(Parameter::SmashWaves)));
				Shake(17.5f, 0.91f, 72);
			}
		}
		return false;
	}

	void FOdin::SmashWaves(std::array<float, 2> Place, int32 Count)
	{
		// The shock where he strikes, and a row of waves ahead, each further and later.
		LaunchGroundShot(OdinShot::Shock, Place, {FacingX, 0.0f}, 0, 1.0f, Place[1], 320.0f);
		if (0 < Count)
		{
			LaunchGroundRow(OdinShot::ShockWave, Place, static_cast<float>(Parameters.Int(Parameter::WaveApart)) * FacingX,
				Parameters.Float(Parameter::WaveStep), 1.0f, 0.0f, Count, Parameters.Int(Parameter::WaveFirst),
				Parameters.Int(Parameter::WaveEvery), 1);
		}
	}

	void FOdin::DashPunchAction()
	{
		if (Sequence.OnEntry(0, true))
		{
			Shake(5.5f, 0.92f, 60);
		}
		const int32 WindUp = static_cast<int32>(Shortened(Parameter::DashWindUp));
		// His target behind him, he stops short.
		if (Engaged != nullptr && NotFacing(Engaged))
		{
			bChargeHalted = true;
		}
		if (Charge(Parameters.Float(Parameter::DashSpeed), 0.0f, 0.0f, Parameters.Float(Parameter::DashSlowing), 1.0f, 1,
			0x40, 0x41, 0x42, Point, WindUp, DashAttack, -1, false, false))
		{
			EndAction(0);
		}
	}

	void FOdin::MagicAction(bool bChosen)
	{
		if (!bChosen && Sequence.OnEntry(0, true))
		{
			MagicWait = static_cast<int32>(Parameters.Float(Parameter::MagicWait));
		}
		int32 Chant = 60;
		switch (MagicKind)
		{
		case 0:
			Chant = Parameters.Int(Parameter::BeamChant);
			break;
		case 1:
			Chant = Parameters.Int(Parameter::SoulChant);
			break;
		case 2:
			Chant = Parameters.Int(Parameter::SummonChant);
			break;
		case 3:
			Chant = Parameters.Int(Parameter::VolleyChant);
			break;
		case 4:
			Chant = Parameters.Int(Parameter::StraightChant);
			break;
		default:
			break;
		}
		std::array<int32, 3> Poses = {0x43, 0x45, 0x46};
		if (!bChosen && static_cast<uint32>(MagicKind - 1) < 2)
		{
			// His soul magic and his summons: their own poses, and flashes about his hands as the chant begins.
			Poses = {0x47, 0x48, 0x49};
			const uint32 Age = Sequence.Ages()[0];
			if (Age < 10 && Age % 5 == 0)
			{
				const std::optional<FStrikeBox> Hands = PlacedZone(1);
				FStageEffect* Flash = Hands ? RaiseCommonEffect(SoulFlash) : nullptr;
				if (Flash != nullptr)
				{
					Flash->Place = PointIn(*Hands);
					Flash->Direction = {FacingX, 0.0f};
					const float Scale = Parameters.Float(Parameter::SoulScale);
					Flash->Scale = {Scale, Scale};
					Flash->PlayFrames = static_cast<int32>(Parameters.Float(Parameter::SoulFrames));
					Flash->Layer = 49u < Random.Next() % 100u ? 4 : 2;
				}
			}
		}
		// His release ends as his hand first carries its box.
		bReleaseAtShotPoint = true;
		if (CastSequence(MagicKind, Poses[0], -1, Chant, Poses[1], -1, Poses[2]))
		{
			EndAction(0);
		}
	}

	void FOdin::DrawInPhozons()
	{
		constexpr uint32 Level = 1;
		ObjectFlags[1] |= 1u << 25;
		switch (Sequence.Steps()[Level])
		{
		case 0:
		{
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(0x87);
				if (Objects != nullptr)
				{
					Objects->Phozons().AddAbsorber(*this);
				}
			}
			ObjectFlags[1] &= ~NotAbsorbing;
			AbsorbingReach = DrawingReach;
			if (AbsorbDone(Sequence.Ages()[Level]))
			{
				if (Objects != nullptr)
				{
					Objects->Phozons().RemoveAbsorber(*this);
				}
				Sequence.SetStep(Level, 1);
			}
			// The player near him gives up phozons as he draws.
			FRefinedObject* const Player = Objects != nullptr ? Objects->Player() : nullptr;
			if (Player != nullptr && StagePlaces::Distance(Player->Body.Motion.Position, Body.Motion.Position,
				StagePlaces::EMeasure::Straight) < EmitWithin)
			{
				if (FRefinedPlayer* const AsPlayer = Player->AsPlayer())
				{
					AsPlayer->EmitPhozon(static_cast<int32>(Sequence.Ages()[0]), 60, 20);
				}
			}
			return;
		}
		case 1:
			if (PlayToEnd(Level + 1, 0x88))
			{
				EndAction(0);
			}
			return;
		default:
			return;
		}
	}

	void FOdin::TakeBalorAction(bool bTake)
	{
		BalorFrame();
		if (TakeStrikeEvent())
		{
			if (bTake)
			{
				Shake(18.0f, 0.87f, 72);
			}
			else
			{
				Shake(17.5f, 0.7f, 20);
			}
		}
		if (!PlayToEnd(1, bTake ? 0x8B : 0x8C))
		{
			return;
		}
		if (bTake)
		{
			BalorWait = static_cast<int32>(Parameters.Float(Parameter::BalorHeld));
			SwingWait = static_cast<int32>(Parameters.Float(Parameter::ShortSwingWait));
			bBalor = true;
		}
		else
		{
			BalorWait = static_cast<int32>(Parameters.Float(Parameter::BalorWait));
			bBalor = false;
		}
		EndAction(0);
	}

	bool FOdin::BalorSmashSteps(uint32 Level)
	{
		if (AttackSequence(1.0f, 0.0f, 0.5f, Level, 0x74, 0x75, 0x76,
			static_cast<int32>(Shortened(Parameter::BalorSmashWindUp)), -1, false))
		{
			return true;
		}
		if (!ShotPointPosed())
		{
			return false;
		}
		const auto Corner = BoxCorner(ShotBox, 0);
		if (!Corner)
		{
			return false;
		}
		// Landing at the end of a swing, it shakes all the harder and sends waves ahead.
		switch (Action())
		{
		case OdinAction::LongSwing:
			Shake(19.0f, 0.88f, 60);
			SmashWaves(*Corner, static_cast<int32>(Parameters.Float(Parameter::BalorLongWaves)));
			break;
		case OdinAction::ShortSwing:
			Shake(17.0f, 0.88f, 60);
			SmashWaves(*Corner, static_cast<int32>(Parameters.Float(Parameter::BalorShortWaves)));
			break;
		default:
			Shake(16.0f, 0.88f, 60);
			break;
		}
		return false;
	}

	bool FOdin::SwingSteps(uint32 Level, float Pull, int32 Pose, int32 Least, int32 Most, int32 SwingAttack)
	{
		BalorFrame();
		switch (Sequence.Steps()[Level])
		{
		case 0:
		{
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(Pose);
			}
			AttackId = SwingAttack;
			// After its least frames, it comes down once its target is near; after its most, regardless.
			bool bFar = true;
			if (static_cast<uint32>(Least) < Sequence.Ages()[Level] && Engaged != nullptr && Engaged->CanBeTargeted())
			{
				bFar = Parameters.Float(Parameter::RangeShort) <= DistanceAcrossTo(Engaged->Body.Motion.Position[0]);
			}
			if ((!bFar || static_cast<uint32>(Most) < Sequence.Ages()[Level]) && InEventWindow(5, 6))
			{
				Sequence.SetStep(Level, 1);
			}
			// All are drawn toward the Balor as it swings.
			if (const auto Corner = BoxCorner(ShotBox, 0); Corner && Objects != nullptr)
			{
				FForceZone Zone;
				Zone.Point = *Corner;
				Zone.Power = Pull;
				Zone.Area = FStrikeBox{};
				Zone.Owner = this;
				Objects->AddForceZone(Zone);
			}
			return false;
		}
		case 1:
			AttackId = BalorSmashAttack;
			return BalorSmashSteps(Level + 1);
		default:
			return false;
		}
	}

	void FOdin::BalorThrowAction()
	{
		if (Sequence.OnEntry(0, true))
		{
			ThrowShakes = 0;
		}
		BalorFrame();
		AttackId = ThrowAttack;
		if (AttackSequence(1.0f, 0.0f, 0.5f, 1, 0x7D, 0x7E, 0x7F, static_cast<int32>(Shortened(Parameter::ThrowWindUp)),
			static_cast<int32>(Parameters.Float(Parameter::ThrowRecovery)), false))
		{
			EndAction(0);
		}
		// The Balor hits the ground as it is drawn back; flung, it shakes the ground three times, each less.
		if (BodySprite.Animation == 0x7F)
		{
			if (TakeStrikeEvent())
			{
				Shake(6.0f, 0.9f, 60);
			}
			return;
		}
		if (BodySprite.Animation != 0x7E || 2 < ThrowShakes || !TakeStrikeEvent())
		{
			return;
		}
		switch (ThrowShakes)
		{
		case 0:
			Shake(17.5f, 0.7f, 20);
			break;
		case 1:
			Shake(6.0f, 0.9f, 60);
			break;
		default:
			Shake(3.0f, 0.9f, 30);
			break;
		}
		++ThrowShakes;
	}

	void FOdin::BalorKeepAction()
	{
		constexpr uint32 Level = 1;
		BalorFrame();
		const auto Next = [this] { Sequence.SetStep(Level, static_cast<uint16>(Sequence.Steps()[Level] + 1)); };
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// Swung back.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x7D);
			}
			if (BodySprite.MainTrackTurnedBack() || (BodyEvents.Flags & StrikeEvent) != 0)
			{
				Next();
			}
			return;
		case 1:
			if (Shortened(Parameter::KeepWindUp) < static_cast<float>(Sequence.Ages()[Level]))
			{
				Next();
			}
			return;
		case 2:
			// Flung out.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x82);
			}
			if (TakeStrikeEvent())
			{
				Shake(17.5f, 0.7f, 20);
			}
			AttackId = KeepAttack;
			if (60.0f < static_cast<float>(Sequence.Ages()[Level]))
			{
				Next();
			}
			return;
		case 3:
		{
			// Held out in its wind, drawing all ahead toward it, for its frames.
			std::array<float, 2> Place = Body.Motion.Position;
			if (const auto Corner = BoxCorner(BalorBox, 0))
			{
				Place = *Corner;
				if (Objects != nullptr)
				{
					FForceZone Zone;
					Zone.Point = Place;
					Zone.Power = Parameters.Float(Parameter::KeepPull);
					Zone.Area = PlacedZone(0).value_or(FStrikeBox{});
					Zone.Owner = this;
					Objects->AddForceZone(Zone);
				}
			}
			if (Sequence.OnEntry(Level, true))
			{
				if (Wind != nullptr)
				{
					Wind->Vanish();
				}
				Wind = LaunchShot(OdinShot::Wind, Place, {FacingX, 0.0f}, 0);
			}
			if (Wind != nullptr)
			{
				Wind->Body.Motion.Position = Place;
			}
			if (static_cast<uint32>(Parameters.Float(Parameter::KeepFrames)) < Sequence.Ages()[Level])
			{
				if (Wind != nullptr)
				{
					Wind->Vanish();
				}
				Next();
			}
			return;
		}
		case 4:
			// Drawn back in.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x83);
			}
			if (TakeStrikeEvent())
			{
				Shake(12.0f, 0.87f, 60);
			}
			if (AnimationEnded())
			{
				EndAction(0);
			}
			return;
		default:
			return;
		}
	}

	void FOdin::ThrowBallAction()
	{
		if (AttackSequence(1.0f, 0.0f, 0.5f, 1, 0x7D, 0x85, 0x86, static_cast<int32>(Parameters.Float(Parameter::BallWindUp)),
			static_cast<int32>(Parameters.Float(Parameter::BallRecovery)), false))
		{
			EndAction(0);
		}
		// The ball flung off ahead, the Balor's handle left: it is put away.
		if (ShotPointPosed())
		{
			if (const auto Corner = BoxCorner(ShotBox, 0))
			{
				LaunchShot(OdinShot::Ball, *Corner, {FacingX, 0.0f}, 0);
				BalorWait = static_cast<int32>(Parameters.Float(Parameter::BalorWait));
				bBalor = false;
			}
		}
		if (BodySprite.Animation == 0x85 && TakeStrikeEvent())
		{
			Shake(17.5f, 0.7f, 20);
		}
	}

	void FOdin::DropAction()
	{
		ObjectFlags[1] |= 1u << 25;
		// Down onto his target from above the view's edge behind it; with none, where he stands.
		std::array<float, 2> Goal = Body.Motion.Position;
		if (Engaged != nullptr && Objects != nullptr)
		{
			Goal[0] = SideOf(Body.Motion.Position[0], Engaged->Body.Motion.Position[0]) <= 0.0f
				? Objects->Camera().Left() - 100.0f : Objects->Camera().Right() + 100.0f;
		}
		Goal[1] = Body.Ground.Contact.Position[1];
		if (DropAttack(static_cast<float>(Parameters.Int(Parameter::DropSpeed)), 1, MapAnimation(10016),
			MapAnimation(10017), MapAnimation(10018), MapAnimation(10020), Goal, -1, -1,
			static_cast<uint32>(Parameters.Int(Parameter::DropWait)), -1))
		{
			EndAction(0);
		}
	}

	void FOdin::TwoStrikes(bool bUppercut)
	{
		constexpr uint32 Level = 1, Inner = 2;
		switch (Sequence.Steps()[Level])
		{
		case 0:
		{
			// His smash, the longer-held when another follows.
			const float WindUp = Shortened(Parameter::SmashWindUp);
			const int32 Frames = bUppercut ? static_cast<int32>(WindUp)
				: static_cast<int32>(static_cast<float>(static_cast<int32>(WindUp)) * 1.2f);
			if (SmashSteps(Inner, 1.0f, Frames, !bUppercut))
			{
				Sequence.SetStep(Level, 1);
			}
			return;
		}
		case 1:
		{
			// Then his uppercut quickly, or a second smash quicker still.
			bool bDone = false;
			if (bUppercut)
			{
				bDone = UppercutSteps(Inner, 1.3f, 5);
			}
			else
			{
				const float WindUp = Shortened(Parameter::SmashWindUp);
				bDone = SmashSteps(Inner, 1.2f, static_cast<int32>(static_cast<float>(static_cast<int32>(WindUp)) * 0.0f),
					true);
			}
			if (bDone)
			{
				EndAction(0);
			}
			return;
		}
		default:
			return;
		}
	}

	void FOdin::PoseAction()
	{
		constexpr uint32 Level = 1;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			ChangeAnimation(0x2D);
			if (BodySprite.MainTrackTurnedBack())
			{
				Sequence.SetStep(Level, 1);
			}
			return;
		case 1:
			if (PlayToEnd(Level + 1, 0x2E))
			{
				EndAction(0);
			}
			return;
		default:
			return;
		}
	}

	bool FOdin::CastSpell(uint32 Level, int32 Spell)
	{
		switch (Spell)
		{
		case 0:
			return BeamSpell(Level);
		case 1:
			return SoulSpell(Level);
		case 2:
			return SummonSpell(Level);
		case 3:
			return VolleySpell(Level);
		case 4:
			return StraightSpell(Level);
		default:
			return true;
		}
	}

	std::array<float, 2> FOdin::WayAhead(float Degrees) const
	{
		const std::array<float, 2> Way = Simulation::TableWay(GameQuarterSine(), Degrees * 0.017453292f);
		return {Way[0] * FacingX, Way[1]};
	}

	bool FOdin::BeamSpell(uint32 Level)
	{
		const uint32 Age = Sequence.Ages()[Level];
		if (static_cast<uint32>(Parameters.Int(Parameter::BeamFrames)) < Age)
		{
			return true;
		}
		if (static_cast<uint32>(Parameters.Int(Parameter::BeamLoosing)) < Age
			|| Age % static_cast<uint32>(Parameters.Int(Parameter::BeamEvery)) != 0)
		{
			return false;
		}
		// A beam from his hand, any way from behind him over to ahead.
		if (const auto Corner = BoxCorner(ShotBox, 0))
		{
			std::array<float, 2> Way = {-1.0f, 0.0f};
			const float Turn = Combat::RandomBetween(Random, -10.0f, 190.0f);
			Simulation::TurnPoint(GameQuarterSine(), Turn * 0.017453292f, Way[0], Way[1]);
			LaunchShot(OdinShot::Beam, *Corner, Way, 0);
		}
		return false;
	}

	bool FOdin::SoulSpell(uint32 Level)
	{
		const uint32 Age = Sequence.Ages()[Level];
		if (static_cast<uint32>(static_cast<int64>(Parameters.Float(Parameter::SoulFrames))) < Age)
		{
			return true;
		}
		if (static_cast<uint32>(static_cast<int64>(Parameters.Float(Parameter::SoulLoosing))) < Age
			|| Age % static_cast<uint32>(static_cast<int32>(Parameters.Float(Parameter::SoulEvery))) != 0)
		{
			return false;
		}
		// A soul bullet ahead, up to 80 degrees up or down.
		if (const auto Corner = BoxCorner(ShotBox, 0))
		{
			LaunchShot(OdinShot::SoulBullet, *Corner, WayAhead(Combat::RandomBetween(Random, -80.0f, 80.0f)), 0);
		}
		return false;
	}

	void FOdin::SummonBeside(int32 SummonType, int32 SummonVariant, float Across, int32 Mode)
	{
		if (Objects == nullptr)
		{
			return;
		}
		const std::array<float, 2> Place = {Across, Body.Motion.Position[1]};
		if (FRefinedEnemy* Summoned = Objects->Summon(SummonType, SummonVariant, *this, Place, FacingX))
		{
			Summoned->EnterFromViewEdge(0.0f < FacingX ? 1.0f : 0.0f, Mode);
		}
	}

	bool FOdin::SummonSpell(uint32 Level)
	{
		const uint32 Age = Sequence.Ages()[Level];
		if (static_cast<uint32>(Parameters.Int(Parameter::SummonFrames)) < Age)
		{
			return true;
		}
		if (static_cast<uint32>(Parameters.Int(Parameter::SummonCalling)) < Age
			|| Age % static_cast<uint32>(Parameters.Int(Parameter::SummonEvery)) != 0)
		{
			return false;
		}
		const float X = Body.Motion.Position[0];
		// At his last gauge, three creeps behind and ahead of him and a geist behind.
		if (std::fabs(HitPointShare()) < NoShare)
		{
			float Offset = static_cast<float>(static_cast<int32>(FacingX * -300.0f));
			for (int32 Index = 0; Index < 3; ++Index)
			{
				if (Index != 0)
				{
					Offset = static_cast<float>(static_cast<int32>(FacingX * 500.0f + Offset));
				}
				const float Across = Offset + X;
				SummonBeside(FCreeps::Type, static_cast<int32>(Random.Next() & 1u), Across, 1);
			}
			SummonBeside(FGeist::Type, 0, FacingX * -250.0f + X, 6);
		}
		// Two haunts ahead.
		SummonBeside(FHaunt::Type, 0, X + FacingX * 250.0f, 6);
		SummonBeside(FHaunt::Type, 0, FacingX * 500.0f + X, 6);
		return false;
	}

	bool FOdin::VolleySpell(uint32 Level)
	{
		const uint32 Age = Sequence.Ages()[Level];
		switch (Sequence.Steps()[Level])
		{
		case 0:
		{
			// A fan of shots ahead, one after another; low on hit points, the fan again the other way.
			const int32 From = Parameters.Int(Parameter::VolleyFrom);
			const int32 To = Parameters.Int(Parameter::VolleyTo);
			const int32 Shots = Parameters.Int(Parameter::VolleyShots);
			if (const auto Corner = BoxCorner(ShotBox, 0))
			{
				const float Step = static_cast<float>(To - From) / static_cast<float>(Shots);
				const int32 Count = Parameters.Int(Parameter::VolleyShots);
				const int32 Every = Parameters.Int(Parameter::VolleyEvery);
				const auto Degrees = [Step, From](int32 Index)
				{
					return static_cast<float>(Index) * Step + static_cast<float>(From);
				};
				for (int32 Index = 0; Index < Count; ++Index)
				{
					LaunchShot(OdinShot::Volley, *Corner, WayAhead(Degrees(Index)), Every * Index);
				}
				if (HitPointShare() <= Parameters.Float(Parameter::MoreMagicFromShare))
				{
					for (int32 Index = 0; Index < Count; ++Index)
					{
						LaunchShot(OdinShot::Volley, *Corner, WayAhead(Degrees(Count - 1 - Index)),
							Every * Count + Every * Index);
					}
				}
			}
			Sequence.SetStep(Level, 1);
			return false;
		}
		case 1:
			return static_cast<uint32>(Parameters.Int(Parameter::VolleyFrames)) < Age;
		default:
			return false;
		}
	}

	bool FOdin::StraightSpell(uint32 Level)
	{
		const uint16 Step = Sequence.Steps()[Level];
		if (Step == 2)
		{
			return static_cast<uint32>(Parameters.Int(Parameter::StraightFrames)) < Sequence.Ages()[Level];
		}
		if (2 < Step)
		{
			return false;
		}
		// Two bursts of shots straight ahead at their angles, a few more when low on hit points.
		if (Sequence.OnEntry(Level, true))
		{
			const int32 Angle = Parameters.Int(Step == 0 ? Parameter::StraightAngle1 : Parameter::StraightAngle2);
			if (const auto Corner = BoxCorner(ShotBox, 0))
			{
				const int32 Shots = Parameters.Int(Parameter::StraightShots);
				const int32 Count = Parameters.Float(Parameter::MoreMagicFromShare) < HitPointShare() ? Shots : Shots + 2;
				for (int32 Index = 0; Index < Count; ++Index)
				{
					const float Degrees = Combat::RandomBetween(Random, -3.0f, 3.0f) + static_cast<float>(Angle);
					LaunchShot(OdinShot::Straight, *Corner, WayAhead(Degrees), Parameters.Int(Parameter::StraightEvery) * Index);
				}
			}
		}
		if (static_cast<uint32>(Parameters.Int(Parameter::StraightBurstEvery)) < Sequence.Ages()[Level])
		{
			Sequence.SetStep(Level, static_cast<uint16>(Step + 1));
		}
		return false;
	}

	bool FOdin::CounterStep(uint32 Level)
	{
		if (!bBalor)
		{
			AttackId = MantleAttack;
			return AttackSequence(Parameters.Float(Parameter::MantleRate), Parameters.Float(Parameter::MantleSpeed), 0.5f,
				Level, 0x29, 0x2B, 0x2C, -1, static_cast<int32>(Parameters.Float(Parameter::MantleFrames)), false);
		}
		AttackId = BalorSmashAttack;
		return BalorSmashSteps(Level);
	}
}
