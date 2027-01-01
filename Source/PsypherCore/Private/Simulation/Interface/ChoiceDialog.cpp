#include "Simulation/Interface/ChoiceDialog.h"

#include "Simulation/Interface/MenuSounds.h"

#include <algorithm>
#include <utility>

namespace Psypher
{
	namespace
	{
		/** The backdrop for no line at all, each line more taking the third after; and the plates as they come, rest, stand
		 * under the cursor and go. */
		constexpr int32 Backdrop = 0x36F, BackdropsALine = 3;
		constexpr int32 Comes = 0x39D, Rests = 0x39E, UnderCursor = 0x39F, Goes = 0x3A0;
	}

	FChoiceDialog::FChoiceDialog(std::vector<FLine> InLines, bool bInMayLeave, const FSpriteAnimationSet* Sprites)
		: Listed(std::move(InLines)), Plates(Listed.size()), bMayLeave(bInMayLeave)
	{
		SetAnimations(Sprites);
		for (FScreenSprite& Plate : Plates)
		{
			Plate.SetAnimations(Sprites);
		}
		Open();
	}

	void FChoiceDialog::WhileOpening(FScreenFrame&)
	{
		Panel.Change(Backdrop + BackdropsALine * static_cast<int32>(Listed.size()));
		for (FScreenSprite& Plate : Plates)
		{
			Plate.Change(Comes);
		}
		Sequence.SetStep(0, ScreenStep::Running);
	}

	void FChoiceDialog::WhileRunning(FScreenFrame& Frame)
	{
		// The list goes round from either end.
		const std::size_t Count = Listed.size();
		if (Frame.Repeated(ELogicalInput::MenuUp))
		{
			Frame.PlaySound(MenuSound::Cursor);
			Chosen = (Chosen + Count - 1) % Count;
		}
		else if (Frame.Repeated(ELogicalInput::MenuDown))
		{
			Frame.PlaySound(MenuSound::Cursor);
			Chosen = (Chosen + 1) % Count;
		}
		else if (Frame.Pressed(ELogicalInput::MenuConfirm))
		{
			Frame.PlaySound(MenuSound::Decided);
			Taken = Chosen;
			Close();
		}
		else if (bMayLeave && Frame.Pressed(ELogicalInput::MenuCancel))
		{
			Frame.PlaySound(MenuSound::Cancelled);
			Close();
		}
	}

	void FChoiceDialog::WhileClosing(FScreenFrame&)
	{
		if (Sequence.OnEntry(0, true))
		{
			for (FScreenSprite& Plate : Plates)
			{
				Plate.Change(Goes);
			}
		}
		if (std::ranges::all_of(Plates, &FScreenSprite::Marked))
		{
			Sequence.SetStep(0, ScreenStep::Closed);
		}
	}

	void FChoiceDialog::Carry(FScreenFrame&)
	{
		for (std::size_t Index = 0; Index < Plates.size(); ++Index)
		{
			FScreenSprite& Plate = Plates[Index];
			if (Plate.Playing() != Goes && (Plate.Playing() != Comes || Plate.Marked() || Plate.TurnedBack()))
			{
				Plate.Change(Index == Chosen ? UnderCursor : Rests);
			}
		}
	}

	void FChoiceDialog::FinishPictures()
	{
		FInterfaceScreen::FinishPictures();
		for (FScreenSprite& Plate : Plates)
		{
			Plate.Step();
		}
	}
}
