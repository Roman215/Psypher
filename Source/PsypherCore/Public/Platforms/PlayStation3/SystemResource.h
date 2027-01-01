#pragma once

#include "Formats/Texture.h"
#include "Foundation/Result.h"
#include "Foundation/Types.h"

#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace Psypher::PlayStation3
{
	/** A sound of one channel, its samples from -1 to 1. */
	struct FSystemSound
	{
		uint32 Rate = 0;
		std::vector<float> Samples;
	};

	/** A resource file of the PS3's own system (RCO): pictures, sounds and messages, each found by its label. */
	class FSystemResource
	{
	public:
		PSYPHERCORE_API static TResult<FSystemResource> Open(std::vector<uint8> File);

		PSYPHERCORE_API TResult<FTexture> Picture(std::string_view Label) const;
		PSYPHERCORE_API TResult<FSystemSound> Sound(std::string_view Label) const;
		/** A message in a language, by the system's number for it, in UTF-8. */
		PSYPHERCORE_API TResult<std::string> Message(std::string_view Label, uint32 Language) const;

	private:
		/** One of a table's entries: where it begins, and its end. */
		struct FEntry { std::size_t At = 0, End = 0; };

		std::string_view LabelAt(std::size_t Offset) const;
		std::vector<FEntry> EntriesOf(std::size_t Table) const;
		/** The words that are an entry's own, or none when the table has no such entry. */
		std::span<const uint8> Own(std::size_t Table, std::string_view Label) const;

		/** The file; and its beginning with its tables unpacked in their place. */
		std::vector<uint8> File, Tables;
	};
}
