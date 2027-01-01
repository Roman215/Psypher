#pragma once

#include "Foundation/Types.h"
#include "Simulation/Math/Matrix44.h"

#include <array>
#include <cstddef>
#include <functional>
#include <optional>
#include <vector>

namespace Psypher::Simulation
{
	class FClassicCharacter;
	struct FSpriteBoxResult;

	/** What a box of a drawing is for, by its number. */
	namespace ClassicBox
	{
		constexpr uint32 Blow = 1, Body = 2, Hand = 0x10;
		/** What holds others up or back: a floor's two (whoever falls stands on either, but only the first is a wall too), and
		 * a wall that nobody stands on. */
		constexpr uint32 Solid = 4, Wall = 0x40, Platform = 0x80;
	}

	/** A box as it lies in the area: its corners one after another, and which way each side looks that begins at one. */
	struct FClassicOutline
	{
		using FPoint = std::array<float, 2>;

		std::array<FPoint, 4> Corners{};
		std::array<FPoint, 4> Normals{};
		/** What it spans: left, top, right, bottom. */
		std::array<float, 4> Span{};

		PSYPHERCORE_API static FClassicOutline Of(const FSpriteBoxResult& Box, const FMatrix44& Matrix);
		/** By its corners as they lie in the area. */
		PSYPHERCORE_API static FClassicOutline Of(const std::array<FPoint, 4>& Corners);
		/** Moved along the area. */
		void Move(float X);
		/** Whether it and one laid out meet: a side of it goes into the other's, or the one lies whole within the other. */
		PSYPHERCORE_API bool Meets(const FClassicOutline& Laid) const;
	};

	/**
	 * The boxes the bodies lay out for one another, step by step: what is laid in one is found in the next. The area is
	 * parted into columns, and what is found is what the last of them holds.
	 */
	class FClassicStrikes
	{
	public:
		struct FLaid
		{
			FClassicOutline Box;
			FClassicCharacter* Of = nullptr;
			uint32 Kind = 0;
			/** The first of its sides, each a line of its own: by its drawing's animation and its number there (none: all are the line 0). */
			std::optional<uint32> Line;
		};
		/** A side of one that is a floor at a place: how high it is there, its ends from the left on, how far along it that is,
		 * and whose. */
		struct FTop
		{
			float Height = 0.0f;
			std::array<FClassicOutline::FPoint, 2> Ends{};
			float Share = 0.0f;
			uint32 Line = 0;
			FClassicCharacter* Of = nullptr;
		};
		struct FCeiling
		{
			float Height = 0.0f;
			uint32 Kind = 0;
		};

		/** For an area so wide. */
		void SetWidth(float Width) { Scale = 0.0f < Width ? 1.0f / (Width / static_cast<float>(Columns)) : 0.0f; }
		/** What was laid can be found from now on, and no more what was before. */
		PSYPHERCORE_API void TurnOver();
		/** One laid without a line of its own has that of what lay in its place before, however long ago. */
		PSYPHERCORE_API void Lay(const FClassicOutline& Box, FClassicCharacter& Of, uint32 Kind, std::optional<uint32> Line = 0);
		/** The one of a kind that a box meets, of those that can strike it (none: null). */
		PSYPHERCORE_API const FLaid* Find(const FClassicOutline& Box, uint32 Kind, const std::function<bool(FClassicCharacter&)>& Strikes) const;
		/** Where the way from one place to another first goes into a side of one of the kinds, but for one's own (it does not:
		 * nothing). */
		PSYPHERCORE_API std::optional<FClassicOutline::FPoint> Crossed(const FClassicOutline::FPoint& From, FClassicOutline::FPoint To, uint32 Kinds,
			const FClassicCharacter* ButOf) const;
		/** Where one that spans so much and stands there has to stand to be out of the steep sides of what it has come into (it
		 * is in none: nothing). */
		PSYPHERCORE_API std::optional<float> Outside(const std::array<float, 4>& Span, float X, uint32 Kinds, const FClassicCharacter* ButOf) const;
		/** The lowest underside over somebody at a place (none: nothing). */
		PSYPHERCORE_API std::optional<FCeiling> Over(float X, float Below, uint32 Kinds, const FClassicCharacter* ButOf) const;
		/** What one whose feet are there stands on or falls to, no higher than so (the area's floor, or none: nothing). */
		PSYPHERCORE_API std::optional<FTop> Beneath(float X, float Highest, float Feet, uint32 Kinds, const FClassicCharacter* ButOf,
			std::optional<float> Floor) const;
		/** The ends of a side of one, from the left on, as it lies now (not laid: nothing). */
		PSYPHERCORE_API std::optional<std::array<FClassicOutline::FPoint, 2>> EndsOf(const FClassicCharacter& Of, uint32 Line) const;
		/** Nothing of a body that is gone is found again. */
		PSYPHERCORE_API void Forget(const FClassicCharacter& Of);

	private:
		static constexpr std::size_t Columns = 32, MostInColumn = 127, MostLaid = 457;

		struct FSide
		{
			std::vector<FLaid> Laid;
			std::array<std::vector<uint16>, Columns> Held;
			/** The lines last given to each place in the row of the laid. */
			std::vector<std::optional<uint32>> Lines;
		};

		std::array<FSide, 2> Sides;
		std::size_t Filling = 0;
		float Scale = 0.0f;
	};
}
