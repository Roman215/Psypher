#pragma once

#include "Foundation/Result.h"
#include "Simulation/Classic/ClassicFlags.h"
#include "Simulation/Classic/ClassicPlayer.h"
#include "Simulation/Classic/ClassicTrophies.h"
#include "Simulation/Classic/ClassicZoneWalk.h"
#include "Simulation/Story/SaveDate.h"

#include <array>
#include <memory>
#include <optional>
#include <span>
#include <vector>

namespace Psypher::Simulation
{
	/** A book's character as she is kept: what she was, what she had over from her battles, where she was and how far her book was told. */
	struct FClassicKept
	{
		/** None: she has not been kept. */
		std::optional<FClassicPlayerKept> Her;
		int32 Over = 0;
		FClassicZonePlace At;
		int32 Chapter = 0, Act = 0;
	};

	/** A game of the Classic mode as it is played and kept. */
	struct FClassicSave
	{
		FClassicFlags Flags;
		/** And as they were when a character was last kept. */
		FClassicFlags KeptFlags;
		/** How many of its books have been played to their end. */
		int32 BooksTold = 0;
		/** The time played, in steps. */
		uint64 Steps = 0;
		FSaveDate Saved;
		/** Its place in the order in which all the games were saved. */
		uint32 Order = 0;

		/** Its file's bytes; and a game of them, or why they are none. */
		PSYPHERCORE_API std::vector<uint8> Write() const;
		PSYPHERCORE_API static TResult<std::unique_ptr<FClassicSave>> Read(std::span<const uint8> Bytes);

		static constexpr int32 Books = 7, Characters = 5;
		/** The time each of the five has been played, in steps. */
		std::array<uint64, Characters> StepsOf{};
		/** What is counted for the trophies. */
		FClassicCounts Counts;

		/** When she was kept: at the last home, whenever anything was last, and before the battle she was last led to. */
		enum class EWhen : uint8 { AtHome, Last, BeforeBattle };
		static constexpr std::size_t Whens = 3;
		std::array<std::array<FClassicKept, Whens>, Characters> Kept;

		FClassicKept& Of(int32 Book, EWhen When) { return Kept[static_cast<std::size_t>(Book)][static_cast<std::size_t>(When)]; }
		const FClassicKept& Of(int32 Book, EWhen When) const { return Kept[static_cast<std::size_t>(Book)][static_cast<std::size_t>(When)]; }
	};
}
