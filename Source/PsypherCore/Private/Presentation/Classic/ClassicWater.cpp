#include "Presentation/Classic/ClassicWater.h"

#include "Presentation/Classic/ClassicShow.h"
#include "Presentation/DisplayList.h"
#include "Presentation/RefinedViews.h"
#include "Simulation/Random/MersenneTwister.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace Psypher::Presentation
{
	using namespace Simulation;

	namespace
	{
		constexpr uint32 WaterView = 0x2D;
		constexpr float HalfWidth = 400.0f, HalfHeight = 224.0f, Apart = 30.0f;
	}

	FClassicWater::FClassicWater(EWay InWay, FMersenneTwister& Luck) : Way(InWay)
	{
		if (Way == EWay::Goes) { return; }
		constexpr int32 Drops = 30;
		constexpr float Unrest = 0.1f;
		const auto Any = [&Luck] { return static_cast<float>((Luck.Next() + 1) & 3) * Unrest; };
		for (std::size_t Row = 0; Row < Down; ++Row)
		{
			for (std::size_t Column = 0; Column < Across; ++Column)
			{
				FPoint& Point = At(Column, Row);
				Point.Height = Any();
				Point.Before = Any();
			}
		}
		for (int32 Drop = 0; Drop < Drops; ++Drop)
		{
			LetDropFall(Luck);
			Spread();
		}
	}

	void FClassicWater::LetDropFall(FMersenneTwister& Luck)
	{
		constexpr float Deep = 0.3f;
		const std::size_t Column = Luck.Next() % Across, Row = Luck.Next() % Down;
		At(Column, Row).Height -= Deep;
	}

	void FClassicWater::Spread()
	{
		constexpr float OfOthers = 0.09f, OfOwn = 1.64f, Stays = 0.99f;
		const std::array<FPoint, Across * Down> Was = Points;
		const auto Height = [&Was](std::size_t Column, std::size_t Row) { return Was[Column * Down + Row].Height; };
		for (std::size_t Column = 0; Column < Across; ++Column)
		{
			for (std::size_t Row = 0; Row < Down; ++Row)
			{
				FPoint& Point = At(Column, Row);
				// Those at the edges stay as they are.
				if (0 < Column && Column < Across - 1 && 0 < Row && Row < Down - 1)
				{
					const float Others = Height(Column, Row + 1) + Height(Column, Row - 1) + Height(Column + 1, Row) + Height(Column - 1, Row);
					Point.Height = (Others * OfOthers + Height(Column, Row) * OfOwn - Point.Before) * Stays;
				}
				Point.Before = Height(Column, Row);
			}
		}
	}

	void FClassicWater::Step(FMersenneTwister& Luck)
	{
		++Gone;
		if (Way == EWay::Goes && Gone % 2 == 0)
		{
			LetDropFall(Luck);
			LetDropFall(Luck);
		}
		Spread();
	}

	int32 FClassicWater::Seen() const
	{
		constexpr int32 Full = 255, StaysFor = 61, GoesIn = 60;
		return Way == EWay::Goes ? Full : Full - std::max(Gone - StaysFor, 0) * Full / GoesIn;
	}

	int32 FClassicWater::Dark() const
	{
		constexpr int32 Full = 255, Each = 16, From = 105;
		return Way == EWay::Comes ? std::max(Full - Gone * Each, 0) : std::clamp((Gone - From) * Each, 0, Full);
	}

	std::array<float, 2> FClassicWater::TakenFrom(int32 Column, int32 Row, float Width, float Height) const
	{
		constexpr float Far = 100.0f;
		constexpr int32 Last = static_cast<int32>(Across) - 1;
		const std::array<float, 2> Off{static_cast<float>(Column) * Apart - HalfWidth, static_cast<float>(Row) * Apart - HalfHeight};
		const float Whole = 1.0f / std::sqrt(Off[0] * Off[0] + Off[1] * Off[1]);
		const std::size_t Within = static_cast<std::size_t>(Column < 0 ? -Column : Last < Column ? 2 * Last - Column : Column);
		const float Moved = At(Within, static_cast<std::size_t>(Row)).Height * Far;
		const float Beside = (Width - FScreenSpan::Usual) * 0.5f;
		return {std::min(std::max(0.0f, FScreenSpan::Usual / (HalfWidth * 2.0f) * Apart * static_cast<float>(Column) + Moved * (Off[0] * Whole) + Beside), Width - 1.0f),
			std::min(std::max(0.0f, Height / (HalfHeight * 2.0f) * Apart * static_cast<float>(Row) + Moved * (Off[1] * Whole)), Height - 1.0f)};
	}

	void FClassicWater::Draw(FDisplayList& List) const
	{
		const float Width = List.Screen.Width, Height = RefinedScreenHeight;
		const int32 Beside = static_cast<int32>(std::ceil(std::max(List.Screen.Across(HalfWidth) - HalfWidth, 0.0f) / Apart));
		const int32 First = -Beside, Last = static_cast<int32>(Across) - 1 + Beside;
		const std::array<uint8, 4> Colour{255, 255, 255, static_cast<uint8>(Seen())};
		const auto Corner = [&](int32 Column, int32 Row) -> FShapeVertex
		{
			const std::array<float, 2> From = TakenFrom(Column, Row, Width, Height);
			return {{static_cast<float>(Column) * Apart - HalfWidth, static_cast<float>(Row) * Apart - HalfHeight, 0.0f}, Colour, {From[0] / Width, From[1] / Height}};
		};
		std::vector<FShapeVertex> Corners;
		for (int32 Row = 0; Row + 1 < static_cast<int32>(Down); ++Row)
		{
			for (int32 Column = First; Column < Last; ++Column)
			{
				for (const auto& [X, Y] : {std::array{Column, Row}, {Column + 1, Row}, {Column + 1, Row + 1}, {Column, Row + 1}}) { Corners.push_back(Corner(X, Y)); }
			}
		}
		List.Queue(WaterView, 0, 0, FSnapshotItem{KeptPicture, {0, 0, static_cast<int16>(Width), static_cast<int16>(Height)}, true});
		FShapeDrawItem Item;
		Item.Kind = static_cast<uint32>(EShapeKind::Quads);
		Item.Flags = ShapeDrawFlags::Bilinear | ShapeDrawFlags::Normalized | ShapeDrawFlags::OpaqueTexture;
		Item.Vertices = Corners;
		Item.Texture = KeptPicture;
		List.Queue(WaterView, 0, 0, Item);
		DrawClassicFade(List, WaterView, {0, 0, 0, static_cast<uint8>(Dark())});
	}
}
