#include "Presentation/Classic/ClassicShow.h"

#include "Presentation/Classic/ClassicDirector.h"
#include "Presentation/RefinedViews.h"
#include "Simulation/Classic/ClassicPlayer.h"
#include "Simulation/Math/SingleFloat.h"
#include "Simulation/Math/TableSine.h"
#include "Text/GameTables.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace Psypher::Presentation
{
	using namespace Simulation;

	namespace
	{
		using FPoint = std::array<float, 2>;
		using FColour = std::array<uint8, 4>;

		constexpr float HalfWidth = 400.0f, HalfHeight = 224.0f;
		constexpr int32 AddsTo = 1;

		/** The pictures of the others' art. */
		constexpr int32 GlowPicture = 0, ShadowPicture = 1;
		constexpr float GlowWidth = 96.0f, GlowHeight = 128.0f;

		constexpr float TrailOpacity = 64.0f, TrailStep = 8.0f, TrailSight = 300.0f;

		/** The dark: its view; the players it lights, at most; the circle about each (wider under the draught that lights the dark),
		 * so far over her feet, in so many points round, the dark softening over a ring so much wider. */
		constexpr uint32 DarkView = 0x27;
		constexpr std::size_t MostLit = 8;
		constexpr FPoint LitWider{400.0f, 300.0f};
		constexpr float LitAbove = 96.0f, Softens = 130.0f;
		constexpr std::size_t LitPoints = 17;
		constexpr FColour Unlit{255, 255, 255, 255}, Lit{0, 0, 0, 255}, LitRim{0, 0, 0, 240}, Softened{0, 0, 0, 0};
		constexpr std::array<uint8, 3> MoteColour{200, 0, 255};

		void Band(std::vector<FShapeVertex>& Into, const FPoint& At, const FPoint& Side, const FColour& Colour)
		{
			Into.push_back({{At[0] - Side[0], At[1] - Side[1], 0.0f}, Colour, {}});
			Into.push_back({{At[0] + Side[0], At[1] + Side[1], 0.0f}, Colour, {}});
		}

		void QueueBand(FDisplayList& List, uint32 View, std::span<const FShapeVertex> Corners)
		{
			FShapeDrawItem Item;
			Item.Kind = static_cast<uint32>(EShapeKind::TriangleStrip);
			Item.Blend = AddsTo;
			Item.Vertices = Corners;
			List.Queue(View, 0, 0, Item);
		}

		void DrawTrail(FDisplayList& List, const FClassicTrail& Trail, float ViewX, float Sight)
		{
			const auto& Points = Trail.Points;
			if (!Trail.bShown || std::ranges::none_of(Points, [ViewX, Sight](const FPoint& At) { return std::fabs(At[0] - ViewX) < Sight; }))
			{
				return;
			}
			std::vector<FShapeVertex> Corners;
			constexpr std::size_t Last = FClassicTrail::Places - 1;
			for (std::size_t I = 0; I <= Last; ++I)
			{
				FPoint At = Points[I];
				if (I == Last && Trail.Interval != 0)
				{
					// The end draws in as its place's steps run out.
					const float Share = static_cast<float>(Trail.Left) / static_cast<float>(Trail.Interval);
					for (std::size_t J = 0; J < 2; ++J) { At[J] = Share * Points[Last][J] + (1.0f - Share) * Points[Last - 1][J]; }
				}
				const auto Opacity = static_cast<uint8>(Trail.Opacity - Trail.Opacity / 8 * static_cast<int32>(I));
				Band(Corners, At, Trail.Sides[I], {Trail.Colour[0], Trail.Colour[1], Trail.Colour[2], Opacity});
			}
			QueueBand(List, Trail.Layer, Corners);
		}

		void DrawMote(FDisplayList& List, const FClassicActor& Actor, const FClassicMote& Mote, uint32 Others)
		{
			if (!Mote.bShown) { return; }
			std::vector<FShapeVertex> Corners;
			for (std::size_t I = 0; I < FClassicMote::Places; ++I)
			{
				const float Opacity = std::max(0.0f, TrailOpacity - TrailStep * static_cast<float>(I)) * Mote.Opacity;
				Band(Corners, Mote.Points[I], Mote.Sides[I],
					{MoteColour[0], MoteColour[1], MoteColour[2], static_cast<uint8>(TruncateToInt32(Opacity))});
			}
			QueueBand(List, Actor.Layer, Corners);

			constexpr uint32 Swells = 16, Round = 32;
			const uint32 Time = Mote.Drawn & (Round - 1);
			const uint32 Swell = Time < Swells ? Time : Round - Time;
			const float Wide = static_cast<float>((Swell * 6 >> 4) + 18), High = static_cast<float>((Swell >> 1) + 24);
			const FColour Colour{255, 255, 255, static_cast<uint8>(TruncateToInt32(Mote.Opacity * 255.0f))};
			const std::array<FShapeVertex, 2> Glow{{
				{{Actor.Place[0] - Wide, Actor.Place[1] - High, 0.0f}, Colour, {0.0f, 0.0f}},
				{{Actor.Place[0] + Wide, Actor.Place[1] + High, 0.0f}, Colour, {GlowWidth, GlowHeight}}
			}};
			FShapeDrawItem Item;
			Item.Kind = static_cast<uint32>(EShapeKind::Rectangles);
			Item.Blend = AddsTo;
			Item.Flags = ShapeDrawFlags::Bilinear;
			Item.Vertices = Glow;
			Item.Texture = FTextureReference{Others, GlowPicture};
			List.Queue(Actor.Layer, 0, 0, Item);
		}

		void DrawStrip(FDisplayList& List, const FClassicStrip& Strip, uint32 View)
		{
			constexpr FColour AsItIs{128, 128, 128, 255};
			for (const FClassicStrip::FQuad& Quad : Strip.Quads)
			{
				std::array<FShapeVertex, 4> Corners;
				for (std::size_t Each = 0; Each < Corners.size(); ++Each)
				{
					const auto& [X, Y] = Quad.Corners[Each];
					Corners[Each] = {{X, Y, 0.0f}, AsItIs, {Quad.Texels[Each][0] / FClassicStrip::Across, Quad.Texels[Each][1] / FClassicStrip::Across}};
				}
				FShapeDrawItem Item;
				Item.Kind = static_cast<uint32>(EShapeKind::TriangleFan);
				Item.Blend = Quad.bAdds ? AddsTo : 0;
				Item.Flags = ShapeDrawFlags::Bilinear | ShapeDrawFlags::Normalized;
				Item.Vertices = Corners;
				Item.Texture = FTextureReference{Strip.Picture, 0};
				List.Queue(View, 0, 0, Item);
			}
		}

		void DrawShadow(FDisplayList& List, const FClassicActor::FShadow& Shadow, uint32 View, uint32 Others)
		{
			/** Where two stretches all but meet, their ends are one. */
			constexpr float Meets = 2.0f;
			const FColour Colour{Shadow.Colour[0], Shadow.Colour[1], Shadow.Colour[2], Shadow.Opacity};
			std::vector<FShapeVertex> Corners;
			for (std::size_t I = 0; I < Shadow.Stretches.size(); ++I)
			{
				const FClassicFloors::FStretch& Floor = Shadow.Stretches[I];
				float Right = Floor.To[0];
				if (I + 1 < Shadow.Stretches.size() && std::fabs(Shadow.Stretches[I + 1].From[0] - Right) <= Meets)
				{
					Right = Shadow.Stretches[I + 1].From[0];
				}
				Corners.push_back({{Floor.From[0], Floor.From[1] - Shadow.Up, 0.0f}, Colour, {Floor.Across[0], 0.0f}});
				Corners.push_back({{Right, Floor.To[1] - Shadow.Up, 0.0f}, Colour, {Floor.Across[1], 0.0f}});
				Corners.push_back({{Right, Floor.To[1] + Shadow.Down, 0.0f}, Colour, {Floor.Across[1], 1.0f}});
				Corners.push_back({{Floor.From[0], Floor.From[1] + Shadow.Down, 0.0f}, Colour, {Floor.Across[0], 1.0f}});
			}
			if (Corners.empty()) { return; }
			FShapeDrawItem Item;
			Item.Kind = static_cast<uint32>(EShapeKind::Quads);
			Item.Blend = Shadow.bAdds ? AddsTo : 0;
			Item.Flags = ShapeDrawFlags::Bilinear | ShapeDrawFlags::Normalized;
			Item.Vertices = Corners;
			Item.Texture = FTextureReference{Others, ShadowPicture};
			List.Queue(View, 0, 0, Item);
		}

		/** Shapes that add their light to what is there. */
		void QueueLight(FDisplayList& List, EShapeKind Kind, std::span<const FShapeVertex> Corners)
		{
			constexpr uint32 LightView = 0x26;
			FShapeDrawItem Item;
			Item.Kind = static_cast<uint32>(Kind);
			Item.Blend = AddsTo;
			Item.Vertices = Corners;
			List.Queue(LightView, 0, 0, Item);
		}

		/** What lies between two circles, from one colour to another (from the middle: a disc). */
		void DrawRing(FDisplayList& List, const std::array<float, 2>& At, float From, float To, const FColour& Inner, const FColour& Outer, int32 Sides = 16)
		{
			std::vector<FShapeVertex> Corners;
			for (int32 Side = 0; Side <= Sides; ++Side)
			{
				const float Angle = static_cast<float>(Side) * (2.0f * std::numbers::pi_v<float> / static_cast<float>(Sides));
				const float Across = std::sin(Angle), Down = std::cos(Angle);
				Corners.push_back({{At[0] + Across * From, At[1] + Down * From, 0.0f}, Inner, {}});
				Corners.push_back({{At[0] + Across * To, At[1] + Down * To, 0.0f}, Outer, {}});
			}
			QueueLight(List, EShapeKind::TriangleStrip, Corners);
		}

		void DrawSpark(FDisplayList& List, const FClassicSpark& Spark, const std::array<float, 2>& At)
		{
			if (Spark.Age <= FClassicSpark::Bursts)
			{
				const bool bWhite = Spark.Age < 4;
				const FColour Inner = bWhite ? FColour{255, 255, 255, 255} : Spark.bRed ? FColour{250, 0, 50, 64} : FColour{0, 150, 250, 64};
				const float Share = 1.0f - static_cast<float>(Spark.Age) / static_cast<float>(FClassicSpark::Bursts);
				DrawRing(List, At, 0.0f, Share * 100.0f, Inner, Inner);
				DrawRing(List, At, Share * 100.0f, Share * 150.0f, Inner, {0, 50, 250, 0});
			}
			const float Share = static_cast<float>(Spark.Age) / static_cast<float>(FClassicSpark::Glows);
			const uint8 Opacity = static_cast<uint8>(TruncateToInt32(96.0f - Share * 96.0f));
			const FColour Glow = Spark.bRed ? FColour{64, 0, 16, Opacity} : FColour{0, 0, 64, Opacity};
			DrawRing(List, At, 0.0f, Share * 200.0f + 100.0f, Glow, Glow);
			DrawRing(List, At, Share * 200.0f + 100.0f, Share * 200.0f + 200.0f, Glow, {0, 0, 50, 0});
			if (FClassicSpark::Shines < Spark.Age) { return; }
			constexpr float Length = 300.0f, HalfWide = 16.0f;
			std::vector<FShapeVertex> Corners;
			for (const float Angle : Spark.Rays)
			{
				const float Sine = std::sin(Angle), Cosine = std::cos(Angle);
				const auto Corner = [&](float X, float Y, uint8 Opaque)
				{
					Corners.push_back({{At[0] + X * Cosine - Y * Sine, At[1] + X * Sine + Y * Cosine, 0.0f}, {255, 255, 255, Opaque}, {}});
				};
				Corner(0.0f, 0.0f, 16);
				Corner(Length, HalfWide, 0);
				Corner(Length, -HalfWide, 0);
			}
			QueueLight(List, EShapeKind::Triangles, Corners);
		}

		/** A ring of light, strongest along its middle: the wider it spreads the fainter it is, and one that closes in is as strong to its end. */
		void DrawRingOfLight(FDisplayList& List, const FClassicRing& Ring, const std::array<float, 2>& At)
		{
			constexpr FColour Edge{0xFF, 0xF5, 0xC8, 0};
			constexpr int32 Sides = 32, Strongest = 0x40, Closing = 0x20;
			constexpr float Spreads = 32.0f, HalfWide = 16.0f, Closes = 64.0f;
			const int32 Age = static_cast<int32>(Ring.Age), Lasts = static_cast<int32>(Ring.Lasts());
			FColour Middle = Edge;
			Middle[3] = static_cast<uint8>(Ring.bCloses ? Closing : std::max(Strongest - Age * Strongest / Lasts, 0));
			const float Inside = Ring.bCloses ? 0.0f : static_cast<float>(Age) * Spreads;
			const float Along = Ring.bCloses ? static_cast<float>(Lasts - Age) * Closes : Inside + HalfWide;
			DrawRing(List, At, Inside, Along, Edge, Middle, Sides);
			DrawRing(List, At, Along, Along + (Ring.bCloses ? Closes : HalfWide), Middle, Edge, Sides);
		}

		FSnapshotItem WholeScreen(const FDisplayList& List, bool bForFrame)
		{
			return {KeptPicture, {0, 0, static_cast<int16>(List.Screen.Width), static_cast<int16>(RefinedScreenHeight)}, bForFrame};
		}

		/** What is seen there once more, in a disc that grows over it: drawn together, and less so the older it is. */
		void DrawGlint(FDisplayList& List, const FClassicGlint& Glint, const std::array<float, 2>& At)
		{
			constexpr uint32 GlintView = 0x25;
			constexpr int32 Sides = 12;
			constexpr float Grows = 5.0f, Wider = 0.2f;
			constexpr FColour White{255, 255, 255, 255};
			const FMatrix44& View = List.Settings[GlintView].View;
			const float Age = static_cast<float>(Glint.Age), Radius = Age * Grows;
			const float Seen = Radius * (1.0f + Wider * (static_cast<float>(FClassicGlint::Lasts) - Age) / static_cast<float>(FClassicGlint::Lasts));
			const auto Corner = [&](const FPoint& Shown, const FPoint& From) -> FShapeVertex
			{
				const FPoint On = TransformPoint(View, From[0], From[1]);
				return {{Shown[0], Shown[1], 0.0f}, White, {std::clamp(0.5f + On[0] / List.Screen.Across(HalfWidth * 2.0f), 0.0f, 1.0f), std::clamp(0.5f + On[1] / (HalfHeight * 2.0f), 0.0f, 1.0f)}};
			};
			std::vector<FShapeVertex> Corners{Corner(At, At)};
			for (int32 Side = 0; Side <= Sides; ++Side)
			{
				const float Angle = static_cast<float>(Side) * (2.0f * std::numbers::pi_v<float> / static_cast<float>(Sides));
				const FPoint Way{std::cos(Angle), std::sin(Angle)};
				Corners.push_back(Corner({At[0] + Way[0] * Radius, At[1] + Way[1] * Radius}, {At[0] + Way[0] * Seen, At[1] + Way[1] * Seen}));
			}
			List.Queue(GlintView, 0, 0, WholeScreen(List, true));
			FShapeDrawItem Item;
			Item.Kind = static_cast<uint32>(EShapeKind::TriangleFan);
			Item.Flags = ShapeDrawFlags::Bilinear | ShapeDrawFlags::Normalized | ShapeDrawFlags::OpaqueTexture;
			Item.Vertices = Corners;
			Item.Texture = KeptPicture;
			List.Queue(GlintView, 0, 0, Item);
		}

		void DrawPicture(FDisplayList& List, const FClassicPicture& Picture)
		{
			if (Picture.bShown) { QueueSpriteDraws(List, Picture.Sprite, Picture.Look, Picture.Picture); }
		}

		/** The picture kept, larger by so much about the middle of the screen. */
		void DrawKept(FDisplayList& List, uint8 Opacity, float Scale)
		{
			const FColour Colour{255, 255, 255, Opacity};
			const float Wide = List.Screen.Across(HalfWidth) * Scale, High = HalfHeight * Scale;
			const std::array<FShapeVertex, 2> Corners{{{{-Wide, -High, 0.0f}, Colour, {0.0f, 0.0f}}, {{Wide, High, 0.0f}, Colour, {1.0f, 1.0f}}}};
			FShapeDrawItem Item;
			Item.Kind = static_cast<uint32>(EShapeKind::Rectangles);
			Item.Flags = ShapeDrawFlags::Bilinear | ShapeDrawFlags::Normalized | ShapeDrawFlags::OpaqueTexture;
			Item.Vertices = Corners;
			Item.Texture = KeptPicture;
			List.Queue(ClassicViews::OverAll, 0, 0, Item);
		}
	}

	void SetupClassicViews(FDisplayList& List)
	{
		const FMatrix44 Projection = RefinedProjection(List.Screen.Across(HalfWidth * 2.0f), HalfHeight * 2.0f, false);
		for (uint32 View = 0; View < ClassicViews::Count; ++View)
		{
			FViewSettings& Settings = List.Settings[View];
			SetViewport(Settings, 0.0f, 0.0f, List.Screen.Width, RefinedScreenHeight);
			Settings.Order = static_cast<uint32>(ELayerOrder::Ascending);
			SetProjection(Settings, Projection);
			SetView(Settings, FMatrix44::Identity());
		}
	}

	void DrawClassicActors(FDisplayList& List, const FClassicWorld& World, uint32 Others)
	{
		const auto Effects = [&](const FClassicActor* Of)
		{
			for (const FClassicEffect& Effect : World.Effects)
			{
				if (Effect.Of == Of) { DrawPicture(List, Effect.Picture); }
			}
		};
		const float Sight = TrailSight + (List.Screen.Across(HalfWidth) - HalfWidth) / World.Zoom;
		for (const std::unique_ptr<FClassicActor>& Actor : World.Actors())
		{
			for (const FClassicPicture* Held : Actor->Under()) { DrawPicture(List, *Held); }
			if (Actor->Mote) { DrawMote(List, *Actor, *Actor->Mote, Others); }
			else { DrawPicture(List, Actor->Picture); }
			if (Actor->Strip) { DrawStrip(List, *Actor->Strip, Actor->Layer); }
			for (const FClassicPicture* Held : Actor->Over()) { DrawPicture(List, *Held); }
			if (Actor->Trail) { DrawTrail(List, *Actor->Trail, World.View[0] + World.PictureAside, Sight); }
			if (Actor->Shadow) { DrawShadow(List, *Actor->Shadow, World.GroundLayer + 1u, Others); }
			Effects(Actor.get());
		}
		Effects(nullptr);
		for (const FClassicGlint& Glint : World.Glints) { DrawGlint(List, Glint, {World.Around(Glint.Place[0]), Glint.Place[1]}); }
		for (const FClassicRing& Ring : World.Rings) { DrawRingOfLight(List, Ring, {World.Around(Ring.Place[0]), Ring.Place[1]}); }
		if (World.Spark) { DrawSpark(List, *World.Spark, {World.Around(World.Spark->Place[0]), World.Spark->Place[1]}); }
	}

	void DrawClassicDark(FDisplayList& List, const FClassicWorld& World)
	{
		// A blank copy made white, black where each is lit; the screen made less by it.
		List.Queue(DarkView, 0, 0, FScreenPassItem{FScreenPassItem::EPass::Blank, {}});
		const float Across = List.Screen.Across(HalfWidth);
		const std::array<FShapeVertex, 4> Whole{{{{-Across, -HalfHeight, 0.0f}, Unlit, {}}, {{Across, -HalfHeight, 0.0f}, Unlit, {}},
			{{Across, HalfHeight, 0.0f}, Unlit, {}}, {{-Across, HalfHeight, 0.0f}, Unlit, {}}}};
		FShapeDrawItem Screen;
		Screen.World.Rows[3] = {World.View[0] + World.PictureAside, World.View[1], 0.0f, 1.0f};
		Screen.Kind = static_cast<uint32>(EShapeKind::TriangleFan);
		Screen.Vertices = Whole;
		List.Queue(DarkView, 0, 0, Screen);
		std::size_t Lights = 0;
		const std::span<const float> Quarter = GameQuarterSine();
		for (const std::unique_ptr<FClassicActor>& Actor : World.Actors())
		{
			const FClassicCharacter* const Body = Actor->AsCharacter();
			const float Far = Body != nullptr ? Body->LitAbout() : 0.0f;
			if (Far <= 0.0f || MostLit <= Lights++) { continue; }
			const FPoint About = Body->IsUnder(ClassicCharm::LightsTheDark) ? LitWider : FPoint{Far, Far};
			// Each point is reckoned from where one is seen and taken back from it, as the original's are (its height from where
			// one is across, as it is there too).
			const FPoint Seen{World.Around(Body->Place[0]) - World.View[0], World.Around(Body->Place[0] - LitAbove) - World.View[1]};
			std::vector<FShapeVertex> Disc(LitPoints * 2), Ring(LitPoints * 2);
			for (std::size_t Point = 0; Point < LitPoints; ++Point)
			{
				const auto [Cosine, Sine] = TableWay(Quarter, static_cast<float>(Point) * 6.2831855f * 0.0625f);
				const auto Off = [&Seen, Cosine, Sine](float AcrossBy, float DownBy) -> std::array<float, 3>
				{
					return {Seen[0] + Cosine * AcrossBy - Seen[0], Seen[1] + Sine * DownBy - Seen[1], 0.0f};
				};
				Disc[Point * 2] = {Off(0.0f, 0.0f), Lit, {}};
				Disc[Point * 2 + 1] = Ring[Point * 2] = {Off(About[0], About[1]), LitRim, {}};
				Ring[Point * 2 + 1] = {Off(About[0] + Softens, About[1] + Softens), Softened, {}};
			}
			for (const std::vector<FShapeVertex>* Each : {&Disc, &Ring})
			{
				FShapeDrawItem Item;
				Item.World.Rows[3] = {Body->Place[0], Body->Place[1] - LitAbove, 0.0f, 1.0f};
				Item.Kind = static_cast<uint32>(EShapeKind::TriangleStrip);
				Item.Vertices = *Each;
				List.Queue(DarkView, 0, 0, Item);
			}
		}
		List.Queue(DarkView, 0, 0, FScreenPassItem{FScreenPassItem::EPass::Subtract, {}});
	}

	void DrawClassicFade(FDisplayList& List, uint32 View, const FColour& Colour)
	{
		if (Colour[3] == 0) { return; }
		const float Across = List.Screen.Across(HalfWidth);
		const std::array<FShapeVertex, 2> Corners{{{{-Across, -HalfHeight, 0.0f}, Colour, {}}, {{Across, HalfHeight, 0.0f}, Colour, {}}}};
		FShapeDrawItem Item;
		Item.World = Invert(List.Settings[View].View);
		Item.Kind = static_cast<uint32>(EShapeKind::Rectangles);
		Item.Vertices = Corners;
		List.Queue(View, 0, 0, Item);
	}

	void QueueClassicLetters(FDisplayList& List, uint32 View, int32 Layer, const FClassicTextFrame& Frame, uint32 FontPicture)
	{
		if (!Frame.bDrawn) { return; }
		std::vector<FTextGlyph> Glyphs;
		Glyphs.reserve(Frame.Quads.size());
		for (const FClassicQuad& Quad : Frame.Quads)
		{
			FTextGlyph& Glyph = Glyphs.emplace_back();
			for (std::size_t Corner = 0; Corner < 4; ++Corner)
			{
				Glyph.Corners[Corner] = {Quad.Corners[Corner * 2], Quad.Corners[Corner * 2 + 1]};
				Glyph.Texels[Corner] = {Quad.TexCoords[Corner * 2], Quad.TexCoords[Corner * 2 + 1]};
			}
			Glyph.Colour = Quad.Colour;
			Glyph.Page = Quad.Page;
		}
		FTextDrawItem Item;
		Item.World.Rows[0][0] = Item.World.Rows[1][1] = Frame.Scale;
		Item.World.Rows[3] = {Frame.X, Frame.Y, 0.0f, 1.0f};
		Item.Glyphs = Glyphs;
		Item.Picture = FontPicture;
		List.Queue(View, Layer, 0, Item);
	}

	void DrawClassicKept(FDisplayList& List, FClassicDirector& Director)
	{
		if (const uint8 Opacity = Director.KeptOpacity(); Opacity != 0) { DrawKept(List, Opacity, 1.0f); }
		if (const uint8 Opacity = Director.WaveOpacity(); Opacity != 0)
		{
			List.Queue(ClassicViews::OverAll, 0, 0, WholeScreen(List, true));
			DrawKept(List, Opacity, Director.WaveScale());
		}
		if (Director.WantsPicture())
		{
			List.Queue(ClassicViews::Last, 0, 0, WholeScreen(List, false));
			Director.PictureKept();
		}
	}
}
