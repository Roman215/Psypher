#include "Presentation/Classic/ClassicBagBoardView.h"

#include "Presentation/Classic/ClassicRingView.h"
#include "Presentation/Classic/ClassicWindows.h"
#include "Presentation/SpriteSubmission.h"
#include "Simulation/Classic/ClassicPlayer.h"

namespace Psypher::Presentation
{
	using namespace Simulation;

	namespace
	{
		constexpr uint32 BoardView = 0x2F;
		/** What is told of a bag itself. */
		constexpr int32 TellsOfBags = 0x814;
		constexpr float ThingSize = 0.8f, OpenLower = 20.0f;
		constexpr FSpriteColour White{255, 255, 255, 255}, Dim{128, 128, 128, 255};
	}

	FClassicBagBoardView::FClassicBagBoardView(const FClassicPen& InPen, const FClassicArt& InThings)
		: Pen(InPen), Things(InThings), Points(InPen.Sprite("BAG_CURSOR_A", BoardView)), Picks(InPen.Sprite("BAG_CURSOR_C", BoardView))
		, IsOpen(InPen.Sprite("BAG_ACTIVE", BoardView))
	{
	}

	void FClassicBagBoardView::Step(const FClassicPlayer& Her, FClassicWindows& Windows) const
	{
		const FClassicBagBoard& Board = Her.Board();
		if (!Board.IsOpen()) { return; }
		const FClassicBagBoard::FAt& At = Board.Chosen();
		if (At.Place == FClassicBagBoard::FAt::Itself) { return Windows.Hint(TellsOfBags); }
		const std::optional<FClassicCarried>& What = Her.Bags.All()[At.Bag].At(static_cast<std::size_t>(At.Place));
		if (!What) { return; }
		const FClassicItemRecord& Is = *FindClassicItem(What->Item);
		Windows.Name(Is.Name, FClassicBagBoard::PlaceOf(At, Her.Bags.Count()));
		Windows.Hint(Is.Tells);
	}

	void FClassicBagBoardView::DrawAt(FDisplayList& List, FSprite& Sprite, const std::array<float, 2>& At) const
	{
		Sprite.Matrix.Rows[3] = {At[0], At[1], 0.0f, 1.0f};
		Pen.Draw(List, Sprite);
	}

	void FClassicBagBoardView::Draw(FDisplayList& List, const FClassicPlayer& Her)
	{
		using FAt = FClassicBagBoard::FAt;
		const FClassicBagBoard& Board = Her.Board();
		if (!Board.IsSeen()) { return; }
		const std::size_t Count = Her.Bags.Count();
		const FAt& Chosen = Board.Chosen();
		const auto Picture = [&List](const FClassicPicture& Of) { QueueSpriteDraws(List, Of.Sprite, Of.Look, Of.Picture); };
		// The one she points at lies over the others.
		for (std::size_t Each = 1; Each <= Count; ++Each)
		{
			const std::size_t Bag = (Chosen.Bag + Each) % Count;
			const bool bChosen = Bag == Chosen.Bag;
			Picture(Board.Row(Bag).Strip);
			if (Board.IsOpen() && bChosen) { DrawAt(List, Points, FClassicBagBoard::PlaceOf(Chosen, Count)); }
			Picture(Board.Row(Bag).Bag);
			if (!Board.IsOpen()) { continue; }
			const auto [X, Y] = FClassicBagBoard::PlaceOf({Bag}, Count);
			if (Bag == Her.Bags.Opened()) { DrawAt(List, IsOpen, {X, Y + OpenLower}); }

			const FClassicBag& Of = Her.Bags.All()[Bag];
			const std::size_t From = Chosen.Place == FAt::Itself ? 0 : static_cast<std::size_t>(Chosen.Place);
			for (std::size_t Next = 1; Next <= Of.Places(); ++Next)
			{
				const std::size_t Place = (From + Next) % Of.Places();
				const std::optional<FClassicCarried>& What = Of.At(Place);
				if (!What) { continue; }
				const FAt Here{Bag, static_cast<int32>(Place)};
				const std::array<float, 2> Lies = FClassicBagBoard::PlaceOf(Here, Count);
				const float Size = Here == Chosen ? 1.0f : ThingSize;
				FPlace& Drawn = Shown[Bag][Place];
				Drawn.Thing.Sprite.Colours[0] = Drawn.Tens.Sprite.Colours[0] = bChosen ? White : Dim;
				DrawClassicThing(List, Drawn.Thing, Things, What->Drawing(), Lies, Size, BoardView);
				DrawClassicThing(List, Drawn.Tens, Things, What->Tens(), Lies, Size, BoardView);
				DrawClassicStack(List, Pen, Of.HowMany(Place), Lies, Size, BoardView);
			}
		}
		if (Board.IsOpen() && Board.Picked()) { DrawAt(List, Picks, FClassicBagBoard::PlaceOf(*Board.Picked(), Count)); }
	}
}
