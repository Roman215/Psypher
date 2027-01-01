#include "Presentation/Classic/ClassicRadar.h"

#include "Presentation/Classic/ClassicStage.h"
#include "Presentation/Interface/MapWindow.h"
#include "Presentation/SpriteSubmission.h"
#include "Simulation/Classic/ClassicCharacter.h"
#include "Simulation/Classic/ClassicWorld.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace Psypher::Presentation
{
	using namespace Simulation;

	namespace
	{
		constexpr float Smaller = 0.1f, IconSize = 0.49f;
		/** What the camera looks at stands there. */
		constexpr std::array<float, 2> Middle{400.0f / 3.0f, -174.0f};
		constexpr float Left = -475.0f / 3.0f, Top = -294.0f, Width = 3350.0f / 3.0f, Height = 300.0f, UnderGround = 10.0f;
		constexpr FMapWindow Window{{Left + Width * 0.5f, Top + Height * 0.5f}, {Width, Height}, 3};
		constexpr float ScreenTop = -224.0f, ScreenSide = 400.0f;
		/** So far past the edge of the original's screen, on a wider one, its ground fades out. */
		constexpr float FadesOver = 80.0f;
		/** So near two stretches of ground are one. */
		constexpr float Joins = 1.0f;
		constexpr std::array<uint8, 4> Above{0, 0, 0, 0x7F}, Below{64, 64, 64, 0x7F}, Seen{255, 255, 255, 0x20};
		/** Half of what is seen, as small. */
		constexpr std::array<float, 2> SeenHalf{40.0f, 22.4f};
		constexpr uint32 LayersShown = 0x23;

		struct FStretch
		{
			std::array<float, 2> From, To;

			std::array<float, 2> At(float X) const
			{
				const float Share = (X - From[0]) / (To[0] - From[0]);
				return {X, From[1] + (To[1] - From[1]) * Share};
			}
		};

		/** The corners of what stands over a stretch, as much of it as is seen at its two ends. */
		void Stand(std::vector<FShapeVertex>& Corners, const FStretch& Of, float SeenFrom = 1.0f, float SeenTo = 1.0f)
		{
			const auto Corner = [&Corners](float X, float Y, std::array<uint8, 4> Colour, float Shown)
			{
				Colour[3] = static_cast<uint8>(static_cast<float>(Colour[3]) * Shown);
				Corners.push_back({{X, Y, 0.0f}, Colour, {}});
			};
			Corner(Of.From[0], ScreenTop, Above, SeenFrom);
			Corner(Of.To[0], ScreenTop, Above, SeenTo);
			Corner(Of.To[0], Of.To[1], Below, SeenTo);
			Corner(Of.From[0], Of.From[1], Below, SeenFrom);
		}
	}

	FClassicRadar::FClassicRadar(const FClassicPen& InPen, uint32 InEdges, bool bInBlind)
		: Pen(InPen), Edges(InEdges), Blind(Pen.Sprite("NO_INDICATION_00", ClassicViews::Cockpit)), bBlind(bInBlind)
	{
		Sign.Flags |= SpriteFlags::Playing;
		Sign.DisplayList = static_cast<int16>(ClassicViews::Cockpit);
		Blind.Matrix.Rows[3] = {Middle[0], Middle[1], 0.0f, 1.0f};
	}

	void FClassicRadar::DrawGround(FDisplayList& List, const FClassicWorld& World, const FScreenMask& Mask, float Beside) const
	{
		const bool bWide = FScreenSpan::Usual < List.Screen.Shown;
		const float Edge = ScreenSide + Beside, End = bWide ? Edge + FadesOver : ScreenSide;
		// Ground that reaches the edge of the original's screen goes on past it as the area goes round.
		const float Lap = bWide && World.bGoesRound && ScreenSide <= Middle[0] + World.Width * Smaller * 0.5f ? World.Width * Smaller : 0.0f;
		std::vector<FStretch> Ground;
		float Lowest = Top;
		for (const FAreaFloor& Floor : World.Floors.All())
		{
			const float Run = Floor.To[0] - Floor.From[0];
			if (Run <= 0.0f) { continue; }
			const auto Down = [&World](float Y) { return Middle[1] + (Y - World.Camera[1]) * Smaller; };
			const float X = Middle[0] + (World.Around(Floor.From[0]) - World.Camera[0]) * Smaller;
			FStretch Of{{X, Down(Floor.From[1])}, {X + Run * Smaller, Down(Floor.To[1])}};
			Lowest = std::max({Lowest, Of.From[1], Of.To[1]});
			if (Of.To[0] < -ScreenSide) { continue; }
			while (Of.From[0] <= End)
			{
				for (const FStretch& Other : Ground)
				{
					if (std::fabs(Other.To[0] - Of.From[0]) < Joins) { Of.From[0] = Other.To[0]; }
					else if (std::fabs(Other.From[0] - Of.To[0]) < Joins) { Of.To[0] = Other.From[0]; }
				}
				Ground.push_back(Of);
				if (Lap == 0.0f) { break; }
				for (float* const Each : {&Of.From[0], &Of.To[0]}) { *Each += Lap; }
			}
		}
		List.Queue(ClassicViews::Cockpit, 0, 0, FScissorItem{static_cast<uint32>(EScissorKind::Units), Left, Top, Width, Lowest + UnderGround - Top});
		std::vector<FShapeVertex> Corners;
		for (const FStretch& Of : Ground)
		{
			if (!bWide || Of.To[0] <= Edge)
			{
				Stand(Corners, Of);
				continue;
			}
			const float Fades = std::max(Of.From[0], Edge), Ends = std::min(Of.To[0], End);
			if (Of.From[0] < Fades) { Stand(Corners, {Of.From, Of.At(Fades)}); }
			if (Fades < Ends) { Stand(Corners, {Of.At(Fades), Of.At(Ends)}, (End - Fades) / FadesOver, (End - Ends) / FadesOver); }
		}
		if (!Corners.empty())
		{
			FShapeDrawItem Item;
			Item.Kind = static_cast<uint32>(EShapeKind::Quads);
			Item.Vertices = Corners;
			Item.Mask = Mask;
			List.Queue(ClassicViews::Cockpit, 0, 0, Item);
		}
	}

	void FClassicRadar::Draw(FDisplayList& List, const FClassicWorld& World, float Zoom, bool bBlindNow, float Beside)
	{
		if (bBlind || bBlindNow)
		{
			Pen.Draw(List, Blind);
			return;
		}
		const FScreenMask Mask = Window.Mask(Edges, List.Screen);
		DrawGround(List, World, Mask, Beside);
		FSpriteLook Look;
		Look.Mask = Mask;
		for (const auto& Actor : World.Actors())
		{
			const FClassicCharacter* const Of = Actor->AsCharacter();
			if (Of == nullptr || Of->Icon().Art.Animations == nullptr || !Of->Picture.bShown || Of->bGone || Of->IsGripped() || LayersShown <= Of->Layer) { continue; }
			Sign.Set = Of->Icon().Art.Animations;
			if (!Sign.SetAnimation(Of->Animation(), Of->Picture.Sprite.Time, nullptr)) { continue; }
			const bool bMirrored = (Of->Side < 0.0f) != Of->bOtherWay;
			Sign.Matrix = ScaleRotateZXY({bMirrored ? -IconSize : IconSize, IconSize}, {0.0f, 0.0f, Of->Tilt});
			Sign.Matrix.Rows[3] = {Middle[0] + (World.Around(Of->Place[0]) - World.Camera[0]) * Smaller,
				Middle[1] + (Of->Place[1] - World.Camera[1]) * Smaller + static_cast<float>(Of->Icon().Down), 0.0f, 1.0f};
			const auto& Shade = Of->Icon().Shade;
			const auto& Tint = Of->Tint();
			SetSpriteColour(Sign, 0, {Tint[0] * Shade[0], Tint[1] * Shade[1], Tint[2] * Shade[2], Tint[3] * Shade[3]});
			Sign.Pose();
			QueueSpriteDraws(List, Sign, Look, Of->Icon().Art.Picture);
		}
		const std::array<float, 2> Half{SeenHalf[0] / Zoom, SeenHalf[1] / Zoom};
		const auto Corner = [&Half](float X, float Y) { return FShapeVertex{{Middle[0] + Half[0] * X, Middle[1] + Half[1] * Y, 0.0f}, Seen, {}}; };
		const std::array<FShapeVertex, 5> Round{Corner(-1.0f, -1.0f), Corner(1.0f, -1.0f), Corner(1.0f, 1.0f), Corner(-1.0f, 1.0f), Corner(-1.0f, -1.0f)};
		FShapeDrawItem Item;
		Item.Kind = static_cast<uint32>(EShapeKind::LineStrip);
		Item.Vertices = Round;
		Item.Mask = Mask;
		List.Queue(ClassicViews::Cockpit, 0, 0, Item);
		List.Queue(ClassicViews::Cockpit, 0, 0, FScissorItem{});
	}
}
