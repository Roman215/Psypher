#include "Simulation/Enemies/Battleship.h"

#include "Presentation/DisplayList.h"
#include "Presentation/RefinedSpritePlacement.h"
#include "Presentation/SpriteSubmission.h"
#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Effects/StageEffects.h"
#include "Simulation/Enemies/BattleshipParameters.h"
#include "Simulation/Enemies/Dwarf.h"
#include "Simulation/Enemies/GyroDwarf.h"
#include "Simulation/Math/TableArctangent.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/RefinedPlayer.h"
#include "Simulation/Shots/RefinedShot.h"

#include <algorithm>
#include <cmath>

namespace Psypher
{
	using namespace ObjectFlags;
	namespace Parameter = BattleshipParameter;

	namespace
	{
		constexpr float Epsilon = 1.1920929e-07f;
		/** The cannon's line and marker: a piece of the line, the marker as it aims and once it has. */
		constexpr int32 LinePiece = 0x131, MarkerAiming = 0x129, MarkerSet = 0x12A;
		constexpr int32 LineLayer = 6;
		/** A hatch's or muzzle's box. */
		constexpr uint32 MouthBox = 3;

		/** Its launcher's poses: still, opening, sending one off; its hatch opening for its flamethrower. */
		constexpr int32 LauncherStill = 0x22, LauncherOpening = 0x23, LauncherSending = 0x24, HatchForFlames = 0x29;
		/** Its balloons' poses: whole (a burst's the next), shaken (one of two, two further on for a burst's); the one
		 * ahead's this much further on. */
		constexpr int32 BalloonStill = 0x41, BalloonShaken = 0x44, FrontBalloonPoses = 0xB;
		/** What a gyro dwarf it sends out holds: one of the five mandragoras. */
		constexpr int32 Mandragoras[] = {0xF9, 0xF5, 0xF6, 0xF7, 0xF8};

		/** Its cannon's pose over its whole sweep, the time it lies level at; its poses winding up and firing, by how far
		 * it is raised (past the last, the lowest's). */
		constexpr int32 CannonSweep = 0x56;
		constexpr float CannonLevel = 22.0f, CannonLowest = 52.0f, CannonSweepDegrees = 135.0f;
		constexpr int32 WindUps[] = {0x59, 0x5D, 0x62, 0x67, 0x6C, 0x71, 0x76, 0x7B, 0x80, 0x85};
		constexpr int32 Firings[] = {0x5A, 0x5E, 0x63, 0x68, 0x6D, 0x72, 0x77, 0x7C, 0x81, 0x86};

		/** A value brought toward another by a share of the way, no more than a most at once. */
		float Approach(float Value, float Goal, float Share, float Most)
		{
			if (Value == Goal)
			{
				return Value;
			}
			float Step = (Goal - Value) * Share;
			if (Step <= 0.0f)
			{
				if (Step < -Most)
				{
					Step = -Most;
				}
			}
			else if (Most < Step)
			{
				Step = Most;
			}
			return Step + Value;
		}
	}

	void FBattleship::RunOwnTasks()
	{
		FRefinedEnemy::RunOwnTasks();
		if (!bFitted || bTasksHeld)
		{
			return;
		}
		const auto Run = [](FFitting& Fitting, auto&& Step)
		{
			Fitting.Sequence.Update([&](ESequencePhase Phase)
			{
				if (Phase == ESequencePhase::Step)
				{
					Step();
				}
				return true;
			});
		};
		Run(GyroHatch, [this] { GyroHatchStep(); });
		Run(RearHatch, [this] { DwarfHatchStep(RearHatch, true); });
		Run(FrontHatch, [this] { DwarfHatchStep(FrontHatch, false); });
		Run(RearBalloon, [this] { BalloonStep(RearBalloon, 0); });
		Run(FrontBalloon, [this] { BalloonStep(FrontBalloon, FrontBalloonPoses); });
		Run(Cannon, [this] { CannonStep(); });
	}

	void FBattleship::GyroHatchStep()
	{
		if (GyroHatch.State() != 2)
		{
			return;
		}
		FTaskSequence& Steps = GyroHatch.Sequence;
		Simulation::FSprite& Launcher = *SpriteAt(GyroHatch.Sprite);
		switch (Steps.Steps()[1])
		{
		case 0:
			// Opening, until its pose may be cut short.
			if (Steps.OnEntry(1, true))
			{
				SetSprite(GyroHatch.Sprite, LauncherOpening);
			}
			else if (static_cast<float>(SpriteEventTime(Launcher, 0)) < Launcher.Time)
			{
				Steps.SetStep(1, 1);
			}
			break;
		case 1:
			if (Steps.OnEntry(1, true))
			{
				// A gyro dwarf sent off, each of three holding a mandragora at its own height.
				SetSprite(GyroHatch.Sprite, LauncherSending);
				const std::array<float, 2> Mouth =
					SpriteCorner(GyroHatch.Sprite, MouthBox, 0).value_or(std::array<float, 2>{});
				FRefinedEnemy* Sent = Objects != nullptr
					? Objects->MakeActor(FGyroDwarf::Type, 0, *this, Mouth, FacingX) : nullptr;
				const int32 Which = Combat::RandomBelow(Random, 5);
				if (Sent != nullptr)
				{
					static_cast<FGyroDwarf*>(Sent)->SetElevation(static_cast<int32>(GyroHatch.Count % 3u));
					Sent->Body.Drops.Items.push_back({Mandragoras[Which], 0, 1});
				}
				++GyroHatch.Count;
			}
			if ((Launcher.Flags & Simulation::SpriteFlags::Marked) != 0)
			{
				ChangeSprite(GyroHatch.Sprite, LauncherStill);
				if (2 < GyroHatch.Count)
				{
					GyroHatch.Set(0);
				}
				Steps.SetStep(1, 0);
			}
			break;
		default:
			break;
		}
	}

	void FBattleship::DwarfHatchStep(FDwarfHatch& Hatch, bool bOpensAlone)
	{
		FTaskSequence& Steps = Hatch.Sequence;
		Simulation::FSprite& Sprite = *SpriteAt(Hatch.Sprite);
		if (Hatch.State() == 3 && bOpensAlone)
		{
			// Opening for what comes up out of it.
			if (Steps.OnEntry(2, true))
			{
				SetSprite(Hatch.Sprite, HatchForFlames);
			}
			else if ((Sprite.Flags & Simulation::SpriteFlags::Marked) != 0)
			{
				Hatch.Set(0);
			}
			return;
		}
		if (Hatch.State() != 2 || Steps.Steps()[1] != 0)
		{
			return;
		}
		if (Steps.OnEntry(1, true))
		{
			Hatch.bSent = false;
		}
		int32 Pose = Hatch.Pose;
		if (0 <= Hatch.OtherPose && Random.Next() % 100u < 50u)
		{
			Pose = Hatch.OtherPose;
		}
		if (Steps.OnEntry(2, true))
		{
			SetSprite(Hatch.Sprite, Pose);
		}
		else if ((Sprite.Flags & Simulation::SpriteFlags::Marked) != 0)
		{
			if (Hatch.Count < 2)
			{
				Steps.SetStep(1, 0);
			}
			else
			{
				Hatch.Set(0);
			}
		}
		Sprite.Pose();
		if (Hatch.bSent)
		{
			return;
		}
		if (const std::optional<std::array<float, 2>> Mouth = SpriteCorner(Hatch.Sprite, MouthBox, 0))
		{
			if (Objects != nullptr)
			{
				Objects->MakeActor(FDwarf::Type, DwarfVariant, *this, *Mouth, FacingX * Hatch.Side);
			}
			++Hatch.Count;
			Hatch.bSent = true;
		}
	}

	void FBattleship::BalloonStep(FFitting& Balloon, int32 Offset)
	{
		FTaskSequence& Steps = Balloon.Sequence;
		const bool bShaken = Balloon.State() == 3;
		if ((Balloon.State() != 2 && !bShaken) || Steps.Steps()[1] != 0)
		{
			return;
		}
		// Shaken, one of two poses by a draw; then still until it is shaken anew.
		const int32 Burst = static_cast<int32>(Balloon.Count);
		int32 Pose = Burst + BalloonStill;
		if (bShaken)
		{
			const int32 Other = Random.Next() % 100u < 50u ? 1 : 0;
			Pose = (Other | Burst * 2) + BalloonShaken;
		}
		if (Steps.OnEntry(2, true))
		{
			SetSprite(Balloon.Sprite, Pose + Offset);
		}
		else if ((SpriteAt(Balloon.Sprite)->Flags & Simulation::SpriteFlags::Marked) != 0)
		{
			Balloon.Set(bShaken ? 2 : 3);
		}
	}

	// Its cannon.

	void FBattleship::CannonStep()
	{
		switch (Cannon.State())
		{
		case 1:
			CannonHeld();
			break;
		case 2:
			CannonTrained();
			break;
		default:
			break;
		}
	}

	void FBattleship::CannonHeld()
	{
		// While the ship turns it is brought level, then takes up where it was.
		Simulation::FSprite& Sprite = *SpriteAt(Cannon.Sprite);
		if (Cannon.Sequence.OnEntry(0, true))
		{
			constexpr int16 FadeFrames = 30;
			Cannon.Line.Sprite.ColourTargets[0] = {255, 255, 255, 0};
			Cannon.Line.Sprite.ColourFades[0] = FadeFrames;
			SetMarker(-1);
			SetSprite(Cannon.Sprite, CannonSweep, Cannon.Time + -0.1f);
			Cannon.Time = CannonLevel;
		}
		if (Sprite.Time != CannonLevel)
		{
			SetSprite(Cannon.Sprite, CannonSweep,
				Approach(Sprite.Time, CannonLevel, Parameters.Float(Parameter::CannonFollow), 1.0f));
		}
		if (Action() != ObjectAction::Turn)
		{
			Cannon.Set(Cannon.KeptState);
		}
	}

	void FBattleship::TrainCannon(std::array<float, 2> From, const FRefinedObject& At)
	{
		std::array<float, 2> Goal = At.DamageCentre();
		Goal[0] = NearerX(Body.Motion.Position[0], Goal[0]);
		// The floor under its target; a Mercedes ahead and far enough, herself, up to a height above it.
		constexpr int32 MercedesVariant = 2;
		constexpr float Below = 100000.0f, Reach = 400.0f, Highest = -300.0f;
		if (At.IsPlayer() && At.Variant == MercedesVariant && LiesAhead(Goal[0])
			&& Parameters.Float(Parameter::CannonAirReach) < DistanceAcrossTo(Goal[0]))
		{
			const float Across = Goal[0] - From[0], Down = Goal[1] - From[1];
			const float Length = std::sqrt(Across * Across + Down * Down);
			if (Length < Reach)
			{
				std::array<float, 2> Way{};
				if (Epsilon <= Length)
				{
					Way = {Across * (Reach / Length), Down * (Reach / Length)};
				}
				Goal = {From[0] + Way[0], From[1] + Way[1]};
			}
			Goal[1] = std::max(Goal[1], From[1] + Highest);
		}
		else
		{
			Goal[1] = FloorHeightAt({Goal[0], Below});
		}
		// Brought nearer it, so much at most at once, and held within its range ahead.
		constexpr float Share = 0.05f, MostStep = 50.0f;
		std::array<float, 2> Aim{NearerX(Body.Motion.Position[0], Cannon.Aim[0]), Cannon.Aim[1]};
		if (Aim != Goal)
		{
			std::array<float, 2> Off{(Aim[0] - Goal[0]) * Share, (Aim[1] - Goal[1]) * Share};
			const float Length = std::sqrt(Off[0] * Off[0] + Off[1] * Off[1]);
			if (MostStep < Length)
			{
				const float Inverse = 1.0f / Length;
				Off = {Off[0] * Inverse * MostStep, Off[1] * Inverse * MostStep};
			}
			Aim = {Aim[0] - Off[0], Aim[1] - Off[1]};
		}
		const float X = Body.Motion.Position[0];
		const float Nearest = Parameters.Float(Parameter::CannonNearest);
		const float Furthest = Parameters.Float(Parameter::CannonFurthest);
		const float Low = FacingX <= 0.0f ? X - Furthest : X + Nearest;
		const float High = FacingX <= 0.0f ? X - Nearest : X + Furthest;
		Cannon.Aim = {Low <= Aim[0] ? std::min(High, Aim[0]) : Low, Aim[1]};
	}

	void FBattleship::CannonTrained()
	{
		FTaskSequence& Steps = Cannon.Sequence;
		Simulation::FSprite& Sprite = *SpriteAt(Cannon.Sprite);
		const std::array<float, 2> From = SpritePlaces[static_cast<std::size_t>(Cannon.Sprite)];
		const auto NextCannonStep = [&Steps] { Steps.SetStep(1, static_cast<uint16>(Steps.Steps()[1] + 1)); };
		if (Steps.Steps()[1] != 0)
		{
			Cannon.bStepsItself = true;
		}
		// It fires only while the ship idles, raises its shield, looses its missile or closes in.
		const uint16 Number = Action();
		const bool bMayFire = Number == ObjectAction::Idle || Number == BattleshipAction::RaiseShield
			|| Number == BattleshipAction::Missile || Number == BattleshipAction::CloseIn;
		ShadeCannonLine(Engaged != nullptr && bMayFire);
		if (Engaged == nullptr || !bMayFire)
		{
			return;
		}
		const uint32 Age = Steps.Ages()[1];
		if (Steps.Steps()[1] == 0)
		{
			TrainCannon(From, *Engaged);
		}
		switch (Steps.Steps()[1])
		{
		case 0:
		{
			// It is raised or lowered toward its aim.
			const float Off = Cannon.Aim[0] - From[0];
			const float Across = FacingX < 0.0f ? -Off : Off;
			const float Angle = static_cast<float>(Simulation::TableArctangent(Cannon.Aim[1] - From[1], Across))
				* 9.58738e-05f * 57.295776f;
			float Raised = 0.0f;
			if (-45.0f <= Angle)
			{
				Raised = 90.0f < Angle ? CannonSweepDegrees : Angle + 45.0f;
			}
			float Goal = ((CannonSweepDegrees - Raised) / CannonSweepDegrees) * CannonLowest + -2.0f;
			Goal = 0.0f <= Goal ? std::min(CannonLowest, Goal) : 0.0f;
			const float Time = Sprite.Time;
			if (Steps.OnEntry(1, true))
			{
				PlaySound(BattleshipSound::CannonTrained);
				if (FStageEffect* Line = RaiseOwnEffect(0xC0))
				{
					Line->PlayFrames = 120;
					CannonLine = Line->weak_from_this();
				}
				SetSprite(Cannon.Sprite, CannonSweep, Cannon.Time + -0.1f);
				SetMarker(MarkerAiming);
			}
			else
			{
				const float Next = Approach(Time, Goal, Parameters.Float(Parameter::CannonFollow), 1.0f);
				SetSprite(Cannon.Sprite, CannonSweep, Next);
				Cannon.Time = Next;
			}
			if (0x78 < Age)
			{
				SetMarker(MarkerSet);
				NextCannonStep();
			}
			break;
		}
		case 1:
		{
			if (Steps.OnEntry(1, true))
			{
				Cannon.Pose = Sprite.Tracks.empty() ? 0 : Sprite.Tracks[0].Start + Sprite.Tracks[0].Key;
				Cannon.Time = Sprite.Time;
			}
			if (Steps.OnEntry(2, true))
			{
				const uint32 Pose = static_cast<uint32>(Cannon.Pose);
				SetSprite(Cannon.Sprite, Pose < std::size(WindUps) ? WindUps[Pose] : WindUps[0]);
			}
			if (0x39 < Age)
			{
				NextCannonStep();
			}
			break;
		}
		case 2:
		{
			if (Steps.OnEntry(1, true))
			{
				FireCannon();
			}
			if (Steps.OnEntry(2, true))
			{
				SetSprite(Cannon.Sprite, Cannon.Pose < static_cast<int32>(std::size(Firings))
					? Firings[Cannon.Pose] : Firings[0]);
			}
			const uint32 Wait = static_cast<uint32>(static_cast<int64>(Parameters.Float(Parameter::CannonBlastWait)));
			if (Age <= Wait)
			{
				break;
			}
			// What it fired bursts where it aimed: on the ground a row either side, or about it in the air.
			if (Objects != nullptr)
			{
				Objects->Camera().Sequence.Shake.QueuePreset(ECameraShakeAxis::Vertical, 0);
			}
			if (FRefinedShot* Blast = LaunchShot(BattleshipShot::CannonBlast, Cannon.Aim, {FacingX, 0.0f}))
			{
				const float Scale = Parameters.Float(Parameter::CannonMainScale);
				Blast->Rescale({Scale, Scale});
			}
			constexpr float Below = 100000.0f;
			const float Floor = FloorHeightAt({Cannon.Aim[0], Below});
			if (50.0f <= Floor - Cannon.Aim[1])
			{
				BurstInAir(Cannon.Aim);
			}
			else
			{
				const float Apart = Parameters.Float(Parameter::CannonBlastApart);
				const int32 Count = static_cast<int32>(Parameters.Float(Parameter::CannonBlasts));
				const int32 Time = static_cast<int32>(Parameters.Float(Parameter::CannonBlastTime));
				const float Scale = Parameters.Float(Parameter::CannonScale);
				const float ScaleStep = Parameters.Float(Parameter::CannonScaleStep);
				LaunchGroundRow(BattleshipShot::CannonBlast, Cannon.Aim, Apart, Below, Scale, ScaleStep, Count, 0, Time, 1);
				LaunchGroundRow(BattleshipShot::CannonBlast, Cannon.Aim, -Apart, Below, Scale, ScaleStep, Count, 0, Time,
					1);
			}
			NextCannonStep();
			break;
		}
		case 3:
			if (static_cast<uint32>(static_cast<int64>(Parameters.Float(Parameter::CannonWait))) < Age)
			{
				Cannon.Set(2);
			}
			break;
		default:
			break;
		}
	}

	void FBattleship::SetMarker(int32 Animation)
	{
		if (0 <= Animation)
		{
			PlayAimSprite(Cannon.Marker, Animation);
		}
		else
		{
			Cannon.Marker.Sprite.Animation = -1;
		}
	}

	void FBattleship::PlayAimSprite(FAimSprite& Aim, int32 Animation)
	{
		Aim.Sprite.Set = &Animations;
		Aim.Sprite.Priority = LineLayer;
		Aim.Sprite.Flags |= Simulation::SpriteFlags::Playing;
		SetRefinedSpritePose(Aim.Sprite, Animation, 0.0f, &Aim.Events);
	}

	void FBattleship::ShadeCannonLine(bool bMayFire)
	{
		Simulation::FSprite& Line = Cannon.Line.Sprite;
		if (Line.Set == nullptr)
		{
			PlayAimSprite(Cannon.Line, LinePiece);
			Line.Colours[0].A = 0;
		}
		// Its shot away, or kept from firing, it fades out; else in.
		constexpr int32 Pace = 10;
		constexpr uint32 ShownAfter = 30;
		const bool bShotAway = 2 < Cannon.Sequence.Steps()[1] && ShownAfter < Cannon.Sequence.Ages()[1];
		const int32 Was = Line.Colours[0].A;
		const uint8 Now = static_cast<uint8>(std::clamp(!bMayFire || bShotAway ? Was - Pace : Was + Pace, 0, 255));
		Line.Colours[0] = Line.ColourTargets[0] = {255, 255, 255, Now};
		Line.ColourFades[0] = 0;
		Simulation::FSprite& Marker = Cannon.Marker.Sprite;
		Marker.Colours[0] = Marker.ColourTargets[0] = {255, 255, 255, bMayFire ? uint8{255} : Now};
	}

	void FBattleship::FinalPass()
	{
		FRefinedEnemy::FinalPass();
		if (LogicHeld())
		{
			return;
		}
		const bool bMuted = Objects != nullptr && Objects->Mutes(*this);
		for (FAimSprite* Aim : {&Cannon.Marker, &Cannon.Line})
		{
			if (bMuted)
			{
				Aim->Voice.Mute();
			}
			else if (Aim->Sprite.Set != nullptr && 0 <= Aim->Sprite.Animation)
			{
				FSpriteSoundFrame Heard;
				Heard.PlaceSounds = true;
				Aim->Voice.Step(Objects != nullptr ? Objects->Sounds() : nullptr, Aim->Sprite, &Aim->Events, Heard);
			}
		}
	}

	void FBattleship::DrawBeside(Presentation::FDisplayList& List, uint32 View, uint32 Picture)
	{
		if (!bFitted || Cannon.State() != 2 || Objects == nullptr || Cannon.Line.Sprite.Set == nullptr)
		{
			return;
		}
		const std::array<float, 2>& Mount = SpritePlaces[static_cast<std::size_t>(Cannon.Sprite)];
		const std::array<float, 2> From{Objects->NearerTheView(Mount[0]), Parameters.Float(Parameter::LineDown) + Mount[1]};
		const std::array<float, 2> To{Objects->NearerTheView(Cannon.Aim[0]), Cannon.Aim[1]};
		const std::array<float, 2> Gap{To[0] - From[0], To[1] - From[1]};
		const float Length = std::sqrt(Gap[0] * Gap[0] + Gap[1] * Gap[1]);
		const std::array<float, 2> Way = Epsilon <= Length
			? std::array<float, 2>{Gap[0] / Length, Gap[1] / Length} : std::array<float, 2>{};
		const auto Draw = [&](Simulation::FSprite& Sprite, const Presentation::FRefinedSpritePlacement& Placement)
		{
			if (Sprite.Animation < 0)
			{
				return;
			}
			Sprite.DisplayList = static_cast<int16>(View);
			Sprite.Matrix = Presentation::RefinedSpriteMatrix(Placement, Sprite.Flags);
			Sprite.Pose();
			Presentation::QueueSpriteDraws(List, Sprite, {}, Picture);
		};

		// Its pieces from a little off the cannon on, cut off a little short of where it aims.
		const float Short = Parameters.Float(Parameter::LineEnd);
		const std::array<float, 2> End{To[0] - Short * Way[0], To[1] - Short * Way[1]};
		List.Queue(View, LineLayer, 0, Presentation::FScissorItem{static_cast<uint32>(Presentation::EScissorKind::Units),
			std::min(From[0], End[0]), std::min(From[1], End[1]), std::fabs(End[0] - From[0]), std::fabs(End[1] - From[1])});
		const float Start = Parameters.Float(Parameter::LineStart), Piece = Parameters.Float(Parameter::LinePiece);
		Presentation::FRefinedSpritePlacement Placement;
		Placement.Position = {From[0] + Start * Way[0], From[1] + Start * Way[1]};
		Placement.Rotation[2] = static_cast<float>(Simulation::TableArctangent(Way[1], Way[0])) * 9.58738e-05f;
		for (float Left = Length - Start; 0.0f < Left && 0.0f < Piece; Left -= Piece)
		{
			Draw(Cannon.Line.Sprite, Placement);
			Placement.Position = {Placement.Position[0] + Piece * Way[0], Placement.Position[1] + Piece * Way[1]};
		}
		List.Queue(View, LineLayer, 0, Presentation::FScissorItem{});

		Presentation::FRefinedSpritePlacement At;
		At.Position = To;
		At.Scale = {Parameters.Float(Parameter::MarkerScale), Parameters.Float(Parameter::MarkerScale)};
		Draw(Cannon.Marker.Sprite, At);
	}

	void FBattleship::FireCannon()
	{
		// Its muzzle's flash, along its barrel, and its smoke.
		const std::array<float, 2> Muzzle = SpriteCorner(Cannon.Sprite, MouthBox, 0).value_or(std::array<float, 2>{});
		const std::array<float, 2> Ahead = SpriteCorner(Cannon.Sprite, MouthBox, 3).value_or(Muzzle);
		if (FStageEffect* Flash = RaiseOwnEffect(0xC1))
		{
			Flash->Direction[0] = 1.0f;
			Flash->Turn = static_cast<float>(Simulation::TableArctangent(Ahead[1] - Muzzle[1], Ahead[0] - Muzzle[0]))
				* 9.58738e-05f;
			Flash->Place = Muzzle;
		}
		if (Objects != nullptr)
		{
			Objects->Camera().Sequence.Shake.QueuePreset(ECameraShakeAxis::Vertical, 2);
		}
		if (FStageEffect* Smoke = RaiseCommonEffect(0x21F))
		{
			Smoke->Scale = {1.0f, 1.0f};
			Smoke->Place = Muzzle;
		}
	}

	void FBattleship::BurstInAir(std::array<float, 2> Place)
	{
		const float Apart = Parameters.Float(Parameter::CannonBlastApart);
		const int32 Time = static_cast<int32>(Parameters.Float(Parameter::CannonBlastTime));
		const float ScaleStep = Parameters.Float(Parameter::CannonScaleStep);
		float Scale = Parameters.Float(Parameter::CannonScale), Across = Apart;
		int32 Delay = Time;
		for (int32 Left = static_cast<int32>(Parameters.Float(Parameter::CannonBlasts)); Left != 0; --Left)
		{
			for (const float X : {Place[0] - Across, Across + Place[0]})
			{
				const float Faced = 0x31 < Random.Next() % 100u ? -1.0f : 1.0f;
				if (FRefinedShot* Blast = LaunchShot(BattleshipShot::CannonBlast, {X, Place[1]}, {Faced, 0.0f}, Delay))
				{
					Blast->Rescale({Scale, Scale});
				}
			}
			Delay = Delay + Time;
			Across = Across + Apart;
			Scale = Scale + ScaleStep;
		}
	}
}
