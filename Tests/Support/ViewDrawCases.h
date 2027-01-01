#pragma once

#include "Foundation/Types.h"
#include "Presentation/ScissorDraw.h"
#include "Presentation/ViewDraw.h"
#include "Support/TextDrawCases.h"

#include <array>
#include <vector>

namespace Psypher::Tests
{
	/** The views' cases, value for value in the order the oracle's script draws them. */
	struct FViewDrawCase
	{
		static constexpr uint32 Seed = 0x56445257;
		static constexpr uint32 Count = 40;
		static constexpr std::array<std::array<float, 2>, 3> Sizes = {
			{{1920.0f, 1080.0f}, {1280.0f, 720.0f}, {800.0f, 448.0f}}};

		Simulation::FMatrix44 Projection;
		Simulation::FMatrix44 View;
		std::array<float, 4> Rectangle{};
		uint32 Flags = 0;
		uint32 Order = 0;
		/** Each layer's items' priorities, in the order they were queued. */
		std::vector<std::vector<int32>> Layers;
		float ScreenWidth = 0.0f;
		float ScreenHeight = 0.0f;
		std::array<Presentation::FScissorItem, 4> Scissors{};

		explicit FViewDrawCase(uint32 Index)
		{
			FDrawCaseValues Values(Seed + Index * 0x9E3779B9u);
			Projection = Values.Matrix(-2.0, 2.0);
			View = Values.Matrix(-2.0, 2.0);
			std::vector<float> Corner = {0.0f, 0.0f};
			if (Values.Below(3) == 0)
			{
				Corner = Values.Floats(2, 0.0, 300.0);
			}
			const std::vector<float> Size = Values.Floats(2, 100.0, 1920.0);
			Rectangle = {Corner[0], Corner[1], Size[0], Size[1]};
			Flags = Values.Below(16);
			Order = Values.Below(4);
			const uint32 LayerCount = Values.Below(4);
			for (uint32 Layer = 0; Layer < LayerCount; ++Layer)
			{
				const bool Wide = Values.Below(2) == 0;
				const uint32 Many = Values.Below(41);
				std::vector<int32> Priorities;
				for (uint32 Item = 0; Item < Many; ++Item)
				{
					Priorities.push_back(Wide ? static_cast<int32>(static_cast<int64>(Values.Next()) - 0x80000000LL)
											  : static_cast<int32>(Values.Below(5)) - 2);
				}
				Layers.push_back(Priorities);
			}
			const std::array<float, 2> Screen = Sizes[Values.Below(3)];
			ScreenWidth = Screen[0];
			ScreenHeight = Screen[1];
			for (uint32 Kind = 0; Kind < Scissors.size(); ++Kind)
			{
				const std::vector<float> Place = Values.Floats(2, -300.0, 2200.0);
				const std::vector<float> Extent = Values.Floats(2, -100.0, 1500.0);
				Scissors[Kind] = {Kind, Place[0], Place[1], Extent[0], Extent[1]};
			}
		}
	};
}
