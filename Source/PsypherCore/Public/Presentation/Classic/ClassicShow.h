#pragma once

#include "Presentation/DisplayList.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Text/ClassicText.h"

namespace Psypher::Presentation
{
	class FClassicDirector;

	/** The views of what lies over a Classic area: the colour under the words, what lies over all, the last of the frame. */
	namespace ClassicViews
	{
		constexpr uint32 Count = 0x43;
		/** Over the bodies, in the area's own units. */
		constexpr uint32 Bodies = 0x26;
		constexpr uint32 UnderWords = 0x28;
		constexpr uint32 Narration = 0x2C;
		constexpr uint32 Plate = 0x2E;
		/** How she stands, and what else is told while she plays. */
		constexpr uint32 Risings = 0x28, Cockpit = 0x2E, Gauge = 0x30;
		constexpr uint32 Names = 0x2F;
		/** The zone's map: its ground, what stands on it, where she is. */
		constexpr uint32 Map = 0x2F, MapMarks = 0x30, MapPlace = 0x31;
		constexpr uint32 Archive = 0x31, ArchiveTable = 0x32, ArchiveFront = 0x33, ArchiveWords = 0x34;
		constexpr uint32 Questions = 0x36;
		constexpr uint32 Lines = 0x37;
		constexpr uint32 Labels = 0x3D;
		constexpr uint32 OverAll = 0x3E;
		constexpr uint32 Interface = 0x3F;
		constexpr uint32 OverInterface = 0x40;
		constexpr uint32 Last = 0x41;
		constexpr uint32 Sign = 0x42;
	}

	/** The views as the Classic game sets them when it starts, all over the screen: the rest are left as they are. On a wider screen
	 * each goes as much farther to both sides. */
	PSYPHERCORE_API void SetupClassicViews(FDisplayList& List);

	/** The art the actors' shadows and the phozons' glow are drawn from. */
	inline constexpr std::string_view ClassicOthersFile = "OTHER.FTX";

	/** The area's actors and the effects they have let go, as they were last shown; `Others` is the art's number. */
	PSYPHERCORE_API void DrawClassicActors(FDisplayList& List, const Simulation::FClassicWorld& World, uint32 Others);
	/** The dark of an area that has no light: all but a circle about each player, softening over a ring round it. */
	PSYPHERCORE_API void DrawClassicDark(FDisplayList& List, const Simulation::FClassicWorld& World);
	/** A colour over the whole screen, whatever the view looks at. */
	PSYPHERCORE_API void DrawClassicFade(FDisplayList& List, uint32 View, const std::array<uint8, 4>& Colour);
	/** A text of the Classic lettering as it is drawn in a frame, its letters from the picture of their font. */
	PSYPHERCORE_API void QueueClassicLetters(FDisplayList& List, uint32 View, int32 Layer, const FClassicTextFrame& Frame,
		uint32 FontPicture);
	/** The frame's picture kept, when the director asks for it, and what is drawn of the one kept before. */
	PSYPHERCORE_API void DrawClassicKept(FDisplayList& List, FClassicDirector& Director);
}
