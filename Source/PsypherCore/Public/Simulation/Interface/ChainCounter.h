#pragma once

#include "Foundation/Types.h"

namespace Psypher
{
	/**
	 * Her chain as the interface shows it: its strikes in full at each one, then fading away until the chain breaks. It
	 * slides to its place as the chain begins. Her strikes are counted only where it stands.
	 */
	class FChainCounter
	{
	public:
		/** The stage's gauges have it. */
		bool bStands = false;
		/** It stands still, as the gauges do while a menu holds them. */
		bool bHeld = false;

		/** Another strike, and the frames until the chain breaks. */
		PSYPHERCORE_API void Show(int32 Strikes, int32 Frames);
		/** The chain is broken: the count goes, at once if asked. */
		PSYPHERCORE_API void Break(bool bAtOnce);
		/** One frame, after the objects' logic; and the frame's last pass. */
		PSYPHERCORE_API void Logic();
		PSYPHERCORE_API void Finish();

		/** The strikes it counts (0: shown no more, though its last picture fades). */
		int32 Strikes() const { return Count; }
		uint8 Alpha() const { return static_cast<uint8>(Shown); }
		/** How far it is on its way to its place, from 0 to 1. */
		float Way() const { return 1.0f - Left; }

	private:
		enum class EStep : uint8 { Closed, Opening, Running };
		EStep Step = EStep::Closed;
		int32 Count = 0;
		int32 Shown = 0xFF, FadeLeft = 0;
		float Left = 1.0f;
		bool bBroken = false;
	};
}
