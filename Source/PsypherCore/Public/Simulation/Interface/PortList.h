#pragma once

#include "Simulation/Interface/PortRows.h"
#include "Simulation/PortOptions.h"

#include <cstddef>
#include <vector>

namespace Psypher
{
	/** What an item of the port's own lists sets. */
	struct FPortItem
	{
		enum class EKind : uint8 { TakesBy, ButtonStyle, PadButtons, PadButton, Keyboard, Key, TouchStrength, TouchWays, WideView, HudArea, SmoothMotion, SmoothCamera, SharpArt, Style, InterfaceStyle, MusicStyle, Outfit, TrophyStyle, Vibration, BelialTime, LessonBerserk, ItemStacks, ClassicStacks, Fixes,
			FixList, Fix, Reward, Balance, Characters, Defaults };
		EKind Kind = EKind::Defaults;
		EPortFix Fix{};
		EPortBalance Balance{};
		EReward Reward{};
		/** The pad's control a key is given to, or another of its buttons. */
		std::size_t Control = 0;
	};

	/**
	 * What the port offers beside the original, page by page: its enhancements with its fixes as one choice, gone through one by one
	 * on a page behind it where that is Custom; the Balance page, how much she is given and the fixes that change how play goes,
	 * with those that name characters and enemies on a page behind it; and how the game is played, the button that takes, whose buttons are shown, and
	 * behind it the pad's buttons and the keyboard's keys.
	 */
	class PSYPHERCORE_API FPortList final : public IPortRows
	{
	public:
		enum class EPage : uint8 { Controls, PadButtons, Keyboard, Enhancements, FixList, Balance, Characters };
		/** A page behind another, the item there that opens it, and whether that warns first. */
		struct FBehind
		{
			EPage Page, Front;
			FPortItem::EKind Item;
			bool bWarns;
		};

		explicit FPortList(EPage InPage) : Shown(InPage) {}

		/** Its items by the options as they stand. `bInTrophyStyles`: there are trophies, and the PS3's notice to tell of them;
		 * `bInTouched`: the game may be played on the screen itself; `bInHasDress`: Gwendolyn's dress is there to be chosen. */
		void Read(const FPortOptions& Options, const FReleaseWays& InOwnWays, bool bInTrophyStyles, bool bInTouched, bool bInHasDress);
		/** Another page in its place: the item to stand on, that which opens the page before where there is one. */
		int32 Turn(EPage To);
		EPage Page() const { return Shown; }
		/** The page an item opens, and the one that this is behind (none: null). */
		const FBehind* OpenedBy(int32 Place) const;
		const FBehind* Behind() const;
		const FPortItem& ItemAt(int32 Place) const { return Listed[static_cast<std::size_t>(Place)]; }
		/** An item waits for a key or for a button of the pad to be struck: what is said meanwhile (none: it is no such item). */
		struct FWaits
		{
			int32 Line, Help;
		};
		static const FWaits* WaitsAs(const FPortItem& Item);
		bool Waits(int32 Place) const { return WaitsAs(ItemAt(Place)) != nullptr; }
		/** It is given what was struck (false: none of that is for it). */
		bool Give(int32 Place, FKeyNumber Key, std::optional<EPadButton> Button);

		static int32 TitleOf(EPage Of);
		int32 Title() const override { return TitleOf(Shown); }
		int32 Count() const override { return static_cast<int32>(Listed.size()); }
		int32 LineOf(int32 Place) const override;
		int32 HelpOf(int32 Place) const override;
		FListValue Value(int32 Place) const override;
		void Change(int32 Place, int32 Side) override;
		void SetBack() override;
		void Hand(FPortOptions& Into) const override { Into = Port; }

	private:
		/** The items there are by the choices as they stand. */
		void Gather();

		EPage Shown;
		std::vector<FPortItem> Listed;
		FPortOptions Port;
		FReleaseWays OwnWays;
		bool bTrophyStyles = false, bTouched = false, bHasDress = false;
	};
}
