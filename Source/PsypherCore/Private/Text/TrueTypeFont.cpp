#include "Text/TrueTypeFont.h"

#include "Foundation/BigEndian.h"

#include <algorithm>
#include <cmath>
#include <optional>

namespace Psypher
{
	namespace
	{
		constexpr uint32 Tag(const char (&Name)[5])
		{
			return static_cast<uint32>(Name[0]) << 24 | static_cast<uint32>(Name[1]) << 16 | static_cast<uint32>(Name[2]) << 8
				| static_cast<uint32>(Name[3]);
		}

		constexpr int32 DeepestPart = 5;

		/** A curve's lines: a curve of this font's letters bends little, and is small. */
		constexpr int32 CurveLines = 8;

		/** Adds a line's share of each row's pixels: what lies right of it, summed up along the row later. */
		void AddLine(const std::array<float, 2>& From, const std::array<float, 2>& To, const FCoverage& Size, std::vector<float>& Sums)
		{
			if (From[1] == To[1])
			{
				return;
			}
			const float Way = From[1] < To[1] ? 1.0f : -1.0f;
			const std::array<float, 2>& Top = From[1] < To[1] ? From : To;
			const std::array<float, 2>& Bottom = From[1] < To[1] ? To : From;
			const float Slope = (Bottom[0] - Top[0]) / (Bottom[1] - Top[1]);
			const int32 Last = std::min(static_cast<int32>(std::ceil(Bottom[1])), Size.Height);
			for (int32 Row = std::max(static_cast<int32>(std::floor(Top[1])), 0); Row < Last; ++Row)
			{
				const float Upper = std::max(Top[1], static_cast<float>(Row)), Lower = std::min(Bottom[1], static_cast<float>(Row + 1));
				const float Share = (Lower - Upper) * Way;
				if (Lower <= Upper)
				{
					continue;
				}
				const float Widest = static_cast<float>(Size.Width);
				const float XUpper = std::clamp(Top[0] + (Upper - Top[1]) * Slope, 0.0f, Widest);
				const float XLower = std::clamp(Top[0] + (Lower - Top[1]) * Slope, 0.0f, Widest);
				const float Left = std::min(XUpper, XLower), Right = std::max(XUpper, XLower);
				float* Sum = Sums.data() + static_cast<std::size_t>(Row) * static_cast<std::size_t>(Size.Width + 2);
				const int32 FirstPixel = static_cast<int32>(Left), LastPixel = static_cast<int32>(std::ceil(Right));
				if (LastPixel <= FirstPixel + 1)
				{
					const float Covered = 1.0f - ((Left + Right) * 0.5f - static_cast<float>(FirstPixel));
					Sum[FirstPixel] += Share * Covered;
					Sum[FirstPixel + 1] += Share * (1.0f - Covered);
					continue;
				}
				// Across several pixels: the area right of the line grows by the trapezium each of them cuts from it.
				const float PerPixel = 1.0f / (Right - Left);
				float Before = 0.0f;
				for (int32 Pixel = FirstPixel; Pixel < LastPixel; ++Pixel)
				{
					const float In = std::max(Left, static_cast<float>(Pixel)), Out = std::min(Right, static_cast<float>(Pixel + 1));
					const float Crossed = (Out - Left) * PerPixel, Entered = (In - Left) * PerPixel;
					const float Area = (Entered + Crossed) * 0.5f * (Out - In) + Crossed * (static_cast<float>(Pixel + 1) - Out);
					Sum[Pixel] += Share * (Area - Before);
					Before = Area;
				}
				Sum[LastPixel] += Share * (1.0f - Before);
			}
		}
	}

	TResult<FTrueTypeFont> FTrueTypeFont::Open(std::vector<uint8> File)
	{
		FTrueTypeFont Font;
		Font.Bytes = std::move(File);
		const std::span<const uint8> Bytes(Font.Bytes);
		if (Bytes.size() < 12 || BigEndian::ReadU32(Bytes, 0) != 0x00010000)
		{
			return MakeError("not a TrueType font");
		}
		const std::size_t Count = BigEndian::ReadU16(Bytes, 4);
		const auto Find = [&Bytes, Count](uint32 Name) -> std::optional<FTable>
		{
			for (std::size_t At = 12; At + 16 <= Bytes.size() && At < 12 + Count * 16; At += 16)
			{
				const std::size_t Offset = BigEndian::ReadU32(Bytes, At + 8), Size = BigEndian::ReadU32(Bytes, At + 12);
				if (BigEndian::ReadU32(Bytes, At) == Name && Offset <= Bytes.size() && Size <= Bytes.size() - Offset)
				{
					return FTable{Offset, Size};
				}
			}
			return std::nullopt;
		};
		const auto Head = Find(Tag("head")), Across = Find(Tag("hhea")), Most = Find(Tag("maxp")), Map = Find(Tag("cmap"));
		const auto Outlines = Find(Tag("glyf")), Places = Find(Tag("loca")), Advances = Find(Tag("hmtx"));
		if (!Head || Head->Size < 54 || !Across || Across->Size < 36 || !Most || Most->Size < 6 || !Map || Map->Size < 4 || !Outlines
			|| !Places || !Advances)
		{
			return MakeError("a TrueType font without all its tables");
		}
		Font.Outlines = *Outlines;
		Font.Places = *Places;
		Font.Advances = *Advances;
		Font.UnitsPerEm = BigEndian::ReadU16(Bytes, Head->At + 18);
		Font.bLongPlaces = BigEndian::ReadU16(Bytes, Head->At + 50) != 0;
		Font.AscentUnits = BigEndian::ReadS16(Bytes, Across->At + 4);
		Font.DescentUnits = BigEndian::ReadS16(Bytes, Across->At + 6);
		Font.AdvanceCount = BigEndian::ReadU16(Bytes, Across->At + 34);
		Font.GlyphCount = BigEndian::ReadU16(Bytes, Most->At + 4);
		const std::size_t Maps = BigEndian::ReadU16(Bytes, Map->At + 2);
		for (std::size_t Index = 0; Index < Maps && 4 + (Index + 1) * 8 <= Map->Size; ++Index)
		{
			// Unicode's letters, by runs of them.
			const std::size_t At = Map->At + 4 + Index * 8, Offset = BigEndian::ReadU32(Bytes, At + 4);
			const uint16 Platform = BigEndian::ReadU16(Bytes, At), Encoding = BigEndian::ReadU16(Bytes, At + 2);
			if ((Platform == 0 || (Platform == 3 && Encoding == 1)) && Offset + 16 <= Map->Size
				&& BigEndian::ReadU16(Bytes, Map->At + Offset) == 4)
			{
				const std::size_t Size = BigEndian::ReadU16(Bytes, Map->At + Offset + 2);
				Font.Letters = {Map->At + Offset, std::min(Size, Map->Size - Offset)};
			}
		}
		const std::size_t PlaceBytes = (std::size_t{Font.GlyphCount} + 1) * (Font.bLongPlaces ? 4 : 2);
		if (Font.Letters.Size == 0 || Font.UnitsPerEm == 0 || Font.AdvanceCount == 0 || Font.Advances.Size < Font.AdvanceCount * 4
			|| Font.Places.Size < PlaceBytes)
		{
			return MakeError("a damaged TrueType font");
		}
		return Font;
	}

	uint16 FTrueTypeFont::GlyphOf(char32_t Letter) const
	{
		const std::span<const uint8> Map = std::span(Bytes).subspan(Letters.At, Letters.Size);
		const std::size_t Runs = BigEndian::ReadU16(Map, 6) / 2;
		const std::size_t Ends = 14, Starts = Ends + Runs * 2 + 2, Deltas = Starts + Runs * 2, Offsets = Deltas + Runs * 2;
		if (0xFFFF < Letter || Map.size() < Offsets + Runs * 2)
		{
			return 0;
		}
		for (std::size_t Run = 0; Run < Runs; ++Run)
		{
			if (BigEndian::ReadU16(Map, Ends + Run * 2) < Letter)
			{
				continue;
			}
			const uint16 Start = BigEndian::ReadU16(Map, Starts + Run * 2), Delta = BigEndian::ReadU16(Map, Deltas + Run * 2);
			const std::size_t Offset = BigEndian::ReadU16(Map, Offsets + Run * 2);
			if (Letter < Start)
			{
				return 0;
			}
			if (Offset == 0)
			{
				return static_cast<uint16>(Letter + Delta);
			}
			const std::size_t At = Offsets + Run * 2 + Offset + (Letter - Start) * 2;
			const uint16 Glyph = At + 2 <= Map.size() ? BigEndian::ReadU16(Map, At) : uint16{0};
			return Glyph != 0 ? static_cast<uint16>(Glyph + Delta) : uint16{0};
		}
		return 0;
	}

	float FTrueTypeFont::Advance(char32_t Letter, float Size) const
	{
		const std::size_t Glyph = std::min<std::size_t>(GlyphOf(Letter), AdvanceCount - 1);
		return Size * static_cast<float>(BigEndian::ReadU16(Bytes, Advances.At + Glyph * 4)) / static_cast<float>(UnitsPerEm);
	}

	std::span<const uint8> FTrueTypeFont::GlyphBytes(uint16 Glyph) const
	{
		if (GlyphCount <= Glyph)
		{
			return {};
		}
		const auto Place = [this](std::size_t Index) -> std::size_t
		{
			return bLongPlaces ? BigEndian::ReadU32(Bytes, Places.At + Index * 4) : std::size_t{BigEndian::ReadU16(Bytes, Places.At + Index * 2)} * 2;
		};
		const std::size_t From = Place(Glyph), To = Place(std::size_t{Glyph} + 1);
		return From < To && To <= Outlines.Size ? std::span(Bytes).subspan(Outlines.At + From, To - From) : std::span<const uint8>{};
	}

	void FTrueTypeFont::Outline(uint16 Glyph, const std::array<float, 6>& Placed, int32 Depth, std::vector<FLine>& Into) const
	{
		const std::span<const uint8> Data = GlyphBytes(Glyph);
		if (Data.size() < 12 || DeepestPart < Depth)
		{
			return;
		}
		const int32 Contours = BigEndian::ReadS16(Data, 0);
		if (Contours < 0)
		{
			// Made of others, each placed, and scaled where it says so.
			constexpr uint16 Words = 1, Offsets = 2, OneScale = 8, More = 0x20, TwoScales = 0x40, FourScales = 0x80;
			uint16 Flags = More;
			for (std::size_t At = 10; (Flags & More) != 0 && At + 8 <= Data.size();)
			{
				Flags = BigEndian::ReadU16(Data, At);
				const uint16 Part = BigEndian::ReadU16(Data, At + 2);
				At += 4;
				float Across = 0.0f, Up = 0.0f;
				if ((Flags & Words) != 0)
				{
					Across = BigEndian::ReadS16(Data, At);
					Up = BigEndian::ReadS16(Data, At + 2);
					At += 4;
				}
				else
				{
					Across = static_cast<int8>(Data[At]);
					Up = static_cast<int8>(Data[At + 1]);
					At += 2;
				}
				if ((Flags & Offsets) == 0)
				{
					Across = Up = 0.0f;
				}
				std::array<float, 4> Scale{1.0f, 0.0f, 0.0f, 1.0f};
				const std::size_t Scales = (Flags & OneScale) != 0 ? 1 : (Flags & TwoScales) != 0 ? 2 : (Flags & FourScales) != 0 ? 4 : 0;
				if (Data.size() < At + Scales * 2)
				{
					return;
				}
				const auto Scaled = [&Data, At](std::size_t Index) { return static_cast<float>(BigEndian::ReadS16(Data, At + Index * 2)) / 16384.0f; };
				if (Scales == 4)
				{
					Scale = {Scaled(0), Scaled(1), Scaled(2), Scaled(3)};
				}
				else if (Scales != 0)
				{
					Scale = {Scaled(0), 0.0f, 0.0f, Scaled(Scales - 1)};
				}
				At += Scales * 2;
				Outline(Part, {Scale[0] * Placed[0] + Scale[1] * Placed[2], Scale[0] * Placed[1] + Scale[1] * Placed[3],
					Scale[2] * Placed[0] + Scale[3] * Placed[2], Scale[2] * Placed[1] + Scale[3] * Placed[3],
					Across * Placed[0] + Up * Placed[2] + Placed[4], Across * Placed[1] + Up * Placed[3] + Placed[5]}, Depth + 1, Into);
			}
			return;
		}

		const std::size_t EndsAt = 10, HintsAt = EndsAt + static_cast<std::size_t>(Contours) * 2;
		if (Contours == 0 || Data.size() < HintsAt + 2)
		{
			return;
		}
		const std::size_t Points = std::size_t{BigEndian::ReadU16(Data, HintsAt - 2)} + 1;
		std::size_t At = HintsAt + 2 + BigEndian::ReadU16(Data, HintsAt);
		constexpr uint8 OnCurve = 1, ShortX = 2, ShortY = 4, Repeats = 8, SameX = 16, SameY = 32;
		std::vector<uint8> Flags;
		while (Flags.size() < Points && At < Data.size())
		{
			const uint8 Flag = Data[At++];
			const std::size_t Times = (Flag & Repeats) != 0 && At < Data.size() ? std::size_t{Data[At++]} + 1 : 1;
			Flags.insert(Flags.end(), std::min(Times, Points - Flags.size()), Flag);
		}
		if (Flags.size() < Points)
		{
			return;
		}
		std::vector<FPoint> Plain(Points);
		for (std::size_t Axis = 0; Axis < 2; ++Axis)
		{
			const uint8 Short = Axis == 0 ? ShortX : ShortY, Same = Axis == 0 ? SameX : SameY;
			int32 Value = 0;
			for (std::size_t Point = 0; Point < Points; ++Point)
			{
				const std::size_t Size = (Flags[Point] & Short) != 0 ? 1 : (Flags[Point] & Same) != 0 ? 0 : 2;
				if (Data.size() < At + Size)
				{
					return;
				}
				Value += Size == 1 ? ((Flags[Point] & Same) != 0 ? int32{Data[At]} : -int32{Data[At]})
					: Size == 2 ? int32{BigEndian::ReadS16(Data, At)} : 0;
				At += Size;
				Plain[Point][Axis] = static_cast<float>(Value);
			}
		}
		for (FPoint& Point : Plain)
		{
			Point = {Point[0] * Placed[0] + Point[1] * Placed[2] + Placed[4], Point[0] * Placed[1] + Point[1] * Placed[3] + Placed[5]};
		}
		const auto Middle = [](const FPoint& A, const FPoint& B) { return FPoint{(A[0] + B[0]) * 0.5f, (A[1] + B[1]) * 0.5f}; };
		std::size_t First = 0;
		for (int32 Contour = 0; Contour < Contours; ++Contour)
		{
			const std::size_t Last = BigEndian::ReadU16(Data, EndsAt + static_cast<std::size_t>(Contour) * 2);
			if (Last < First + 1 || Points <= Last)
			{
				return;
			}
			const std::size_t Count = Last - First + 1;
			const auto PointAt = [&, First](std::size_t Index) -> const FPoint& { return Plain[First + Index % Count]; };
			const auto IsOn = [&, First](std::size_t Index) { return (Flags[First + Index % Count] & OnCurve) != 0; };
			// Two points off the curve have one on it halfway between them.
			std::size_t Begin = 0;
			while (Begin < Count && !IsOn(Begin))
			{
				++Begin;
			}
			const bool bNoneOn = Begin == Count;
			Begin = bNoneOn ? 0 : Begin;
			FPoint Now = bNoneOn ? Middle(PointAt(Count - 1), PointAt(0)) : PointAt(Begin);
			const FPoint Start = Now;
			for (std::size_t Step = bNoneOn ? 0 : 1; Step < Count + (bNoneOn ? 0 : 1); ++Step)
			{
				const std::size_t Index = Begin + Step;
				if (IsOn(Index))
				{
					Into.push_back({Now, PointAt(Index)});
					Now = PointAt(Index);
					continue;
				}
				const FPoint& Control = PointAt(Index);
				const bool bEnds = Step + 1 == Count + (bNoneOn ? 0 : 1);
				const FPoint To = bEnds ? Start : IsOn(Index + 1) ? PointAt(Index + 1) : Middle(Control, PointAt(Index + 1));
				FPoint Before = Now;
				for (int32 Piece = 1; Piece <= CurveLines; ++Piece)
				{
					const float T = static_cast<float>(Piece) / static_cast<float>(CurveLines), U = 1.0f - T;
					const FPoint Next{U * U * Now[0] + 2.0f * U * T * Control[0] + T * T * To[0],
						U * U * Now[1] + 2.0f * U * T * Control[1] + T * T * To[1]};
					Into.push_back({Before, Next});
					Before = Next;
				}
				Now = To;
			}
			First = Last + 1;
		}
	}

	void FTrueTypeFont::Draw(char32_t Letter, float Size, float X, float Y, FCoverage& Into) const
	{
		const float Scale = Size / static_cast<float>(UnitsPerEm);
		std::vector<FLine> Lines;
		Outline(GlyphOf(Letter), {Scale, 0.0f, 0.0f, -Scale, X, Y}, 0, Lines);
		if (Lines.empty())
		{
			return;
		}
		std::vector<float> Sums(static_cast<std::size_t>(Into.Height) * static_cast<std::size_t>(Into.Width + 2));
		for (const FLine& Line : Lines)
		{
			AddLine(Line[0], Line[1], Into, Sums);
		}
		for (int32 Row = 0; Row < Into.Height; ++Row)
		{
			const float* Sum = Sums.data() + static_cast<std::size_t>(Row) * static_cast<std::size_t>(Into.Width + 2);
			float* Pixel = Into.Pixels.data() + static_cast<std::size_t>(Row) * static_cast<std::size_t>(Into.Width);
			float Covered = 0.0f;
			for (int32 Column = 0; Column < Into.Width; ++Column)
			{
				Covered += Sum[Column];
				Pixel[Column] = std::max(Pixel[Column], std::min(std::fabs(Covered), 1.0f));
			}
		}
	}
}
