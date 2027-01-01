#pragma once

#include "Presentation/Interface/SpriteWidget.h"

namespace Psypher::Presentation
{
	/** A picture that plays through once over all else: the plate of a book opened for the first time, or the game's own
	 * sign. */
	class FPassingPicture
	{
	public:
		static constexpr int32 View = 0x3D;

		FPassingPicture(const FSpriteSheet& Sheet, int32 Animation) : Picture(Root.Carry<FSpriteWidget>(Sheet, Animation))
		{
			Root.View = View;
		}

		/** Played on at another pace. */
		void Hurry(float Pace) { Picture.SetPace(Pace); }
		bool IsOver() const { return bEnded || Picture.Over(); }
		/** Taken away at once. */
		void End() { bEnded = true; }
		void Draw(FDisplayList& List) { Root.Draw(List); }
		void Step() { Root.Step(); }

	private:
		FWidget Root;
		FSpriteWidget& Picture;
		bool bEnded = false;
	};
}
