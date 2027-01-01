#pragma once

#include "Simulation/Interface/InterfaceScreen.h"

namespace Psypher
{
	/** The picture that closes over the screen as a stage is left, and opens on the next: by an edge of the stage it
	 * sweeps across the way she goes. Closed, it stays so until another is asked for or it is taken away. */
	class PSYPHERCORE_API FScreenWipe
	{
	public:
		enum class EWay : int32 { None, OutByLeft, InByRight, OutByRight, InByLeft, Out, In };
		/** The view it covers, under the fade's. */
		static constexpr int32 View = 0x44;

		void SetAnimations(const FSpriteAnimationSet* Set) { Picture.SetAnimations(Set); }
		/** Taken up by its next step. */
		void Ask(EWay InWay)
		{
			Asked = InWay;
			bOver = false;
		}
		/** The last one asked for has played through. */
		bool Over() const { return bOver; }
		/** None covers or uncovers the screen. */
		bool Idle() const { return Asked == EWay::None && Way == EWay::None; }
		void Clear();
		void Step();
		void Finish() { Picture.Step(); }

		/** The interface's animation it plays, or -1; the sweeps to and from the right are the left's turned over. */
		int32 Playing() const { return Picture.Playing(); }
		bool Mirrored() const { return bMirrored; }

	private:
		EWay Asked = EWay::None, Way = EWay::None;
		bool bOver = false, bMirrored = false;
		FScreenSprite Picture;
	};
}
