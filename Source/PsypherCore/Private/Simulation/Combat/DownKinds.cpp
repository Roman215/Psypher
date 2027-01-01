#include "Simulation/Combat/DownKinds.h"

#include "Simulation/Combat/Data/CombatTableData.h"

namespace Psypher::DownKinds
{
	namespace
	{
		const CombatTableData::FDownKind* Find(int32 Kind)
		{
			if (Kind < 0 || static_cast<std::size_t>(Kind) >= std::size(CombatTableData::DownKinds))
			{
				return nullptr;
			}
			return &CombatTableData::DownKinds[Kind];
		}

		float Value(const FRefinedParameters& Parameters, const CombatTableData::FDownSource& Source)
		{
			return Source.Parameter < 0 ? Source.Constant : Parameters.Float(static_cast<std::size_t>(Source.Parameter));
		}

		/** The kinds past the table read as the program's routines answer any kind they do not list. */
		constexpr std::size_t DefaultRise = 0xCD, DefaultFall = 0xCE;

	}

	std::array<float, 2> Launch(const FRefinedParameters& Parameters, int32 Kind)
	{
		const CombatTableData::FDownKind* Found = Find(Kind);
		if (Found == nullptr)
		{
			return {0.0f, 0.0f};
		}
		return {Value(Parameters, Found->Launch[0]), Value(Parameters, Found->Launch[1])};
	}

	bool LaunchByHeight(const FRefinedParameters& Parameters, int32 Kind, FLaunchByHeight& Out)
	{
		const CombatTableData::FDownKind* Found = Find(Kind);
		if (Found == nullptr || Found->Heights[0] < 0)
		{
			return false;
		}
		const auto At = [&](std::size_t Index) { return Parameters.Float(static_cast<std::size_t>(Found->Heights[Index])); };
		Out.Upper = {At(0), At(1)};
		Out.UpperHeight = At(2);
		Out.Lower = {At(3), At(4)};
		Out.LowerHeight = At(5);
		return true;
	}

	float RisingGravity(const FRefinedParameters& Parameters, int32 Kind)
	{
		const CombatTableData::FDownKind* Found = Find(Kind);
		return Found != nullptr ? Value(Parameters, Found->Rise) : Parameters.Float(DefaultRise);
	}

	float FallingGravity(const FRefinedParameters& Parameters, int32 Kind)
	{
		const CombatTableData::FDownKind* Found = Find(Kind);
		return Found != nullptr ? Value(Parameters, Found->Fall) : Parameters.Float(DefaultFall);
	}

	float CameraBounceRate(const FRefinedParameters& Parameters, int32 Kind)
	{
		// The dash's launch (BLOWDOWNVEC.C_DASH_CAMBOUNDRATE) and three kinds of their own bounce back; no other does.
		constexpr std::size_t DashRate = 1982;
		switch (Kind)
		{
		case 3: return 0.4f;
		case 0x4B: return Parameters.Float(DashRate);
		case 0x75: case 0x7F: return 0.24f;
		default: return -1.0f;
		}
	}

	float GroundBounceRate(int32 Kind)
	{
		// The kind Cornelius's last blow in the air gives a body already thrown.
		return Kind == 0x4D ? 0.52f : 0.0f;
	}
}
