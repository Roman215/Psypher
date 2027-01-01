#pragma once

#include "Foundation/Types.h"

#include <algorithm>

namespace Psypher
{
	/** Shared by Refined tasks that pause stage objects while allowing the camera to follow its target. */
	class FObjectPauseTimer
	{
	public:
		void Request(int32 Ticks) { Pending = std::max(Pending, Ticks); }

		/** At the start of a step, a fresh request replaces the remaining time, even if shorter. */
		bool ApplyRequests()
		{
			if (Pending != -1) { Remaining = Pending; Pending = -1; }
			return Remaining != 0;
		}

		void Tick() { if (Remaining > 0) { --Remaining; } }
		int32 RemainingTicks() const { return Remaining; }
		int32 PendingTicks() const { return Pending; }

	private:
		int32 Remaining = 0, Pending = -1;
	};
}
