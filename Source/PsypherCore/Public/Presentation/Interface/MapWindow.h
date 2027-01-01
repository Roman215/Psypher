#pragma once

#include "Presentation/Interface/InterfaceArtwork.h"
#include "Simulation/Math/Matrix44.h"

#include <array>

namespace Psypher::Presentation
{
	/** A window of the cockpit's picture that a map shows through: its middle and size in the units of a view 800 by 448,
	 * and the texture of the interface's that softens its edges. */
	struct FMapWindow
	{
		std::array<float, 2> Middle{}, Size{};
		int32 Edge = 0;

		/** The mask what is drawn in it is under, on a screen. */
		FScreenMask Mask(const FInterfaceArtwork& Artwork, const FScreenSpan& Screen) const { return Mask(Artwork.Edges, Screen); }
		/** The same, by the number of the interface's picture that has the edges. */
		FScreenMask Mask(uint32 Edges, const FScreenSpan& Screen) const
		{
			constexpr float Down = 2.0f / 448.0f;
			const float Across = 2.0f / Screen.Across(800.0f);
			return {{Edges, Edge}, (Middle[0] - Size[0] * 0.5f) * Across, -(Middle[1] - Size[1] * 0.5f) * Down,
				Size[0] * Across, -Size[1] * Down};
		}

		/** A view of a map: a place of the map's at a place of the picture's, by a scale. */
		static Simulation::FMatrix44 Looks(const std::array<float, 2>& Place, const std::array<float, 2>& At, float Scale)
		{
			Simulation::FMatrix44 Made = Simulation::FMatrix44::Identity();
			for (int32 Axis = 0; Axis < 2; ++Axis)
			{
				Made.Rows[Axis][Axis] = Scale;
				Made.Rows[3][Axis] = At[Axis] - Place[Axis] * Scale;
			}
			return Made;
		}
	};
}
