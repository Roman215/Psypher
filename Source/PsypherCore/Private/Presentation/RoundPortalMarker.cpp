#include "Presentation/RoundPortalMarker.h"

namespace Psypher::Presentation
{
	FRoundPortalMarker MakeRoundPortalMarker(const FMapPortalFields& Portal, const FRoundPortalState& State)
	{
		FRoundPortalMarker Marker;
		const auto [X,Y] = State.MapPosition;
		Marker.Position = State.MapPosition;
		Marker.Bounds = {X-20.f,Y-20.f,X+20.f,Y+20.f};
		Marker.Visible = State.StageVisible && State.PortalVisible;
		Marker.StartPortal = Portal.StageStartPortal;
		if (Portal.AppearOnly) { Marker.OverlayTint = {60,60,60,255}; }

		const int32 Key = Portal.KeyLabel.empty() ? -1 : State.KeyState;
		if (Key == 0 || Key == 1)
		{
			Marker.BaseIcon = 25;
			Marker.OverlayIcon = Key == 1 ? 26 : -1;
			Marker.Highlight = Key == 1;
		}
		else if (Key < 0 && Portal.PortalDst == 3)
		{
			Marker.BaseIcon = 52;
			Marker.Highlight = !State.StageMarked;
		}
		return Marker;
	}
}
