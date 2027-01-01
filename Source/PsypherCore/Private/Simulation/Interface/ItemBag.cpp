#include "Simulation/Interface/ItemView.h"

#include "Simulation/Interface/MenuSounds.h"
#include "Simulation/Interface/StageScreens.h"
#include "Simulation/Player/RefinedPlayer.h"
#include "Simulation/PlayerInventory.h"

#include <algorithm>

namespace Psypher
{
	namespace
	{
		/** Her bag's first loose place, the seeds' and the mandragoras'. */
		constexpr int32 FirstLoose = 34, FirstSeed = 10, FirstMandragora = 5;
		/** The loose items' rows on a page and their places; the rows after them. */
		constexpr int32 LooseRows = 4, RowPlaces = 8, PagePlaces = LooseRows * RowPlaces;
		constexpr int32 SeedRow = 4, MandragoraRow = 5, AllRows = 6, SeedPlaces = 7, MandragoraPlaces = 5;
		/** Its animations, Gwendolyn's: opening, shown, closing. */
		constexpr int32 Opens = 0x1F0, ShownLoop = 0x1F1, Closes = 0x1F2;
		/** An item box's. */
		constexpr int32 BoxOpens = 0x1DD, BoxShownLoop = 0x1DE, BoxCloses = 0x1DF;
		/** The frames it waits for her pose's mark before opening anyway, and those after its panel has opened. */
		constexpr uint32 MarkWait = 300, SettleFrames = 10;
		constexpr uint32 OpenEvent = 0;
		/** Its level-1 steps as it opens: waiting, marking what she has found, opening. */
		constexpr uint16 Waiting = 0, Marking = 1, OpeningPanel = 2;

		/** An index brought round into a count. */
		int32 Wrapped(int32 Index, int32 Count)
		{
			return ((Index % Count) + Count) % Count;
		}
	}

	int32 FItemBag::RowLength(int32 Row)
	{
		return Row == SeedRow ? SeedPlaces : Row == MandragoraRow ? MandragoraPlaces : RowPlaces;
	}

	bool FItemBag::PanelUp() const
	{
		return Running() || Step() == ScreenStep::Closing
			|| (Step() == ScreenStep::Opening && (Part == EPart::Box || Sequence.Steps()[1] == OpeningPanel));
	}

	int32 FItemBag::FrontPlace() const
	{
		if (Row == SeedRow)
		{
			return FirstSeed + Column();
		}
		if (Row == MandragoraRow)
		{
			return FirstMandragora + Column();
		}
		const int32 Place = FirstLoose + Page * PagePlaces + Row * RowPlaces + Column();
		return Place < Records ? Place : -1;
	}

	FPlayerInventory& FItemBag::Shown(FRefinedPlayer& Player) const
	{
		return Part == EPart::Box ? Player.ItemBoxes[BoxOf] : Player.Inventory;
	}

	void FItemBag::Reset(const FRefinedPlayer& Player)
	{
		const bool bBox = Part == EPart::Box;
		const int32 Most = bBox ? FPlayerInventory::BoxCapacity : FPlayerInventory::Capacity(Player.Progress);
		Records = static_cast<int32>((bBox ? Player.ItemBoxes[BoxOf] : Player.Inventory).Items().size());
		bPages = PagePlaces < Most - FirstLoose;
		Key = EKey::None;
	}

	void FItemBag::Select(int32 InRow, int32 InColumn)
	{
		Row = InRow;
		Columns[static_cast<std::size_t>(Row)] = std::clamp(InColumn, 0, RowLength(Row) - 1);
	}

	int32 FItemBag::PanelOf(int32 OfBag, int32 OfBox, const FRefinedPlayer& Player) const
	{
		return Part == EPart::Box ? OfBox : CharacterAnimation(OfBag, Player);
	}

	bool FItemBag::ShowPlace(const FRefinedPlayer& Player, int32 BagPlace)
	{
		Reset(Player);
		if (BagPlace == -1)
		{
			return false;
		}
		// The second page is turned to for a place past its first; the first is not turned back to, and the cursor then
		// goes by rows counted back round the six.
		const int32 Loose = BagPlace - FirstLoose;
		if (PagePlaces < Loose)
		{
			Page = 1;
		}
		const int32 OnPage = Loose - Page * PagePlaces;
		const int32 Counted = OnPage / RowPlaces;
		Row = Wrapped(Counted, AllRows);
		if (0 <= Counted)
		{
			Columns[static_cast<std::size_t>(Row)] = std::clamp(OnPage % RowPlaces, 0, RowLength(Row) - 1);
		}
		return false;
	}

	void FItemBag::WhileOpening(FScreenFrame& Frame)
	{
		// A box's opens at once.
		if (Part == EPart::Box)
		{
			OpenPanel(Frame);
			return;
		}
		switch (Sequence.Steps()[1])
		{
		case Waiting:
			// As the ring, it waits for her pose's mark, or opens anyway after a while.
			if (Frame.Player.PoseReached(OpenEvent) || MarkWait < Sequence.Ages()[1])
			{
				Sequence.NextStep(1);
			}
			break;
		case Marking:
			Sequence.NextStep(1);
			break;
		case OpeningPanel:
			OpenPanel(Frame);
			break;
		default:
			break;
		}
	}

	void FItemBag::OpenPanel(FScreenFrame& Frame)
	{
		if (Sequence.Steps()[2] != 0)
		{
			if (SettleFrames < Sequence.Ages()[2])
			{
				Sequence.SetStep(0, ScreenStep::Running);
				Sequence.StopRepeating = true;
			}
			return;
		}
		if (Sequence.OnEntry(2, true))
		{
			Panel.Change(PanelOf(Opens, BoxOpens, Frame.Player));
			Key = EKey::None;
			return;
		}
		if (Panel.Marked())
		{
			// What she has laid out for a merchant stays laid out.
			if (Frame.Player.Action() != PlayerAction::SellingItems)
			{
				Shown(Frame.Player).PutInOrder();
			}
			Reset(Frame.Player);
			Sequence.NextStep(2);
		}
	}

	void FItemBag::WhileRunning(FScreenFrame& Frame)
	{
		if (Sequence.Steps()[1] == 0)
		{
			Panel.Change(PanelOf(ShownLoop, BoxShownLoop, Frame.Player));
			Sequence.SetStep(1, 1);
			Sequence.StopRepeating = true;
			return;
		}
		if (Sequence.Steps()[1] != 1 || bCursorHidden)
		{
			return;
		}
		Key = EKey::None;
		// The menu's own is read while the menu has read no button.
		if (Part == EPart::MenuBag && !Frame.Screens.Menu.bInputsFree)
		{
			return;
		}
		int32& Along = Columns[static_cast<std::size_t>(Row)];
		if (Frame.Pressed(ELogicalInput::MenuConfirm))
		{
			Key = EKey::Taken;
		}
		else if (Frame.Pressed(ELogicalInput::MenuCancel))
		{
			Key = EKey::Left;
		}
		else if (Frame.Repeated(ELogicalInput::MenuUp) || Frame.Repeated(ELogicalInput::MenuDown))
		{
			MoveRow(Frame.Repeated(ELogicalInput::MenuUp) ? -1 : 1);
			Frame.PlaySound(MenuSound::Cursor);
		}
		else if (Frame.Repeated(ELogicalInput::MenuLeft) || Frame.Repeated(ELogicalInput::MenuRight))
		{
			const bool bBack = Frame.Repeated(ELogicalInput::MenuLeft);
			if (Along == (bBack ? 0 : RowLength(Row) - 1))
			{
				Key = bBack ? EKey::PastFirst : EKey::PastLast;
				return;
			}
			Along += bBack ? -1 : 1;
			Frame.PlaySound(MenuSound::Cursor);
		}
		else if (bPages)
		{
			const bool bBack = Frame.Repeated(ELogicalInput::MenuBack);
			if (bBack || Frame.Repeated(ELogicalInput::MenuNext))
			{
				Frame.PlaySound(MenuSound::RingChanges);
				Page = Wrapped(Page + (bBack ? -1 : 1), PageCount());
				Reset(Frame.Player);
			}
		}
	}

	void FItemBag::MoveRow(int32 Step)
	{
		const int32 Along = Column();
		Row = Wrapped(Row + Step, AllRows);
		Columns[static_cast<std::size_t>(Row)] = std::min(Along, RowLength(Row) - 1);
	}

	void FItemBag::WhileClosing(FScreenFrame& Frame)
	{
		if (Sequence.OnEntry(0, true))
		{
			Panel.Change(PanelOf(Closes, BoxCloses, Frame.Player));
			return;
		}
		if (Panel.Marked())
		{
			Sequence.SetStep(0, ScreenStep::Closed);
		}
	}
}
