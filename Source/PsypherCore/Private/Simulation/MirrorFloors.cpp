#include "Simulation/MirrorFloors.h"

#include "Simulation/Math/TableSine.h"
#include "Text/GameTables.h"

#include <algorithm>
#include <cmath>

namespace Psypher
{
	namespace
	{
		Presentation::FScissorItem CutAbout(const FStrikeBox& Bounds, float Top, float Height)
		{
			// Twice as wide as the body, so that what wavers or swings out of its bounds is not lost.
			const float Width = Bounds.X1 - Bounds.X0;
			return {static_cast<uint32>(Presentation::EScissorKind::Units), Bounds.X0 + Width * -0.5f, Top, Width + Width, Height};
		}

		float TableCosine(float Radians)
		{
			return Simulation::TableSine(GameQuarterSine(), static_cast<uint16>(Simulation::TableAngle(Radians) + 0x4000));
		}

		uint8 Times(uint8 A, uint8 B) { return static_cast<uint8>(static_cast<uint32>(A) * B / 255u); }

		uint8 Led(uint8 From, uint8 To, float Share)
		{
			const float Own = static_cast<float>(From);
			return static_cast<uint8>(std::clamp(static_cast<int32>(Own + Share * (static_cast<float>(To) - Own)), 0, 255));
		}
	}

	FSeenSprite ReflectInFloor(const FMirrorFloorFields& Floor, float Surface, const FStrikeBox& Bounds,
		const FSeenSprite& Seen, uint32 Phase)
	{
		constexpr float Nothing = 1.1920929e-07f, FullTurn = 6.2831855f;
		FSeenSprite Shown;
		Shown.Colour = {Times(Seen.Colour.R, Floor.Color.Red), Times(Seen.Colour.G, Floor.Color.Green),
			Times(Seen.Colour.B, Floor.Color.Blue), Times(Seen.Colour.A, Floor.Color.Alpha)};
		const float Share = static_cast<float>(Floor.FogColor.Alpha) * 0.003921569f;
		Shown.Fog = {Led(Seen.Fog.Red, Floor.FogColor.Red, Share), Led(Seen.Fog.Green, Floor.FogColor.Green, Share),
			Led(Seen.Fog.Blue, Floor.FogColor.Blue, Share), Led(Seen.Fog.Alpha, 255, Share)};

		const float Over = Surface - Seen.Place[1];
		float Down = Floor.MirrorScaleY;
		if (std::fabs(Floor.Yuragi) < Nothing)
		{
			Shown.Place = {Seen.Place[0], Seen.Place[1] + (Down + 1.0f) * Over};
			Shown.Scale = {Seen.Scale[0], Seen.Scale[1] * Down};
			return Shown;
		}
		// It sways to and fro, and draws together across and down by as much of its size as a small body's would be.
		constexpr float LeastWidth = 200.0f, LeastHeight = 160.0f, Sway = 3.0f, Drawn = 20.0f;
		const float Width = Bounds.X1 - Bounds.X0, Height = Bounds.Y1 - Bounds.Y0;
		const float OfWidth = LeastWidth < Width ? 1.0f / Width : 0.005f;
		const float OfHeight = LeastHeight < Height ? 1.0f / Height : 0.00625f;
		const float Across = TableCosine(static_cast<float>(Phase & 0x7Fu) * FullTurn / 127.0f);
		const float Upright = std::fabs(TableCosine(static_cast<float>(Phase & 0x3Fu) * FullTurn / 63.0f));
		const float Narrow = OfWidth * Drawn, Short = OfHeight * Drawn;
		const float Wide = 1.0f - Narrow + std::fabs(Across) * (Floor.Yuragi * 60.0f * OfWidth + Narrow);
		Down = (1.0f - Short + Upright * (Floor.Yuragi * 20.0f * OfHeight + Short)) * Down;
		Shown.Place = {Seen.Place[0] + Across * Sway, Seen.Place[1] + (Over + Over * Down * Seen.Scale[1])};
		Shown.Scale = {Seen.Scale[0] * Wide, Seen.Scale[1] * Down};
		return Shown;
	}

	std::optional<Presentation::FScissorItem> ReflectionCut(const FMirrorFloorFields& Floor, float Surface,
		const FStrikeBox& Bounds)
	{
		if (Floor.MirrorScissorOff)
		{
			return std::nullopt;
		}
		return CutAbout(Bounds, std::max((Surface - Bounds.Y1) * Floor.MirrorScaleY + Surface, Surface),
			(Bounds.Y1 - Bounds.Y0) * Floor.MirrorScaleY);
	}

	std::optional<Presentation::FScissorItem> SurfaceCut(const FMirrorFloorFields& Floor, float Surface,
		const FStrikeBox& Bounds)
	{
		if (Floor.MainScissorOff)
		{
			return std::nullopt;
		}
		return CutAbout(Bounds, Bounds.Y0, std::min(Surface, Bounds.Y1) - Bounds.Y0 + 1.0f);
	}
}
