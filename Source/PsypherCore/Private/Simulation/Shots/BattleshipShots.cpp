#include "Simulation/Shots/BattleshipShots.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Combat/HitRecord.h"
#include "Simulation/Effects/StageEffects.h"
#include "Simulation/Enemies/Battleship.h"
#include "Simulation/Enemies/BattleshipParameters.h"
#include "Simulation/Math/TableArctangent.h"
#include "Simulation/Math/TableSine.h"
#include "Simulation/Objects/ActorQuery.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/RefinedSpriteEvents.h"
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
	}

	// The flame.

	FBattleshipFlame::FBattleshipFlame(int32 Kind, FRefinedObject& InOwner, const FShotLook& InLook,
		std::array<float, 2> Place, std::array<float, 2> Direction, int32 InDelay)
		: FRefinedShot(Kind, InOwner, InLook, Place, Direction, InDelay)
	{
		SetSpriteCount(4);
	}

	void FBattleshipFlame::Trail(std::array<float, 2> From)
	{
		const std::size_t Index = static_cast<std::size_t>(Newest);
		Offs[Index] = {Body.Motion.Position[0] - From[0], Body.Motion.Position[1] - From[1]};
		Ways[Index] = Heading;
		if (++Newest == Kept)
		{
			Newest = 0;
			bRound = true;
		}
	}

	void FBattleshipFlame::AnimationSet()
	{
		// Its trail's flames, each in a pair of its own: flying, and going out.
		const auto Plays = [this](int32 First)
		{
			for (int32 Index = 1; Index <= 3; ++Index)
			{
				Simulation::FSprite* Flame = SpriteAt(Index);
				const int32 Pose = First + (Index - 1) * 2;
				if (Flame != nullptr && Flame->Animation != Pose)
				{
					SetRefinedSpritePose(*Flame, Pose, 0.0f, &ExtraEvents[static_cast<std::size_t>(Index - 1)]);
				}
			}
		};
		if (BodySprite.Animation == Look().Poses[3])
		{
			Plays(0xCA);
		}
		if (BodySprite.Animation == Look().Poses[8])
		{
			Plays(0xCB);
		}
	}

	void FBattleshipFlame::SyncSprites()
	{
		FRefinedShot::SyncSprites();
		const FRefinedObject* Mount = Owner();
		if (Mount == nullptr || (!bRound && Newest == 0))
		{
			return;
		}
		// Each flame of its trail where it was so many frames before, as far back as it remembers.
		const int32 Apart = static_cast<int32>(Parameters.Float(Parameter::FlameDelay));
		const auto Ago = [this](int32 Frames)
		{
			const int32 Remembered = bRound ? Kept - 1 : Newest - 1;
			return static_cast<std::size_t>((Newest - 1 - std::min(Frames, Remembered) + Kept) % Kept);
		};
		const std::array<float, 2>& From = Mount->Body.Motion.Position;
		const float Faced = Ways[Ago(Apart * 2)][0];
		for (int32 Index = 1; Index <= 3; ++Index)
		{
			const std::size_t Then = Ago(Apart * Index);
			const std::array<float, 2>& Way = Ways[Then];
			const bool bMirrored = (Index == 3 ? Way[0] : Faced) <= 0.0f;
			const float Turned = Simulation::VectorAngle(Way, bMirrored ? -1.0f : 1.0f, 0.0f);
			PlaceExtraSprite(*SpriteAt(Index), {From[0] + Offs[Then][0], From[1] + Offs[Then][1]}, Turned, bMirrored);
		}
	}

	// The bombs.

	void FBattleshipBomb::ActionChanging(uint16 Next)
	{
		FRefinedShot::ActionChanging(Next);
		if (Action() != ShotAction::Flight)
		{
			return;
		}
		// Its flight over, it bursts larger, facing either way.
		const float Size = Parameters.Float(Parameter::BombLandScale);
		const float More = static_cast<float>(Random.Next() & 0x7FFFu) / 32767.0f * -0.2f + 0.2f;
		FacingX = Random.Next() % 100u < 50u ? -1.0f : 1.0f;
		DrawScale = {More + Size, More + Size};
	}

	void FBattleshipBomb::AfterSteps()
	{
		if (Action() == ShotAction::Flight)
		{
			DrawTurn = Turning + DrawTurn;
		}
	}

	bool FBattleshipBomb::Reflect()
	{
		const bool bBack = Random.Next() % 100u < 50u;
		const std::array<float, 2> Way{Parameters.Float(Parameter::StruckBombAcross) * (bBack ? -1.0f : 1.0f),
			Parameters.Float(Parameter::StruckBombUp)};
		FRefinedShot* Back = LaunchAsOwner(BattleshipShot::StruckBomb, Body.Motion.Position, Way);
		if (Back == nullptr)
		{
			return true;
		}
		Back->SetStartSpeed(std::sqrt(Way[0] * Way[0] + Way[1] * Way[1]));
		Back->Group = 1;
		float Each = Parameters.Float(Parameter::StruckBombTurn) * RadiansPerDegree;
		if (Random.Next() % 100u < 50u)
		{
			Each = -Each;
		}
		static_cast<FBattleshipBomb*>(Back)->Spin(Each);
		return true;
	}

	bool FBattleshipBomb::MayHurt(const FHitRecord& Hit) const
	{
		return Kind() != BattleshipShot::StruckBomb || Hit.Target == nullptr || Hit.Target->AsShot() == nullptr;
	}

	// The missile.

	int32 FBattleshipMissile::StopFrames(const FHitRecord& Hit, int32 Frames) const
	{
		return (Hit.Flags & HitFlag::Guarded) != 0 ? 10 : Frames;
	}

	bool FBattleshipMissile::MayHurt(const FHitRecord& Hit) const
	{
		return Group == 0 || Hit.Target == nullptr || Hit.Target->AsShot() == nullptr;
	}

	bool FBattleshipMissile::AdmitsStrike(FHitRecord& Hit)
	{
		// Not its own blasts'.
		constexpr int32 Blast = 0x1B, StruckBlast = 0x1C;
		return Hit.Attack != Blast && Hit.Attack != StruckBlast;
	}

	bool FBattleshipMissile::FlightEnds(uint32 Level)
	{
		const auto Frames = [this](std::size_t Number)
		{
			return static_cast<uint32>(static_cast<int64>(Parameters.Float(Number)));
		};
		if (Group == 1)
		{
			// Struck back it is out of play, and glows.
			ObjectFlags[0] |= 1u << 16;
			if (Glow.expired())
			{
				if (FStageEffect* Effect = RaiseCommonEffect(0x22D))
				{
					Glow = Effect->weak_from_this();
					Effect->AttachAtCentre(*this, true, -1);
					Effect->Colour = 0xA0FFFFFFu;
					Effect->bSoundsPlaced = false;
				}
			}
			ObjectFlags[1] |= Object1::BodySilent;
		}
		else if (Sequence.Ages()[0] < Frames(Parameter::MissileHarmless))
		{
			ObjectFlags[0] |= Object::Seventeen;
		}
		ObjectFlags[0] |= Object::NearFallStart;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// It drops, then lights.
			SetLookGravity(0.2f);
			if (Frames(Parameter::MissileIgnite) < Sequence.Ages()[Level])
			{
				ChangeAnimation(0xBF);
				Sequence.SetStep(Level, 1);
			}
			break;
		case 1:
			Home();
			break;
		default:
			break;
		}
		TurnAlong(Heading);
		return false;
	}

	void FBattleshipMissile::Home()
	{
		FActorQuery Query;
		Query.Source = this;
		Query.Distance = EQueryDistance::Straight;
		Query.Admits = FActorQuery::Airborne | FActorQuery::Down | FActorQuery::OffView | FActorQuery::Status5
			| FActorQuery::Attached | FActorQuery::Status3;
		// Flown, it homes only while in the view, and turns faster.
		const bool bFlown = Objects != nullptr && Objects->Flown();
		if (bFlown && (Body.Motion.ContactFlags & Contact::OutOfView) != 0)
		{
			return;
		}
		const FRefinedObject* Nearest = Objects != nullptr ? Objects->Query(Query) : nullptr;
		if (Nearest == nullptr)
		{
			return;
		}
		const std::array<float, 2> Way = UnitWayTo(Nearest->DamageCentre());
		float Turned = Parameters.Float(Group == 1 ? Parameter::StruckMissileTurn
			: bFlown ? Parameter::FlownMissileTurn : Parameter::MissileTurn);
		// Near her, one of the ship's own tells her that guarding turns them back.
		constexpr float TipReach = 400.0f;
		if (Group != 1 && Objects->StageType() != MapStageType::Shooting
			&& !Objects->Tips.Told(*Objects, Tip::BattleshipMissiles) && DistanceTo(*Nearest) < TipReach)
		{
			Objects->Tips.Ask(*Objects, Tip::BattleshipMissiles);
		}
		// Turned toward it; low over the ground, up off it.
		const bool bLow = HeightAboveFloor() < 100.0f;
		const float Side = bLow ? 0.0f : Heading[0] * Way[1] - Heading[1] * Way[0];
		const float Against = bLow ? Heading[0] : 0.0f;
		if (Side <= Against)
		{
			Turned = -Turned;
		}
		bool bBounced = false;
		if (Grounded() && GroundFrames == 0)
		{
			// Meeting the ground it is turned sharply off it.
			GroundFrames = static_cast<int32>(Parameters.Float(Parameter::MissileGroundWait));
			RaiseCommonEffect(0x1A8);
			const float Sharp = Parameters.Float(Parameter::MissileGroundTurn);
			Turned = FacingX <= 0.0f ? Turned + Sharp : Turned - Sharp;
			bBounced = true;
		}
		std::array<float, 2> Next = Heading;
		Simulation::TurnPoint(GameQuarterSine(), Turned * RadiansPerDegree, Next[0], Next[1]);
		if (GroundFrames != 0)
		{
			--GroundFrames;
		}
		std::array<float, 2> Speed{VelocityX, Body.Ground.VerticalVelocity};
		const auto Scaled = [](std::array<float, 2> Of, float To)
		{
			const float Length = std::sqrt(Of[0] * Of[0] + Of[1] * Of[1]);
			if (Length < Epsilon)
			{
				return std::array<float, 2>{};
			}
			const float Scale = To / Length;
			return std::array<float, 2>{Of[0] * Scale, Of[1] * Scale};
		};
		if (bBounced)
		{
			// Its speed kept, its way brought part of the way to its new heading.
			const float Length = std::sqrt(Speed[0] * Speed[0] + Speed[1] * Speed[1]);
			const std::array<float, 2> Unit = Scaled(Speed, 1.0f);
			const std::array<float, 2> Toward = Scaled(Next, Parameters.Float(Parameter::MissileGroundPush));
			Speed = Scaled({Toward[0] + Unit[0], Toward[1] + Unit[1]}, Length);
		}
		Heading = Next;
		const float Gain = Parameters.Float(Parameter::MissileGain);
		Speed = {Gain * Next[0] + Speed[0], Gain * Next[1] + Speed[1]};
		// No faster than its most.
		const float Held = std::min(Parameters.Float(Parameter::MissileSpeed),
			std::sqrt(Speed[0] * Speed[0] + Speed[1] * Speed[1]));
		const std::array<float, 2> Unit = Scaled(Speed, 1.0f);
		VelocityX = Held * Unit[0];
		Body.Ground.VerticalVelocity = Held * Unit[1];
	}

	void FBattleshipMissile::OnStruck()
	{
		// A blast, and a ring of them, each after a wait of its own.
		if (FStageEffect* Burst = RaiseCommonEffect(0x207))
		{
			Burst->Scale = {1.5f, 1.5f};
		}
		// Flown, one of its own blasts but once.
		const int32 Count = Objects != nullptr && Objects->Flown() && Group == 0 ? 1
			: static_cast<int32>(Parameters.Float(Parameter::BlastCount));
		const float Spread = Parameters.Float(Parameter::BlastSpread);
		const float Radius = Parameters.Float(Parameter::BlastRadius);
		const float Scale = Parameters.Float(Parameter::BlastScale);
		const int32 Wait = static_cast<int32>(Parameters.Float(Parameter::BlastWait));
		const std::array<float, 2> Centre = Body.Motion.Position;
		float Degrees = 0.0f;
		for (int32 Left = Count; Left != 0; --Left)
		{
			const std::array<float, 2> Way = Simulation::TableWay(GameQuarterSine(), Degrees * RadiansPerDegree);
			std::array<float, 2> Place{Centre[0] + Radius * Way[0], Centre[1] + Radius * Way[1]};
			Place[0] = Combat::RandomBetween(Random, -Spread, Spread) + Place[0];
			Place[1] = Combat::RandomBetween(Random, -Spread, Spread) + Place[1];
			const int32 More = Combat::RandomBelow(Random,
				static_cast<int32>(Parameters.Float(Parameter::BlastWaitSpread)));
			const float Faced = Random.Next() % 100u < 50u ? -1.0f : 1.0f;
			FRefinedShot* Blast = LaunchShot(Group == 1 ? BattleshipShot::StruckMissileBlast
				: BattleshipShot::MissileBlast, Place, {Faced, 0.0f}, More + Wait);
			if (Blast != nullptr)
			{
				Blast->Rescale({Scale, Scale});
			}
			Degrees = Degrees + 360.0f / static_cast<float>(Count);
		}
		if (const std::shared_ptr<FStageEffect> Effect = Glow.lock())
		{
			Effect->Fade(30);
		}
	}

	void FBattleshipMissile::DressShot(int32 Kind, FShotLook& Look)
	{
		if (Kind == BattleshipShot::MissileBlast || Kind == BattleshipShot::StruckMissileBlast)
		{
			Look.Poses[3] = 7;
		}
	}
}
