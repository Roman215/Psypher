#pragma once

#include "Simulation/Interface/GameTyping.h"

#include <string_view>

namespace Psypher
{
	/** The text the player types as the frontend gives it, while a menu asks for one: letters, the backspace key, what is pasted, and the key
	 * or the touch that ends it. */
	class FPlayersTyping final : public IGameTyping
	{
	public:
		/** The most bytes a text holds; what is typed past it is dropped. */
		static constexpr std::size_t MostBytes = 256;

		/** A menu asks for text: the keys are the text's then, and not the game's. */
		bool IsAsked() const { return bAsked; }
		bool IsSecret() const { return bSecretText; }
		/** Counts the texts asked for: a keyboard on the screen is opened anew for each. */
		uint32 Asked() const { return Count; }

		/** Letters typed or pasted, in UTF-8: added at the end but for what is no letter (a line's end, a tab). */
		PSYPHERCORE_API void Add(std::string_view Letters);
		/** The last letter goes. */
		PSYPHERCORE_API void Erase();
		/** The player has ended it so. */
		void Close(ETypingEnd How) { Closed = bAsked ? How : ETypingEnd::None; }

		PSYPHERCORE_API void Start(const std::string& Text, bool bSecret) override;
		PSYPHERCORE_API void Stop() override;
		const std::string& Text() const override { return Typed; }
		ETypingEnd End() const override { return Closed; }

	private:
		std::string Typed;
		uint32 Count = 0;
		bool bAsked = false;
		bool bSecretText = false;
		ETypingEnd Closed = ETypingEnd::None;
	};
}
