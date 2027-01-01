#include "Presentation/Interface/ManualView.h"

namespace Psypher::Presentation
{
	namespace
	{
		constexpr int32 View = 0x3E;
		constexpr float Width = 800.0f, Height = 448.0f;
	}

	FManualView::FManualView() : Dark(Root.Carry<FBoxWidget>(std::array<float, 2>{Width, Height}))
	{
		Root.View = View;
		Dark.Colour.FadeTo({0, 0, 0, 0}, 0);
		for (FPictureWidget*& Page : Pages)
		{
			Page = &Root.Carry<FPictureWidget>(std::array<float, 2>{Width, Height});
		}
	}

	void FManualView::Follow(const FManualScreen& Screen, const std::map<int32, uint32>& Pictures)
	{
		if (Screen.Shows() && !bUp)
		{
			bUp = true;
			Dark.Colour.FadeAlphaTo(0xFF, FManualScreen::Darkens);
		}
		if (Screen.Step() == ScreenStep::Closing && !bLeaves)
		{
			bLeaves = true;
			Dark.Colour.FadeAlphaTo(0, FManualScreen::Darkens);
		}
		for (int32 Index = 0; Index < static_cast<int32>(Pages.size()); ++Index)
		{
			const int32 From = Index - 1;
			FPictureWidget& Page = *Pages[static_cast<std::size_t>(Index)];
			const auto Read = Pictures.find(Screen.Page() + From);
			Page.bHidden = !bUp || Read == Pictures.end();
			Page.Picture = Page.bHidden ? 0 : Read->second;
			Page.Position[0] = (static_cast<float>(From) - Screen.Passed()) * Width;
		}
	}

	void FManualView::Draw(FDisplayList& List)
	{
		if (bUp)
		{
			Root.Draw(List);
		}
	}
}
