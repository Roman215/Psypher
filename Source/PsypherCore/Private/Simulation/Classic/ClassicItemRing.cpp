#include "Simulation/Classic/ClassicItemRing.h"

#include "Simulation/Classic/ClassicBagBoard.h"
#include "Simulation/Classic/ClassicFlags.h"
#include "Simulation/Classic/ClassicItems.h"
#include "Simulation/Classic/ClassicLessons.h"
#include "Simulation/Classic/ClassicPad.h"
#include "Simulation/Classic/ClassicShop.h"
#include "Simulation/Classic/ClassicWorld.h"

#include <algorithm>
#include <cstdlib>
#include <utility>

namespace Psypher::Simulation
{
	namespace
	{
		constexpr int32 SoundOfOpening = 0x15E, SoundOfClosing = 0x14F, SoundOfTurning = 0x150, SoundOfTaking = 0x14E;
		/** The options: what is taken out leaves its place free; the third button puts down; the second puts in order. */
		constexpr int32 PlacesKept = 0x1A4, ThirdPutsDown = 0x1A5, SecondSorts = 0x1A6;
		constexpr int32 SaysNoMoreBags = 7, SaysFor = 121;
		/** At a seller's: what cannot be, what is paid or sold; whether she sells it; up and down go on after so many steps,
		 * then every so many. */
		constexpr int32 SoundOfCannot = 0x151, SoundOfPaying = 0x15A, SellsIt = 0x72B;
		constexpr int32 FirstUpDown = 20, NextUpDown = 2;
		/** What a thing is sold for is a fifth of what it is worth, as much of it as is left. */
		constexpr int32 SoldFor = 5;
	}

	void FClassicItemRing::Plays(const FHers& Of, int32 Sound)
	{
		if (Of.Sounds != nullptr) { Of.Sounds->Play(Sound); }
	}

	FClassicBag& FClassicItemRing::Turning(const FHers& Of) const { return Asked == EMode::Pays ? Of.Purse.Places() : Of.Bags.Now(); }

	void FClassicItemRing::Ends(EAnswer With, EState To)
	{
		Told = With;
		State = To;
		bShutHeard = false;
	}

	void FClassicItemRing::Step(const FHers& Of)
	{
		if (Mixer && Mixer->IsGone()) { Mixer.reset(); }
		Earlier.remove_if([](const FClassicMixing& Each) { return Each.IsGone(); });
		Runs(Of);
		// Where she mixes goes on after it, closing even once she has turned from it; those she left first.
		for (FClassicMixing& Each : Earlier) { Each.Step(Of.Flags, Of.MixingFollows, Of.Layer); }
		if (Mixer) { Mixer->Step(Of.Flags, Of.MixingFollows, Of.Layer); }
	}

	void FClassicItemRing::Runs(const FHers& Of)
	{
		if (State == EState::Shut)
		{
			if (!std::exchange(bAsked, false)) { return; }
			State = EState::Comes;
			Clock = Turns = Way = SaysNoMore = 0;
			if (bChangesWait) { return; }
		}
		if (State == EState::Comes)
		{
			if (Clock == 0) { Plays(Of, SoundOfOpening); }
			if (Clock < ComesFor)
			{
				++Clock;
				return;
			}
			State = EState::Open;
			bHears = false;
			if (bChangesWait)
			{
				// It is counted on once more, until it listens.
				++Clock;
				return;
			}
		}
		if (State == EState::MakesWay)
		{
			if (!Of.Board.IsGone()) { return; }
			State = EState::Open;
			bHears = false;
			if (bChangesWait) { return; }
		}
		if (State == EState::Open && Asked != EMode::Uses)
		{
			if (Asked == EMode::Pays) { Pays(Of); }
			else { Sells(Of); }
			if (State != EState::Closes || bChangesWait) { return; }
		}
		else if (State == EState::Open)
		{
			FClassicBag& Bag = Of.Bags.Now();
			const EHeard Heard = Looks(Of);
			if (Heard == EHeard::PutsDown) { Ends(EAnswer::PutsDown, EState::Shut); }
			else if (Heard == EHeard::Leaves)
			{
				Ends(EAnswer::Leaves, EState::Closes);
				if (bChangesWait) { return; }
			}
			else if (Heard == EHeard::Board)
			{
				Of.Board.Open(Of.Bags);
				State = EState::MakesWay;
				return;
			}
			else if (Heard == EHeard::Takes)
			{
				const FClassicCarried& What = *Bag.InHand();
				if (What.How() == EClassicUse::Opened && Of.Bags.Count() == FClassicBags::Most) { SaysNoMore = SaysFor; }
				else if (What.How() != EClassicUse::Mixed) { Ends(EAnswer::Uses, EState::Shut); }
				else
				{
					State = EState::Mixes;
					Line = ELine::Opens;
					if (bChangesWait) { return; }
				}
			}
		}
		// Neither way out of the mixing goes on in the same step: back to what lies open, nor shut. And from then on no change of
		// its own does: the original's ring never lets go of its mark for that.
		if (State == EState::Mixes)
		{
			if (Line == ELine::Opens)
			{
				// The phial is held beside her hand, and she looks for what goes with it from the next step.
				if (Mixer) { Earlier.emplace_back(std::move(*Mixer)); }
				Mixer.emplace(Of.World, Of.MixesAt, Of.Side < 0.0f);
				Mixer->Hold(0, Of.Bags, Of.Flags.Word(PlacesKept) != 0);
				Line = ELine::Chooses;
				bHears = false;
				return;
			}
			if (Line == ELine::Chooses)
			{
				const FClassicBag& Bag = Of.Bags.Now();
				Chooses(Of, Looks(Of), Bag);
				return;
			}
			if (!Mixer)
			{
				Ends(EAnswer::Leaves, EState::Closes);
				bChangesWait = true;
			}
			return;
		}
		if (State == EState::Closes)
		{
			if (!std::exchange(bShutHeard, true)) { Plays(Of, SoundOfClosing); }
			if (--Clock < -1) { State = EState::Shut; }
		}
	}

	FClassicItemRing::EHeard FClassicItemRing::Looks(const FHers& Of)
	{
		EHeard Heard = EHeard::Nothing;
		// As it begins to listen it stands out whole, and does not turn.
		if (!bHears) { Clock = ComesFor; }
		if (std::exchange(bHears, true) && Way == 0 && SaysNoMore == 0) { Heard = Listen(Of); }
		if (0 < SaysNoMore)
		{
			--SaysNoMore;
			if (Of.Fight != nullptr) { Of.Fight->Said(SaysNoMoreBags); }
		}
		if (Way != 0)
		{
			if (std::abs(Turns) < TurnsFor) { Turns -= Way; }
			else
			{
				Turning(Of).Turn(Way);
				Turns = Way = 0;
				bHears = false;
			}
		}
		return Heard;
	}

	void FClassicItemRing::Chooses(const FHers& Of, EHeard Heard, const FClassicBag& Bag)
	{
		const bool bPlacesKept = Of.Flags.Word(PlacesKept) != 0;
		const FClassicCarried* What = Bag.InHand();
		if (Heard == EHeard::Nothing) { Mixer->Before(What); }
		else if (Heard == EHeard::Leaves)
		{
			Mixer->PutBack(Of.Bags, bPlacesKept);
			State = EState::Open;
			bHears = false;
			bChangesWait = true;
		}
		else if (Heard == EHeard::Takes)
		{
			// What does not mix with the phial is not taken.
			const std::optional<FClassicMixed> Made = MixClassic(Mixer->Holds()[0]->What, *What, Of.Flags, Of.World.Lessons);
			if (!Made) { return; }
			Mixer->Hold(1, Of.Bags, bPlacesKept);
			Mixer->Mix(*Made);
			Line = ELine::Mixes;
		}
	}

	FClassicItemRing::EHeard FClassicItemRing::Listen(const FHers& Of)
	{
		const FClassicPad& Pad = Of.Pad;
		const FClassicBag& Bag = Turning(Of);
		const int32 Right = Of.Side <= 0.0f ? -1 : 1;
		for (const auto& [Button, By] : {std::pair(EClassicButton::Left, -Right), std::pair(EClassicButton::Right, Right)})
		{
			if (!Pad.Pressed(Button)) { continue; }
			Plays(Of, SoundOfTurning);
			Way = By;
			return EHeard::Nothing;
		}
		// Her purse is the only bag she pays out of.
		if (Asked != EMode::Pays && Pad.Pressed(EClassicButton::PageBefore))
		{
			Of.Bags.TurnTo(-1);
			return EHeard::Nothing;
		}
		if (Asked != EMode::Pays && Pad.Pressed(EClassicButton::NextPage))
		{
			Of.Bags.TurnTo(1);
			return EHeard::Nothing;
		}

		const bool bTakes = Pad.Pressed(EClassicButton::Take);
		const bool bDown = bTakes && (Pad.Held(EClassicButton::Down) || Pad.Held(EClassicButton::Up));
		const FClassicCarried* const InHand = Bag.InHand();
		const FClassicLessons* const Lessons = Of.World.Lessons;
		if (bDown || (Of.Flags.Word(ThirdPutsDown) != 0 && Pad.Held(EClassicButton::Triangle)))
		{
			if (InHand == nullptr) { return EHeard::Nothing; }
			// While a lesson bars things, what it leaves free is kept: only the barred may be put down.
			if (Lessons != nullptr && Lessons->BarsThings() && !Lessons->IsBarred(*InHand))
			{
				Plays(Of, SoundOfCannot);
				return EHeard::Nothing;
			}
			return EHeard::PutsDown;
		}
		if (bTakes)
		{
			// At a seller's it is heard though nothing lies before her hand.
			if (InHand == nullptr) { return Asked == EMode::Uses ? EHeard::Nothing : EHeard::Takes; }
			// What a lesson bars is not taken, nor what is used in a way it bars.
			if (Lessons != nullptr && (Lessons->IsBarred(*InHand) || (Asked == EMode::Uses && Lessons->IsUseBarred(InHand->How()))))
			{
				return EHeard::Nothing;
			}
			Plays(Of, SoundOfTaking);
			return EHeard::Takes;
		}
		if (Pad.Pressed(EClassicButton::Cancel))
		{
			Plays(Of, SoundOfClosing);
			return EHeard::Leaves;
		}
		const bool bBoard = Pad.Pressed(EClassicButton::Mixing) || Pad.Pressed(EClassicButton::MixingToo);
		if (Asked != EMode::Uses)
		{
			if (bBoard) { return EHeard::Nothing; }
			if (Pad.Repeats(EClassicButton::Up, FirstUpDown, NextUpDown)) { return EHeard::Up; }
			return Pad.Repeats(EClassicButton::Down, FirstUpDown, NextUpDown) ? EHeard::Down : EHeard::Nothing;
		}
		if (bBoard && State == EState::Open) { return EHeard::Board; }
		if (Pad.Pressed(EClassicButton::Square) && Of.Flags.Word(SecondSorts) != 0)
		{
			Plays(Of, SoundOfTurning);
			Of.Bags.Now().Sort();
		}
		return EHeard::Nothing;
	}

	void FClassicItemRing::Pays(const FHers& Of)
	{
		FClassicShop* const Shop = Of.World.Shops != nullptr ? Of.World.Shops->Shop() : nullptr;
		const EHeard Heard = Looks(Of);
		const int32 Kind = Of.Purse.KindAt(Of.Purse.Places().Chosen());
		const auto Kinds = static_cast<std::size_t>(Kind);
		switch (Heard)
		{
		case EHeard::Takes:
			if (Of.Purse.Paid() < (Shop != nullptr ? Shop->Price : 0))
			{
				Plays(Of, SoundOfCannot);
				return;
			}
			Plays(Of, SoundOfPaying);
			if (Shop != nullptr)
			{
				Shop->bPaid = true;
				Shop->Paying = FClassicShop::EPaying::Paid;
			}
			return Ends(EAnswer::Leaves, EState::Closes);
		case EHeard::Leaves:
			// What she has paid out comes back first; with nothing paid she turns from it.
			if (Of.Purse.Paid() != 0) { return Of.Purse.GiveBack(); }
			if (Shop != nullptr) { Shop->Paying = FClassicShop::EPaying::Left; }
			return Ends(EAnswer::Leaves, EState::Closes);
		case EHeard::Up:
			if (0 <= Kind) { (void)Of.Purse.Pay(Kinds, 1); }
			return;
		case EHeard::Down:
			if (0 <= Kind && Of.Purse.PaidOf(Kinds) != 0) { Of.Purse.TakeBack(Kinds, 1); }
			return;
		default: return;
		}
	}

	void FClassicItemRing::Sells(const FHers& Of)
	{
		IClassicShops* const Shops = Of.World.Shops;
		FClassicShop* const Shop = Shops != nullptr ? Shops->Shop() : nullptr;
		FClassicBag& Bag = Of.Bags.Now();
		const FClassicCarried* const What = Bag.InHand();
		// What the seller gives for it is told the whole time.
		int32 Worth = 0;
		if (What != nullptr)
		{
			const FClassicItemRecord& Record = *FindClassicItem(What->Item);
			const int32 Whole = std::max<int32>(Record.Grade, 1), Left = std::min<int32>(What->Grade, Whole);
			Worth = Left != 0 ? Record.Worth / SoldFor * Left / Whole : 1;
		}
		if (Shop != nullptr) { Shop->Price = Worth; }
		if (!bAsksSale)
		{
			const EHeard Heard = Looks(Of);
			if (Heard == EHeard::Leaves)
			{
				Ends(EAnswer::Leaves, EState::Closes);
				if (Shop != nullptr) { Shop->Price = 0; }
			}
			else if (Heard == EHeard::Takes)
			{
				if (What == nullptr) { Plays(Of, SoundOfCannot); }
				else { bAsksSale = bSaleBegins = true; }
			}
			return;
		}
		if (std::exchange(bSaleBegins, false))
		{
			Plays(Of, SoundOfTaking);
			if (Shops != nullptr) { Shops->Ask(SellsIt); }
		}
		const IClassicShops::EAnswer Answer = Shops != nullptr ? Shops->Answer() : IClassicShops::EAnswer::No;
		if (Answer == IClassicShops::EAnswer::None) { return; }
		if (Answer == IClassicShops::EAnswer::Yes && What != nullptr)
		{
			Of.Purse.Receive(Worth);
			Plays(Of, SoundOfPaying);
			// With the last thing in it sold the next bag that holds any is opened.
			Of.Bags.TakeOut(*What, Of.Flags.Word(PlacesKept) != 0);
			if (Bag.Count() == 0) { Of.Bags.OpenNextHolding(); }
		}
		bAsksSale = false;
	}
}
