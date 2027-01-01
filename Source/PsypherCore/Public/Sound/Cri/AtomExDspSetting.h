#pragma once

#include "Formats/Cri/SoundConfiguration.h"
#include "Foundation/Types.h"
#include "Sound/Cri/AtomReverb.h"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace Psypher::Cri
{
	class FAtomRack;

	/**
	 * A DSP setting of the configuration attached to the sound library's rack: each of its buses set on the rack's bus of
	 * the same place (its effects attached in turn, its matrix by its pan, its gain its volume, its sends, all at once,
	 * then its effects' parameters), the buses' order then measured again. A snapshot of the setting (by name; none for
	 * the setting's own buses) is applied at the start of the next server call: each bus's gain, sends' levels and
	 * effects' parameters moved from where they stand to the snapshot's by the library's arithmetic (where it stands,
	 * plus the difference times the whole of the change), the gains and sends ramping across the next chunk, and where
	 * they stand then becomes the snapshot's.
	 *
	 * What this port carries: the buses' plain pan (none turned, at full volume and distance), the reverb (the
	 * configuration's effect type 14, the only one it has) and sends through the matrix; a snapshot applied at once, as
	 * the game applies them.
	 */
	class FAtomExDspSetting
	{
	public:
		/** Whether a setting is one this port can attach (Carried's terms above), on a rack of BusCount buses. */
		PSYPHERCORE_API static bool Carried(const FDspSetting& Setting, uint32 BusCount);

		/** Setting attached to Rack (both must outlive it). */
		PSYPHERCORE_API FAtomExDspSetting(FAtomRack& Rack, const FDspSetting& Setting);

		/** The snapshot of that name (empty for the setting's own buses) to apply at the next server call. */
		PSYPHERCORE_API void ApplySnapshot(std::string_view Name);

		/** At a server call's start: a snapshot asked for applied. */
		PSYPHERCORE_API void Serve();

	private:
		/** Where a bus stands, as the library keeps it for its snapshots. */
		struct FBusState
		{
			float Volume = 0.0f;
			std::vector<float> SendLevels;
			std::vector<FAtomReverbParameters> Reverbs;
		};

		void MoveTo(const FBusSnapshot& Snapshot);

		FAtomRack& Rack;
		const FDspSetting& Setting;
		std::vector<FBusState> Current;
		std::optional<std::string> Pending;
	};
}
