#include "Simulation/Classic/ClassicBagBoard.h"

#include "Simulation/Classic/ClassicFlags.h"
#include "Simulation/Classic/ClassicLessons.h"
#include "Simulation/Classic/ClassicPad.h"
#include "Simulation/Classic/ClassicWorld.h"

#include <algorithm>
#include <span>
#include <string_view>
#include <utility>

namespace Psypher::Simulation
{
	namespace
	{
		constexpr FClassicArtFiles InterfaceArt{"INTERFACE.MBS", "INTERFACE.FTX"}, ThingsArt{"ONMEMORY.MBP", "ONMEMORY.FTP"};
		constexpr uint8 BoardView = 0x2F;
		constexpr int32 PlacesKept = 0x1A4, SoundOfSorting = 0x150;
		/** The strips by the bags' looks: each opens, lies open, and is rolled up again. */
		enum : std::size_t { StripOpens, StripLies, StripShuts, StripShows };
		constexpr std::array<std::array<std::string_view, StripShows>, FClassicBags::LargestLooks + 1> StripNames{{
			{"BAG_3_1", "BAG_3_2", "BAG_3_3"}, {"BAG_5_1", "BAG_5_2", "BAG_5_3"}, {"BAG_6_1", "BAG_6_2", "BAG_6_3"}, {"BAG_8_1", "BAG_8_2", "BAG_8_3"}}};
		/** The bags: each lies shut, stands open, is shut. */
		constexpr int32 FirstBag = 0x230, OfEachBag = 4, BagOpens = 1, BagShuts = 2;
		/** Every other row lies a little to the right; a bag stands lower than its strip, and smaller unless she points at it. */
		constexpr std::array<float, 2> Across{-240.0f, -230.0f};
		constexpr float Down = -10.0f, RowsApart = 48.0f, FirstPlace = 100.0f, PlacesApart = 50.0f, BagLower = 10.0f, BagSmaller = 0.8f;
		/** The steps before its strips are unrolled. */
		constexpr int32 ComesFor = 11;
		/** The first of the bags as things: one more for each of the looks. */
		constexpr uint16 FirstBagThing = 0x1E;

		/** Drawn there, and a step on in its animation. */
		void Show(FClassicPicture& Picture, int32 Animation, const std::array<float, 2>& At, float Size)
		{
			Picture.Change(Animation);
			Picture.Sprite.Matrix = FMatrix44::Identity();
			Picture.Sprite.Matrix.Rows[0][0] = Picture.Sprite.Matrix.Rows[1][1] = Size;
			Picture.Sprite.Matrix.Rows[3] = {At[0], At[1], 0.0f, 1.0f};
			Picture.Sprite.DisplayList = BoardView;
			Picture.Sprite.Update(true, nullptr);
		}
	}

	FClassicBagBoard::FPoint FClassicBagBoard::PlaceOf(const FAt& Which, std::size_t Count)
	{
		const float Row = static_cast<float>(Which.Bag), Rows = static_cast<float>(Count);
		const float X = Across[Which.Bag & 1] + (Which.Place == FAt::Itself ? 0.0f : FirstPlace + PlacesApart * static_cast<float>(Which.Place));
		return {X, Down - RowsApart * Row + (Rows - 1.0f) * RowsApart * 0.5f};
	}

	void FClassicBagBoard::Open(const FClassicBags& Hers)
	{
		State = EState::Comes;
		bEntered = false;
		Clock = 0;
		// What she had picked up as she closed it by its button she still holds.
		At = {Hers.Opened(), FAt::Itself};
	}

	void FClassicBagBoard::Step(const FHers& Of)
	{
		bSeen = false;
		// Whatever it changes to goes on in the same step, but is drawn once.
		bool bDraws = true;
		for (EState Was = State;; Was = State)
		{
			Run(Of, bDraws);
			if (State == Was) { break; }
			bEntered = bDraws = false;
		}
		++Clock;
	}

	void FClassicBagBoard::Run(const FHers& Of, bool bDraws)
	{
		if (State == EState::Gone) { return; }
		if (State == EState::Closes && Of.World.Mends.bBoardKeepsAll) { Held.reset(); }
		if (Of.World.Lessons != nullptr && Of.World.Lessons->IsPieceBarred(ClassicPiece::Board))
		{
			State = EState::Gone;
			return;
		}
		const std::span Unrolled = std::span(Strips).first(Of.Bags.Count()), Beside = std::span(Stands).first(Of.Bags.Count());
		const auto AllAre = [Unrolled](ERolls How) { return std::ranges::all_of(Unrolled, [How](ERolls Each) { return Each == How; }); };
		if (State == EState::Comes)
		{
			if (Clock < ComesFor) { return; }
			if (!std::exchange(bEntered, true))
			{
				if (Of.Flags.Word(PlacesKept) == 0) { Of.Bags.CloseGaps(); }
				Strips.fill(ERolls::Opens);
				Stands.fill(ERolls::Lies);
				Stands[At.Bag] = ERolls::Opens;
			}
			if (AllAre(ERolls::IsOpen)) { State = EState::Hears; }
		}
		else if (State == EState::Closes)
		{
			if (!std::exchange(bEntered, true))
			{
				Strips.fill(ERolls::Shuts);
				Stands[At.Bag] = ERolls::Shuts;
			}
			if (AllAre(ERolls::IsShut) && std::ranges::find(Beside, ERolls::Shuts) == Beside.end())
			{
				State = EState::Gone;
				return;
			}
		}
		if (State == EState::Hears) { Hear(Of); }
		Turn(Of.Bags.Count());
		if (bDraws) { Draw(Of); }
	}

	void FClassicBagBoard::Turn(std::size_t Count)
	{
		if (State != EState::Hears) { return; }
		for (std::size_t Bag = 0; Bag < Count; ++Bag)
		{
			ERolls& Now = Stands[Bag];
			const bool bStands = Now == ERolls::Opens || Now == ERolls::IsOpen;
			if (bStands != (Bag == At.Bag)) { Now = bStands ? ERolls::Shuts : ERolls::Opens; }
		}
	}

	void FClassicBagBoard::Draw(const FHers& Of)
	{
		bSeen = true;
		const std::size_t Count = Of.Bags.Count();
		for (std::size_t Bag = 0; Bag < Count; ++Bag)
		{
			FRow& Row = Rows[Bag];
			if (Row.Strip.Sprite.Set == nullptr)
			{
				Row.Strip.Use(Of.World.FindArt(InterfaceArt));
				Row.Bag.Use(Of.World.FindArt(ThingsArt));
			}
			ERolls& Strip = Strips[Bag];
			ERolls& Itself = Stands[Bag];
			const std::size_t Looks = Of.Bags.All()[Bag].Kind();
			const auto [X, Y] = PlaceOf({Bag}, Count);
			const std::size_t Rolled = Strip == ERolls::IsOpen ? StripLies : Strip == ERolls::Shuts || Strip == ERolls::IsShut ? StripShuts : StripOpens;
			Show(Row.Strip, Row.Strip.Sprite.FindAnimation(StripNames[Looks][Rolled]), {X, Y}, 1.0f);
			if ((Row.Strip.Sprite.Flags & SpriteFlags::Marked) != 0) { Strip = GoesTo(Strip); }
			const int32 Shows = Itself == ERolls::Lies ? 0 : Itself == ERolls::Shuts || Itself == ERolls::IsShut ? BagShuts : BagOpens;
			Show(Row.Bag, FirstBag + OfEachBag * static_cast<int32>(Looks) + Shows, {X, Y + BagLower}, At == FAt{Bag} ? 1.0f : BagSmaller);
			if (Row.Bag.Over()) { Itself = GoesTo(Itself); }
		}
	}

	int32 FClassicBagBoard::LastPlace(const FClassicBag& Bag, bool bPlacesKept)
	{
		const int32 Last = static_cast<int32>(Bag.Places()) - 1;
		return bPlacesKept ? Last : std::min(static_cast<int32>(Bag.Count()), Last);
	}

	void FClassicBagBoard::Hear(const FHers& Of)
	{
		const FClassicPad& Pad = Of.Pad;
		const bool bPlacesKept = Of.Flags.Word(PlacesKept) != 0;
		const std::size_t Count = Of.Bags.Count();
		const auto Last = [&] { return LastPlace(Of.Bags.Bag(At.Bag), bPlacesKept); };
		const auto Sorts = [&Of]
		{
			if (Of.World.Sounds != nullptr) { Of.World.Sounds->Play(SoundOfSorting); }
		};
		if (Pad.Pressed(EClassicButton::Mixing) || Pad.Pressed(EClassicButton::MixingToo)) { State = EState::Closes; }
		else if (Pad.Pressed(EClassicButton::Cancel))
		{
			if (Held) { Held.reset(); }
			else { State = EState::Closes; }
		}
		else if (Pad.Pressed(EClassicButton::Right)) { At.Place = At.Place != FAt::Itself && Last() <= At.Place ? FAt::Itself : At.Place + 1; }
		else if (Pad.Pressed(EClassicButton::Left)) { At.Place = At.Place == FAt::Itself ? Last() : At.Place - 1; }
		else if (Pad.Pressed(EClassicButton::Up) || Pad.Pressed(EClassicButton::Down))
		{
			// The first lies lowest.
			At.Bag = (At.Bag + (Pad.Pressed(EClassicButton::Up) ? 1 : Count - 1)) % Count;
			At.Place = std::min(At.Place, Last());
		}
		else if (Pad.Pressed(EClassicButton::Triangle))
		{
			Sorts();
			Of.Bags.SortAll();
			At.Place = std::min(At.Place, Last());
		}
		else if (Pad.Pressed(EClassicButton::Square))
		{
			Sorts();
			Of.Bags.Bag(At.Bag).Sort();
		}
		else if (Pad.Pressed(EClassicButton::Take))
		{
			if (!Held) { Held = At; }
			else { Lays(Of, *std::exchange(Held, std::nullopt), bPlacesKept); }
		}
	}

	void FClassicBagBoard::Lays(const FHers& Of, const FAt& What, bool bPlacesKept)
	{
		FClassicBag& Into = Of.Bags.Bag(At.Bag);
		FClassicBag& From = Of.Bags.Bag(What.Bag);
		const bool bRoom = Into.Count() < Into.Places();
		if (What.Place == FAt::Itself)
		{
			if (At.Place == FAt::Itself) { return Of.Bags.Swap(At.Bag, What.Bag); }
			if (At.Bag == What.Bag) { return; }
			if (!bRoom && Of.World.Mends.bBoardKeepsAll)
			{
				Held = What;
				return;
			}
			// Laid into another it is emptied out on the ground first, whether there is room for it or not.
			From.CloseGaps();
			while (const std::optional<FClassicCarried> Each = From.TakeOut(0, false)) { Of.Falls(*Each); }
			if (!bRoom) { return; }
			(void)Into.Put(*FClassicCarried::Of(static_cast<uint16>(FirstBagThing + From.Kind())));
			Of.Bags.Remove(What.Bag);
			if (What.Bag < At.Bag) { --At.Bag; }
		}
		else if (At.Place == FAt::Itself)
		{
			// Where each keeps its place that one may be taken already: the two change about then.
			if (!Of.Bags.Joins(At.Bag, What.Bag, static_cast<std::size_t>(What.Place)) && bRoom)
			{
				Of.Bags.SwapPlaces(At.Bag, Into.Count(), What.Bag, static_cast<std::size_t>(What.Place), bPlacesKept);
			}
			else if (!bPlacesKept) { From.CloseGaps(); }
		}
		else if (At == What)
		{
			const std::optional<FClassicCarried>& Thing = Into.At(static_cast<std::size_t>(At.Place));
			if (Thing && Thing->How() == EClassicUse::Opened) { Of.Opens(*Thing); }
		}
		else { Of.Bags.SwapPlaces(At.Bag, static_cast<std::size_t>(At.Place), What.Bag, static_cast<std::size_t>(What.Place), bPlacesKept); }
	}
}
