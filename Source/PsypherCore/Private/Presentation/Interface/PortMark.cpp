#include "Presentation/Interface/PortMark.h"

#include "Presentation/Interface/Canvas.h"
#include "Presentation/Interface/InterfaceArtwork.h"
#include "Simulation/Interface/GameUpdates.h"
#include "Text/PortLines.h"

#include <numbers>
#include <span>
#include <string_view>

namespace Psypher::Presentation
{
	namespace
	{
		using FPoint = FCanvasPoint;
		using FColour = FCanvasColour;

		/** The pictures of a mark's set. */
		enum EPicture : int32 { CrystalPicture, ShinePicture, NamePicture };

		/** In the mark: its name, both pictures' sizes, and the line's end; how high its letters are, and the width they have beside the
		 * crystal. */
		constexpr std::array<float, 2> CrystalSize{100.0f, 132.0f}, NameAt{80.0f, 30.0f}, NameSize{264.0f, 76.0f}, LineEnd{332.0f, 106.0f};
		constexpr float LineHeight = 25.0f, LineWidth = 262.0f;
		constexpr std::array<uint8, 4> PlainLine{0xD8, 0xE4, 0xFF, 0xFF}, NewLine{0xFF, 0xD8, 0x70, 0xFF};
		/** On a screen of 1920 x 1080: how large the mark is shown, and where its corner stands from the middle, the opposite one staying in
		 * the screen's. */
		constexpr float Shown = 0.85f;
		constexpr std::array<float, 2> Screen{1920.0f, 1080.0f}, Corner{938.0f - (NameAt[0] + NameSize[0]) * Shown, 506.0f - CrystalSize[1] * Shown};
		constexpr int32 ComesIn = 20, ShinesFor = 150;

		constexpr FColour Navy{12, 20, 64};

		/** The crystal's corners from its top on, round to the right, and the two where its faces meet: its light has room about it. */
		constexpr std::array<FPoint, 6> Rim{FPoint{68.8f, 20.0f}, {73.4f, 50.1f}, {61.3f, 83.6f}, {27.4f, 112.0f}, {25.3f, 67.7f}, {43.3f, 36.3f}};
		constexpr FPoint Upper{52.5f, 44.7f}, Lower{36.6f, 76.9f};

		struct FFace
		{
			std::vector<FPoint> Corners;
			FColour Above{}, Below{};
		};

		/** How far a point lies outside a figure, less than none within. */
		float ToFigure(FPoint At, std::span<const FPoint> Corners)
		{
			float Near = 1000.0f;
			bool bWithin = false;
			for (std::size_t Each = 0; Each < Corners.size(); ++Each)
			{
				const FPoint A = Corners[Each], B = Corners[(Each + 1) % Corners.size()];
				Near = std::min(Near, ToSegment(At, A, B).first);
				if ((A.Y <= At.Y) != (B.Y <= At.Y) && At.X < A.X + (At.Y - A.Y) / (B.Y - A.Y) * (B.X - A.X)) { bWithin = !bWithin; }
			}
			return bWithin ? -Near : Near;
		}

		/** Light about what begins so far away: how much of it is left there. */
		float GlowAt(float Away, float Reaches)
		{
			const float Left = std::clamp(1.0f - (Away - 1.0f) / Reaches, 0.0f, 1.0f);
			return Left * Left;
		}

		/** A line of a pen that is pressed more and less: straight or bent, and half its breadth where it begins, midway and where it ends. */
		struct FStroke
		{
			std::array<FPoint, 4> Bends;
			std::array<float, 3> Half;
		};
		FStroke Straight(FPoint From, FPoint Onto, std::array<float, 3> Half)
		{
			const auto Along = [&](float Part) { return FPoint{From.X + (Onto.X - From.X) * Part, From.Y + (Onto.Y - From.Y) * Part}; };
			return {{From, Along(1.0f / 3.0f), Along(2.0f / 3.0f), Onto}, Half};
		}

		/** A capital, its height 1. */
		struct FLetter
		{
			std::vector<FStroke> Strokes;
			float Width = 0.0f;
		};

		/** A blade that stands on its point, with its hilt. */
		void AddBlade(FLetter& Letter, float X)
		{
			Letter.Strokes.push_back(Straight({X, 0.045f}, {X + 0.006f, 1.07f}, {0.066f, 0.080f, 0.006f}));
			Letter.Strokes.push_back(Straight({X - 0.17f, 0.075f}, {X + 0.15f, -0.035f}, {0.006f, 0.040f, 0.012f}));
		}

		FLetter LetterOf(char Which)
		{
			constexpr float Stem = 0.17f;
			constexpr FStroke Bowl{{FPoint{Stem, 0.035f}, {Stem + 0.60f, -0.06f}, {Stem + 0.60f, 0.63f}, {Stem, 0.565f}}, {0.030f, 0.080f, 0.010f}};
			FLetter Made;
			switch (Which)
			{
			case 'P':
				AddBlade(Made, Stem);
				Made.Strokes.push_back(Bowl);
				Made.Width = 0.65f;
				break;
			case 'S':
				Made.Strokes = {{{FPoint{0.585f, 0.20f}, {0.42f, -0.12f}, {-0.06f, 0.02f}, {0.10f, 0.34f}}, {0.008f, 0.052f, 0.072f}},
					{{FPoint{0.10f, 0.34f}, {0.22f, 0.56f}, {0.70f, 0.50f}, {0.55f, 0.82f}}, {0.072f, 0.082f, 0.066f}},
					{{FPoint{0.55f, 0.82f}, {0.40f, 1.10f}, {0.10f, 1.02f}, {-0.01f, 0.76f}}, {0.066f, 0.050f, 0.006f}}};
				Made.Width = 0.64f;
				break;
			case 'Y':
				Made.Strokes = {{{FPoint{-0.06f, -0.03f}, {0.12f, 0.02f}, {0.22f, 0.30f}, {0.36f, 0.56f}}, {0.010f, 0.088f, 0.058f}},
					{{FPoint{0.76f, -0.05f}, {0.62f, 0.02f}, {0.50f, 0.30f}, {0.36f, 0.56f}}, {0.008f, 0.040f, 0.040f}},
					Straight({0.36f, 0.52f}, {0.366f, 1.07f}, {0.060f, 0.078f, 0.006f})};
				Made.Width = 0.70f;
				break;
			case 'H':
				AddBlade(Made, Stem);
				AddBlade(Made, 0.63f);
				Made.Strokes.push_back(Straight({0.10f, 0.525f}, {0.70f, 0.475f}, {0.012f, 0.044f, 0.012f}));
				Made.Width = 0.82f;
				break;
			case 'E':
				AddBlade(Made, Stem);
				Made.Strokes.push_back(Straight({Stem, 0.040f}, {0.60f, 0.055f}, {0.034f, 0.050f, 0.006f}));
				Made.Strokes.push_back(Straight({Stem, 0.505f}, {0.52f, 0.480f}, {0.026f, 0.044f, 0.006f}));
				Made.Strokes.push_back({{FPoint{0.165f, 0.93f}, {0.30f, 1.00f}, {0.48f, 0.99f}, {0.64f, 0.86f}}, {0.020f, 0.066f, 0.006f}});
				Made.Width = 0.64f;
				break;
			default:
				AddBlade(Made, Stem);
				Made.Strokes.push_back(Bowl);
				Made.Strokes.push_back({{FPoint{0.24f, 0.55f}, {0.40f, 0.60f}, {0.52f, 0.92f}, {0.84f, 1.05f}}, {0.030f, 0.086f, 0.004f}});
				Made.Width = 0.78f;
				break;
			}
			return Made;
		}

		/** How far each pixel of a canvas lies outside what has been written there, as far as that is asked for. */
		class FWritten
		{
		public:
			explicit FWritten(const FCanvas& Canvas)
				: Width(Canvas.Width), Height(Canvas.Height), Away(static_cast<std::size_t>(Width * Height), Reach) {}

			void Write(const FStroke& Stroke, FPoint From, float Tall)
			{
				constexpr int32 Pieces = 14;
				FPoint Last{};
				float LastHalf = 0.0f;
				for (int32 Each = 0; Each <= Pieces; ++Each)
				{
					const float T = static_cast<float>(Each) / static_cast<float>(Pieces), U = 1.0f - T;
					const std::array<float, 4> By{U * U * U, 3.0f * U * U * T, 3.0f * U * T * T, T * T * T};
					FPoint At{};
					for (std::size_t Bend = 0; Bend < By.size(); ++Bend)
					{
						At.X += By[Bend] * Stroke.Bends[Bend].X;
						At.Y += By[Bend] * Stroke.Bends[Bend].Y;
					}
					At = {From.X + At.X * Tall, From.Y + At.Y * Tall};
					const auto [Begins, Midway, Ends] = Stroke.Half;
					const float Half = std::max(U * U * Begins + 2.0f * U * T * (2.0f * Midway - (Begins + Ends) * 0.5f) + T * T * Ends, 0.0f) * Tall;
					if (Each != 0) { Join(Last, LastHalf, At, Half); }
					Last = At;
					LastHalf = Half;
				}
			}

			float At(std::size_t Pixel) const { return Away[Pixel]; }

		private:
			/** Farther than any light about it goes. */
			static constexpr float Reach = 12.0f;

			void Join(FPoint A, float HalfOfA, FPoint B, float HalfOfB)
			{
				const float Beyond = Reach + std::max(HalfOfA, HalfOfB);
				const auto Pixel = [](float At, int32 Most) { return std::clamp(static_cast<int32>(At * FCanvas::Density), 0, Most); };
				const int32 Left = Pixel(std::min(A.X, B.X) - Beyond, Width), Right = Pixel(std::max(A.X, B.X) + Beyond, Width);
				const int32 Top = Pixel(std::min(A.Y, B.Y) - Beyond, Height), Foot = Pixel(std::max(A.Y, B.Y) + Beyond, Height);
				for (int32 Row = Top; Row < Foot; ++Row)
				{
					for (int32 Column = Left; Column < Right; ++Column)
					{
						const auto [Off, Along] = ToSegment(FCanvas::MiddleOf(Column, Row), A, B);
						float& Now = Away[static_cast<std::size_t>(Row * Width + Column)];
						Now = std::min(Now, Off - (HalfOfA + (HalfOfB - HalfOfA) * Along));
					}
				}
			}

			int32 Width, Height;
			std::vector<float> Away;
		};

		/** The colours down the name, by how far down they stand in it. */
		FColour NameShade(float Down)
		{
			struct FStep
			{
				float At;
				FColour Colour;
			};
			constexpr std::array Steps{FStep{0.0f, {255, 255, 255}}, FStep{0.45f, {206, 232, 255}}, FStep{0.55f, {134, 184, 250}}, FStep{1.0f, {214, 238, 255}}};
			std::size_t Next = 1;
			while (Next + 1 < Steps.size() && Steps[Next].At < Down) { ++Next; }
			const FStep &Before = Steps[Next - 1], &After = Steps[Next];
			const float Part = std::clamp((Down - Before.At) / (After.At - Before.At), 0.0f, 1.0f);
			FColour Shade{};
			for (std::size_t Each = 0; Each < Shade.size(); ++Each) { Shade[Each] = Before.Colour[Each] + (After.Colour[Each] - Before.Colour[Each]) * Part; }
			return Shade;
		}

		FTexture DrawName()
		{
			constexpr FColour Light{40, 70, 190};
			constexpr float Tall = 45.0f, Top = 13.0f, Left = 10.0f, Gap = 0.07f, Outline = 2.2f, Lit = 0.5f, Reaches = 8.0f;
			FCanvas Canvas(NameSize[0], NameSize[1], Light);
			FWritten Written(Canvas);
			FPoint Pen{Left, Top};
			for (const char Which : std::string_view("PSYPHER"))
			{
				const FLetter Letter = LetterOf(Which);
				for (const FStroke& Stroke : Letter.Strokes) { Written.Write(Stroke, Pen, Tall); }
				Pen.X += (Letter.Width + Gap) * Tall;
			}
			const auto Plain = [](FColour Colour) { return [Colour](FPoint) { return Colour; }; };
			Canvas.Lay([&](FPoint, std::size_t Pixel) { return GlowAt(Written.At(Pixel), Reaches) * Lit; }, Plain(Light));
			Canvas.Lay([&](FPoint, std::size_t Pixel) { return FCanvas::CoverOf(Written.At(Pixel) - Outline); }, Plain(Navy));
			Canvas.Lay([&](FPoint, std::size_t Pixel) { return FCanvas::CoverOf(Written.At(Pixel)); },
				[](FPoint At) { return NameShade((At.Y - Top) / Tall); });
			return Canvas.Texture();
		}

		FTexture DrawCrystal()
		{
			constexpr FColour Light{96, 170, 255}, Edge{196, 232, 255}, Glint{250, 253, 255}, Spark{228, 190, 255};
			constexpr float Outline = 1.7f, Lit = 0.45f, Reaches = 9.0f;
			FCanvas Canvas(CrystalSize[0], CrystalSize[1], Light);
			const auto Plain = [](FColour Colour) { return [Colour](FPoint) { return Colour; }; };
			Canvas.Lay([](FPoint At, std::size_t) { return GlowAt(ToFigure(At, Rim), Reaches) * Lit; }, Plain(Light));
			Canvas.Paint([](FPoint At) { return ToFigure(At, Rim) - Outline; }, Navy);
			const std::array Faces{FFace{{Rim[5], Rim[0], Upper}, {150, 214, 255}, {110, 180, 250}}, FFace{{Rim[0], Rim[1], Upper}, {214, 244, 255}, {150, 220, 255}},
				FFace{{Rim[5], Upper, Lower, Rim[4]}, {74, 140, 240}, {36, 84, 206}}, FFace{{Upper, Rim[1], Rim[2], Lower}, {120, 200, 255}, {44, 120, 236}},
				FFace{{Rim[4], Lower, Rim[3]}, {34, 64, 184}, {20, 38, 140}}, FFace{{Lower, Rim[2], Rim[3]}, {56, 120, 234}, {28, 64, 190}}};
			// Each a little over the next, so that nothing shows between two.
			constexpr float Over = 0.35f, FromRim = 0.2f;
			for (const FFace& Face : Faces)
			{
				const auto [Highest, Lowest] = std::ranges::minmax(Face.Corners, {}, &FPoint::Y);
				Canvas.Paint([&](FPoint At) { return std::max(ToFigure(At, Face.Corners) - Over, ToFigure(At, Rim) + FromRim); }, Face.Above, Face.Below,
					Highest.Y, Lowest.Y);
			}
			constexpr float Thin = 0.35f, Clear = 0.75f;
			const std::pair<FPoint, FPoint> Edges[]{{Rim[0], Upper}, {Rim[5], Upper}, {Upper, Rim[1]}, {Upper, Lower}, {Rim[4], Lower}, {Lower, Rim[2]}, {Lower, Rim[3]}};
			for (const auto& [From, Onto] : Edges)
			{
				Canvas.Lay([&, A = From, B = Onto](FPoint At, std::size_t)
				{
					return FCanvas::CoverOf(std::max(ToSegment(At, A, B).first - Thin, ToFigure(At, Rim) + Thin)) * Clear;
				}, Plain(Edge));
			}
			// A glint on its brightest face, widest midway; and two sparks beside it.
			constexpr std::array<FPoint, 3> Along{FPoint{65.9f, 31.7f}, {62.6f, 51.0f}, {58.8f, 71.9f}};
			constexpr float GlintHalf = 2.0f;
			Canvas.Paint([&](FPoint At)
			{
				const auto [First, OfFirst] = ToSegment(At, Along[0], Along[1]);
				const auto [Second, OfSecond] = ToSegment(At, Along[1], Along[2]);
				return std::min(First - GlintHalf * OfFirst, Second - GlintHalf * (1.0f - OfSecond));
			}, Glint);
			for (const auto& [Middle, Points] : {std::pair{FPoint{16.1f, 41.3f}, 7.0f}, {FPoint{79.7f, 87.7f}, 8.5f}})
			{
				Canvas.Lay([At = Middle, Size = Points](FPoint Pixel, std::size_t)
				{
					const float Out = std::sqrt(std::fabs(Pixel.X - At.X) / Size) + std::sqrt(std::fabs(Pixel.Y - At.Y) / Size) - 1.0f;
					return FCanvas::CoverOf(Out * Size * 0.45f);
				}, Plain(Spark));
			}
			return Canvas.Texture();
		}

		/** The light that is added to the crystal as it shines. */
		FTexture DrawShine()
		{
			constexpr FColour Light{150, 205, 255};
			constexpr float Within = 0.6f, Reaches = 17.0f;
			FCanvas Canvas(CrystalSize[0], CrystalSize[1], Light);
			Canvas.Lay([](FPoint At, std::size_t) { return GlowAt(std::max(ToFigure(At, Rim), 1.0f), Reaches) * Within; }, [&](FPoint) { return Light; });
			return Canvas.Texture();
		}

		FPictureWidget& Picture(FWidget& In, uint32 Set, int32 Index, const std::array<float, 2>& At, const std::array<float, 2>& Size)
		{
			FPictureWidget& Made = In.Carry<FPictureWidget>(Size);
			Made.Position = {At[0] + Size[0] * 0.5f, At[1] + Size[1] * 0.5f};
			Made.Texels = {Size[0] * FCanvas::Density, Size[1] * FCanvas::Density};
			Made.Picture = Set;
			Made.Index = Index;
			return Made;
		}
	}

	std::vector<FTexture> FPortMark::Draw()
	{
		static const std::vector<FTexture> Drawn{DrawCrystal(), DrawShine(), DrawName()};
		return Drawn;
	}

	FPortMark::FPortMark(const FInterfaceArtwork& InArtwork, uint32 Pictures, int32 View, const std::array<float, 2>& InScreen)
		: Artwork(InArtwork), Usual(InScreen), Shine([&]() -> FPictureWidget&
		{
			Picture(Root, Pictures, CrystalPicture, {}, CrystalSize);
			return Picture(Root, Pictures, ShinePicture, {}, CrystalSize);
		}()), Told([&]() -> FTextWidget&
		{
			Picture(Root, Pictures, NamePicture, NameAt, NameSize);
			return Root.Carry<FTextWidget>(Artwork, EGameFont::A);
		}())
	{
		Root.View = View;
		Root.Scale = {Usual[0] / Screen[0] * Shown, Usual[1] / Screen[1] * Shown};
		Root.Colour.Now[3] = 0;
		Root.FadeIn(ComesIn);
		constexpr int32 Adds = 1;
		Shine.Blend = Adds;
		Shine.bHidden = true;
		Told.Across = ETextAlignment::End;
		Told.Down = ETextAlignment::Centre;
		Told.Position = LineEnd;
		Told.MostWidth = LineWidth * Root.Scale[0];
		Told.bShadow = true;
	}

	void FPortMark::Follow(const IGameUpdates& Updates)
	{
		const FUpdateNews& News = Updates.News();
		const bool bNewer = News.State == EUpdateState::Newer;
		const std::string Line = bNewer ? std::string(Artwork.Letters.PortLine(Artwork.Language, PortLine::UpdateAvailable)) + "  " + News.Version : Updates.Running();
		if (Line == Told.Text())
		{
			return;
		}
		Told.SetText(Line);
		Told.SetSize(LineHeight);
		Told.Colour.Now = bNewer ? NewLine : PlainLine;
		Shine.bHidden = !bNewer;
		Clock = 0;
	}

	void FPortMark::Draw(FDisplayList& List)
	{
		const float Turn = static_cast<float>(Clock) / static_cast<float>(ShinesFor) * 2.0f * std::numbers::pi_v<float>;
		Shine.Colour.Now[3] = static_cast<uint8>(std::lround((0.5f - 0.5f * std::cos(Turn)) * 255.0f));
		// In the corner of the whole picture, however wide it is.
		Root.Position = {Corner[0] * Usual[0] / Screen[0] + (List.Screen.Across(Usual[0]) - Usual[0]) * 0.5f, Corner[1] * Usual[1] / Screen[1]};
		Root.Draw(List);
	}

	void FPortMark::Step()
	{
		Root.Step();
		Clock = (Clock + 1) % ShinesFor;
	}
}
