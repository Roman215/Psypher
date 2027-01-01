#include "Presentation/Interface/Widget.h"

#include "Presentation/RefinedSpritePlacement.h"

#include <algorithm>

namespace Psypher::Presentation
{
	void FWidgetColour::FadeTo(const std::array<uint8, 4>& To, int32 Frames)
	{
		Target = To;
		FramesLeft = Frames;
		if (Frames == 0)
		{
			Now = To;
		}
	}

	void FWidgetColour::Step()
	{
		if (FramesLeft == 0)
		{
			return;
		}
		for (std::size_t Byte = 0; Byte < Now.size(); ++Byte)
		{
			const int32 Gap = static_cast<int32>(Target[Byte]) - static_cast<int32>(Now[Byte]);
			Now[Byte] = static_cast<uint8>(Now[Byte] + Gap / FramesLeft);
		}
		--FramesLeft;
	}

	Simulation::FMatrix44 WidgetMatrix(const std::array<float, 2>& Position, const std::array<float, 2>& Scale, float Turn)
	{
		FRefinedSpritePlacement Placement;
		Placement.Position = Position;
		Placement.Rotation[2] = Turn;
		Placement.Scale = Scale;
		return RefinedSpriteMatrix(Placement, 0);
	}

	std::array<uint8, 4> WidgetColourWithin(const std::array<uint8, 4>& Colour, const std::array<uint8, 4>& Carrier)
	{
		std::array<uint8, 4> Out{};
		for (std::size_t Byte = 0; Byte < Out.size(); ++Byte)
		{
			Out[Byte] = static_cast<uint8>(static_cast<uint32>(Colour[Byte]) * Carrier[Byte] / 0xFF);
		}
		return Out;
	}

	FWidget::FWidget() = default;
	FWidget::~FWidget() = default;

	void FWidget::FadeIn(int32 Frames)
	{
		if (!bFadingIn && Colour.Now[3] != 0xFF)
		{
			bFadingIn = true;
			Colour.FadeAlphaTo(0xFF, Frames);
		}
	}

	void FWidget::FadeOut(int32 Frames)
	{
		if (!bFadingOut && Colour.Now[3] != 0)
		{
			bFadingOut = true;
			Colour.FadeAlphaTo(0, Frames);
		}
	}

	void FWidget::Draw(FDisplayList& List, const FWidget* Carrier)
	{
		if (bHidden || bUnseen || Colour.Now[3] == 0)
		{
			return;
		}
		Placed.World = Outright ? *Outright : WidgetMatrix(Position, Scale, Turn);
		Placed.Colour = Colour.Now;
		Placed.View = View;
		Placed.Layer = Layer;
		if (Carrier != nullptr)
		{
			Placed.World = Simulation::Multiply(Placed.World, Carrier->Placed.World);
			Placed.Colour = WidgetColourWithin(Colour.Now, Carrier->Placed.Colour);
			Placed.View = View == CarriersView ? Carrier->Placed.View : View;
			Placed.Layer = std::max(Layer, Carrier->Placed.Layer);
		}
		if (bAtOrigin)
		{
			FPlaced AtOrigin = Placed;
			AtOrigin.World.Rows[3][0] = AtOrigin.World.Rows[3][1] = 0.0f;
			DrawOwn(List, AtOrigin);
		}
		else
		{
			DrawOwn(List, Placed);
		}
		for (const std::unique_ptr<FWidget>& Part : Parts)
		{
			Part->Draw(List, this);
		}
	}

	void FWidget::Step()
	{
		if (bHidden)
		{
			return;
		}
		StepOwn();
		Colour.Step();
		if (!Colour.Fading())
		{
			bFadingIn = bFadingOut = false;
		}
		for (const std::unique_ptr<FWidget>& Part : Parts)
		{
			Part->Step();
		}
	}
}
