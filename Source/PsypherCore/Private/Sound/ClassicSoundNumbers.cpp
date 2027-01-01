#include "Sound/ClassicSoundNumbers.h"

#include "Simulation/Random/LibraryRandom.h"
#include "Sound/Data/GameSoundData.h"

#include <array>

namespace Psypher::SoundNumbers
{
	namespace
	{
		using namespace GameSoundData;

		/** The floors' sound sets, by the floor's kind they choose. */
		constexpr std::array<std::string_view, 6> FloorSets = {"S_DEFAULT.DAT", "S_HARD.DAT", "S_SNOW.DAT",
			"S_WATER.DAT", "S_GRASS.DAT", "S_STAGE1.DAT"};
		/** The characters' sound sets, by the variant they choose. */
		constexpr std::array<std::string_view, 5> CharacterSets = {"GWENDLYN.DAT", "POOKA01.DAT", "MERCEDES.DAT",
			"OSWALD.DAT", "VELBET.DAT"};

		/** The variant a character chooses: each of the five's forms. */
		int32 CharacterVariant(int32 Character)
		{
			switch (Character)
			{
			case 6:
				return 0;
			case 22:
				return 1;
			case 31:
			case 63:
			case 64:
				return 2;
			case 55:
			case 67:
				return 3;
			case 66:
			case 81:
			case 82:
				return 4;
			default:
				return -1;
			}
		}

		template <size_t Count>
		int32 SetIndex(const std::array<std::string_view, Count>& Sets, std::string_view Name)
		{
			for (size_t Index = 0; Index < Count; ++Index)
			{
				if (Sets[Index] == Name)
				{
					return static_cast<int32>(Index);
				}
			}
			return -1;
		}

		/** The distance curve's points: one at each of these distances, the last at any farther. */
		constexpr std::array<float, 8> CurveDistances = {100.0f, 300.0f, 500.0f, 700.0f, 900.0f, 1100.0f, 1300.0f,
			1500.0f};
	}

	int32 ClassicCue(const FSoundRecord& Record, int32 Given, const FClassicSoundSet& Set)
	{
		if (Record.Cue != -1)
		{
			return Record.Cue;
		}
		if (!Record.bHasVariants)
		{
			return -1;
		}
		int32 Variant = -1;
		if (Record.VariantKind == EVariants::Floors)
		{
			if (Record.Kind != 2)
			{
				return -1;
			}
			if (Set.bStageUp)
			{
				const uint32 Index = static_cast<uint32>(Set.Ground) - 1u;
				Variant = Index < std::size(GroundKinds) ? GroundKinds[Index] : 0;
			}
			else
			{
				Variant = SetIndex(FloorSets, Set.FloorSet);
			}
		}
		else
		{
			if (Given >= 0 || Record.Kind != 1)
			{
				return -1;
			}
			Variant = Set.bPlayerOut ? CharacterVariant(Set.Character) : SetIndex(CharacterSets, Set.CharacterSet);
		}
		return Variant >= 0 ? Record.Variants[Variant] : -1;
	}

	std::string_view ClassicSnapshot(int32 Area)
	{
		switch (Area)
		{
		case 12: case 41: case 43: case 44: return "Snapshot_TYPE1";
		case 14: return "Snapshot_TYPE2";
		case 40: return "Snapshot_TYPE3";
		case 8: case 17: case 45: return "Snapshot_TYPE4";
		case 30: case 36: case 37: return "Snapshot_TYPE5";
		default: return "Snapshot_DEFAULT";
		}
	}

	int32 ClassicStepThere(int32 Number)
	{
		constexpr std::array<uint8, 31> Steps = {0x1F, 0x20, 0x21, 0x22, 0x23, 0x24, 0x23, 0x24, 0x23, 0x24, 0x25, 0x26, 0x27, 0x27, 0x27,
			0x28, 0x29, 0x2A, 0x2A, 0x2A, 0x2B, 0x2C, 0x2D, 0x2D, 0x2D, 0x2E, 0x2F, 0x30, 0x30, 0x30, 0x31};
		return 0 <= Number && Number < static_cast<int32>(Steps.size()) ? Steps[static_cast<std::size_t>(Number)] : Number;
	}

	int32 ClassicAlternative(int32 Number, Simulation::FLibraryRand& Rand, int32 Counter)
	{
		uint32 Chosen = static_cast<uint32>(Number);
		for (const FAlternativesEntry& Group : ClassicAlternatives)
		{
			for (uint32 Index = 0; Index < Group.Count; ++Index)
			{
				if (static_cast<uint32>(Group.Numbers[Index]) == static_cast<uint32>(Number))
				{
					const uint32 Draw = Rand.Next() + static_cast<uint32>(Counter);
					Chosen = Group.Numbers[Draw % Group.Count];
					break;
				}
			}
		}
		return static_cast<int32>(Chosen);
	}

	FDistanceShare ClassicDistanceShare(float Distance, Simulation::EMultiplyAdd Rule)
	{
		uint32 Point = 0;
		float From = 0.0f;
		if (!(CurveDistances[0] > Distance))
		{
			Point = 1;
			while (Point < CurveDistances.size() && !(CurveDistances[Point] > Distance))
			{
				++Point;
			}
			From = Point < CurveDistances.size() ? CurveDistances[Point - 1] : Distance;
		}
		const float Along = (Distance - From) / 200.0f;
		FDistanceShare Share;
		Share.Volume = Simulation::MultiplyAdd(DistanceVolumes[Point + 1] - DistanceVolumes[Point], Along,
			DistanceVolumes[Point], Rule);
		Share.Pan = Simulation::MultiplyAdd(DistancePans[Point + 1] - DistancePans[Point], Along, DistancePans[Point],
			Rule) * 0.015625f;
		return Share;
	}
}
