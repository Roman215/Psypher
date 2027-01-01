#include "Presentation/RoundMapDraw.h"

#include "Simulation/Sprites/Sprite.h"

#include <algorithm>
#include <cmath>

namespace Psypher::Presentation
{
	namespace
	{
		std::array<float,4> VisibleBounds(const FRoundMapDrawSettings& Settings)
		{
			std::array<float,4> Bounds{100000,100000,-100000,-100000};
			const auto& M = Settings.InversePixels.Rows;
			for (float X : {0.f,Settings.ScreenSize[0]})
			{
				for (float Y : {0.f,Settings.ScreenSize[1]})
				{
					for (int Axis = 0; Axis < 2; ++Axis)
					{
						const float V = Settings.Arithmetic == Simulation::EMultiplyAdd::Fused
							? std::fma(X,M[0][Axis],Y*M[1][Axis]) + M[3][Axis]
							: M[3][Axis] + X*M[0][Axis] + Y*M[1][Axis];
						Bounds[Axis] = std::min(Bounds[Axis],V);
						Bounds[Axis+2] = std::max(Bounds[Axis+2],V);
					}
				}
			}
			return Bounds;
		}

		uint8 Pulse(const FRoundMapDrawSettings& Settings)
		{
			const auto Tick = static_cast<int32>(Settings.Frame);
			float T = std::fmod(static_cast<float>(Tick),60.f)/30.f;
			if (T > 1.f) { T = 1.f-(T-1.f); }
			const float Alpha = Settings.Opacity/255.f;
			return static_cast<uint8>(std::clamp((T*255.f)*Alpha,0.f,255.f));
		}
	}

	void QueueRoundMap(FDisplayList& List, const FRoundMapArtwork& Art,
		std::span<const FRoundMapStageDraw> Stages, std::span<const FRoundPortalMarker> Portals,
		FRoundMapPaths& Paths, const FRoundMapDrawSettings& Settings, const FRoundItemDraw& DrawItem)
	{
		if (Stages.empty()) { return; }
		const auto Screen = VisibleBounds(Settings);
		const auto OnScreen = [&](const std::array<float,4>& B) {
			return B[0] <= Screen[2] && Screen[0] <= B[2] && B[1] <= Screen[3] && Screen[1] <= B[3];
		};
		FRoundIconStyle Style;
		Style.TextureSet = Settings.TextureSet;
		Style.View = Settings.View;
		Style.Mask = Settings.Mask;
		const uint8 StageAlpha = Settings.Dimmed ? static_cast<uint8>(Settings.Opacity*0.75f) : Settings.Opacity;
		const uint8 PulseAlpha = Pulse(Settings);
		const auto Focus = static_cast<std::size_t>(Settings.FocusedStage);
		for (std::size_t I = 0; I < Stages.size(); ++I)
		{
			const auto& Entry = Stages[I];
			if (Entry.Item)
			{
				Entry.Item->Colours[0].A = StageAlpha;
				Entry.Item->DisplayList = static_cast<int16>(Settings.View);
			}
			if (!Entry.Marker.Display) { continue; }
			if (Settings.FocusedStage >= 0)
			{
				if (I != (Focus < Stages.size() ? Focus : 0)) { continue; }
			}
			else if (!OnScreen(Entry.Marker.Bounds)) { continue; }
			const std::size_t Count = Settings.Dimmed ? 2 : Entry.Marker.Icons.size();
			for (std::size_t Slot = 0; Slot < Count; ++Slot)
			{
				Style.Tint.Alpha = Slot == 1 && Entry.Marker.Current && !Settings.Dimmed ? PulseAlpha : StageAlpha;
				Art.Queue(List,Entry.Marker.Icons[Slot],Style,Settings.Arithmetic);
			}
			if (!Settings.Dimmed && Entry.Item && DrawItem) { DrawItem(List,*Entry.Item); }
		}
		Paths.Queue(List,Settings);
		if (Settings.FocusedStage >= 0) { return; }
		for (std::size_t I = 0; I < Portals.size(); ++I)
		{
			const auto& Portal = Portals[I];
			if (!Portal.Visible || !OnScreen(Portal.Bounds)) { continue; }
			Style.Tint = Portal.OverlayTint;
			Style.Tint.Alpha = Settings.Opacity;
			Art.Queue(List,{Portal.BaseIcon,Portal.Position,0},Style,Settings.Arithmetic);
			if (Portal.Highlight)
			{
				if (Settings.Frame%40 < 20) { Style.Tint.Alpha = 0; }
			}
			else { Style.Tint.Alpha = I == static_cast<std::size_t>(Settings.SelectedPortal) ? PulseAlpha : 0; }
			Art.Queue(List,{Portal.OverlayIcon,Portal.Position,0},Style,Settings.Arithmetic);
		}
	}
}
