#pragma once

#include "Foundation/Types.h"
#include "Sound/Cri/AtomPlayer.h"

#include <memory>
#include <vector>

namespace Psypher::Cri
{
	class FAtomRack;

	/**
	 * A pool of the sound library's voices: lower-level players made at once for sounds of up to its channels and rate,
	 * which the upper level's sounds are given in turn. A player names the pools it takes voices from by their
	 * identifier; a streamed wave takes only a streaming pool's (which plays waves in memory as well). A sound is given
	 * the first voice no sound owns whose player is stopped or has ended, else the last no sound owns (still finishing a
	 * sound let go), else none from this pool.
	 */
	class FAtomVoicePool
	{
	public:
		PSYPHERCORE_API FAtomVoicePool(FAtomRack& Rack, uint32 Identifier, bool bStreaming, uint32 Voices, uint32 Channels,
			uint32 MostRate, uint32 ServerRate);

		uint32 Identifier() const { return PoolIdentifier; }
		bool IsStreaming() const { return bStreams; }
		uint32 Channels() const { return ChannelCapacity; }
		uint32 MostRate() const { return RateCapacity; }
		/** Whether a sound a player of Identifier starts, of Channels channels at Rate, streamed or not, may take its voices. */
		bool Fits(uint32 Player, uint32 Channels, uint32 Rate, bool bStreamed) const
		{
			return Player == PoolIdentifier && Channels <= ChannelCapacity && Rate <= RateCapacity && (!bStreamed || bStreams);
		}
		const std::vector<std::unique_ptr<FAtomPlayer>>& Players() const { return PlayerList; }
		/** The voices sounds own. */
		uint32 UsedVoices() const { return Used; }

		/** A voice for a sound, now owned by it; null when every voice is owned. */
		PSYPHERCORE_API FAtomPlayer* Acquire();
		/** A voice no longer owned. */
		PSYPHERCORE_API void Release(const FAtomPlayer& Player);

	private:
		uint32 PoolIdentifier;
		bool bStreams;
		uint32 ChannelCapacity;
		uint32 RateCapacity;
		std::vector<std::unique_ptr<FAtomPlayer>> PlayerList;
		std::vector<bool> Owned;
		uint32 Used = 0;
	};
}
