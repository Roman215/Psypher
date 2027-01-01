#pragma once

#include "Foundation/Types.h"

#include <array>
#include <span>

namespace Psypher::Cri
{
	/** The speakers CRI's mixer renders to on the game's consoles. */
	inline constexpr uint32 AtomSpeakers = 8;

	/** The most frames the mixer renders at once. */
	inline constexpr uint32 AtomChunkFrames = 256;

	/**
	 * What a bus gathers in a chunk: a buffer a speaker, and how much of it the chunk has written so far (the channels
	 * rounded up to an even count, the frames up to a multiple of 32), which is what the bus then processes.
	 */
	struct FAtomBusBuffer
	{
		uint32 Channels = 0;
		uint32 Frames = 0;
		std::array<std::array<float, AtomChunkFrames>, AtomSpeakers> Samples{};

		/** Emptied as a chunk starts: a bus nothing wrote to in the last chunk is already empty. */
		PSYPHERCORE_API void Clear();
	};

	/** How a send turns a routing's channels into the bus's speakers. */
	enum class EAtomSendKind : uint8
	{
		/** Through the routing's matrix, scaled by the send's level and the routing's gain. */
		Matrix = 0,
		/** Each channel to the speaker of its own number, scaled by the level and the gain. */
		Direct = 1,
		/** Each channel to the speaker of its own number, scaled by the level alone. */
		DirectUnscaled = 2,
	};

	/** A send to a bus: the bus's number (negative for none), its level now and the one it moves to, its kind. */
	struct FAtomSend
	{
		int8 Bus = -1;
		float Level = 0.0f;
		float TargetLevel = 0.0f;
		/** An `EAtomSendKind`; any other value sends nothing. */
		uint8 Kind = 0;
	};

	/**
	 * A voice's or a bus's routing into the buses: up to eight sends, a matrix from its channels to the speakers (a row
	 * a channel) and a gain, each as it stands and as it is to become. A routing changed since the last chunk moves from
	 * the one to the other across the next chunk it mixes.
	 */
	struct FAtomRouting
	{
		std::array<FAtomSend, 8> Sends{};
		std::array<float, AtomSpeakers * AtomSpeakers> Matrix{};
		std::array<float, AtomSpeakers * AtomSpeakers> TargetMatrix{};
		float Gain = 0.0f;
		float TargetGain = 0.0f;
		bool bChanged = false;
		/** Whether, as the last change left it, the matrix is exactly the identity and the gain one. */
		bool bPlain = false;

		/** A routing as the library makes one: no sends, both matrices the identity, both gains one, not yet plain. */
		PSYPHERCORE_API static FAtomRouting Made();

		/**
		 * The send to Bus moved to Level, of the given kind; a bus not yet sent to takes the first free send, its level
		 * at once, and none when all eight are taken. The routing is marked changed in every case.
		 */
		PSYPHERCORE_API void SetSend(int8 Bus, float Level, uint8 Kind);

		/** The send to Bus moved to Level, when there is one. */
		PSYPHERCORE_API void SetSendLevel(int8 Bus, float Level);

		/** Every send let go of (their levels and kinds kept). */
		PSYPHERCORE_API void ClearSends();

		/** The target matrix's first Rows rows, each its first Columns columns, from Values (row by row). */
		PSYPHERCORE_API void SetMatrix(int32 Rows, int32 Columns, std::span<const float> Values);

		/** Both matrices the identity and both gains one, the routing's mark left as it is. */
		PSYPHERCORE_API void ResetMatrix();

		PSYPHERCORE_API void SetGain(float Gain);

		/** The targets made the routing's own at once, without a ramp. */
		PSYPHERCORE_API void CommitAtOnce();
	};

	/**
	 * A routing's input (Channels channels of Frames frames) mixed into the buses it sends to, each bus by its number in
	 * Buses (a missing one skipped): at its levels when nothing changed since the last chunk, else ramped from its
	 * levels to its targets across the frames, the targets then becoming its levels. Single precision, in the
	 * original's order.
	 */
	PSYPHERCORE_API void MixRouting(FAtomRouting& Routing, std::span<FAtomBusBuffer* const> Buses, uint32 Channels,
		uint32 Frames, std::span<const float* const> Input);
}
