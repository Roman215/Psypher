#include "Presentation/Interface/ButtonPictures.h"

#include "Presentation/Interface/ButtonLetters.h"
#include "Presentation/Interface/Canvas.h"

#include <algorithm>
#include <cmath>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

namespace Psypher::Presentation
{
	namespace
	{
		/** The page's pixels to a unit of the interface, its width, and what is left free about a picture. */
		constexpr float Density = FCanvas::Density;
		constexpr int32 PageWidth = 512, Gutter = 2;
		/** How far a button goes down as it is pressed, and how much brighter it is then. */
		constexpr float Pressed = 1.125f;
		constexpr uint8 Glow = 0x58;

		using FPoint = FCanvasPoint;
		using FColour = FCanvasColour;
		constexpr FColour Black{8, 8, 10}, White{244, 246, 250}, Shade{14, 15, 18};

		/** A box and its corners' roundness, the two above and the two below. */
		struct FBox
		{
			float X = 0.0f, Y = 0.0f, Width = 0.0f, Height = 0.0f;
			std::array<float, 4> Round{};

			FBox Within(float Sides, float Above, float Below) const
			{
				FBox Inner{X + Sides, Y + Above, Width - 2.0f * Sides, Height - Above - Below, Round};
				for (float& Corner : Inner.Round)
				{
					Corner = std::max(Corner - Sides, 0.5f);
				}
				return Inner;
			}
			FPoint Middle() const { return {X + Width / 2.0f, Y + Height / 2.0f}; }
			/** How far a point lies outside it, less than none within. */
			float To(FPoint At) const
			{
				const FPoint Centre = Middle();
				const std::size_t Corner = (At.Y < Centre.Y ? 0u : 2u) + (At.X < Centre.X ? 0u : 1u);
				const float Radius = Round[Corner];
				const float Across = std::fabs(At.X - Centre.X) - Width / 2.0f + Radius, Down = std::fabs(At.Y - Centre.Y) - Height / 2.0f + Radius;
				return Length(std::max(Across, 0.0f), std::max(Down, 0.0f)) + std::min(std::max(Across, Down), 0.0f) - Radius;
			}
		};

		void Paint(FCanvas& Canvas, const FBox& Box, FColour Above, FColour Below)
		{
			Canvas.Paint([&Box](FPoint At) { return Box.To(At); }, Above, Below, Box.Y, Box.Y + Box.Height);
		}

		/** Strokes over their own shadow. */
		void Stroke(FCanvas& Canvas, const std::vector<std::pair<FPoint, FPoint>>& Strokes, float Half, FColour Colour)
		{
			const auto To = [&Strokes, Half](FPoint At)
			{
				float Near = 1000.0f;
				for (const auto& [From, Onto] : Strokes)
				{
					Near = std::min(Near, ToSegment(At, From, Onto).first);
				}
				return Near - Half;
			};
			Canvas.Paint([&To](FPoint At) { return To({At.X - 0.6f, At.Y - 0.8f}) - 0.3f; }, Shade);
			Canvas.Paint(To, Colour);
		}

		/** What is left between two letters, of a capital's height. */
		constexpr float LetterGap = 0.3f;

		/** How wide letters are, a capital so high. */
		float LettersWidth(std::string_view Letters, float Tall)
		{
			float Width = -LetterGap;
			for (const char Letter : Letters)
			{
				Width += ButtonLetter(Letter).Width + LetterGap;
			}
			return Width * Tall;
		}

		/** Letters about a middle. */
		void Write(FCanvas& Canvas, std::string_view Letters, FPoint Middle, float Tall, float Half, FColour Colour)
		{
			std::vector<std::pair<FPoint, FPoint>> Strokes;
			float Pen = Middle.X - LettersWidth(Letters, Tall) / 2.0f;
			for (const char Letter : Letters)
			{
				const FButtonLetter& Drawn = ButtonLetter(Letter);
				const auto Place = [&](const std::array<float, 2>& Point) { return FPoint{Pen + Point[0] * Tall, Middle.Y + (Point[1] - 0.5f) * Tall}; };
				for (const auto& Stroke : Drawn.Strokes)
				{
					for (std::size_t Point = 1; Point < Stroke.size(); ++Point)
					{
						Strokes.emplace_back(Place(Stroke[Point - 1]), Place(Stroke[Point]));
					}
				}
				Pen += (Drawn.Width + LetterGap) * Tall;
			}
			Stroke(Canvas, Strokes, Half, Colour);
		}

		/** A round button, dark as the game's are. */
		void Disc(FCanvas& Canvas, FPoint Middle, float Radius)
		{
			const auto Round = [Middle](float Within) { return [Middle, Within](FPoint At) { return Length(At.X - Middle.X, At.Y - Middle.Y) - Within; }; };
			const float Top = Middle.Y - Radius, Bottom = Middle.Y + Radius;
			Canvas.Paint(Round(Radius), Black);
			Canvas.Paint(Round(Radius - 1.1f), {96, 98, 104}, {40, 41, 45}, Top, Bottom);
			Canvas.Paint(Round(Radius - 2.2f), {62, 63, 68}, {22, 22, 25}, Top, Bottom);
		}

		/** A shoulder button's plate, or a trigger's. */
		void Plate(FCanvas& Canvas, const FBox& Box)
		{
			Paint(Canvas, Box, Black, Black);
			Paint(Canvas, Box.Within(1.1f, 1.1f, 1.1f), {142, 150, 164}, {58, 63, 74});
			Paint(Canvas, Box.Within(2.0f, 2.4f, 1.6f), {88, 95, 108}, {64, 70, 82});
		}

		/** A key, its face higher than its foot. */
		void Key(FCanvas& Canvas, const FBox& Box)
		{
			Paint(Canvas, Box, Black, Black);
			Paint(Canvas, Box.Within(1.0f, 1.0f, 1.0f), {70, 75, 86}, {34, 37, 44});
			Paint(Canvas, Box.Within(2.4f, 1.7f, 4.2f), {104, 111, 126}, {70, 76, 90});
		}

		std::array<float, 4> Corners(float All) { return {All, All, All, All}; }

		/** The picture a page is made of: where it stands from the pen, in units. */
		struct FPicture
		{
			FCanvas Canvas;
			float X = 0.0f, Y = 0.0f;
		};

		constexpr float DiscSize = 27.4f, DiscX = -2.06f, DiscY = -3.4f;

		FPicture RoundButton(std::string_view Letter, FColour Colour)
		{
			FPicture Made{FCanvas(DiscSize, DiscSize), DiscX, DiscY};
			const FPoint Middle{DiscSize / 2.0f, DiscSize / 2.0f};
			Disc(Made.Canvas, Middle, 13.2f);
			Write(Made.Canvas, Letter, Middle, 11.0f, 1.2f, Colour);
			return Made;
		}

		/** The top of a stick, which is pressed down, with its two letters. */
		FPicture StickButton(std::string_view Letters)
		{
			FPicture Made{FCanvas(DiscSize, DiscSize), DiscX, DiscY};
			const FPoint Middle{DiscSize / 2.0f, DiscSize / 2.0f};
			Disc(Made.Canvas, Middle, 13.2f);
			Disc(Made.Canvas, Middle, 11.0f);
			Write(Made.Canvas, Letters, Middle, 8.0f, 0.9f, White);
			return Made;
		}

		/** One with strokes of its own, from its middle. */
		FPicture RoundButton(std::vector<std::pair<FPoint, FPoint>> Strokes)
		{
			FPicture Made{FCanvas(DiscSize, DiscSize), DiscX, DiscY};
			const FPoint Middle{DiscSize / 2.0f, DiscSize / 2.0f};
			Disc(Made.Canvas, Middle, 13.2f);
			for (auto& [From, Onto] : Strokes)
			{
				From = {From.X + Middle.X, From.Y + Middle.Y};
				Onto = {Onto.X + Middle.X, Onto.Y + Middle.Y};
			}
			Stroke(Made.Canvas, Strokes, 0.95f, White);
			return Made;
		}

		FPicture Shoulder(std::string_view Letters, bool bTrigger, bool bLeft)
		{
			constexpr float Width = 34.0f, Height = 21.0f, Higher = 4.0f, Outer = 8.0f, Corner = 3.5f;
			const float Tall = Height + (bTrigger ? Higher : 0.0f);
			FPicture Made{FCanvas(Width, Tall), -4.0f, bTrigger ? -2.0f : 0.5f};
			const FBox Box{0.0f, 0.0f, Width, Tall, bTrigger ? std::array<float, 4>{9.0f, 9.0f, Corner, Corner}
				: std::array<float, 4>{bLeft ? Outer : Corner, bLeft ? Corner : Outer, Corner, Corner}};
			Plate(Made.Canvas, Box);
			Write(Made.Canvas, Letters, {Width / 2.0f, Tall / 2.0f + (bTrigger ? 0.8f : 0.0f)}, 8.8f, 1.0f, White);
			return Made;
		}

		/** A letter alone stands larger on a key than a word does. */
		constexpr float KeyHeight = 25.0f, LetterTall = 10.0f, WordTall = 7.2f;
		bool IsWord(std::string_view Letters) { return 1 < Letters.size(); }

		float KeyWidth(std::string_view Letters)
		{
			return std::max(KeyHeight, LettersWidth(Letters, IsWord(Letters) ? WordTall : LetterTall) + 12.0f);
		}

		FPicture OneKey(FKeyNumber Number)
		{
			const std::string_view Letters = KeyLabel(Number);
			const float Width = KeyWidth(Letters);
			FPicture Made{FCanvas(Width, KeyHeight), -1.0f, -2.0f};
			const FBox Box{0.0f, 0.0f, Width, KeyHeight, Corners(4.0f)};
			Key(Made.Canvas, Box);
			const FPoint Face = Box.Within(2.4f, 1.7f, 4.2f).Middle();
			Write(Made.Canvas, Letters, Face, IsWord(Letters) ? WordTall : LetterTall, IsWord(Letters) ? 0.75f : 1.0f, White);
			return Made;
		}

		/** Several keys at once, small: beside each other, or the first above the others. */
		FPicture SomeKeys(std::span<const FKeyNumber> Numbers)
		{
			constexpr float Size = 15.5f, Apart = 0.5f, Tall = 6.4f, Small = 4.6f;
			const bool bCross = Numbers.size() == 4;
			const auto Wide = [=](FKeyNumber Number)
			{
				return std::max(Size, LettersWidth(KeyLabel(Number), KeyLabel(Number).size() == 1 ? Tall : Small) + 7.0f);
			};
			// Those in the row below, or all of them, in the order left, down, right.
			std::vector<FKeyNumber> Row(Numbers.begin(), Numbers.end());
			if (bCross)
			{
				Row = {Numbers[2], Numbers[1], Numbers[3]};
			}
			float Width = -Apart;
			for (const FKeyNumber Number : Row)
			{
				Width += Wide(Number) + Apart;
			}
			const float Height = bCross ? 2.0f * Size + Apart : Size;
			FPicture Made{FCanvas(Width, Height), -1.0f, bCross ? -6.0f : 2.0f};
			const auto Draw = [&Made](FKeyNumber Number, float X, float Y, float Across)
			{
				const FBox Box{X, Y, Across, Size, Corners(3.0f)};
				Paint(Made.Canvas, Box, Black, Black);
				Paint(Made.Canvas, Box.Within(0.9f, 0.9f, 0.9f), {70, 75, 86}, {34, 37, 44});
				const FBox Face = Box.Within(1.7f, 1.3f, 2.8f);
				Paint(Made.Canvas, Face, {104, 111, 126}, {70, 76, 90});
				const std::string_view Letters = KeyLabel(Number);
				Write(Made.Canvas, Letters, Face.Middle(), Letters.size() == 1 ? Tall : Small, Letters.size() == 1 ? 0.7f : 0.5f, White);
			};
			float Pen = 0.0f;
			for (std::size_t Each = 0; Each < Row.size(); ++Each)
			{
				const float Across = Wide(Row[Each]);
				if (bCross && Each == 1)
				{
					const float Above = Wide(Numbers[0]);
					Draw(Numbers[0], Pen + (Across - Above) / 2.0f, 0.0f, Above);
				}
				Draw(Row[Each], Pen, Height - Size, Across);
				Pen += Across + Apart;
			}
			return Made;
		}

		/** Pictures laid on a page as they come, and the animations they are shown by. */
		class FPageMaker
		{
		public:
			FPageMaker(const FSpriteAnimationSet& Game, int32 MovesAs)
			{
				Made.ByNumber.fill(-1);
				for (auto& Keys : Made.ByControl)
				{
					Keys.fill(-1);
				}
				const FSpriteSequence& Moves = Game.Sequences[Game.Animations[static_cast<std::size_t>(MovesAs)].FirstSequence];
				Like = Moves;
				KeysLike.assign(Game.Keys.begin() + Moves.FirstKey, Game.Keys.begin() + Moves.FirstKey + Moves.Keys);
				FSpriteAnimationSet& Set = Made.Sprites;
				Set.Name = "Buttons";
				Set.MostTracks = 1;
				Set.Transforms.push_back({.Scale = {1.0f, 1.0f}, .Colour = {255, 255, 255, 255}});
				FSpriteColourFan Whole, Brighter;
				Whole.fill({255, 255, 255, 255});
				Brighter.fill({255, 255, 255, Glow});
				Set.ColourFans = {Whole, Brighter};
			}

			int16 Add(const FPicture& Picture)
			{
				const FCanvas& Canvas = Picture.Canvas;
				if (PageWidth < Across + Canvas.Width + Gutter)
				{
					Across = Gutter;
					Top += Tallest + Gutter;
					Tallest = 0;
				}
				const std::array<int32, 2> Place{Across, Top};
				Across += Canvas.Width + Gutter;
				Tallest = std::max(Tallest, Canvas.Height);
				Rows.resize(static_cast<std::size_t>((Top + Tallest + Gutter) * PageWidth * 4));
				for (int32 Row = 0; Row < Canvas.Height; ++Row)
				{
					for (int32 Column = 0; Column < Canvas.Width; ++Column)
					{
						const std::array<uint8, 4> Pixel = Canvas.At(Column, Row);
						std::copy(Pixel.begin(), Pixel.end(), Rows.begin() + ((Place[1] + Row) * PageWidth + Place[0] + Column) * 4);
					}
				}
				return Show(Picture, Place);
			}

			FButtonPictures Take()
			{
				Made.Page.Name = "Buttons";
				Made.Page.Format = ETextureFormat::Rgba8;
				Made.Page.Width = PageWidth;
				Made.Page.Height = static_cast<uint32>(Rows.size()) / (PageWidth * 4);
				Made.Page.Levels.push_back(std::move(Rows));
				return std::move(Made);
			}

			FButtonPictures Made;

		private:
			static FSpritePointFan Fan(float X0, float Y0, float X1, float Y1)
			{
				return {{{(X0 + X1) / 2.0f, (Y0 + Y1) / 2.0f}, {X0, Y0}, {X1, Y0}, {X1, Y1}, {X0, Y1}, {X0, Y0}}};
			}

			/** The animation of one: at rest, then down and brighter, for as long as the game's. */
			int16 Show(const FPicture& Picture, std::array<int32, 2> Place)
			{
				FSpriteAnimationSet& Set = Made.Sprites;
				const auto Next = [](const auto& Table) { return static_cast<uint16>(Table.size()); };
				const float Width = static_cast<float>(Picture.Canvas.Width), Height = static_cast<float>(Picture.Canvas.Height);
				const std::array<float, 4> Bounds{Picture.X, Picture.Y, Picture.X + Width / Density, Picture.Y + Height / Density + Pressed};
				const uint16 OnPage = Next(Set.TextureFans), Stands = Next(Set.PositionFans), Rests = Next(Set.Frames);
				const float Left = static_cast<float>(Place[0]), Above = static_cast<float>(Place[1]);
				Set.TextureFans.push_back(Fan(Left, Above, Left + Width, Above + Height));
				Set.PositionFans.push_back(Fan(Bounds[0], Bounds[1], Bounds[2], Bounds[3] - Pressed));
				Set.PositionFans.push_back(Fan(Bounds[0], Bounds[1] + Pressed, Bounds[2], Bounds[3]));
				const uint32 First = static_cast<uint32>(Set.Parts.size());
				const auto Part = [&](uint8 Blend, uint16 Colours, uint16 Positions)
				{
					Set.Parts.push_back({.Flags = SpritePartFlags::Bilinear, .Blend = Blend, .TextureCoordinates = OnPage, .Colours = Colours,
						.Positions = Positions});
				};
				constexpr uint8 Adds = 1;
				Part(0, 0, Stands);
				Part(0, 0, static_cast<uint16>(Stands + 1));
				Part(Adds, 1, static_cast<uint16>(Stands + 1));
				Set.Frames.push_back({.Bounds = Bounds, .FirstPart = First, .Parts = 1});
				Set.Frames.push_back({.Bounds = Bounds, .FirstPart = First + 1, .Parts = 2});
				FSpriteAnimation Animation;
				Animation.Bounds = Bounds;
				Animation.FirstSequence = Next(Set.Sequences);
				Animation.Tracks = 1;
				FSpriteSequence Sequence = Like;
				Sequence.FirstKey = Next(Set.Keys);
				for (std::size_t Each = 0; Each < KeysLike.size(); ++Each)
				{
					FSpriteKey Step = KeysLike[Each];
					Step.Frame = static_cast<uint16>(Rests + (Each + 1 == KeysLike.size() ? 1 : 0));
					Step.Transform = 0;
					Set.Keys.push_back(Step);
				}
				Set.Sequences.push_back(Sequence);
				Set.Animations.push_back(std::move(Animation));
				return static_cast<int16>(Set.Animations.size() - 1);
			}

			FSpriteSequence Like;
			std::vector<FSpriteKey> KeysLike;
			std::vector<uint8> Rows;
			int32 Across = Gutter, Top = Gutter, Tallest = 0;
		};
	}

	FButtonPictures DrawPadButtons(EButtonStyle Style, const FSpriteAnimationSet& Game, int32 MovesAs)
	{
		using namespace ButtonNumber;
		FPageMaker Page(Game, MovesAs);
		const auto Give = [&Page](int32 Number, const FPicture& Picture) { Page.Made.ByNumber[static_cast<std::size_t>(Number)] = Page.Add(Picture); };
		if (Style == EButtonStyle::PlayStation)
		{
			Give(L3, StickButton("L3"));
			Give(R3, StickButton("R3"));
			return Page.Take();
		}
		if (Style == EButtonStyle::Nintendo)
		{
			Give(L3, StickButton("LS"));
			Give(R3, StickButton("RS"));
			Give(Circle, RoundButton("A", White));
			Give(Cross, RoundButton("B", White));
			Give(Triangle, RoundButton("X", White));
			Give(Square, RoundButton("Y", White));
			Give(L1, Shoulder("L", false, true));
			Give(R1, Shoulder("R", false, false));
			Give(L2, Shoulder("ZL", true, true));
			Give(R2, Shoulder("ZR", true, false));
			Give(Options, RoundButton({{{-5.0f, 0.0f}, {5.0f, 0.0f}}, {{0.0f, -5.0f}, {0.0f, 5.0f}}}));
			Give(TouchPad, RoundButton({{{-5.0f, 0.0f}, {5.0f, 0.0f}}}));
			return Page.Take();
		}
		Give(L3, StickButton("LS"));
		Give(R3, StickButton("RS"));
		Give(Circle, RoundButton("B", {240, 84, 70}));
		Give(Cross, RoundButton("A", {120, 208, 84}));
		Give(Triangle, RoundButton("Y", {248, 206, 62}));
		Give(Square, RoundButton("X", {84, 164, 246}));
		Give(L1, Shoulder("LB", false, true));
		Give(R1, Shoulder("RB", false, false));
		Give(L2, Shoulder("LT", true, true));
		Give(R2, Shoulder("RT", true, false));
		// Three lines, and two windows of which one lies behind the other.
		Give(Options, RoundButton({{{-5.0f, -4.0f}, {5.0f, -4.0f}}, {{-5.0f, 0.0f}, {5.0f, 0.0f}}, {{-5.0f, 4.0f}, {5.0f, 4.0f}}}));
		Give(TouchPad, RoundButton({{{-5.5f, -4.8f}, {2.0f, -4.8f}}, {{-5.5f, -4.8f}, {-5.5f, 1.2f}}, {{-2.0f, -1.2f}, {5.5f, -1.2f}},
			{{-2.0f, 4.8f}, {5.5f, 4.8f}}, {{-2.0f, -1.2f}, {-2.0f, 4.8f}}, {{5.5f, -1.2f}, {5.5f, 4.8f}}, {{2.0f, -4.8f}, {2.0f, -3.6f}},
			{{-5.5f, 1.2f}, {-4.4f, 1.2f}}}));
		return Page.Take();
	}

	FButtonPictures DrawKeys(const FKeyBindings& Bindings, const FSpriteAnimationSet& Game, int32 MovesAs)
	{
		using namespace ButtonNumber;
		FPageMaker Page(Game, MovesAs);
		for (std::size_t Control = 0; Control < Bindings.Keys.size(); ++Control)
		{
			for (std::size_t Each = 0; Each < FKeyBindings::Each; ++Each)
			{
				if (const FKeyNumber Key = Bindings.Keys[Control][Each]; Key != NoKey)
				{
					Page.Made.ByControl[Control][Each] = Page.Add(OneKey(Key));
				}
			}
		}
		const auto Give = [&Page](int32 Number, std::size_t Control)
		{
			Page.Made.ByNumber[static_cast<std::size_t>(Number)] = Page.Made.ByControl[Control][0];
		};
		for (const auto& [Number, Button] : {std::pair{Circle, EPadButton::Circle}, {Cross, EPadButton::Cross}, {Triangle, EPadButton::Triangle},
			{Square, EPadButton::Square}, {L1, EPadButton::L1}, {R1, EPadButton::R1}, {L2, EPadButton::L2}, {R2, EPadButton::R2},
			{Options, EPadButton::Options}, {TouchPad, EPadButton::TouchPad}})
		{
			Give(Number, PadControl::Of(Button));
		}
		for (const auto& [Number, First] : {std::pair{LeftStick, PadControl::LeftStickUp}, {RightStick, PadControl::RightStickUp},
			{Pad, PadControl::Of(EPadButton::Up)}})
		{
			std::array<FKeyNumber, 4> Ways{};
			for (std::size_t Way = 0; Way < Ways.size(); ++Way)
			{
				Ways[Way] = Bindings.Keys[First + Way][0];
				// The right stick's left and right come before its up and down.
				Give(Number + static_cast<int32>(Number == RightStick ? Way ^ 2 : Way), First + Way);
			}
			const auto Several = [&](int32 Which, std::span<const FKeyNumber> Keys)
			{
				Page.Made.ByNumber[static_cast<std::size_t>(Number + Which)] = Page.Add(SomeKeys(Keys));
			};
			Several(UpAndDown, std::span(Ways).first(2));
			Several(LeftAndRight, std::span(Ways).last(2));
			Several(EveryWay, Ways);
		}
		return Page.Take();
	}
}
