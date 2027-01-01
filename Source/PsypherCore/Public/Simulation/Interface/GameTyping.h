#pragma once

#include "Foundation/Types.h"

#include <string>

namespace Psypher
{
	/** How the player has ended their typing. */
	enum class ETypingEnd : uint8
	{
		/** They have not. */
		None,
		Done,
		Cancelled,
	};

	/** Text the player types into the menus: on the keyboard, or on the one a device puts on its screen. */
	class IGameTyping
	{
	public:
		virtual ~IGameTyping() = default;

		/** Typing goes on from a text. `bSecret`: a password, which the device neither shows nor learns. */
		virtual void Start(const std::string& Text, bool bSecret) = 0;
		virtual void Stop() = 0;
		/** The text as typed so far, in UTF-8. */
		virtual const std::string& Text() const = 0;
		virtual ETypingEnd End() const = 0;
	};
}
