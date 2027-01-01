#pragma once

#include "Presentation/Interface/InterfaceArtwork.h"
#include "Presentation/Interface/Widget.h"
#include "Simulation/Sprites/Sprite.h"
#include "Text/TextLayout.h"

#include <array>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace Psypher::Presentation
{
	/** Where a text lies about its place. */
	enum class ETextAlignment : uint8
	{
		Start,
		Centre,
		End,
	};

	/** A part that is a text in one of the game's fonts, shown whole or letter by letter, with the pictures it holds. */
	class FTextWidget : public FWidget
	{
	public:
		FTextWidget(const FInterfaceArtwork& InArtwork, EGameFont Font) : Artwork(InArtwork), Face(Font) {}

		ETextAlignment Across = ETextAlignment::Start, Down = ETextAlignment::Start;
		/** Drawn narrower to stand within a width of the view's; 0, as wide as it is. */
		float MostWidth = 0.0f;
		/** The space after each letter, taken as its words are set. */
		float LetterSpace = 1.0f;
		/** What lies between two lines, taken with them. */
		float LineGap = 4.0f;
		/** The reveal's frames from one letter to the next, taken with them. */
		uint16 LetterStep = 2;
		/** 0 over what is under it, 1 adding to it, 2 taking from it. */
		int32 Blend = 0;
		/** A black copy stands under it, a step to the right and down. */
		bool bShadow = false;
		/** Its letters end at the edges of a box about its own place, left, top, right and bottom before its scale. */
		std::optional<std::array<float, 4>> Cut;

		/** The game's own words in it replaced, then laid out. */
		PSYPHERCORE_API void SetText(std::string_view Text);
		const std::string& Text() const { return Shown; }
		/** Scaled so that its letters stand so high. */
		PSYPHERCORE_API void SetSize(float Height);
		/** Scaled so that a letter's cell stands so wide and so high. */
		PSYPHERCORE_API void SetLetters(float Width, float Height);
		int32 LineCount() const { return static_cast<int32>(Layout.LineWidths.size()); }
		/** How wide it is before its scale. */
		float Width() const { return Layout.Width; }
		/** Its letters shown as its reveal's clock has come to them; below 0, shown whole. */
		void Reveal(float Clock) { RevealClock = Clock; }
		/** Where its reveal's clock shows its last letter whole. */
		float RevealEnd() const { return Layout.RevealEnd; }

	protected:
		PSYPHERCORE_API void DrawOwn(FDisplayList& List, const FPlaced& At) override;
		PSYPHERCORE_API void StepOwn() override;

	private:
		/** Its text laid out, the buttons it names as they are given now. */
		void LayOut();
		std::array<float, 2> LineStart(int32 Line) const;
		/** What of a letter stands in a box; false when nothing does. */
		static bool CutTo(FTextGlyph& Glyph, const std::array<float, 4>& Box);
		void DrawIcons(FDisplayList& List, const FPlaced& At);

		const FInterfaceArtwork& Artwork;
		EGameFont Face;
		std::string Shown;
		FTextLayout Layout;
		uint32 LaidOutFor = 0;
		/** The pictures the text holds, in their order. */
		std::vector<Simulation::FSprite> Icons;
		float RevealClock = -1.0f;
	};

	/**
	 * A text's words the game replaces as it is shown: `##(GUARD)` and its like by the line that tells the button now
	 * given to it, `$$(0)` by how the button of an action is told when it may be two together. What replaces them is read
	 * again for more.
	 */
	PSYPHERCORE_API std::string ReplaceWords(std::string_view Text, const FInterfaceArtwork& Artwork);
}
