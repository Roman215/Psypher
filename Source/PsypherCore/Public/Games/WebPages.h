#pragma once

#include "Foundation/Types.h"

#include <optional>
#include <string>

namespace Psypher
{
	/** What a server is asked. */
	struct FWebQuery
	{
		/** An https address. */
		std::string Address;
		/** The fields of a form, as a browser writes them, which the server is sent (none: the page alone is asked for). */
		std::string Form{};
		/** What the program names itself to the server (empty: by its name and version). */
		std::string Agent{};
	};

	/** What a server answered. */
	struct FWebAnswer
	{
		/** The HTTP status; 0 where no answer came. */
		int32 Status = 0;
		std::string Body{};
	};

	/** The web as the program reaches it: what servers are asked, several questions at a time, and the player's browser. */
	class IWebPages
	{
	public:
		virtual ~IWebPages() = default;
		/** Asks without waiting; the number the answer is taken by, 0 when it cannot ask. */
		virtual uint32 Ask(const FWebQuery& Query) = 0;
		/** The answer to a question, once, when it has come: with no status where the server was not reached in time. */
		virtual std::optional<FWebAnswer> TakeAnswer(uint32 Number) = 0;
		/** Opens an address in the player's browser; false when it cannot. */
		virtual bool Open(const std::string& Address) = 0;
	};
}
