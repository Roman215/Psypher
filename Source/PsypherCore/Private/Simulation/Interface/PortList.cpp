#include "Simulation/Interface/PortList.h"

#include "Text/PortLines.h"

#include <algorithm>
#include <array>
#include <string>

namespace Psypher
{
	namespace
	{
		using EItem = FPortItem::EKind;

		/** The keyboard's list: what moves her, what she acts with, and the rest. */
		constexpr std::array Keyed = {PadControl::LeftStickUp, PadControl::LeftStickDown, PadControl::LeftStickLeft,
			PadControl::LeftStickRight, PadControl::Of(EPadButton::Square), PadControl::Of(EPadButton::Cross),
			PadControl::Of(EPadButton::Circle), PadControl::Of(EPadButton::Triangle), PadControl::Of(EPadButton::R1),
			PadControl::Of(EPadButton::L1), PadControl::Of(EPadButton::L2), PadControl::Of(EPadButton::R2),
			PadControl::Of(EPadButton::TouchPad), PadControl::Of(EPadButton::Options), PadControl::Of(EPadButton::Up),
			PadControl::Of(EPadButton::Down), PadControl::Of(EPadButton::Left), PadControl::Of(EPadButton::Right),
			PadControl::RightStickUp, PadControl::RightStickDown, PadControl::RightStickLeft, PadControl::RightStickRight};

		/** The pad's: those she acts with, and the rest. */
		constexpr std::array OnPad = {EPadButton::Square, EPadButton::Cross, EPadButton::Circle, EPadButton::Triangle, EPadButton::R1,
			EPadButton::L1, EPadButton::L2, EPadButton::R2, EPadButton::TouchPad, EPadButton::Options, EPadButton::L3, EPadButton::R3,
			EPadButton::Up, EPadButton::Down, EPadButton::Left, EPadButton::Right};
		static_assert(OnPad.size() == FPadButtons::Count);

		/** Where a rate stands among those that are offered: what comes singly has none of one and a half. */
		constexpr int32 PlaceOf(EReward Of, ERewardRate Rate)
		{
			const int32 Place = static_cast<int32>(Rate);
			return IsWhole(Of) && 0 < Place ? Place - 1 : Place;
		}
		constexpr ERewardRate RateAt(EReward Of, int32 Place) { return static_cast<ERewardRate>(IsWhole(Of) && 0 < Place ? Place + 1 : Place); }

		using EPage = FPortList::EPage;
		constexpr std::array PagesBehind = {
			FPortList::FBehind{EPage::PadButtons, EPage::Controls, EItem::PadButtons, false},
			FPortList::FBehind{EPage::Keyboard, EPage::Controls, EItem::Keyboard, false},
			FPortList::FBehind{EPage::FixList, EPage::Enhancements, EItem::FixList, true},
			FPortList::FBehind{EPage::Characters, EPage::Balance, EItem::Characters, true}};
	}

	int32 FPortList::TitleOf(EPage Of)
	{
		switch (Of)
		{
		case EPage::Controls: return PortLine::Controls;
		case EPage::PadButtons: return PortLine::PadButtons;
		case EPage::Keyboard: return PortLine::Keyboard;
		case EPage::FixList: return PortLine::FixList;
		case EPage::Balance: return PortLine::Balance;
		case EPage::Characters: return PortLine::Characters;
		default: return PortLine::Enhancements;
		}
	}

	void FPortList::Gather()
	{
		Listed.clear();
		if (Shown == EPage::Controls)
		{
			Listed.push_back({.Kind = EItem::TakesBy});
			Listed.push_back({.Kind = EItem::ButtonStyle});
			Listed.push_back({.Kind = EItem::PadButtons});
			Listed.push_back({.Kind = EItem::Keyboard});
			if (bTouched)
			{
				Listed.push_back({.Kind = EItem::TouchWays});
				Listed.push_back({.Kind = EItem::TouchStrength});
			}
		}
		else if (Shown == EPage::PadButtons)
		{
			for (const EPadButton Button : OnPad)
			{
				Listed.push_back({.Kind = EItem::PadButton, .Control = PadControl::Of(Button)});
			}
		}
		else if (Shown == EPage::Keyboard)
		{
			for (const std::size_t Control : Keyed)
			{
				Listed.push_back({.Kind = EItem::Key, .Control = Control});
			}
		}
		else if (Shown == EPage::FixList)
		{
			for (std::size_t Fix = 0; Fix < Port.CustomFixes.size(); ++Fix)
			{
				Listed.push_back({.Kind = EItem::Fix, .Fix = static_cast<EPortFix>(Fix)});
			}
		}
		else if (Shown != EPage::Enhancements)
		{
			for (std::size_t Row = 0; Shown == EPage::Balance && Row < Port.Rewards.Rates.size(); ++Row)
			{
				Listed.push_back({.Kind = EItem::Reward, .Reward = static_cast<EReward>(Row)});
			}
			for (std::size_t Row = 0; Row < Port.Balance.size(); ++Row)
			{
				if (const EPortBalance Each = static_cast<EPortBalance>(Row); TellsAhead(Each) == (Shown == EPage::Characters))
				{
					Listed.push_back({.Kind = EItem::Balance, .Balance = Each});
				}
			}
			if (Shown == EPage::Balance)
			{
				Listed.push_back({.Kind = EItem::ItemStacks});
				Listed.push_back({.Kind = EItem::ClassicStacks});
			}
			if (Shown == EPage::Characters)
			{
				Listed.push_back({.Kind = EItem::BelialTime});
				Listed.push_back({.Kind = EItem::LessonBerserk});
			}
			else
			{
				Listed.push_back({.Kind = EItem::Characters});
			}
		}
		else
		{
			Listed.push_back({.Kind = EItem::WideView});
			Listed.push_back({.Kind = EItem::HudArea});
			Listed.push_back({.Kind = EItem::SmoothMotion});
			Listed.push_back({.Kind = EItem::SmoothCamera});
			Listed.push_back({.Kind = EItem::SharpArt});
			Listed.push_back({.Kind = EItem::Style});
			if (Port.Style == EStylePreset::Custom)
			{
				Listed.push_back({.Kind = EItem::InterfaceStyle});
				Listed.push_back({.Kind = EItem::MusicStyle});
			}
			if (bHasDress)
			{
				Listed.push_back({.Kind = EItem::Outfit});
			}
			if (bTrophyStyles)
			{
				Listed.push_back({.Kind = EItem::TrophyStyle});
			}
			Listed.push_back({.Kind = EItem::Vibration});
			Listed.push_back({.Kind = EItem::Fixes});
			if (Port.Fixes == EFixesPreset::Custom)
			{
				Listed.push_back({.Kind = EItem::FixList});
			}
		}
		Listed.push_back({});
	}

	void FPortList::Read(const FPortOptions& Options, const FReleaseWays& InOwnWays, bool bInTrophyStyles, bool bInTouched, bool bInHasDress)
	{
		Port = Options;
		OwnWays = InOwnWays;
		bTrophyStyles = bInTrophyStyles;
		bTouched = bInTouched;
		bHasDress = bInHasDress;
		Gather();
	}

	int32 FPortList::Turn(EPage To)
	{
		const FBehind* const Left = Behind();
		Shown = To;
		Gather();
		const auto From = Left != nullptr ? std::ranges::find(Listed, Left->Item, &FPortItem::Kind) : Listed.begin();
		return From != Listed.end() ? static_cast<int32>(From - Listed.begin()) : 0;
	}

	const FPortList::FBehind* FPortList::OpenedBy(int32 Place) const
	{
		const auto Found = std::ranges::find(PagesBehind, ItemAt(Place).Kind, &FBehind::Item);
		return Found != PagesBehind.end() ? &*Found : nullptr;
	}

	const FPortList::FBehind* FPortList::Behind() const
	{
		const auto Found = std::ranges::find(PagesBehind, Shown, &FBehind::Page);
		return Found != PagesBehind.end() ? &*Found : nullptr;
	}

	const FPortList::FWaits* FPortList::WaitsAs(const FPortItem& Item)
	{
		static constexpr FWaits ForKey{PortLine::StrikeKey, PortLine::StrikeKeyHelp}, ForButton{PortLine::StrikeButton, PortLine::StrikeButtonHelp};
		return Item.Kind == EItem::Key ? &ForKey : Item.Kind == EItem::PadButton ? &ForButton : nullptr;
	}

	bool FPortList::Give(int32 Place, FKeyNumber Key, std::optional<EPadButton> Button)
	{
		const FPortItem& Item = ItemAt(Place);
		if (Item.Kind == EItem::Key && Key != NoKey)
		{
			Port.Keys.Give(Item.Control, Key);
			return true;
		}
		if (Item.Kind == EItem::PadButton && Button)
		{
			Port.PadButtons.Give(static_cast<EPadButton>(Item.Control), *Button);
			return true;
		}
		return false;
	}

	int32 FPortList::LineOf(int32 Place) const
	{
		const FPortItem& Item = ItemAt(Place);
		switch (Item.Kind)
		{
		case EItem::TakesBy: return PortLine::TakesBy;
		case EItem::ButtonStyle: return PortLine::ButtonStyle;
		case EItem::Keyboard: return PortLine::Keyboard;
		case EItem::PadButtons: return PortLine::PadButtons;
		case EItem::TouchWays: return PortLine::TouchWays;
		case EItem::TouchStrength: return PortLine::TouchStrength;
		case EItem::PadButton:
		case EItem::Key: return PortLine::FirstControl + static_cast<int32>(Item.Control);
		case EItem::WideView: return PortLine::WideView;
		case EItem::HudArea: return PortLine::HudArea;
		case EItem::SmoothMotion: return PortLine::SmoothMotion;
		case EItem::SmoothCamera: return PortLine::SmoothCamera;
		case EItem::SharpArt: return PortLine::SharpArt;
		case EItem::Style: return PortLine::Style;
		case EItem::InterfaceStyle: return PortLine::InterfaceStyle;
		case EItem::MusicStyle: return PortLine::MusicStyle;
		case EItem::Outfit: return PortLine::Outfit;
		case EItem::TrophyStyle: return PortLine::TrophyStyle;
		case EItem::Vibration: return PortLine::Vibration;
		case EItem::BelialTime: return PortLine::BelialTime;
		case EItem::LessonBerserk: return PortLine::LessonBerserk;
		case EItem::ItemStacks: return PortLine::ItemStacks;
		case EItem::ClassicStacks: return PortLine::ClassicStacks;
		case EItem::Fixes: return PortLine::Fixes;
		case EItem::FixList: return PortLine::FixList;
		case EItem::Fix: return PortLine::NameOf(Item.Fix);
		case EItem::Reward: return PortLine::NameOf(Item.Reward);
		case EItem::Balance: return PortLine::NameOf(Item.Balance);
		case EItem::Characters: return PortLine::Characters;
		default: return PortLine::Defaults;
		}
	}

	int32 FPortList::HelpOf(int32 Place) const
	{
		const FPortItem& Item = ItemAt(Place);
		switch (Item.Kind)
		{
		case EItem::TakesBy: return PortLine::TakesByHelp;
		case EItem::ButtonStyle: return PortLine::ButtonStyleHelp;
		case EItem::Keyboard: return PortLine::KeyboardHelp;
		case EItem::Key: return PortLine::KeysHelp;
		case EItem::PadButtons: return PortLine::PadButtonsHelp;
		case EItem::PadButton: return PortLine::PadButtonHelp;
		case EItem::TouchWays: return PortLine::TouchWaysHelp;
		case EItem::TouchStrength: return PortLine::TouchStrengthHelp;
		case EItem::WideView: return PortLine::WideViewHelp;
		case EItem::HudArea: return PortLine::HudAreaHelp;
		case EItem::SmoothMotion: return PortLine::SmoothMotionHelp;
		case EItem::SmoothCamera: return PortLine::SmoothCameraHelp;
		case EItem::SharpArt: return PortLine::SharpArtHelp;
		case EItem::Style: return PortLine::StyleHelp;
		case EItem::InterfaceStyle: return PortLine::InterfaceStyleHelp;
		case EItem::MusicStyle: return PortLine::MusicStyleHelp;
		case EItem::Outfit: return PortLine::OutfitHelp;
		case EItem::TrophyStyle: return PortLine::TrophyStyleHelp;
		case EItem::Vibration: return PortLine::VibrationHelp;
		case EItem::BelialTime: return PortLine::BelialTimeHelp;
		case EItem::LessonBerserk: return PortLine::LessonBerserkHelp;
		case EItem::ItemStacks: return PortLine::ItemStacksHelp;
		case EItem::ClassicStacks: return PortLine::ClassicStacksHelp;
		case EItem::Fixes: return PortLine::AllFixesHelp + static_cast<int32>(Port.Fixes);
		case EItem::Fix: return PortLine::HelpOf(Item.Fix);
		case EItem::Reward: return PortLine::HelpOf(Item.Reward);
		case EItem::Balance: return PortLine::HelpOf(Item.Balance);
		case EItem::FixList:
		case EItem::Characters: return PortLine::CharactersHelp;
		default: return PortLine::DefaultsHelp;
		}
	}

	FListValue FPortList::Value(int32 Place) const
	{
		const FPortItem& Item = ItemAt(Place);
		const auto Words = [](int32 Now, int32 Choices, int32 First)
		{
			return FListValue{.Shown = FListValue::EShown::Words, .Value = Now, .Count = Choices, .Line = First + Now};
		};
		switch (Item.Kind)
		{
		case EItem::TakesBy: return Words(Port.TakesByCross(OwnWays) ? 1 : 0, 2, PortLine::CircleTakes);
		case EItem::ButtonStyle:
			return Words(Port.ButtonStyle ? static_cast<int32>(*Port.ButtonStyle) + 1 : 0, static_cast<int32>(EButtonStyle::Count) + 1,
				PortLine::AnyStyle);
		case EItem::Key:
			return {.Shown = FListValue::EShown::Told, .Line = KeyLine::Of(Item.Control, Port.Keys.Keys[Item.Control][1] != NoKey)};
		case EItem::PadButton: return {.Shown = FListValue::EShown::Told, .Line = ButtonLine::Of(static_cast<EPadButton>(Item.Control))};
		case EItem::TouchWays: return Words(static_cast<int32>(Port.TouchWays), static_cast<int32>(ETouchWays::Count), PortLine::FirstTouchWays);
		case EItem::TouchStrength:
			return {.Shown = FListValue::EShown::Words, .Value = Port.TouchStrength / FPortOptions::TouchStep - 1, .Count = FPortOptions::StrongestTouch / FPortOptions::TouchStep,
				.Line = GivenLine::Of(std::to_string(Port.TouchStrength) + "%")};
		case EItem::WideView: return Words(Port.bWideView ? 1 : 0, 2, PortLine::Off);
		case EItem::HudArea: return Words(static_cast<int32>(Port.HudArea), static_cast<int32>(EHudArea::Count), PortLine::UsualHud);
		case EItem::SmoothMotion: return Words(Port.bSmoothMotion ? 1 : 0, 2, PortLine::Off);
		case EItem::SmoothCamera: return Words(Port.bSmoothCamera ? 1 : 0, 2, PortLine::Off);
		case EItem::SharpArt: return Words(Port.bSharpArt ? 1 : 0, 2, PortLine::Off);
		case EItem::Style: return Words(static_cast<int32>(Port.Style), static_cast<int32>(EStylePreset::Count), PortLine::FirstStylePreset);
		case EItem::InterfaceStyle:
			return Words(static_cast<int32>(Port.CustomInterface), static_cast<int32>(EStyle::Count), PortLine::FirstStylePreset);
		case EItem::MusicStyle: return Words(static_cast<int32>(Port.CustomMusic), static_cast<int32>(EStyle::Count), PortLine::FirstStylePreset);
		case EItem::Outfit: return Words(Port.bGwendolynsDress ? 1 : 0, 2, PortLine::InArmour);
		case EItem::TrophyStyle:
			return Words(static_cast<int32>(Port.TrophyStyle), static_cast<int32>(ETrophyStyle::Count), PortLine::FirstTrophyStyle);
		case EItem::Vibration: return Words(Port.bVibration ? 1 : 0, 2, PortLine::Off);
		case EItem::BelialTime: return Words(static_cast<int32>(Port.BelialTime.value_or(OwnWays.BelialTime)), 2, PortLine::NinetySeconds);
		case EItem::LessonBerserk: return Words(static_cast<int32>(Port.LessonBerserk.value_or(OwnWays.LessonBerserk)), 2, PortLine::SlowedDrain);
		case EItem::ItemStacks:
			return Words(static_cast<int32>(Port.ItemStacks), static_cast<int32>(EItemStacks::Count), PortLine::FirstItemStacks);
		case EItem::ClassicStacks:
			return Words(static_cast<int32>(Port.ClassicStacks), static_cast<int32>(EItemStacks::Count), PortLine::FirstItemStacks);
		case EItem::Fixes:
			return Words(static_cast<int32>(Port.Fixes), static_cast<int32>(EFixesPreset::Count), PortLine::PortEnhancements);
		case EItem::Fix: return Words(Port.CustomFixes.test(static_cast<std::size_t>(Item.Fix)) ? 1 : 0, 2, PortLine::Original);
		case EItem::Reward:
		{
			const ERewardRate Rate = Port.Rewards.Of(Item.Reward);
			return {.Shown = FListValue::EShown::Words, .Value = PlaceOf(Item.Reward, Rate), .Count = PlaceOf(Item.Reward, ERewardRate::Count),
				.Line = PortLine::FirstRewardRate + static_cast<int32>(Rate)};
		}
		case EItem::Balance: return Words(Port.Mends(Item.Balance) ? 1 : 0, 2, PortLine::Original);
		default: return {};
		}
	}

	void FPortList::Change(int32 Place, int32 Side)
	{
		const FListValue Now = Value(Place);
		if (!Now.HasOn(Side))
		{
			return;
		}
		const int32 Next = Now.Value + Side;
		const FPortItem Item = ItemAt(Place);
		switch (Item.Kind)
		{
		case EItem::TakesBy:
			Port.CrossTakes = Next != 0;
			Port.Keys.LetEnterTake(*Port.CrossTakes);
			break;
		case EItem::ButtonStyle:
			Port.ButtonStyle.reset();
			if (0 < Next)
			{
				Port.ButtonStyle = static_cast<EButtonStyle>(Next - 1);
			}
			break;
		case EItem::TouchWays: Port.TouchWays = static_cast<ETouchWays>(Next); break;
		case EItem::TouchStrength: Port.TouchStrength = static_cast<uint8>((Next + 1) * FPortOptions::TouchStep); break;
		case EItem::WideView: Port.bWideView = Next != 0; break;
		case EItem::HudArea: Port.HudArea = static_cast<EHudArea>(Next); break;
		case EItem::SmoothMotion: Port.bSmoothMotion = Next != 0; break;
		case EItem::SmoothCamera: Port.bSmoothCamera = Next != 0; break;
		case EItem::SharpArt: Port.bSharpArt = Next != 0; break;
		case EItem::Style:
			Port.Style = static_cast<EStylePreset>(Next);
			Gather();
			break;
		case EItem::InterfaceStyle: Port.CustomInterface = static_cast<EStyle>(Next); break;
		case EItem::MusicStyle: Port.CustomMusic = static_cast<EStyle>(Next); break;
		case EItem::Outfit: Port.bGwendolynsDress = Next != 0; break;
		case EItem::TrophyStyle: Port.TrophyStyle = static_cast<ETrophyStyle>(Next); break;
		case EItem::Vibration: Port.bVibration = Next != 0; break;
		case EItem::BelialTime: Port.BelialTime = static_cast<EBelialScoreTime>(Next); break;
		case EItem::LessonBerserk: Port.LessonBerserk = static_cast<ELessonBerserk>(Next); break;
		case EItem::ItemStacks: Port.ItemStacks = static_cast<EItemStacks>(Next); break;
		case EItem::ClassicStacks: Port.ClassicStacks = static_cast<EItemStacks>(Next); break;
		case EItem::Fixes:
			Port.Fixes = static_cast<EFixesPreset>(Next);
			Gather();
			break;
		case EItem::Fix: Port.CustomFixes.set(static_cast<std::size_t>(Item.Fix), Next != 0); break;
		case EItem::Reward: Port.Rewards.Set(Item.Reward, RateAt(Item.Reward, Next)); break;
		case EItem::Balance: Port.Balance.set(static_cast<std::size_t>(Item.Balance), Next != 0); break;
		default: break;
		}
	}

	void FPortList::SetBack()
	{
		const FPortOptions AsNew;
		if (Shown == EPage::Controls || Shown == EPage::Keyboard || Shown == EPage::PadButtons)
		{
			// The first page sets back those behind it too.
			if (Shown != EPage::PadButtons) { Port.Keys = AsNew.Keys; }
			if (Shown != EPage::Keyboard) { Port.PadButtons = AsNew.PadButtons; }
			if (Shown == EPage::Controls)
			{
				Port.CrossTakes = AsNew.CrossTakes;
				Port.ButtonStyle = AsNew.ButtonStyle;
				Port.TouchWays = AsNew.TouchWays;
				Port.TouchStrength = AsNew.TouchStrength;
			}
			Port.Keys.LetEnterTake(Port.TakesByCross(OwnWays));
			return;
		}
		if (Shown == EPage::FixList)
		{
			Port.CustomFixes = AsNew.CustomFixes;
			return;
		}
		if (Shown != EPage::Enhancements)
		{
			// Balance sets back the page behind it too.
			for (std::size_t Row = 0; Row < Port.Balance.size(); ++Row)
			{
				if (Shown == EPage::Balance || TellsAhead(static_cast<EPortBalance>(Row)))
				{
					Port.Balance.set(Row, AsNew.Balance.test(Row));
				}
			}
			Port.BelialTime = AsNew.BelialTime;
			Port.LessonBerserk = AsNew.LessonBerserk;
			if (Shown == EPage::Balance)
			{
				Port.Rewards = AsNew.Rewards;
				Port.ItemStacks = AsNew.ItemStacks;
				Port.ClassicStacks = AsNew.ClassicStacks;
			}
			return;
		}
		Port.bWideView = AsNew.bWideView;
		Port.HudArea = AsNew.HudArea;
		Port.bSmoothMotion = AsNew.bSmoothMotion;
		Port.bSmoothCamera = AsNew.bSmoothCamera;
		Port.bSharpArt = AsNew.bSharpArt;
		Port.Style = AsNew.Style;
		Port.CustomInterface = AsNew.CustomInterface;
		Port.CustomMusic = AsNew.CustomMusic;
		// What is not in the list is left as it is.
		if (bHasDress) { Port.bGwendolynsDress = AsNew.bGwendolynsDress; }
		Port.TrophyStyle = AsNew.TrophyStyle;
		Port.bVibration = AsNew.bVibration;
		Port.Fixes = AsNew.Fixes;
		Port.CustomFixes = AsNew.CustomFixes;
		Gather();
	}
}
