#include "Presentation/RefinedViews.h"

#include "Presentation/ViewDraw.h"
#include "Simulation/PortOptions.h"

#include <algorithm>
#include <cmath>

namespace Psypher::Presentation
{
	namespace
	{
		using Simulation::FMatrix44;

		float RefinedReciprocal(float Value)
		{
			float Estimate = 1.0f / Value;
			for (int Step = 0; Step < 2; ++Step)
			{
				Estimate = (Estimate + Estimate) - Estimate * Estimate * Value;
			}
			return Estimate;
		}

		enum class ECamera { Keep, Identity };
	}

	FMatrix44 RefinedProjection(float Width, float Height, bool TopLeft)
	{
		const float X = RefinedReciprocal(Width);
		const float Y = RefinedReciprocal(-Height);
		const float Z = RefinedReciprocal(-3000.0f);
		FMatrix44 Projection;
		Projection.Rows[0][0] = X + X;
		Projection.Rows[1][1] = Y + Y;
		Projection.Rows[2][2] = Z + Z;
		Projection.Rows[3] = {-X * (TopLeft ? Width : 0.0f), -Y * (TopLeft ? Height : 0.0f), Z * 0.0f, 1.0f};
		return Projection;
	}

	float ScreenWidthOf(float WidthOverHeight)
	{
		return std::clamp(std::round(WidthOverHeight * RefinedScreenHeight), RefinedScreenWidth, RefinedScreenWidth * 2.0f);
	}

	float GaugesBeside(float Shown, EHudArea Area)
	{
		constexpr float HalfWidth = 400.0f;
		/** Of the screens called 21:9, which are 64:27. */
		constexpr float Ultrawide = RefinedScreenHeight * 64.0f / 27.0f;
		const float Reach = Area == EHudArea::Screen ? Shown : std::min(Shown, Area == EHudArea::Ultrawide ? Ultrawide : FScreenSpan::Usual);
		return HalfWidth * (Reach / FScreenSpan::Usual - 1.0f);
	}

	void SetupRefinedViews(FDisplayList& List, float ScreenWidth)
	{
		List.Screen = {ScreenWidth, ScreenWidth};
		const auto Across = [&List](float OfUsual) { return List.Screen.Across(OfUsual); };
		constexpr float ScreenHeight = RefinedScreenHeight, SmallWidth = 1280.0f;
		const FMatrix44 Gameplay = RefinedProjection(Across(800.0f), 448.0f, false);
		const FMatrix44 Interface = RefinedProjection(Across(960.0f), 540.0f, false);
		const FMatrix44 Full = RefinedProjection(Across(1920.0f), 1080.0f, false);
		const FMatrix44 Screen = RefinedProjection(ScreenWidth, ScreenHeight, true);
		FMatrix44 Small = RefinedProjection(Across(SmallWidth), 720.0f, true);
		// Its corner stays where the original's screen has it.
		Small.Rows[3][0] = Small.Rows[0][0] * -0.5f * SmallWidth;
		for (uint32 View = 0; View <= 70; ++View)
		{
			FViewSettings& Settings = List.Settings[View];
			SetViewport(Settings, 0.0f, 0.0f, ScreenWidth, ScreenHeight);
			Settings.Order = static_cast<uint32>(ELayerOrder::Ascending);
			const FMatrix44* Projection = &Gameplay;
			ECamera Camera = ECamera::Identity;
			if ((View >= 1 && View <= 37) || (View >= 39 && View <= 44) || View == 46)
			{
				Camera = ECamera::Keep;
			}
			else if (View == 38)
			{
				Projection = &Screen;
			}
			else if (View == 50 || View == 64 || View == 66)
			{
				Projection = &Interface;
				Camera = ECamera::Keep;
			}
			else if (View >= 51 && View <= 54)
			{
				Projection = &Full;
				Camera = ECamera::Keep;
			}
			else if (View == 65)
			{
				Projection = &Small;
				Camera = ECamera::Keep;
			}
			else if (View == 70)
			{
				continue;
			}
			SetProjection(Settings, *Projection);
			if (Camera == ECamera::Identity)
			{
				SetView(Settings, FMatrix44::Identity());
			}
		}
	}
}
