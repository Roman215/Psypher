#pragma once

#include "Foundation/Types.h"
#include "Text/GlyphTable.h"

#include <array>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace Psypher
{
	/** An inline icon of the Classic lettering: its animation in the interface's sprite, its width at size 11. */
	struct FClassicIcon
	{
		uint16 Animation = 0;
		float Width = 0.0f;
	};

	/** A step of a Classic letter's pop: its move across and up, and how many steps it lasts. */
	struct FClassicPopStep
	{
		float Across = 0.0f;
		float Up = 0.0f;
		uint8 Steps = 0;
	};

	/** How many steps a popping letter takes, after its start. */
	PSYPHERCORE_API int32 ClassicPopLength(std::span<const FClassicPopStep> Pop);

	/** The tables the Classic lettering reads, which the game keeps in its program. */
	struct FClassicTextTables
	{
		/** The colours @c(n) chooses. */
		std::span<const std::array<uint8, 4>> Palette;
		/** The letter sizes @s(n) chooses, in elevenths of the font's. */
		std::span<const uint8> Sizes;
		/** The tempos @M(n) chooses: the steps between letters' starts, then each letter's fade. */
		std::span<const std::array<uint8, 2>> Tempos;
		std::span<const FClassicPopStep> Pop;
		/** The icons @#(n) shows: the release's own, matching its own interface sprite. */
		std::span<const FClassicIcon> Icons;
		/** The port's own, whose numbers begin past all that the game's words name (nothing: it has none). */
		std::span<const FClassicIcon> Own;
		static constexpr int32 FirstOwn = 1000;
	};

	/** What a Classic glyph's flags say. */
	namespace EClassicGlyphFlags
	{
		/** An inline icon, not a letter. */
		inline constexpr uint8 Icon = 0x01;
		/** Drawn twice, the first stroke a little up and right and fainter. */
		inline constexpr uint8 Bold = 0x04;
		inline constexpr uint8 Italic = 0x08;
		/** It pops as it appears, and every glyph after @F starts with it. */
		inline constexpr uint8 Pop = 0x10;
		/** Drawn in its own colour, not its box's. */
		inline constexpr uint8 OwnColour = 0x20;
		/** The first glyph after a line break. */
		inline constexpr uint8 LineStart = 0x40;
	}

	/** A letter or inline icon of a Classic text, placed: what the drawing reads of it. */
	struct FClassicGlyph
	{
		uint8 Flags = 0;
		/** In elevenths of the font's size. */
		uint8 Size = 11;
		/** The page of the font's grid, set for a placed glyph (0). */
		uint8 Page = 0xFF;
		/** When it starts to appear, in steps of its box's clock, and how many steps it takes. */
		uint16 Start = 0;
		int16 Fade = 0;
		float X = 0.0f;
		float Width = 0.0f;
		float Y = 0.0f;
		float Height = 0.0f;
		int32 Cell = 0;
		std::array<uint8, 4> Colour = {0, 0, 0, 255};
		float Scale = 1.0f;
		/** Which icon, or -1 for a letter. */
		int32 Icon = -1;
		/** The letter (a space for an icon), and its glyph in the font; none for a glyph the layout never reached. */
		uint16 Character = 0;
		const FGlyph* Glyph = nullptr;
		float Advance = 0.0f;
	};

	/** A Classic text's settings before its markup changes them, as its sheet or its caller gives them. */
	struct FClassicTextStyle
	{
		/** Added after each letter, and between lines. */
		float Spacing = 0.0f;
		float LineGap = 0.0f;
		/** The steps between letters' starts, and each letter's fade. */
		int32 Step = 0;
		int16 Fade = 0;
		uint8 Flags = 0;
		/** In elevenths of the font's size. */
		uint8 Size = 11;
		float Scale = 1.0f;
		/** Each line centred on the widest. */
		bool bCentred = false;
	};

	/** What the Classic lettering reads besides its text and style. */
	struct FClassicTextSettings
	{
		/** The font the letters are drawn from (font B's drawing table); without one nothing is laid out. */
		const FGlyphTable* Font = nullptr;
		const FClassicTextTables* Tables = nullptr;
		/** Every letter's width is multiplied by it (the language's). */
		float WidthFactor = 0.9f;
		/** Every letter stands so many units lower (the language's too). */
		float Lower = 0.0f;
		/** Icons 100 and 101 show the cancel and confirm buttons, not confirm and cancel (the system's choice). */
		bool bSwapConfirm = false;
		/** The icon the control of each number from 140 on shows, as an index into the tables' icons; the first
		 * icon for a control without one. */
		std::span<const uint8> ControlIcons;
	};

	/**
	 * The icon @#(n) shows: the tables' icon n, but the confirm and cancel buttons for 100 and 101 and a control's
	 * button from 140 on; none for a number past the tables' icons.
	 */
	PSYPHERCORE_API const FClassicIcon* FindClassicIcon(int32 Icon, const FClassicTextSettings& Settings);

	/** What a Classic text's layout returns besides its glyphs. */
	namespace EClassicTextResult
	{
		/** A code the lettering does not know. */
		inline constexpr int32 UnknownCode = static_cast<int32>(0x80000002);
		/** A letter of @e from 16 to 99. */
		inline constexpr int32 NoSuchLetter = static_cast<int32>(0x80000004);
		/** The drawing: a text without glyphs. */
		inline constexpr int32 NothingLaidOut = static_cast<int32>(0x80000005);
	}

	/** A Classic text laid out. */
	struct FClassicTextLayout
	{
		/** How many bytes of the text were read, or a failure (EClassicTextResult, or a negative count). */
		int32 Result = 0;
		/**
		 * The original stops with a fault here, reading a glyph that is not there (a letter of @e below 16, a letter
		 * the font has no page for) or past the text's end (arguments never closed); the layout stops as it was.
		 */
		bool bFaulted = false;
		/** As many as the text's letters were counted, those the layout did not reach as they were made. */
		std::vector<FClassicGlyph> Glyphs;
		/** The glyphs placed, a bold one twice. */
		uint16 Strokes = 0;
		float Width = 0.0f;
		float Height = 0.0f;
		/** When the last glyph has appeared (and popped). */
		int32 RevealEnd = 0;
		/** The number of the last @$, or -1. */
		int32 Mark = -1;
	};

	/**
	 * Counts a Classic text's letters through its markup, as the lettering does to make room for its glyphs; a line
	 * break counts when asked. Negative when the counting meets a code it does not know; none where the original
	 * faults (an argument list never closed, which it reads past the text's end).
	 */
	PSYPHERCORE_API std::optional<int32> CountClassicLetters(const std::string& Text, bool bCountLineBreaks);

	/** Lays a Classic text out as the Classic mode's lettering does: its markup read, its letters placed on lines. */
	PSYPHERCORE_API FClassicTextLayout LayOutClassicText(const std::string& Text, const FClassicTextStyle& Style,
		const FClassicTextSettings& Settings);

	/** The fields of a Classic text the drawing reads besides its layout. */
	struct FClassicTextPlacement
	{
		float OffsetX = 0.0f;
		float OffsetY = 0.0f;
		/** A wider text is squeezed to this width. */
		float MaxWidth = 100000.0f;
		/** Shown whole at once (as if its box's clock were 255). */
		bool bShownWhole = false;
	};

	/** What a Classic text's box's flags say. */
	namespace EClassicTextBoxFlags
	{
		/** Every glyph has appeared. */
		inline constexpr uint32 Finished = 0x01;
		/** The box draws its text. */
		inline constexpr uint32 Shown = 0x02;
		/** The text fades out. */
		inline constexpr uint32 FadingOut = 0x04;
		/** It has faded out. */
		inline constexpr uint32 FadedOut = 0x08;
		/** The clock is held. */
		inline constexpr uint32 Held = 0x10;
	}

	/** A box that shows a Classic text: the clock its glyphs appear by, its fade-out, its colour. */
	struct FClassicTextBox
	{
		int32 Clock = 0;
		uint32 Flags = 0;
		/** The display list's layer it is drawn on. */
		int16 Layer = 0x3D;
		/** The fade-out's length and the steps it has left. */
		uint16 FadeSteps = 60;
		uint16 FadeLeft = 0;
		/** The colour of glyphs without their own, and of every glyph of a copy. */
		std::array<uint8, 4> Colour = {255, 255, 255, 255};
	};

	/** A glyph drawn: its corners (top left, bottom left, bottom right, top right), their texels in the font's
	 * picture, its colour and the page of the font's grid. */
	struct FClassicQuad
	{
		std::array<float, 8> Corners = {};
		std::array<float, 8> TexCoords = {};
		std::array<uint8, 4> Colour = {};
		uint8 Page = 0;
	};

	/** An inline icon drawn: its sprite (made the first frame it shows) set to the animation at the box's clock. */
	struct FClassicIconFrame
	{
		/** Its glyph in the layout. */
		int32 Glyph = 0;
		uint16 Animation = 0;
		float Time = 0.0f;
		float Scale = 0.0f;
		uint8 Alpha = 0;
		/** Where the sprite is drawn, set only by the text's own drawing, not a copy's. */
		bool bPlaced = false;
		float X = 0.0f;
		float Y = 0.0f;
	};

	/** A Classic text's frame: its glyphs' quads and icons, its origin and its squeeze. */
	struct FClassicTextFrame
	{
		/** How many quads, or a failure (EClassicTextResult); 0 when nothing was drawn. */
		int32 Result = 0;
		/** The display item was made (with the quads, the origin and the scale). */
		bool bDrawn = false;
		std::vector<FClassicQuad> Quads;
		std::vector<FClassicIconFrame> Icons;
		float X = 0.0f;
		float Y = 0.0f;
		/** On a layer of the stage's: X is in the stage's space, which its camera maps to the screen's. */
		bool bOnStage = false;
		/** The squeeze to the text's widest allowed: 1, or less. */
		float Scale = 1.0f;
	};

	/** How a Classic text is drawn in a frame. */
	struct FClassicTextDrawing
	{
		/** Where the box (or the caller) puts it; on the centred layer, from the screen's centre. */
		float X = 0.0f;
		float Y = 0.0f;
		/** How far the box's clock moves after the frame. */
		int32 Step = 1;
		/** The layer when there is no box. */
		int16 Layer = 0x3D;
		/** 0 for the text itself; n for a copy (an outline) drawn in its box's colour, n steps further into its
		 * fade-out, which moves nothing. */
		uint8 Copy = 0;
	};

	/**
	 * Draws a laid-out Classic text as the Classic mode's lettering does: the glyphs that have appeared by its box's
	 * clock (or all, shown whole), each fading in and popping as its flags say; then, for the text itself, the box's
	 * clock and flags moved on. Without a box the clock is 0.
	 */
	PSYPHERCORE_API FClassicTextFrame DrawClassicText(const FClassicTextLayout& Text, const FClassicTextPlacement& Placement,
		FClassicTextBox* Box, const FClassicTextDrawing& Drawing, const FClassicTextSettings& Settings);
}
