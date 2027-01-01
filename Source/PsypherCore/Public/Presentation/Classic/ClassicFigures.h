#pragma once

#include "Presentation/Classic/ClassicPanels.h"

#include <array>
#include <string>
#include <string_view>
#include <vector>

namespace Psypher::Simulation { class FLibraryRand; }

namespace Psypher::Presentation
{
	/**
	 * A line of the Classic interface's letters, each a sprite of its own. They stand as soon as they are set, or come one after
	 * another, and may shake and go again; only those that do need be stepped.
	 */
	class FClassicFigures
	{
	public:
		/** How its letters go: away from where they stand, or up. */
		enum class EGoes : uint8 { Away, Up };

		/** From a place on, so large. */
		PSYPHERCORE_API FClassicFigures(const FClassicPen& InPen, uint32 InView, std::array<float, 2> InAt, float InSize);

		/** What it says; as many letters as there were change in their places, and keep their colours. */
		PSYPHERCORE_API void Set(std::string_view Text);
		/** The same, come one after another. */
		PSYPHERCORE_API void Say(std::string_view Text);
		/** They all stand. */
		void Rest();
		/** It says nothing, and what it says next is all new. */
		void Clear();
		void Go(EGoes How);
		/** None of its letters is left; each has come and stands. */
		bool IsGone() const { return Letters.empty(); }
		PSYPHERCORE_API bool IsWritten() const;
		/** Each letter off its place by chance for so many steps, less by the last bit of those left. */
		void Shake(int32 Steps, int32 By);

		PSYPHERCORE_API void MoveTo(const std::array<float, 2>& To);
		void Resize(float To);
		/** Each letter has its own width; else they all have the same. */
		void Fit();
		/** The colour of what it says now. */
		void Tint(const FSpriteColour& Colour)
		{
			for (FLetter& Letter : Letters) { Letter.Sprite.Colours[0] = Colour; }
		}
		/** The zeros before the number it is are grey. */
		void DimZeros();

		/** A step of those that come, shake or go. */
		PSYPHERCORE_API void Step(Simulation::FLibraryRand& Random);
		PSYPHERCORE_API void Draw(FDisplayList& List);
		const std::string& Text() const { return Shown; }
		const std::array<float, 2>& Place() const { return At; }

	private:
		enum class EPhase : uint8 { Comes, Rests, Goes };
		struct FLetter
		{
			Simulation::FSprite Sprite;
			std::array<float, 2> Stands{};
			std::array<int32, 2> Off{};
			EPhase Phase = EPhase::Comes;
			bool bBegun = false;
			/** The steps until it begins; those it shakes for. */
			int32 Wait = 0;
			int32 Shakes = 0, By = 0;
			int32 GoesFrom = 0;
		};

		void Tell(std::string_view Text);
		/** Where each of them stands. */
		void Lay();
		float WidthOf(std::size_t Letter) const;

		FClassicPen Pen;
		uint32 View;
		std::array<float, 2> At;
		float Size;
		bool bFitted = false;
		std::string Shown;
		std::vector<FLetter> Letters;
	};

	/** A number as a format has it written. */
	PSYPHERCORE_API std::string ClassicNumberText(const char* Format, int32 Number);
	/** A time in steps of the game as it is written: hours (so many digits), minutes and seconds. */
	PSYPHERCORE_API std::string ClassicTimeText(uint64 Steps, int32 HourDigits);
	/** The time of a battle: minutes, seconds and their hundredths. */
	PSYPHERCORE_API std::string ClassicClockText(int32 Steps);
}
