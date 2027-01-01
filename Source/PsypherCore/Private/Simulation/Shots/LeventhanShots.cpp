#include "Simulation/Shots/LeventhanShots.h"

#include "Simulation/Combat/HitRecord.h"
#include "Simulation/Enemies/Leventhan.h"
#include "Simulation/Math/TableArctangent.h"

#include <algorithm>
#include <cmath>

namespace Psypher
{
	namespace
	{
		/** The fireball's attack setting off; its burst's, and its burst's as its pose strikes. */
		constexpr int32 FireballAttack = 0x332, BurstAttack = 0x333, StrikingBurstAttack = 0x334;
		/** The keyframe event a pose raises as its strike begins. */
		constexpr uint32 StrikeEvent = 1u << 5;
		/** Leventhan's laser is drawn over the bodies. */
		constexpr int32 LaserLayer = 6;
		/** The laser's glow on the floor, and its fading as the laser goes; how far along it stands ahead of the head. */
		constexpr int32 FloorGlow = 0x4A, FloorGlowFading = 0x4B;
		constexpr float GlowAhead = 60.0f;
		/** The side no other is friendly to: every side may strike it. */
		constexpr int32 EverySidesFoe = 3;
		/** Leventhan's attacks that catch its egg back: its glide's and its tackle's. */
		constexpr int32 GlideAttack = 0x32F, TackleAttack = 0x331;
		constexpr float NoFloor = 100000.0f;
		constexpr float Epsilon = 1.1920929e-07f;
	}

	void FLeventhanFireball::ClassStep()
	{
		if (StepAction == ShotAction::Launch)
		{
			StrikeWith(FireballAttack);
		}
	}

	void FLeventhanFireball::LandedStep()
	{
		StrikeWith((BodyEvents.Flags & StrikeEvent) != 0 ? StrikingBurstAttack : BurstAttack);
		FRefinedShot::LandedStep();
	}

	FLeventhanLaserPiece::FLeventhanLaserPiece(int32 Kind, FRefinedObject& InOwner, const FShotLook& Look,
		std::array<float, 2> Place, std::array<float, 2> Direction, int32 InDelay)
		: FRefinedShot(Kind, InOwner, Look, Place, Direction, InDelay), EndingPose(Look.EndingPose)
	{
		DrawLayer = LaserLayer;
	}

	void FLeventhanLaserPiece::EndHeld()
	{
		if (0 <= EndingPose)
		{
			SetLookPose(10008, EndingPose);
		}
		Vanish();
	}

	void FLeventhanLaserPiece::FaceAlongFlight(std::array<float, 2>)
	{
		// It faces and turns along its beam's way, however it moves.
		FacingX = 0.0f <= Heading[0] ? 1.0f : -1.0f;
		DrawTurn = Simulation::VectorAngle(Heading, FacingX, DrawTurn);
	}

	FLeventhanLaser::FLeventhanLaser(int32 Kind, FRefinedObject& InOwner, const FShotLook& Look,
		std::array<float, 2> Place, std::array<float, 2> Direction, int32 InDelay)
		: FLeventhanLaserPiece(Kind, InOwner, Look, Place, Direction, InDelay)
		, Unit(Kind == LeventhanShot::LongLaser ? 200.0f : 100.0f)
	{
	}

	int32 FLeventhanLaser::PieceKind() const
	{
		return Kind() == LeventhanShot::LongLaser ? LeventhanShot::LongLaserPiece : LeventhanShot::LaserPiece;
	}

	int32 FLeventhanLaser::HeadKind() const
	{
		return Kind() == LeventhanShot::LongLaser ? LeventhanShot::LongLaserHead : LeventhanShot::LaserHead;
	}

	void FLeventhanLaser::DressShot(int32 Kind, FShotLook& Look)
	{
		// Its lengths and its head wear its own sprite set; the long beam's lengths are one of three.
		const FSpriteAnimationSet* Set = &Animations;
		Look.Sign = ERadarSign::Mark;
		switch (Kind)
		{
		case LeventhanShot::LaserPiece:
			Look.Animations = Set;
			Look.Poses[3] = 0x42;
			Look.Poses[8] = 0x43;
			Look.EndingPose = -1;
			return;
		case LeventhanShot::LaserHead:
			Look.Animations = Set;
			Look.Poses[3] = 0x44;
			Look.Poses[8] = 0x45;
			Look.EndingPose = -1;
			return;
		case LeventhanShot::LongLaserPiece:
		{
			const int32 Draw = static_cast<int32>(Random.Next() % 3u);
			Look.Animations = Set;
			Look.Poses[3] = Draw * 3 + 0x58;
			Look.Poses[8] = Draw * 3 + 0x59;
			Look.EndingPose = 0x5A;
			return;
		}
		case LeventhanShot::LongLaserHead:
			Look.Animations = Set;
			Look.Poses[3] = 0x61;
			Look.Poses[8] = 0x62;
			Look.EndingPose = 0x63;
			return;
		default:
			return;
		}
	}

	std::optional<float> FLeventhanLaser::HeadNearFloor() const
	{
		if (Head == nullptr || Heading[1] <= 0.0f)
		{
			return std::nullopt;
		}
		const std::array<float, 2>& At = Head->Body.Motion.Position;
		const float Floor = FloorHeightAt(At);
		if (NoFloor <= Floor || At[1] <= Floor - Unit)
		{
			return std::nullopt;
		}
		return Floor;
	}

	bool FLeventhanLaser::FlightEnds(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// Its head first, out along its way; on once it flies.
			if (Sequence.OnEntry(Level, true) && Head == nullptr)
			{
				Head = static_cast<FLeventhanLaserPiece*>(LaunchShot(HeadKind(), Body.Motion.Position, Heading));
			}
			if (Head != nullptr && Head->Action() == ShotAction::Flight)
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true) && Head != nullptr)
			{
				Head->TakeTime(PoseTime());
			}
			if (StretchStep(Level + 1))
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 2:
			bStretched = true;
			return false;
		default:
			return false;
		}
	}

	bool FLeventhanLaser::StretchStep(uint32 Level)
	{
		// Its length so far: its own and its head's full lengths, and its lengths' shares.
		const int32 Whole = static_cast<int32>(Unit);
		int32 Total = Whole << (Head != nullptr ? 1 : 0);
		for (const FLeventhanLaserPiece* Piece : Pieces)
		{
			if (Piece != nullptr)
			{
				Total += static_cast<int32>(static_cast<float>(Whole) * Piece->Length());
			}
		}
		if (0 < Reach && Reach <= Total)
		{
			return true;
		}
		// Its head down at the floor, it stretches no further.
		if (HeadNearFloor())
		{
			return false;
		}
		FLeventhanLaserPiece* const Last = Pieces.empty() ? nullptr : Pieces.back();
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// The newest length stretched a share a frame (from its beam's time); another once it is whole.
			if (Last == nullptr)
			{
				Sequence.SetStep(Level, 1);
				return false;
			}
			if (Sequence.OnEntry(Level, true))
			{
				Last->ReplayAt(PoseTime());
			}
			Last->SetLength(std::min(1.0f, static_cast<float>(Stretch) / Unit + Last->Length()));
			if (Last->Length() < 1.0f)
			{
				return false;
			}
			Sequence.SetStep(Level, 1);
			return false;
		case 1:
			// Another length, made at its mouth with no length yet, in time with it.
			if (Sequence.OnEntry(Level, true))
			{
				FLeventhanLaserPiece* const Piece = static_cast<FLeventhanLaserPiece*>(
					LaunchShot(PieceKind(), Body.Motion.Position, Heading));
				if (Piece != nullptr)
				{
					Piece->TakeTime(PoseTime());
					Piece->SetLength(0.0f);
				}
				Pieces.push_back(Piece);
			}
			Sequence.NextStep(Level);
			return false;
		case 2:
			// Stretched once it flies.
			if (Last == nullptr || Last->Action() == ShotAction::Flight)
			{
				Sequence.SetStep(Level, 0);
			}
			return false;
		default:
			return false;
		}
	}

	void FLeventhanLaser::DrawPass()
	{
		FRefinedShot::DrawPass();
		// Its lengths in line from a full length ahead of it, each as long as its share, then its head.
		const float Along = std::sqrt(Heading[0] * Heading[0] + Heading[1] * Heading[1]);
		const auto Step = [this, Along](float Length)
		{
			if (Along < Epsilon)
			{
				return std::array<float, 2>{0.0f, 0.0f};
			}
			const float Scale = Length / Along;
			return std::array<float, 2>{Heading[0] * Scale, Heading[1] * Scale};
		};
		std::array<float, 2> At = Body.Motion.Position;
		const std::array<float, 2> First = Step(Unit);
		At = {At[0] + First[0], At[1] + First[1]};
		for (FLeventhanLaserPiece* Piece : Pieces)
		{
			if (Piece == nullptr)
			{
				continue;
			}
			Piece->LayAt(At, Heading);
			const std::array<float, 2> Next = Step(static_cast<float>(static_cast<int32>(Unit * Piece->Length())));
			At = {At[0] + Next[0], At[1] + Next[1]};
		}
		if (Head != nullptr)
		{
			Head->LayAt(At, Heading);
		}
		// Its head down at the floor, a glow on the floor a little ahead of it.
		if (const std::optional<float> Floor = HeadNearFloor())
		{
			if (Glow == nullptr)
			{
				if (FStageEffect* Raised = RaiseOwnEffect(FloorGlow))
				{
					Glow.Hold(*Raised);
				}
			}
			if (Glow != nullptr)
			{
				Glow->Place = {Heading[0] * GlowAhead + Head->Body.Motion.Position[0], *Floor};
				Glow->Direction[0] = Heading[0];
			}
			return;
		}
		if (Glow != nullptr)
		{
			Glow->End();
			Glow.LetGo();
		}
	}

	void FLeventhanLaser::VanishStep()
	{
		if (Sequence.OnEntry(0, false))
		{
			// Its lengths and its head go with it; its glow fades.
			for (FLeventhanLaserPiece* Piece : Pieces)
			{
				if (Piece != nullptr)
				{
					Piece->Vanish();
				}
			}
			if (Head != nullptr)
			{
				Head->Vanish();
			}
			if (Glow != nullptr)
			{
				Glow->ChangeAnimation(FloorGlowFading);
			}
		}
		FRefinedShot::VanishStep();
	}

	void FLeventhanLaser::EndHeld()
	{
		for (FLeventhanLaserPiece* Piece : Pieces)
		{
			if (Piece != nullptr)
			{
				Piece->EndHeld();
			}
		}
		if (Head != nullptr)
		{
			Head->EndHeld();
		}
		FLeventhanLaserPiece::EndHeld();
	}

	void FLeventhanLaser::Forget(const FRefinedObject& Gone)
	{
		FLeventhanLaserPiece::Forget(Gone);
		for (FLeventhanLaserPiece*& Piece : Pieces)
		{
			if (Piece == &Gone)
			{
				Piece = nullptr;
			}
		}
		if (Head == &Gone)
		{
			Head = nullptr;
		}
	}

	FLeventhanEgg::FLeventhanEgg(int32 Kind, FRefinedObject& InOwner, const FShotLook& Look, std::array<float, 2> Place,
		std::array<float, 2> Direction, int32 InDelay)
		: FRefinedShot(Kind, InOwner, Look, Place, Direction, InDelay)
	{
		Group = EverySidesFoe;
	}

	bool FLeventhanEgg::TakesStrikeFrom(const FRefinedObject& Attacker) const
	{
		return &Attacker == Owner() && (Attacker.Attack() == GlideAttack || Attacker.Attack() == TackleAttack);
	}

	bool FLeventhanEgg::AdmitsStrike(FHitRecord& Hit)
	{
		// Leventhan has caught it back: it is gone, and the strike does nothing.
		FRefinedObject* const Leventhan = Owner();
		if (Hit.Attacker == Leventhan && Leventhan != nullptr && Leventhan->ObjectType == FLeventhan::Type)
		{
			static_cast<FLeventhan*>(Leventhan)->EggCaught();
			EndTask();
		}
		return false;
	}

	void FLeventhanEgg::LandedStep()
	{
		// It lies where it lands, for good.
		if (Sequence.OnEntry(0, true))
		{
			OnLanding();
		}
		PlayOut(1, Pose(10007), (KindFlags() & ShotFlag::LandsAsFlown) == 0);
	}
}
