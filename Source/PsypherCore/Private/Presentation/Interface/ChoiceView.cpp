#include "Presentation/Interface/ChoiceView.h"

#include "Formats/RefinedParameters.h"
#include "Simulation/Interface/ChoiceDialog.h"

namespace Psypher::Presentation
{
	namespace
	{
		constexpr int32 View = 0x3D;
		/** The frames the list comes in over, and goes over; how far down the words stand on their plates. */
		constexpr int32 ComesIn = 20, GoesOut = 7;
		constexpr float WordsDown = 2.0f;
		constexpr int32 HelpWeight = 12;

		namespace Parameter
		{
			constexpr std::size_t LineHeight = 0x1701, WordsScale = 0x1702;
		}
	}

	FChoiceView::FChoiceView(const FInterfaceArtwork& InArtwork, const FChoiceDialog& Dialog, const FRefinedParameters& Parameters)
		: Artwork(InArtwork), Backdrop(Root.Carry<FSpriteWidget>(Artwork, -1)), Rows(Root.Carry<FWidget>())
	{
		Root.View = View;
		const float Height = Parameters.Float(Parameter::LineHeight);
		const std::vector<FChoiceDialog::FLine>& Lines = Dialog.Lines();
		Rows.Position[1] = -0.5f * Height * static_cast<float>(Lines.size() - 1);
		Rows.Colour.FadeAlphaTo(0, 0);
		for (std::size_t Index = 0; Index < Lines.size(); ++Index)
		{
			FWidget& Row = Rows.Carry<FWidget>();
			Row.Position[1] = Height * static_cast<float>(Index);
			// The plate first, so that it lies under its words.
			FEntry& Entry = Entries.emplace_back();
			Entry.Plate = &Row.Carry<FSpriteWidget>(Artwork, -1);
			Entry.Words = &Row.Carry<FTextWidget>(Artwork, EGameFont::A);
			Entry.Words->Across = Entry.Words->Down = ETextAlignment::Centre;
			Entry.Words->SetScale(Parameters.Float(Parameter::WordsScale));
			Entry.Words->Position = {0.0f, WordsDown};
			Entry.Words->SetText(Artwork.Line(static_cast<std::size_t>(Lines[Index].Words)));
		}
	}

	void FChoiceView::Follow(const FChoiceDialog& Dialog, const FRefinedParameters& Parameters, FFootHelp& Foot)
	{
		Backdrop.Change(Dialog.PanelAnimation());
		for (std::size_t Index = 0; Index < Entries.size(); ++Index)
		{
			Entries[Index].Plate->Change(Dialog.Plate(Index));
		}
		if (Dialog.Running())
		{
			if (!bUp)
			{
				bUp = true;
				Rows.Colour.FadeAlphaTo(0xFF, ComesIn);
			}
			Foot.Tell(Artwork.Line(static_cast<std::size_t>(Dialog.Lines()[Dialog.Choice()].Help)), HelpWeight, Parameters);
		}
		else if (bUp && !bGoes)
		{
			bGoes = true;
			Rows.Colour.FadeAlphaTo(0, GoesOut);
		}
	}
}
