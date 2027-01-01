#pragma once

#include "Formats/Cri/CueSheet.h"
#include "Sound/Cri/AtomExParameters.h"

#include <optional>
#include <span>

/**
 * The AISACs of a cue's sequences and tracks: graphs that drive a sound's parameters from a control. A sequence's or
 * track's AISAC driven by its time has for control 2000 plus its row, which the sequencer sets every serving to that
 * time. Merging a sound's sources, the library applies each source's AISACs right after the source: each AISAC reads
 * its control from the sources (the last that holds it), each of its graphs reads its value there, and the value is
 * combined with the merged parameter the graph drives.
 */
namespace Psypher::Cri::Aisacs
{
	/** The control a sequence's or track's time sets for its time AISAC: this plus the AISAC's row. */
	inline constexpr uint16 TimeControlBase = 2000;

	/** Whether this port carries a source's AISACs: at most eight, each driven by its source's time, without a random
	 * range, with graphs of the parameters it carries (the volume, the pan angle). */
	bool Carried(const FCueSheet& Sheet, std::span<const uint16> List);

	/** The row of the AISAC of the list that the source's time drives (the last such), if any. */
	std::optional<uint16> TimeAisac(const FCueSheet& Sheet, std::span<const uint16> List);

	/** A source's AISACs (List) applied to Merged after the source was merged into it; Sources the sound's sources in
	 * the order merged (a source may be null). A graph's value at its control is the first point's at or before the
	 * first point, the last's past the last, else linear from the point before the first at or past the control; each
	 * point's value over the scale of what the graph drives. What an update must therefore give the player again
	 * (AtomExGiven). */
	uint8 Apply(const FCueSheet& Sheet, std::span<const uint16> List,
		std::span<const FAtomExParameters* const> Sources, FAtomExParameters& Merged);
}
