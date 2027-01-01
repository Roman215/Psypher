#include "Simulation/Player/Cornelius.h"

#include "Simulation/Math/TableArctangent.h"
#include "Simulation/Math/TableSine.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/PlayerFlags.h"
#include "Simulation/Shots/CorneliusShots.h"
#include "Text/GameTables.h"

#include <cmath>

namespace Psypher
{
	using namespace PlayerFlags;

	namespace
	{
		namespace Parameter
		{
			/** The spark ball's scale, which lowers it from his sword's point by forty of it. */
			constexpr std::size_t SparkBallScale = 660;
			/** The frames his sword is held up before it is drawn. */
			constexpr std::size_t SaberWait = 683;
			/** The teleport: its frames, its speeds across and down, the frames before another may follow. */
			constexpr std::size_t TeleportFrames = 800, TeleportAcross = 801, TeleportDown = 802, TeleportInterval = 803;
		}

		/** The teleport's streak and trail are aimed from and to this far above his feet. */
		constexpr float TeleportRise = -50.0f;
		/** The streak's picture's length at its scale of one. */
		constexpr float StreakLength = 140.0f;
		/** The box his sword's point is posed by. */
		constexpr uint32 SwordPoint = 3;
		/** Square held longer than this, with a direction, asks his teleport. */
		constexpr int32 TeleportHold = 12;
		/** The directions of his teleport by the shortcut inputs: up, down (in the air), left, right, up-left, up-right,
		 * down-left and down-right (in the air), as degrees from ahead toward down and the direction's number. */
		struct FTeleportWay
		{
			int32 Input;
			bool bAirOnly;
			float Degrees;
			int32 Direction;
		};
		constexpr FTeleportWay TeleportWays[] = {{0x48, false, -90.0f, 3}, {0x49, true, 90.0f, 1},
			{0x4A, false, -180.0f, 2}, {0x4B, false, 0.0f, 0}, {0x44, false, -135.0f, 5}, {0x45, false, -45.0f, 4},
			{0x46, true, 135.0f, 7}, {0x47, true, 45.0f, 6}};
		/** The order their held frames are compared in. */
		constexpr int32 TeleportHeldOrder[] = {0x48, 0x49, 0x4A, 0x4B, 0x45, 0x44, 0x47, 0x46};
		/** The directions that end a teleport on the ground at once: down, down-right and down-left. */
		constexpr uint32 DownwardDirections = 0xC2u;
		/** The effect of his own body's that marks where a teleport began. */
		constexpr int32 TeleportMark = 0xAB;
		constexpr float Degree = 0.017453292f;

		ELogicalInput Logical(int32 Input)
		{
			return static_cast<ELogicalInput>(Input);
		}
	}

	void FCornelius::ShowSaber()
	{
		const bool bSeen = !HoldsForArt() && HolderObject == nullptr && (ObjectFlags[2] & ObjectFlags::Object2::Hidden) == 0
			&& (Objects == nullptr || !Objects->Paused());
		Lightning.Show(bSeen);
		if (bSeen && PoweredUp() && Objects != nullptr && Action() != PlayerAction::Idle
			&& Action() != PlayerAction::HoldingUpReward && !HoldsUpReward())
		{
			constexpr int32 Every = 5, Frames = 20, Fade = 4;
			constexpr uint32 Reddish = 0xC0FF2020u;
			RaiseAfterImage(Objects->FrameCount(), Every, Frames, Fade, Reddish, true);
		}
	}

	void FCornelius::ThirdPass()
	{
		FRefinedPlayer::ThirdPass();
		Lightning.Step(Animations, {Action() == PlayerAction::Skill, PoweredUp()});
	}

	void FCornelius::DrawPass()
	{
		FRefinedPlayer::DrawPass();
		FSaberLightning::FHeld Held{Body.Motion.Position, FacingX, BodySprite.DisplayList, {}};
		constexpr uint32 BladeBox = 5, HiltCorner = 0, PointCorner = 3;
		const auto Hilt = BoxCorner(BladeBox, HiltCorner), Point = BoxCorner(BladeBox, PointCorner);
		if (Hilt && Point)
		{
			Held.Blade = {*Hilt, *Point};
		}
		Lightning.Pose(Held);
	}

	void FCornelius::FinalPass()
	{
		FRefinedPlayer::FinalPass();
		if (Objects != nullptr && Objects->HeldForItem())
		{
			Lightning.Mute();
			return;
		}
		Lightning.Advance(Objects != nullptr ? Objects->Sounds() : nullptr);
	}

	void FCornelius::LightningSaber()
	{
		ActionFlags |= Action::Quiet;
		const uint16 Step = Sequence.Steps()[1];
		switch (Step)
		{
		case 0:
			// Drawn already, it is put away.
			Sequence.SetStep(1, PoweredUp() ? 4 : 1);
			return;
		case 1:
			// His sword held up a while.
			if (Sequence.OnEntry(1, true))
			{
				Lightning.Gather();
				SetAnimation(0x7B);
			}
			if (Sequence.Ages()[1] < static_cast<uint32>(Parameters.Int(Parameter::SaberWait)))
			{
				return;
			}
			Sequence.SetStep(1, 2);
			return;
		case 2:
			if (Sequence.OnEntry(1, true))
			{
				Lightning.Catch();
				SetAnimation(0x7C);
			}
			if (!AnimationEnded())
			{
				return;
			}
			Sequence.SetStep(1, 3);
			return;
		case 3:
			// Drawn, for the skill's frames.
			if (Sequence.OnEntry(1, true))
			{
				MakeEffect(LightningSaberEffect, SkillValue());
				SetAnimation(0x7D);
			}
			if (!AnimationEnded())
			{
				FinishSkill();
				return;
			}
			EndAction(0);
			return;
		case 4:
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(0x7E);
			}
			if (!AnimationEnded())
			{
				return;
			}
			PutSaberAway();
			EndAction(0);
			return;
		default:
			return;
		}
	}

	void FCornelius::PutSaberAway()
	{
		if (FAttachedEffect* Saber = FindEffect(LightningSaberEffect))
		{
			Saber->End();
		}
		Lightning.PutAway();
	}

	void FCornelius::ReadTeleportDirection()
	{
		TeleportDirection = -1;
		const FLogicalInputs& Inputs = *Current->Inputs;
		const int32 Square = Inputs.HeldTicks(ELogicalInput::Square);
		int32 Longest = 0;
		for (const int32 Input : TeleportHeldOrder)
		{
			const int32 Held = Inputs.HeldTicks(Logical(Input));
			if (Input == TeleportHeldOrder[0] ? -1 < Held : Longest <= Held)
			{
				Longest = Held;
			}
		}
		if (Square <= TeleportHold || Longest <= 0)
		{
			return;
		}
		const FTeleportWay* Way = nullptr;
		for (const FTeleportWay& Candidate : TeleportWays)
		{
			if (Inputs.Held(Logical(Candidate.Input)) && (!Candidate.bAirOnly || !Grounded()))
			{
				Way = &Candidate;
				break;
			}
		}
		if (Way == nullptr)
		{
			return;
		}
		// His angle turns an eighth toward the way held (half round, the way he faces decides).
		const float Now = TeleportAngle;
		float Gap = Way->Degrees - Now;
		while (Gap <= -180.0f)
		{
			Gap += 360.0f;
		}
		while (180.0f < Gap)
		{
			Gap -= 360.0f;
		}
		float Turned = Now;
		if (Gap == 180.0f)
		{
			Turned = FacingX < 0.0f ? Now + 45.0f : Now - 45.0f;
		}
		else if (Gap != 0.0f)
		{
			Turned = 0.0f < Gap ? Now + 45.0f : Now - 45.0f;
		}
		while (Turned <= -180.0f)
		{
			Turned += 360.0f;
		}
		while (180.0f < Turned)
		{
			Turned -= 360.0f;
		}
		int32 Direction = Way->Direction;
		for (const FTeleportWay& Candidate : TeleportWays)
		{
			if (Turned == Candidate.Degrees)
			{
				Direction = Candidate.Direction;
			}
		}
		TeleportDirection = Direction;
		TeleportAngle = Turned;
		Commands[CommandSlot::SideAttack].State |= Command::Triggered;
	}

	void FCornelius::Teleport(uint16 Step)
	{
		ObjectFlags[0] |= Object::NearFallStart | Object::Walking;
		const auto Next = [this, Step] { Sequence.SetStep(1, static_cast<uint16>(Step + 1)); };
		switch (Step)
		{
		case 4:
			TeleportStart = {Body.Motion.Position[0], Body.Motion.Position[1] + TeleportRise};
			Next();
			return;
		case 5:
		{
			// Where he stands is marked, and he turns along his angle.
			const std::array<float, 2> Way = Simulation::TableWay(GameQuarterSine(), TeleportAngle * Degree);
			const float Turn = Simulation::VectorAngle(Way, FacingX, DrawTurn);
			if (Sequence.OnEntry(1, true))
			{
				if (Objects != nullptr)
				{
					FStageEffect& Mark = Objects->Effects().Make(StageEffectKind::Plain);
					Mark.SetAnimation(Animations, TeleportMark);
					Mark.Place = Body.Motion.Position;
					Mark.Direction = {FacingX, 0.0f};
					Mark.Scale = DrawScale;
					Mark.Turn = Turn;
					if (IsUnseen())
					{
						Mark.Flags |= StageEffectFlags::DarkShape;
					}
				}
				FacingX = HeldDirection(FacingX);
				SetAnimation(TeleportMark);
			}
			DrawTurn = Turn;
			VelocityX = 0.0f;
			Body.Ground.VerticalVelocity = 0.0f;
			Gravity = 0.0f;
			Next();
			return;
		}
		case 6:
		{
			if (Sequence.OnEntry(1, true))
			{
				// Thrown along his angle, a streak and its trail loosed where he began, drawn out to him.
				const std::array<float, 2> Way = Simulation::TableWay(GameQuarterSine(), TeleportAngle * Degree);
				VelocityX = Way[0] * Parameters.Float(Parameter::TeleportAcross);
				Body.Ground.VerticalVelocity = Parameters.Float(Parameter::TeleportDown) * Way[1];
				TeleportStart = {Body.Motion.Position[0], Body.Motion.Position[1] + TeleportRise};
				const std::array<float, 2> Facing{FacingX, 0.0f};
				TeleportStreak = LaunchShot(CorneliusShot::TeleportStreak, TeleportStart, Facing);
				TeleportTrail = LaunchShot(CorneliusShot::TeleportTrail, TeleportStart, Facing);
			}
			DrawTurn = Simulation::VectorAngle({VelocityX, Body.Ground.VerticalVelocity}, FacingX, DrawTurn);
			Gravity = 0.0f;
			ObjectFlags[2] |= Object2::Hidden;
			const bool bDownward = static_cast<uint32>(TeleportDirection) < 8u
				&& ((DownwardDirections >> TeleportDirection) & 1u) != 0;
			if (bDownward && Grounded())
			{
				VelocityX = 0.0f;
				Body.Ground.VerticalVelocity = 0.0f;
				DrawTurn = 0.0f;
			}
			else if (Sequence.Ages()[1] < static_cast<uint32>(Parameters.Int(Parameter::TeleportFrames)))
			{
				return;
			}
			Next();
			return;
		}
		case 7:
		{
			// He reappears; square still held and a direction, he goes again.
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(0xAC);
			}
			Gravity = 0.0f;
			VelocityX = 0.0f;
			Body.Ground.VerticalVelocity = 0.0f;
			const EInputSector Toward = Sector();
			if (AnimationEnded())
			{
				if (!PoweredUp() || Toward == EInputSector::None || !bTeleportHeld || TeleportDirection == -1)
				{
					EndAction(0);
					return;
				}
				Sequence.SetStep(1, 5);
			}
			if (PoweredUp())
			{
				const int32 Before = TeleportDirection;
				if (AskCommands(false, 1u << CommandSlot::SideAttack, 4) && TeleportDirection != -1
					&& (static_cast<uint32>(Parameters.Int(Parameter::TeleportInterval)) <= Sequence.Ages()[1]
						|| Before != TeleportDirection))
				{
					Sequence.SetStep(1, 5);
				}
			}
			return;
		}
		default:
			return;
		}
	}

	void FCornelius::AimTeleportShots()
	{
		const std::array<float, 2> Here{Body.Motion.Position[0], Body.Motion.Position[1] + TeleportRise};
		const float To = Objects != nullptr ? Objects->NearerTheView(Here[0]) : Here[0];
		const float From = Objects != nullptr ? Objects->NearerTheView(TeleportStart[0]) : TeleportStart[0];
		const std::array<float, 2> Gap{To - From, Here[1] - TeleportStart[1]};
		const float Length = std::sqrt(Gap[0] * Gap[0] + Gap[1] * Gap[1]);
		std::array<float, 2> Way{0.0f, 0.0f};
		if (1.1920929e-07f <= Length)
		{
			const float Inverse = 1.0f / Length;
			Way = {Gap[0] * Inverse, Gap[1] * Inverse};
		}
		if (TeleportStreak != nullptr)
		{
			TeleportStreak->SetScale({Length / StreakLength, TeleportStreak->BodyScale()[1]});
			TeleportStreak->AimAlong(Way);
		}
		if (TeleportTrail != nullptr)
		{
			TeleportTrail->AimAlong(Way);
		}
	}

	FRefinedShot* FCornelius::LooseSparkBall(int32 Kind)
	{
		const std::array<float, 2> Place = BoxCorner(SwordPoint, 0).value_or(DamageCentre());
		FRefinedShot* Spark = LaunchShot(Kind, Place, {FacingX, 0.0f});
		if (Spark != nullptr)
		{
			Spark->Body.Motion.Position[1] = Parameters.Float(Parameter::SparkBallScale) * -40.0f
				+ Spark->Body.Motion.Position[1];
		}
		return Spark;
	}
}
