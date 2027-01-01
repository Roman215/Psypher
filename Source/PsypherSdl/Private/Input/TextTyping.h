#pragma once

#include "Input/PlayersTyping.h"

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_video.h>

namespace Psypher::Sdl
{
	/** The text a menu asks for, typed on the player's keyboard or the one the system shows on the screen, or pasted. */
	class FTextTyping
	{
	public:
		FPlayersTyping& Typing() { return Typed; }

		/** Each frame: text is taken from the window, with the keyboard on the screen where the system has one, while a menu asks for it. */
		void Follow(SDL_Window* Window);
		/** The event was the text's, and is nobody else's. */
		bool HandleEvent(const SDL_Event& Event);

	private:
		FPlayersTyping Typed;
		/** The last text the window was told to take, by its count (0: none). */
		uint32 Taken = 0;
	};
}
