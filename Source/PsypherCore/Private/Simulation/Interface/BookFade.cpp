#include "Simulation/Interface/BookFade.h"

namespace Psypher
{
	void FBookFade::Begin(int32 Character, bool bToBooks)
	{
		// Each character's two, there and back.
		constexpr int32 First = 0x342;
		Leaves.Restart(First + 2 * Character + (bToBooks ? 0 : 1), 1.0f);
		bGoes = true;
	}

	void FBookFade::Logic()
	{
		if (Leaves.Marked() || Leaves.TurnedBack())
		{
			bGoes = false;
		}
	}

	void FBookFade::Finish()
	{
		if (bGoes)
		{
			Leaves.Step();
		}
	}
}
