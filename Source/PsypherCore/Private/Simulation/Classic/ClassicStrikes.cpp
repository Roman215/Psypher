#include "Simulation/Classic/ClassicStrikes.h"

#include "Simulation/Math/SingleFloat.h"
#include "Simulation/Sprites/Sprite.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace Psypher::Simulation
{
	namespace
	{
		using FPoint = FClassicOutline::FPoint;

		constexpr float NoLength = 1.1920929e-07f, AlmostOne = 0.9999999f, BarelyMore = 1.0000001f;
		constexpr int32 Pairs = 16;

		/** What brings three of a matrix's numbers, taken together, to the length of one. */
		float ToOne(float X, float Y, float Z)
		{
			const float Length = std::fabs(std::sqrt(X * X + Y * Y + Z * Z));
			return Length < NoLength || (AlmostOne <= Length && Length <= BarelyMore) ? 1.0f : 1.0f / Length;
		}

		/** On which side of each other's lines two sides lie, summed over those asked. */
		struct FSides
		{
			int32 OfLaid = 0;
			int32 OfAsked = 0;
		};

		/** Where a line goes into a side of a box that was laid, from without; met at either of its ends it still does. */
		std::optional<FPoint> Enters(const FPoint& From, const FPoint& To, const FPoint& Begin, const FPoint& End, const FPoint& Normal)
		{
			const FPoint Along{To[0] - From[0], To[1] - From[1]}, Off{Begin[0] - From[0], Begin[1] - From[1]};
			const FPoint Side{End[0] - Begin[0], End[1] - Begin[1]}, In{-Normal[0], -Normal[1]};
			const float Deep = Along[0] * In[0] + Along[1] * In[1];
			if (Deep == 0.0f) { return std::nullopt; }
			const float Before = Off[0] * In[0] + Off[1] * In[1];
			const float Past = (Begin[0] - To[0]) * In[0] + (Begin[1] - To[1]) * In[1];
			if (!(0.0f < Before) || !(Past < 0.0f)) { return std::nullopt; }
			const float Share = Before / Deep;
			const FPoint At{From[0] + Along[0] * Share, From[1] + Along[1] * Share};
			const std::size_t Longer = std::fabs(Side[0]) < std::fabs(Side[1]) ? 1 : 0;
			const float Where = (At[Longer] - Begin[Longer]) / Side[Longer];
			return 0.0f <= Where && Where <= 1.0f ? std::optional(At) : std::nullopt;
		}

		/** The same, and on which side of each other's lines the two lie. */
		bool GoesInto(const FPoint& From, const FPoint& To, const FPoint& Begin, const FPoint& End, const FPoint& Normal, FSides& Sums)
		{
			const FPoint Along{To[0] - From[0], To[1] - From[1]};
			const FPoint Off{Begin[0] - From[0], Begin[1] - From[1]};
			const FPoint Side{End[0] - Begin[0], End[1] - Begin[1]};
			Sums.OfLaid += Along[0] * Off[1] - Along[1] * Off[0] < 0.0f ? 1 : -1;
			Sums.OfAsked += Off[0] * Side[1] - Off[1] * Side[0] < 0.0f ? 1 : -1;
			return Enters(From, To, Begin, End, Normal).has_value();
		}

		/** Where a side of a box is over a place: its ends from the left on, how high it is there and how far along. */
		struct FAlong
		{
			std::array<FPoint, 2> Ends{};
			float Share = 0.0f;
			float Height = 0.0f;
		};
		std::optional<FAlong> SideAt(const FClassicOutline& Box, std::size_t Side, float X)
		{
			FAlong Found{{Box.Corners[Side], Box.Corners[(Side + 1) % 4]}};
			auto& [Left, Right] = Found.Ends;
			if (Right[0] < Left[0]) { std::swap(Left, Right); }
			if (Left[0] == Right[0] || Right[0] < X || X < Left[0]) { return std::nullopt; }
			Found.Share = (X - Left[0]) / (Right[0] - Left[0]);
			Found.Height = (Right[1] - Left[1]) * Found.Share + Left[1];
			return Found;
		}
	}

	FClassicOutline FClassicOutline::Of(const FSpriteBoxResult& Box, const FMatrix44& Matrix)
	{
		const auto& M = Matrix.Rows;
		// The second length takes the second row's first number where its column's is meant: a box both turned and drawn out of
		// shape has its normals so.
		const float Across = ToOne(M[0][0], M[1][0], M[2][0]), Down = ToOne(M[1][0], M[1][1], M[2][1]);
		FClassicOutline Out;
		for (std::size_t Index = 0; Index < 4; ++Index)
		{
			Out.Corners[Index] = TransformPoint(Matrix, Box.Corners[Index].X, Box.Corners[Index].Y);
			const std::array<float, 3>& Edge = Box.Edges[Index];
			Out.Normals[Index] = {-(Across * M[0][0] * Edge[0] + Across * M[1][0] * Edge[1]), -(Down * M[0][1] * Edge[0] + Down * M[1][1] * Edge[1])};
		}
		Out.Span = {Out.Corners[0][0], Out.Corners[0][1], Out.Corners[0][0], Out.Corners[0][1]};
		for (const FPoint& Corner : Out.Corners)
		{
			for (std::size_t Axis = 0; Axis < 2; ++Axis)
			{
				Out.Span[Axis] = std::min(Out.Span[Axis], Corner[Axis]);
				Out.Span[Axis + 2] = std::max(Out.Span[Axis + 2], Corner[Axis]);
			}
		}
		return Out;
	}

	FClassicOutline FClassicOutline::Of(const std::array<FPoint, 4>& Corners)
	{
		FClassicOutline Out;
		Out.Corners = Corners;
		Out.Span = {Corners[0][0], Corners[0][1], Corners[0][0], Corners[0][1]};
		for (std::size_t Index = 0; Index < 4; ++Index)
		{
			const FPoint &From = Corners[Index], &To = Corners[(Index + 1) % 4];
			const float Across = To[0] - From[0], Down = To[1] - From[1], Length = std::sqrt(Across * Across + Down * Down);
			if (NoLength <= Length) { Out.Normals[Index] = {Down * (1.0f / Length), -Across * (1.0f / Length)}; }
			for (std::size_t Axis = 0; Axis < 2; ++Axis)
			{
				Out.Span[Axis] = std::min(Out.Span[Axis], From[Axis]);
				Out.Span[Axis + 2] = std::max(Out.Span[Axis + 2], From[Axis]);
			}
		}
		return Out;
	}

	void FClassicOutline::Move(float X)
	{
		for (FPoint& Corner : Corners) { Corner[0] += X; }
		Span[0] = std::min({Corners[0][0], Corners[1][0], Corners[2][0], Corners[3][0]});
		Span[2] = std::max({Corners[0][0], Corners[1][0], Corners[2][0], Corners[3][0]});
	}

	bool FClassicOutline::Meets(const FClassicOutline& Laid) const
	{
		FSides Sums;
		for (std::size_t Mine = 0; Mine < 4; ++Mine)
		{
			for (std::size_t Other = 0; Other < 4; ++Other)
			{
				if (GoesInto(Corners[Mine], Corners[(Mine + 1) % 4], Laid.Corners[Other], Laid.Corners[(Other + 1) % 4], Laid.Normals[Other], Sums))
				{
					return true;
				}
			}
		}
		return std::abs(Sums.OfAsked) == Pairs || std::abs(Sums.OfLaid) == Pairs;
	}

	void FClassicStrikes::TurnOver()
	{
		Filling ^= 1;
		FSide& New = Sides[Filling];
		New.Laid.clear();
		for (std::vector<uint16>& Column : New.Held) { Column.clear(); }
	}

	void FClassicStrikes::Lay(const FClassicOutline& Box, FClassicCharacter& Of, uint32 Kind, std::optional<uint32> Line)
	{
		FSide& New = Sides[Filling];
		if (MostLaid <= New.Laid.size()) { return; }
		const uint16 Number = static_cast<uint16>(New.Laid.size());
		if (New.Lines.size() <= Number) { New.Lines.resize(Number + 1u); }
		if (Line) { New.Lines[Number] = Line; }
		New.Laid.push_back({Box, &Of, Kind, New.Lines[Number]});
		const int32 Last = TruncateToInt32(Scale * Box.Span[2]);
		for (int32 Each = TruncateToInt32(Scale * Box.Span[0]); Each <= Last; ++Each)
		{
			std::vector<uint16>& Column = New.Held[static_cast<uint32>(Each) % Columns];
			if (Column.size() < MostInColumn) { Column.push_back(Number); }
		}
	}

	const FClassicStrikes::FLaid* FClassicStrikes::Find(const FClassicOutline& Box, uint32 Kind, const std::function<bool(FClassicCharacter&)>& Strikes) const
	{
		const FSide& Old = Sides[Filling ^ 1];
		const FLaid* Met = nullptr;
		const int32 Last = TruncateToInt32(Box.Span[2] * Scale);
		for (int32 Each = TruncateToInt32(Box.Span[0] * Scale); Each <= Last; ++Each)
		{
			for (const uint16 Number : Old.Held[static_cast<uint32>(Each) % Columns])
			{
				const FLaid& Laid = Old.Laid[Number];
				const std::array<float, 4>& Its = Laid.Box.Span;
				if ((Laid.Kind & Kind) == 0 || Laid.Of == nullptr || Box.Span[2] < Its[0] || Its[2] < Box.Span[0] || Box.Span[3] < Its[1] || Its[3] < Box.Span[1]) { continue; }
				if (!Strikes(*Laid.Of) || !Box.Meets(Laid.Box)) { continue; }
				Met = &Laid;
				break;
			}
		}
		return Met;
	}

	std::optional<FPoint> FClassicStrikes::Crossed(const FPoint& From, FPoint To, uint32 Kinds, const FClassicCharacter* ButOf) const
	{
		const FSide& Old = Sides[Filling ^ 1];
		const float Left = std::min(From[0], To[0]), Right = std::max(From[0], To[0]);
		std::optional<FPoint> Found;
		const int32 Last = TruncateToInt32(Right * Scale);
		for (int32 Each = TruncateToInt32(Left * Scale); Each <= Last; ++Each)
		{
			for (const uint16 Number : Old.Held[static_cast<uint32>(Each) % Columns])
			{
				const FLaid& Laid = Old.Laid[Number];
				if ((Laid.Kind & Kinds) == 0 || Laid.Of == nullptr || Laid.Of == ButOf || Right < Laid.Box.Span[0] || Laid.Box.Span[2] < Left) { continue; }
				for (std::size_t Side = 0; Side < 4; ++Side)
				{
					// A platform is met from above alone.
					if ((Laid.Kind & ClassicBox::Platform) != 0 && !(Laid.Box.Normals[Side][1] < 0.0f)) { continue; }
					const std::optional<FPoint> At = Enters(From, To, Laid.Box.Corners[Side], Laid.Box.Corners[(Side + 1) % 4], Laid.Box.Normals[Side]);
					if (!At) { continue; }
					// What lies farther on is no longer in the way.
					To = *At;
					Found = At;
					break;
				}
			}
		}
		return Found;
	}

	std::optional<float> FClassicStrikes::Outside(const std::array<float, 4>& Span, float X, uint32 Kinds, const FClassicCharacter* ButOf) const
	{
		constexpr float Steep = 0.707107f;
		constexpr int32 NoneYet = 1000000;
		const FSide& Old = Sides[Filling ^ 1];
		const float Middle = (Span[0] + Span[2]) * 0.5f;
		const float Top = static_cast<float>(TruncateToInt32(Span[1]));
		// Her feet are asked for at the first steep side alone: at all after it her head is, twice.
		float Feet = static_cast<float>(TruncateToInt32(Span[3]));
		int32 Least = NoneYet, Goes = NoneYet;
		const int32 Last = TruncateToInt32(Span[2] * Scale);
		for (int32 Each = TruncateToInt32(Span[0] * Scale); Each <= Last; ++Each)
		{
			for (const uint16 Number : Old.Held[static_cast<uint32>(Each) % Columns])
			{
				const FLaid& Laid = Old.Laid[Number];
				const std::array<float, 4>& Its = Laid.Box.Span;
				if ((Laid.Kind & Kinds) == 0 || Laid.Of == nullptr || Laid.Of == ButOf || Span[2] < Its[0] || Its[2] < Span[0] || Span[3] < Its[1] || Its[3] < Span[1]) { continue; }
				const bool bBefore = Middle <= (Its[0] + Its[2]) * 0.5f;
				const int32 Deep = TruncateToInt32(std::fabs(bBefore ? Span[2] - Its[0] : Its[2] - Span[0]));
				const float Out = bBefore ? X - static_cast<float>(Deep) - 1.0f : static_cast<float>(Deep) + X + 1.0f;
				for (std::size_t Side = 0; Side < 4; ++Side)
				{
					if (!(std::fabs(Laid.Box.Normals[Side][1]) < Steep)) { continue; }
					const float From = Laid.Box.Corners[Side][1], To = Laid.Box.Corners[(Side + 1) % 4][1];
					const float High = std::min(From, To), Low = std::max(From, To);
					for (const float Of : {std::exchange(Feet, Top), Top})
					{
						if (High == Low || Of < High || Low < Of || Least <= Deep) { continue; }
						Least = Deep;
						Goes = TruncateToInt32(Out);
					}
				}
			}
		}
		return Least == NoneYet ? std::nullopt : std::optional(static_cast<float>(Goes));
	}

	std::optional<FClassicStrikes::FCeiling> FClassicStrikes::Over(float X, float Below, uint32 Kinds, const FClassicCharacter* ButOf) const
	{
		const FSide& Old = Sides[Filling ^ 1];
		std::optional<FCeiling> Lowest;
		for (const uint16 Number : Old.Held[static_cast<uint32>(TruncateToInt32(X * Scale)) % Columns])
		{
			const FLaid& Laid = Old.Laid[Number];
			if ((Laid.Kind & Kinds) == 0 || Laid.Of == nullptr || Laid.Of == ButOf || X < Laid.Box.Span[0] || Laid.Box.Span[2] < X) { continue; }
			std::optional<float> Its;
			for (std::size_t Side = 0; Side < 4; ++Side)
			{
				const std::optional<FAlong> At = 0.0f < Laid.Box.Normals[Side][1] ? SideAt(Laid.Box, Side, X) : std::nullopt;
				if (At && (!Its || *Its < At->Height)) { Its = At->Height; }
			}
			if (!Its) { continue; }
			const float Height = std::trunc(*Its);
			if (Height < Below && (!Lowest || Lowest->Height < Height)) { Lowest = {Height, Laid.Kind}; }
		}
		return Lowest;
	}

	std::optional<FClassicStrikes::FTop> FClassicStrikes::Beneath(float X, float Highest, float Feet, uint32 Kinds, const FClassicCharacter* ButOf,
		std::optional<float> Floor) const
	{
		const FSide& Old = Sides[Filling ^ 1];
		std::optional<FTop> Found;
		for (const uint16 Number : Old.Held[static_cast<uint32>(TruncateToInt32(X * Scale)) % Columns])
		{
			const FLaid& Laid = Old.Laid[Number];
			if ((Laid.Kind & Kinds) == 0 || Laid.Of == nullptr || Laid.Of == ButOf || X < Laid.Box.Span[0] || Laid.Box.Span[2] < X) { continue; }
			std::optional<FTop> Its;
			for (std::size_t Side = 0; Side < 4; ++Side)
			{
				const std::optional<FAlong> At = Laid.Box.Normals[Side][1] < 0.0f ? SideAt(Laid.Box, Side, X) : std::nullopt;
				if (!At || (Its && Its->Height <= At->Height)) { continue; }
				Its = {At->Height, At->Ends, At->Share, Laid.Line ? *Laid.Line + static_cast<uint32>(Side) : 0u, Laid.Of};
			}
			// One that her feet are in or under comes before any other.
			if (Its && Highest <= Its->Height && (!Found || Its->Height < Found->Height || Its->Height <= Feet)) { Found = Its; }
		}
		return Found && Floor && Highest <= *Floor && *Floor < Found->Height ? std::nullopt : Found;
	}

	std::optional<std::array<FPoint, 2>> FClassicStrikes::EndsOf(const FClassicCharacter& Of, uint32 Line) const
	{
		for (const FLaid& Laid : Sides[Filling ^ 1].Laid)
		{
			if (Laid.Of != &Of || !Laid.Line || Line < *Laid.Line || *Laid.Line + 3 < Line) { continue; }
			const std::size_t Side = Line - *Laid.Line;
			std::array Ends{Laid.Box.Corners[Side], Laid.Box.Corners[(Side + 1) % 4]};
			if (Ends[1][0] < Ends[0][0]) { std::swap(Ends[0], Ends[1]); }
			return Ends;
		}
		return std::nullopt;
	}

	void FClassicStrikes::Forget(const FClassicCharacter& Of)
	{
		for (FSide& Side : Sides)
		{
			for (FLaid& Laid : Side.Laid)
			{
				if (Laid.Of == &Of) { Laid.Of = nullptr; }
			}
		}
	}
}
