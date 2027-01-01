#include "Simulation/Enemies/MageBase.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Enemies/MageParameters.h"
#include "Simulation/Math/TableSine.h"
#include "Simulation/Shots/MageShots.h"
#include "Text/GameTables.h"

#include <cmath>

namespace Psypher
{
	namespace
	{
		namespace Parameter = MageParameter;

		/** The box its hand is. */
		constexpr uint32 HandBox = 3;
		constexpr float Epsilon = 1.1920929e-07f;
		/** The share of a sword's way down its point lies at. */
		constexpr float SwordDrop = 0.8f;
		/** How tall a sword circle is, for its width. */
		constexpr float CircleHeight = 0.7f;
	}

	bool FMageBase::CastSpell(uint32 Level, int32 Number)
	{
		switch (Number)
		{
		case MageSpell::Firebolts:
			return Bolts(Level, MageShot::Firebolt, Parameters.Int(Parameter::MageFireFrames),
				Parameters.Int(Parameter::MageFirePairs), Parameters.Int(Parameter::MageFireAngle));
		case MageSpell::Icebolts:
			return Bolts(Level, MageShot::Icebolt, Parameters.Int(Parameter::MageIceFrames),
				Parameters.Int(Parameter::MageIcePairs), Parameters.Int(Parameter::MageIceAngle));
		case MageSpell::Swords:
			return LaunchSwords(Level, {0.0f, -1.0f});
		case MageSpell::SwordsAhead:
			return LaunchSwords(Level, {FacingX, -1.0f});
		case MageSpell::FrogCurse:
			return FrogCurse(Level, Parameters.Int(Parameter::CurseFrames));
		case MageSpell::PoisonBlast:
			return PoisonBlast(Level, Parameters.Int(Parameter::BlastFrames));
		default:
			return true;
		}
	}

	bool FMageBase::Bolts(uint32 Level, int32 Kind, int32 Frames, int32 Pairs, int32 Degrees)
	{
		if (static_cast<uint32>(Frames) < Sequence.Ages()[Level])
		{
			return true;
		}
		const std::optional<std::array<float, 2>> Hand = ShotPointPosed() ? BoxCorner(HandBox, 0) : std::nullopt;
		if (!Hand)
		{
			return false;
		}
		// One ahead, then each pair turned a further angle up and down.
		const std::array<float, 2> Ahead{FacingX, 0.0f};
		LaunchShot(Kind, *Hand, Ahead);
		const auto Quarter = GameQuarterSine();
		for (int32 Pair = 1; Pair <= Pairs; ++Pair)
		{
			for (const int32 Sign : {1, -1})
			{
				std::array<float, 2> Way = Ahead;
				Simulation::TurnPoint(Quarter, static_cast<float>(Sign * Pair * Degrees) * 0.017453292f, Way[0], Way[1]);
				LaunchShot(Kind, *Hand, Way);
			}
		}
		return false;
	}

	bool FMageBase::LaunchSwords(uint32 Level, std::array<float, 2> Way)
	{
		if (static_cast<uint32>(Parameters.Int(Parameter::SwordFrames)) < Sequence.Ages()[Level])
		{
			return true;
		}
		const std::optional<std::array<float, 2>> Hand = ShotPointPosed() ? BoxCorner(HandBox, 0) : std::nullopt;
		if (!Hand)
		{
			return false;
		}
		// One along its way, then each pair turned a further angle either way, each pair later.
		LaunchSword(*Hand, Way, 0);
		const int32 Degrees = Parameters.Int(Parameter::SwordAngle), Interval = Parameters.Int(Parameter::SwordInterval);
		const auto Quarter = GameQuarterSine();
		for (int32 Pair = 0; Pair < Parameters.Int(Parameter::SwordPairs); ++Pair)
		{
			const int32 Turn = (Pair + 1) * Degrees;
			for (const int32 Sign : {1, -1})
			{
				std::array<float, 2> Turned = Way;
				Simulation::TurnPoint(Quarter, static_cast<float>(Sign * Turn) * 0.017453292f, Turned[0], Turned[1]);
				LaunchSword(*Hand, Turned, Pair * Interval);
			}
		}
		return false;
	}

	void FMageBase::LaunchSword(std::array<float, 2> Hand, std::array<float, 2> Way, int32 Delay)
	{
		// Its point its distance along its way, a share less far down.
		const float Length = std::sqrt(Way[0] * Way[0] + Way[1] * Way[1]);
		std::array<float, 2> Offset{};
		if (Epsilon <= Length)
		{
			const float Scale = Parameters.Float(Parameter::SwordDistance) / Length;
			Offset = {Scale * Way[0], Scale * Way[1]};
		}
		if (auto* Sword = static_cast<FMageSword*>(LaunchShot(MageShot::Sword, Hand, Way, Delay)))
		{
			Sword->AimAt({Offset[0] + Hand[0], Offset[1] * SwordDrop + Hand[1]});
		}
	}

	bool FMageBase::SwordCircle(uint32 Level, int32 Frames, int32 Wait, float SearchRange, float Radius, int32 Count,
		int32 Interval)
	{
		if (static_cast<uint32>(Frames) < Sequence.Ages()[Level])
		{
			return true;
		}
		const std::optional<std::array<float, 2>> Hand = ShotPointPosed() ? BoxCorner(HandBox, 0) : std::nullopt;
		if (!Hand)
		{
			return false;
		}
		// Evenly about an ellipse round its hand from a drawn start, each flying out from its hand to its place there.
		const int32 Start = Combat::RandomInt(Random, 0, 360);
		if (Count < 1)
		{
			return false;
		}
		const int32 Apart = 360 / Count;
		const float Tall = Radius * CircleHeight;
		const auto Quarter = GameQuarterSine();
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const uint16 Angle = Simulation::TableAngle(static_cast<float>(Index * Apart + Start) * 0.017453292f);
			const std::array<float, 2> Place{(*Hand)[0] + Simulation::TableSine(Quarter, Angle) * Radius,
				(*Hand)[1] + Simulation::TableSine(Quarter, static_cast<uint16>(Angle + 0x4000)) * Tall};
			std::array<float, 2> Way{Place[0] - (*Hand)[0], Place[1] - (*Hand)[1]};
			const float Length = std::sqrt(Way[0] * Way[0] + Way[1] * Way[1]);
			if (Epsilon <= Length)
			{
				const float Inverse = 1.0f / Length;
				Way = {Way[0] * Inverse, Way[1] * Inverse};
			}
			else
			{
				Way = {0.0f, 0.0f};
			}
			if (auto* Sword = static_cast<FMageSword*>(LaunchShot(MageShot::Sword, *Hand, Way, Index * Interval)))
			{
				Sword->AimAt(Place);
				Sword->SetSearch(Wait, SearchRange);
			}
		}
		return false;
	}

	bool FMageBase::FrogCurse(uint32 Level, int32 Frames)
	{
		if (static_cast<uint32>(Frames) < Sequence.Ages()[Level])
		{
			return true;
		}
		// Its hand posed, the curse goes from ahead of its body, not its hand.
		if (!ShotPointPosed() || !BoxCorner(HandBox, 0))
		{
			return false;
		}
		const std::array<float, 2>& Place = Body.Motion.Position;
		LaunchShot(MageShot::FrogCurse, {Parameters.Float(Parameter::CurseAhead) * FacingX + Place[0], Place[1]},
			{FacingX, 0.0f});
		return false;
	}

	bool FMageBase::PoisonBlast(uint32 Level, int32 Frames)
	{
		if (static_cast<uint32>(Frames) < Sequence.Ages()[Level])
		{
			return true;
		}
		// Its hand posed, the row goes along the ground from ahead of its body, each burst a little larger.
		if (!ShotPointPosed() || !BoxCorner(HandBox, 0))
		{
			return false;
		}
		const std::array<float, 2>& Place = Body.Motion.Position;
		const std::array<float, 2> Start{Parameters.Float(Parameter::BlastAhead) * FacingX + Place[0], Place[1]};
		LaunchGroundRow(MageShot::PoisonBlast, Start, Parameters.Float(Parameter::BlastApart) * FacingX,
			Parameters.Float(Parameter::BlastStep), Parameters.Float(Parameter::BlastScale),
			Parameters.Float(Parameter::BlastGrowth), Parameters.Int(Parameter::BlastCount), 0,
			Parameters.Int(Parameter::BlastEvery), 1);
		return false;
	}
}
