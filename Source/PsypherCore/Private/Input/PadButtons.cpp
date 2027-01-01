#include "Input/PadButtons.h"

#include <algorithm>
#include <utility>

namespace Psypher
{
	void FPadButtons::Give(EPadButton Asked, EPadButton Button)
	{
		std::swap(*std::ranges::find(Pressed, Button), Pressed[static_cast<std::size_t>(Asked)]);
	}

	void FPadButtons::Hold(EPadButton Button, FPadState& Pad) const
	{
		Pad.Hold(static_cast<EPadButton>(std::ranges::find(Pressed, Button) - Pressed.begin()));
	}

	bool FPadButtons::Fits() const { return std::ranges::is_permutation(Pressed, Usual()); }
}
