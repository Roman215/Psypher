#pragma once

#include "Simulation/Interface/GameWindow.h"

/**
 * What the engine draws with from the game's start on: DirectX 12, or DirectX 11 once that is chosen. With some drivers DirectX 12 hangs
 * in the first frames, a black screen that only the computer's power button ends. A start with it therefore leaves a note until those
 * frames are through, and a start that finds the note goes over to DirectX 11.
 */
namespace GraphicsStart
{
	/** Before the engine starts either. */
	void Choose();

	Psypher::EGraphicsApi Chosen();
	/** From the next start on. */
	void Keep(Psypher::EGraphicsApi Api);

	/** The window is drawn. */
	void CountFrame();
	/** The program ends in order, however few its frames. */
	void End();
}
