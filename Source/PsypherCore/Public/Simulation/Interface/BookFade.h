#pragma once

#include "Simulation/Interface/InterfaceScreen.h"

namespace Psypher
{
	/** Leaves of her book pass over the screen, as her books are gone to out of a menu and come back from: what stands under
	 * them changes while they cover it. */
	class PSYPHERCORE_API FBookFade
	{
	public:
		/** The view it covers, above the interface's. */
		static constexpr int32 View = 0x45;

		void SetAnimations(const FSpriteAnimationSet* Set) { Leaves.SetAnimations(Set); }
		/** To the books, or back from them, in a character's own colours. */
		void Begin(int32 Character, bool bToBooks);
		/** They have come to cover the screen. */
		bool Covers() const { return bGoes && Leaves.Signalled(); }
		bool Goes() const { return bGoes; }
		int32 Playing() const { return Leaves.Playing(); }
		void Logic();
		void Finish();

	private:
		FScreenSprite Leaves;
		bool bGoes = false;
	};
}
