#include "Input/KeyBindings.h"

#include <algorithm>
#include <bitset>
#include <utility>

namespace Psypher
{
	namespace
	{
		struct FUsualKeys
		{
			std::size_t Control;
			std::string_view First, Second;
		};

		constexpr FUsualKeys UsualKeys[] = {
			{PadControl::LeftStickUp, "W", ""}, {PadControl::LeftStickDown, "S", ""},
			{PadControl::LeftStickLeft, "A", ""}, {PadControl::LeftStickRight, "D", ""},
			{PadControl::Of(EPadButton::Up), "Up", ""}, {PadControl::Of(EPadButton::Down), "Down", ""},
			{PadControl::Of(EPadButton::Left), "Left", ""}, {PadControl::Of(EPadButton::Right), "Right", ""},
			{PadControl::Of(EPadButton::Square), "J", ""}, {PadControl::Of(EPadButton::Circle), "K", "BackSpace"},
			{PadControl::Of(EPadButton::Triangle), "I", ""}, {PadControl::Of(EPadButton::Cross), "SpaceBar", "Enter"},
			{PadControl::Of(EPadButton::Options), "Escape", ""}, {PadControl::Of(EPadButton::TouchPad), "Tab", ""},
			{PadControl::Of(EPadButton::L1), "Q", ""}, {PadControl::Of(EPadButton::R1), "LeftShift", "L"},
			{PadControl::Of(EPadButton::L2), "U", ""}, {PadControl::Of(EPadButton::R2), "O", ""},
			{PadControl::RightStickUp, "T", ""}, {PadControl::RightStickDown, "G", ""},
			{PadControl::RightStickLeft, "F", ""}, {PadControl::RightStickRight, "H", ""}};

		FKeyBindings::FKeys MakeUsual()
		{
			FKeyBindings::FKeys Keys{};
			for (const FUsualKeys& Each : UsualKeys)
			{
				Keys[Each.Control] = {KeyNamed(Each.First), KeyNamed(Each.Second)};
			}
			return Keys;
		}
	}

	FKeyBindings FKeyBindings::Usual()
	{
		static const FKeys Made = MakeUsual();
		return {.Keys = Made};
	}

	void FKeyBindings::Give(std::size_t Control, FKeyNumber Key)
	{
		auto& Own = Keys[Control];
		if (Key == NoKey || Own[0] == Key)
		{
			return;
		}
		if (Own[1] == Key)
		{
			std::swap(Own[0], Own[1]);
			return;
		}
		// With two keys the second goes, and with one that one stays beside the new.
		const FKeyNumber GivenUp = Own[1] != NoKey ? Own[1] : Own[0];
		for (auto& Other : Keys)
		{
			if (const auto Had = std::ranges::find(Other, Key); Had != Other.end())
			{
				*Had = NoKey;
				if (Other[0] == NoKey)
				{
					std::swap(Other[0], Other[1]);
				}
				if (Other[0] == NoKey)
				{
					Other[0] = GivenUp;
					if (GivenUp == Own[0])
					{
						Own[0] = NoKey;
					}
				}
				break;
			}
		}
		Own = {Key, Own[0]};
	}

	void FKeyBindings::LetEnterTake(bool bCrossTakes)
	{
		auto& Cross = Keys[PadControl::Of(EPadButton::Cross)];
		auto& Circle = Keys[PadControl::Of(EPadButton::Circle)];
		auto& Takes = bCrossTakes ? Cross : Circle;
		auto& Cancels = bCrossTakes ? Circle : Cross;
		const auto Enter = std::ranges::find(Cancels, KeyNamed("Enter")), Back = std::ranges::find(Takes, KeyNamed("BackSpace"));
		if (Enter != Cancels.end() && Back != Takes.end()) { std::swap(*Enter, *Back); }
	}

	void FKeyBindings::Hold(FKeyNumber Key, FPadState& Pad) const
	{
		if (Key == NoKey)
		{
			return;
		}
		for (std::size_t Control = 0; Control < Keys.size(); ++Control)
		{
			if (std::ranges::find(Keys[Control], Key) == Keys[Control].end())
			{
				continue;
			}
			if (Control < PadControl::LeftStickUp)
			{
				Pad.Hold(static_cast<EPadButton>(Control));
				return;
			}
			const std::size_t Way = Control - PadControl::LeftStickUp, Stick = Way / 4 * 2;
			float& Axis = Pad.Axes[Stick + (Way % 4 < 2 ? 1 : 0)];
			Axis = std::clamp(Axis + (Way % 2 == 0 ? -1.0f : 1.0f), -1.0f, 1.0f);
			return;
		}
	}

	bool FKeyBindings::Has(FKeyNumber Key) const
	{
		return Key != NoKey && std::ranges::any_of(Keys, [Key](const auto& Own) { return std::ranges::find(Own, Key) != Own.end(); });
	}

	bool FKeyBindings::Fits() const
	{
		std::bitset<256> Used;
		for (const auto& Own : Keys)
		{
			for (const FKeyNumber Key : Own)
			{
				if (KeyNumbersEnd() <= Key || (Key != NoKey && Used.test(Key)))
				{
					return false;
				}
				Used.set(Key);
			}
		}
		return std::ranges::all_of(UsualKeys, [this](const FUsualKeys& Usually) { return Keys[Usually.Control][0] != NoKey; });
	}
}
