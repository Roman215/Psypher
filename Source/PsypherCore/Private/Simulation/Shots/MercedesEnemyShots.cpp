#include "Simulation/Shots/MercedesEnemyShots.h"

#include "Simulation/Enemies/MercedesEnemy.h"
#include "Simulation/Enemies/MercedesEnemyParameters.h"
#include "Simulation/Math/TableSine.h"
#include "Simulation/Math/TableArctangent.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Text/GameTables.h"

#include <algorithm>
#include <cmath>

namespace Psypher
{
	namespace Parameter = MercedesEnemyParameter;

	namespace
	{
		constexpr float Precision = 1.1920929e-07f;

		/** A way turned by degrees, as the game turns one. */
		std::array<float, 2> Turned(std::array<float, 2> Way, float Degrees)
		{
			Simulation::TurnPoint(GameQuarterSine(), Degrees * 0.017453292f, Way[0], Way[1]);
			return Way;
		}

		/** A way's length made a given one (none: no way). */
		std::array<float, 2> Lengthened(std::array<float, 2> Way, float Length)
		{
			const float Of = std::sqrt(Way[0] * Way[0] + Way[1] * Way[1]);
			if (Of < Precision)
			{
				return {0.0f, 0.0f};
			}
			const float Rate = Length / Of;
			return {Rate * Way[0], Rate * Way[1]};
		}
	}

	void FMercedesBurst::DressShot(int32 Kind, FShotLook& Look)
	{
		if (Kind != MercedesEnemyShot::SpreadBolt)
		{
			return;
		}
		// The spread's bolt in the common effects, at the burst's own scale for its shards.
		Look = FShotLook{};
		Look.Animations = Objects != nullptr ? Objects->EffectAnimations() : nullptr;
		Look.Poses[3] = 0x24C;
		Look.Poses[4] = 0x250;
		Look.Poses[6] = 0x250;
		Look.Poses[7] = 0x250;
		const float Scale = Parameters.Float(Parameter::BurstShardScale);
		Look.Scale = std::array<float, 2>{Scale, Scale};
	}

	void FMercedesBurst::Break()
	{
		const std::array<float, 2> Centre = Body.Motion.Position;
		const int32 Count = static_cast<int32>(Parameters.Float(Parameter::BurstShards));
		const float From = static_cast<float>(Random.Next() % 360u);
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const std::array<float, 2> Way = Turned({1.0f, 0.0f},
				static_cast<float>(Index) * (360.0f / static_cast<float>(Count)) + From);
			const std::array<float, 2> Out = Lengthened(Way, 100.0f);
			LaunchShot(MercedesEnemyShot::SpreadBolt, {Out[0] + Centre[0], Out[1] + Centre[1]}, Way);
		}
	}

	void FMercedesBurst::VanishStep()
	{
		if (Sequence.OnEntry(0))
		{
			Break();
		}
		FRefinedShot::VanishStep();
	}

	FMercedesFlame::FMercedesFlame(int32 Kind, FRefinedObject& InOwner, const FShotLook& InLook,
		std::array<float, 2> Place, std::array<float, 2> Direction, int32 InDelay)
		: FRefinedShot(Kind, InOwner, InLook, Place, Direction, InDelay), Stream(InLook.Stream)
	{
	}

	void FMercedesFlame::Forget(const FRefinedObject& Gone)
	{
		FRefinedShot::Forget(Gone);
		if (Stream.Target == &Gone)
		{
			Stream.Target = nullptr;
		}
	}

	void FMercedesFlame::DressShot(int32 Kind, FShotLook& Look)
	{
		if (Kind != MercedesEnemyShot::StreamFlame)
		{
			return;
		}
		// The stream's next flame: its own look, and the stream's rest, one further on.
		Look = FShotLook{};
		Look.Animations = Objects != nullptr ? Objects->EffectAnimations() : nullptr;
		Look.Poses[3] = static_cast<int32>(Random.Next() & 1u) + 0x261;
		Look.Stream = Stream;
		Look.Stream.Index = Stream.Index + 1;
	}

	bool FMercedesFlame::FlightEnds(uint32 Level)
	{
		if (Sequence.Steps()[Level] == 0 && Stream.Index < Stream.Count
			&& static_cast<uint32>(Stream.Every) < Sequence.Ages()[Level])
		{
			LooseNext();
			Sequence.SetStep(Level, 1);
		}
		return false;
	}

	void FMercedesFlame::LooseNext()
	{
		if (Stream.Target == nullptr)
		{
			return;
		}
		const std::array<float, 2> Place = Body.Motion.Position;
		std::array<float, 2> Way = LaunchHeading();
		if (Stream.TurnsFrom <= Stream.Index)
		{
			// Turned toward its target's centre, by at most its turn.
			const std::array<float, 2> Centre = Stream.Target->DamageCentre();
			const std::array<float, 2> To = {NearerX(Place[0], Centre[0]) - Place[0], Centre[1] - Place[1]};
			const float Length = std::sqrt(To[0] * To[0] + To[1] * To[1]);
			std::array<float, 2> Unit{};
			if (Precision <= Length)
			{
				const float Inverse = 1.0f / Length;
				Unit = {To[0] * Inverse, To[1] * Inverse};
			}
			const int16 Units = Simulation::TableArctangent(Unit[1] * Way[0] - Unit[0] * Way[1],
				Unit[0] * Way[0] + Unit[1] * Way[1]);
			const float Degrees = static_cast<float>(Units) * 9.58738e-05f * 57.295776f;
			const float Turn = -Stream.Turn <= Degrees ? std::min(Stream.Turn, Degrees) : -Stream.Turn;
			Way = Turned(Way, Turn);
		}
		// Ahead by its distance times its scale and growth; on a floor, it runs level.
		const float Scale = std::max(0.1f, BodyScale()[0] + Stream.Growth);
		const std::array<float, 2> Ahead = Lengthened(Way, Scale * Stream.Apart);
		const std::array<float, 2> Next = {Ahead[0] + Place[0], Ahead[1] + Place[1]};
		if (FloorHeightAt(Next) <= Next[1])
		{
			Way[1] = 0.0f;
		}
		if (FRefinedShot* Flame = LaunchShot(MercedesEnemyShot::StreamFlame, Next, Way))
		{
			Flame->SetScale({Scale, Scale});
		}
	}

	void FMercedesGrenade::DressShot(int32 Kind, FShotLook& Look)
	{
		if (Kind != MercedesEnemyShot::GrenadeBlast && Kind != MercedesEnemyShot::BigGrenadeBlast)
		{
			return;
		}
		Look = FShotLook{};
		Look.Animations = Objects != nullptr ? Objects->EffectAnimations() : nullptr;
		Look.Poses[3] = static_cast<int32>(Random.Next() & 1u)
			+ (Kind == MercedesEnemyShot::BigGrenadeBlast ? 0x25B : 0x259);
	}

	void FMercedesGrenade::OnLanding()
	{
		// A blast where it lies, then a row of them along its way, each later and smaller.
		const bool bLarge = Kind() == MercedesEnemyShot::BigGrenade;
		const int32 Count = static_cast<int32>(Parameters.Float(bLarge ? Parameter::BigGrenadeBlasts
			: Parameter::GrenadeBlasts));
		const int32 Every = static_cast<int32>(Parameters.Float(bLarge ? Parameter::BigGrenadeBlastEvery
			: Parameter::GrenadeBlastEvery));
		const float Apart = Parameters.Float(bLarge ? Parameter::BigGrenadeBlastApart : Parameter::GrenadeBlastApart);
		const float Step = Parameters.Float(bLarge ? Parameter::BigGrenadeBlastStep : Parameter::GrenadeBlastStep);
		const float Scale = Parameters.Float(bLarge ? Parameter::BigGrenadeBlastScale : Parameter::GrenadeBlastScale);
		const float Shrink = Parameters.Float(bLarge ? Parameter::BigGrenadeBlastShrink
			: Parameter::GrenadeBlastShrink);
		const int32 Blast = bLarge ? MercedesEnemyShot::BigGrenadeBlast : MercedesEnemyShot::GrenadeBlast;
		const float Across = LaunchHeading()[0];
		constexpr float AnyHeight = 100000.0f, BlastStep = 320.0f;
		LaunchGroundShot(Blast, Body.Motion.Position, {Across, 0.0f}, 0, 1.0f, AnyHeight, BlastStep);
		LaunchGroundRow(Blast, Body.Motion.Position, Apart * Across, Step, Scale, -Shrink, Count, 0, Every, 1);
	}
}
