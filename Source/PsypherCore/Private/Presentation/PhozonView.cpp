#include "Presentation/PhozonView.h"

#include "Presentation/ViewDraw.h"
#include "Simulation/Math/TableSine.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Text/GameTables.h"

#include <algorithm>
#include <cmath>

namespace Psypher::Presentation
{
	namespace
	{
		using FPlace = std::array<float, 2>;
		using FColour = FLightTrail::FColour;

		constexpr int32 LightLayer = 6, Adding = 1;
		/** A trail's bands, half as wide as this for each of its width: its own colour's, and the white one's. */
		constexpr float OuterWidth = 6.0f, InnerWidth = 4.0f;

		/** The screen's own view, in its pixels from the top left. */
		constexpr uint32 ScreenView = 38;
		constexpr std::size_t RingPoints = 25;
		constexpr float RingStep = 0.2617994f;
		constexpr uint8 RimAlpha = 0xF0;

		FPlace Along(FPlace From, FPlace Way, float Distance)
		{
			return {From[0] + Way[0] * Distance, From[1] + Way[1] * Distance};
		}

		FColour Clear(FColour Colour) { return {Colour[0], Colour[1], Colour[2], 0}; }

		void QueueQuad(FDisplayList& List, uint32 View, const std::array<FPlace, 4>& Corners,
			const std::array<FColour, 4>& Colours)
		{
			std::array<FShapeVertex, 4> Vertices;
			for (std::size_t Corner = 0; Corner < Corners.size(); ++Corner)
			{
				Vertices[Corner] = {{Corners[Corner][0], Corners[Corner][1], 0.0f}, Colours[Corner], {}};
			}
			FShapeDrawItem Quad;
			Quad.Kind = static_cast<uint32>(EShapeKind::TriangleFan);
			Quad.Blend = Adding;
			Quad.Vertices = Vertices;
			List.Queue(View, LightLayer, 0, Quad);
		}

		/** The white band's light where the trail's own is an alpha: none below two thirds, and steeper from there. */
		FColour WhiteAt(uint8 Alpha, float Strength)
		{
			const int32 Left = std::max(0, 255 - 3 * (255 - Alpha));
			return {255, 255, 255, static_cast<uint8>(static_cast<int32>(Strength * static_cast<float>(Left)))};
		}

		/** An end rounded off: across the trail there and beyond it, away from the point beside it. */
		void QueueCap(FDisplayList& List, uint32 View, const FLightTrail& Trail, const FLightTrail::FPoint& End,
			FPlace Beside, FColour Colour, bool bWhiteAnyway)
		{
			const uint8 Alpha = static_cast<uint8>(static_cast<int32>(Trail.Strength * static_cast<float>(End.Colour[3])));
			if (Alpha == 0)
			{
				return;
			}
			FPlace Away{End.Place[0] - Beside[0], End.Place[1] - Beside[1]};
			const float Length = std::sqrt(Away[0] * Away[0] + Away[1] * Away[1]);
			constexpr float Epsilon = 1.1920929e-07f;
			Away = Epsilon <= Length ? FPlace{Away[0] * (1.0f / Length), Away[1] * (1.0f / Length)} : FPlace{};
			const FColour Edge = Clear(Colour);
			Colour[3] = Alpha;
			const FColour White = WhiteAt(Alpha, Trail.Strength);
			const auto Queue = [&](float Width, FColour Middle)
			{
				QueueQuad(List, View, {End.Place, Along(End.Place, End.Side, -Width), Along(End.Place, Away, Width),
					Along(End.Place, End.Side, Width)}, {Middle, Edge, Edge, Edge});
			};
			Queue(Trail.Width * OuterWidth, Colour);
			if (bWhiteAnyway || White[3] != 0)
			{
				Queue(Trail.Width * InnerWidth, White);
			}
		}

		void QueueGlow(FDisplayList& List, uint32 View, const FPhozon& Phozon, float X, uint32 Picture)
		{
			constexpr float HalfWidth = 24.0f, HalfHeight = 32.0f, TexelsAcross = 96.0f, TexelsDown = 128.0f;
			const FColour Lit{255, 255, 255, static_cast<uint8>(static_cast<int32>(Phozon.Alpha * 255.0f))};
			const float Left = X - HalfWidth, Right = X + HalfWidth;
			const float Top = Phozon.Place[1] - HalfHeight, Bottom = Phozon.Place[1] + HalfHeight;
			const std::array<FShapeVertex, 4> Vertices{{
				{{Left, Top, 0.0f}, Lit, {0.0f, 0.0f}}, {{Right, Top, 0.0f}, Lit, {TexelsAcross, 0.0f}},
				{{Right, Bottom, 0.0f}, Lit, {TexelsAcross, TexelsDown}}, {{Left, Bottom, 0.0f}, Lit, {0.0f, TexelsDown}},
			}};
			FShapeDrawItem Glow;
			Glow.Kind = static_cast<uint32>(EShapeKind::TriangleFan);
			Glow.Blend = Adding;
			Glow.Flags = ShapeDrawFlags::Bilinear;
			Glow.Texture = {Picture, 0};
			Glow.Vertices = Vertices;
			List.Queue(View, LightLayer, 0, Glow);
		}

		/** A ring drawn over the copy of the screen from the screen itself, its texels spread about its centre. */
		void QueueRing(FDisplayList& List, FPlace Centre, const FPhozonSparkles::FSparkle& Sparkle)
		{
			const std::span<const float> Quarter = GameQuarterSine();
			std::array<FShapeVertex, RingPoints + 1> Vertices;
			Vertices[0] = {{Centre[0], Centre[1], 0.0f}, {255, 255, 255, 255}, {Centre[0] + 0.5f, Centre[1] + 0.5f}};
			float Angle = 0.0f;
			for (std::size_t Point = 1; Point < Vertices.size(); ++Point)
			{
				const auto [Across, Down] = Simulation::TableWay(Quarter, Angle);
				const FPlace Rim{Centre[0] + Across * Sparkle.Radius, Centre[1] + Down * Sparkle.Radius};
				Vertices[Point] = {{Rim[0], Rim[1], 0.0f}, {255, 255, 255, RimAlpha},
					{Centre[0] + Sparkle.Shift * (Rim[0] - Centre[0]) + 0.5f,
						Centre[1] + Sparkle.Shift * (Rim[1] - Centre[1]) + 0.5f}};
				Angle += RingStep;
			}
			FShapeDrawItem Ring;
			Ring.Kind = static_cast<uint32>(EShapeKind::TriangleFan);
			Ring.Texture = ScreenPicture;
			Ring.Vertices = Vertices;
			List.Queue(ScreenView, 1, 0, Ring);
		}
	}

	void QueueLightTrail(FDisplayList& List, uint32 View, const FLightTrail& Trail, const FRefinedObjects& Objects)
	{
		std::vector<FLightTrail::FPoint> Points = Trail.Points();
		if (Points.size() < 2)
		{
			return;
		}
		for (FLightTrail::FPoint& Point : Points)
		{
			Point.Place[0] = Objects.NearerTheView(Point.Place[0]);
		}
		const float Outer = Trail.Width * OuterWidth, Inner = Trail.Width * InnerWidth;
		const FColour Edge = Clear(Trail.Colour);
		QueueCap(List, View, Trail, Points.front(), Points[1].Place, Trail.Colour, true);
		for (std::size_t Index = 0; Index + 1 < Points.size(); ++Index)
		{
			const FLightTrail::FPoint& From = Points[Index];
			const FLightTrail::FPoint& To = Points[Index + 1];
			FColour First = Edge, Second = Edge;
			First[3] = static_cast<uint8>(static_cast<int32>(Trail.Strength * static_cast<float>(From.Colour[3])));
			Second[3] = static_cast<uint8>(static_cast<int32>(Trail.Strength * static_cast<float>(To.Colour[3])));
			if (First[3] == 0 && Second[3] == 0)
			{
				continue;
			}
			const auto QueueBand = [&](float Width, FColour A, FColour C)
			{
				QueueQuad(List, View, {From.Place, Along(From.Place, From.Side, Width), Along(To.Place, To.Side, Width),
					To.Place}, {A, Edge, Edge, C});
				QueueQuad(List, View, {Along(From.Place, From.Side, -Width), From.Place, To.Place,
					Along(To.Place, To.Side, -Width)}, {Edge, A, C, Edge});
			};
			QueueBand(Outer, First, Second);
			const FColour FirstWhite = WhiteAt(First[3], Trail.Strength), SecondWhite = WhiteAt(Second[3], Trail.Strength);
			if (FirstWhite[3] != 0 || SecondWhite[3] != 0)
			{
				QueueBand(Inner, FirstWhite, SecondWhite);
			}
		}
		QueueCap(List, View, Trail, Points.back(), Points[Points.size() - 2].Place, Points.back().Colour, false);
	}

	void QueuePhozons(FDisplayList& List, uint32 View, const FRefinedObjects& Objects, std::optional<uint32> Glow)
	{
		if (Glow)
		{
			for (const FPhozon* Phozon : Objects.Phozons().Live())
			{
				if (static_cast<uint8>(static_cast<int32>(Phozon->Alpha * 255.0f)) != 0)
				{
					QueueGlow(List, View, *Phozon, Objects.NearerTheView(Phozon->Place[0]), *Glow);
				}
			}
		}
		Objects.Trails().ForEach([&](const FLightTrail& Trail) { QueueLightTrail(List, View, Trail, Objects); });

		const std::vector<FPhozonSparkles::FSparkle>& Sparkles = Objects.Sparkles().All();
		if (std::ranges::all_of(Sparkles, &FPhozonSparkles::FSparkle::bEnded))
		{
			return;
		}
		List.Queue(ScreenView, 0, 0, FScreenPassItem{FScreenPassItem::EPass::Take, {}});
		const Simulation::FMatrix44 ToScreen = Simulation::Invert(List.Settings[ScreenView].Pixels);
		for (const FPhozonSparkles::FSparkle& Sparkle : Sparkles)
		{
			if (!Sparkle.bEnded)
			{
				QueueRing(List, ConvertViewPoint(Sparkle.Place, List.Settings[View].Pixels, ToScreen,
					Simulation::EMultiplyAdd::Rounded), Sparkle);
			}
		}
		List.Queue(ScreenView, 2, 0, FScreenPassItem{FScreenPassItem::EPass::GiveBack, {}});
	}
}
