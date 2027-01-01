#pragma once

#include "Foundation/Types.h"

#include <array>
#include <atomic>
#include <cstddef>
#include <mutex>
#include <span>
#include <vector>

namespace Psypher
{
	/**
	 * The way from the mix, made a game step at a time, to the audio device, which takes it at a pace of its own: frames of
	 * left and right by turns. It keeps a lead, so that a late step is not heard, and more of one for a device that takes
	 * much at a time: half of it is always more than that. The steps and the device run by two
	 * clocks: as they drift apart, what is put in is drawn out or drawn together ever so slightly until the lead is back.
	 * Run dry, it stays silent until it has its lead again. One thread puts in what another takes.
	 */
	class FSoundQueue
	{
	public:
		/** Its lead, in frames, for a device that takes little at a time. */
		PSYPHERCORE_API explicit FSoundQueue(int32 InLead);

		PSYPHERCORE_API void Put(std::span<const float> Stereo);
		PSYPHERCORE_API void Take(std::span<int16> Stereo);
		/** The frames put in and not taken yet. */
		PSYPHERCORE_API int32 Waiting() const;
		/** The lead it keeps now, in frames. */
		int32 Lead() const { return Ahead; }
		/** How often the device wanted more than there was so far, which is heard as a gap. */
		PSYPHERCORE_API int32 TimesDry() const;

	private:
		using FFrame = std::array<float, 2>;

		void Append(const FFrame& Frame);
		/** A frame put in: the ones that fall before it come out. */
		void Draw(const FFrame& Now);
		/** Looks whether the lead has to be mended, a put behind what waited Before it. */
		void Weigh(std::size_t Before);

		std::atomic<int32> Ahead;
		mutable std::mutex Mutex;
		/** The frames waiting, from First on, round the end. */
		std::vector<FFrame> Frames;
		std::size_t First = 0, Count = 0;
		bool bFlows = false;
		int32 Dry = 0;
		/** Frames of the fade it begins to flow with. */
		int32 FadedIn = 0;

		/** The last frames put in, how far past the second of them the next one out lies, and the next from that: a frame,
		 * or a little off it while the lead is being mended. */
		std::array<FFrame, 3> Last{};
		double Along = 0.0, Pace = 1.0;
		/** How many frames wait as each step's are put in, evened out. */
		double Evened = 0.0;
		bool bMends = false;
	};
}
