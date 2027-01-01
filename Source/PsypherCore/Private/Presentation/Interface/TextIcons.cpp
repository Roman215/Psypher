#include "Presentation/Interface/TextIcons.h"

#include <cmath>
#include <iterator>

namespace Psypher::Presentation
{
	namespace
	{
		/** How many numbers name a picture; from the first of these on they are the items'. */
		constexpr int32 IconCount = 232, FirstItemIcon = 200;

		/** The game's own pictures of the pad, by number. */
		constexpr std::array<int16, ButtonNumber::Count> PadPictures{6, 12, 3, 9, 24, 27, 121, 124, 69, 72, 75, 78, 81, 84, 87, 96, 99, 90,
			93, 102, 105, 108, 15, 18, 30, 33, 36, 39, 42, 45, 113, 21, -1, 115, 116, 118, 117, 292, 125, 126, 127, 128, 129, -1, -1};
		static_assert(PadIcon(EPadButton::Count) <= FirstItemIcon);

		/** The menus' two buttons, and the actions whose buttons the player chooses. */
		constexpr int32 TakeIcon = 100, CancelIcon = 101, MenuTriangleIcon = 102, MenuSquareIcon = 103, OptionsIcon = 105;
		struct FActionIcon
		{
			int32 Number;
			EPadAction Action;
		};
		constexpr FActionIcon ActionIcons[] = {{104, EPadAction::ItemRing}, {106, EPadAction::Attack}, {107, EPadAction::Jump},
			{108, EPadAction::Guard}, {109, EPadAction::Skill}, {110, EPadAction::SkillList}, {111, EPadAction::RoundMap},
			{112, EPadAction::Avoid}};

		/** An item's picture in a text: the mixed potions' signs stand at their font's place, the coins at their own. */
		struct FItemIcon
		{
			int16 Number, Animation;
			float X = 0.0f, Y = 0.0f;
		};
		constexpr FItemIcon ItemIcons[] = {{200, 482}, {201, 516}, {202, 479}, {203, 267, 31, 41}, {204, 269, 28, 41},
			{205, 271, 31, 43}, {206, 273, 33, 45}, {207, 275, 24, 41}, {208, 489}, {209, 492}, {210, 495}, {211, 501},
			{212, 507}, {213, 510}, {214, 522}, {215, 525}, {216, 528}, {217, 531}, {218, 537}, {219, 543}, {220, 546},
			{221, 552}, {222, 558}, {223, 564}, {224, 567}, {225, 570}, {226, 573}, {227, 579}, {228, 582}, {229, 585},
			{230, 588}, {231, 594}};
		constexpr float ItemIconScale = 0.47f, SignWidth = 75.0f;
		/** The sign drawn at the second grade. */
		constexpr int32 SecondGradeIcon = 218;

		/** Each font's place for the pad's pictures and for the signs, from the pen. */
		constexpr std::array<float, 2> PadPlaces[] = {{4.0f, 7.5f}, {4.0f, 0.0f}, {4.0f, 9.0f}};
		constexpr std::array<float, 2> SignPlaces[] = {{24.0f, 47.5f}, {24.0f, 39.5f}, {24.0f, 50.5f}};

		/** A button's number by the settings' code for it; one held is the attack's. */
		int32 NumberOf(int32 Code, const FButtonLayout& Layout)
		{
			constexpr int32 AttackHeld = 22;
			if (Code == AttackHeld)
			{
				Code = Layout.Button(EPadAction::Attack);
			}
			using namespace ButtonNumber;
			switch (Code)
			{
			case 0: case 13: return Circle;
			case 1: case 14: return Cross;
			case 2: case 15: return Square;
			case 3: case 16: return Triangle;
			case 4: case 17: return L1;
			case 5: case 18: return R1;
			case 6: case 19: return L2;
			case 7: case 20: return R2;
			case 21: return TouchPad;
			default: return -1;
			}
		}

		/** The button itself that a number asks for, the menus' and the actions' among them (-1: none). */
		int32 ButtonAsked(int32 Number, const FButtonLayout& Layout)
		{
			for (const FActionIcon& Icon : ActionIcons)
			{
				if (Icon.Number == Number)
				{
					return NumberOf(Layout.Button(Icon.Action), Layout);
				}
			}
			switch (Number)
			{
			case TakeIcon: return Layout.bCrossTakes ? ButtonNumber::Cross : ButtonNumber::Circle;
			case CancelIcon: return Layout.bCrossTakes ? ButtonNumber::Circle : ButtonNumber::Cross;
			case MenuTriangleIcon: return ButtonNumber::Triangle;
			case MenuSquareIcon: return ButtonNumber::Square;
			case OptionsIcon: return ButtonNumber::Options;
			default: return Number < ButtonNumber::L3 ? Number : -1;
			}
		}

		FTextIcons::FIcon ButtonIcon(int32 Number, const FSpriteSheet& Interface, const FButtonLayout& Layout, const FButtonSheets& Sheets)
		{
			const auto Own = [&Interface](const FButtonSheets::FSheet& Sheet, int32 Animation)
			{
				return FTextIcons::FIcon{{&Sheet.Buttons->Sprites, Sheet.Picture, Interface.Sounds}, Animation};
			};
			if (const int32 Key = Number - KeyIcon(0, 0); 0 <= Key && Key < KeyIcon(PadControl::Count, 0) - KeyIcon(0, 0))
			{
				const std::size_t At = static_cast<std::size_t>(Key);
				return Sheets.Keys.Buttons == nullptr ? FTextIcons::FIcon{Interface, -1}
					: Own(Sheets.Keys, Sheets.Keys.Buttons->ByControl[At / FKeyBindings::Each][At % FKeyBindings::Each]);
			}
			const auto On = [&](const FButtonSheets::FSheet& Sheet, int32 Button)
			{
				const std::size_t At = static_cast<std::size_t>(Sheets.StandsFor(Sheet, Button));
				return Sheet.Buttons != nullptr && 0 <= Sheet.Buttons->ByNumber[At] ? Own(Sheet, Sheet.Buttons->ByNumber[At])
					: FTextIcons::FIcon{Interface, PadPictures[At]};
			};
			if (const int32 Asked = Number - PadIcon(EPadButton{}); 0 <= Asked && Asked < static_cast<int32>(FPadButtons::Count))
			{
				return On(Sheets.Pad, ButtonNumber::Of(static_cast<EPadButton>(Asked)));
			}
			const int32 Button = ButtonAsked(Number, Layout);
			return 0 <= Button ? On(Sheets.Device, Button) : FTextIcons::FIcon{Interface, -1};
		}

		float PictureWidth(const FTextIcons::FIcon& Icon)
		{
			const std::size_t Number = static_cast<std::size_t>(Icon.Animation);
			if (Icon.Sheet.Sprites == nullptr || Icon.Animation < 0 || Icon.Sheet.Sprites->Animations.size() <= Number)
			{
				return 0.0f;
			}
			const std::array<float, 4>& Bounds = Icon.Sheet.Sprites->Animations[Number].Bounds;
			return std::fabs(Bounds[2] - Bounds[0]);
		}
	}

	int32 ButtonShownBy(int32 Animation)
	{
		// The buttons, the sticks and the directional pad have three each, of which the last is the texts'.
		constexpr int32 OfThree = ButtonNumber::Pad + 7, Before = 2;
		for (int32 Number = 0; Number < OfThree; ++Number)
		{
			const int32 Last = PadPictures[static_cast<std::size_t>(Number)];
			if (Last - Before <= Animation && Animation <= Last) { return Number; }
		}
		return -1;
	}

	int32 ButtonAnimation(int32 Number, int32 Like)
	{
		const int32 Last = PadPictures[static_cast<std::size_t>(Number)], Shows = ButtonShownBy(Like);
		return Last < 0 || Shows < 0 ? Last : Last - (PadPictures[static_cast<std::size_t>(Shows)] - Like);
	}

	int32 FButtonSheets::StandsFor(const FSheet& Sheet, int32 Number) const
	{
		if (Sheet.Buttons != nullptr && Sheet.Buttons == Keys.Buttons) { return Number; }
		for (std::size_t Asked = 0; Asked < FPadButtons::Count; ++Asked)
		{
			if (ButtonNumber::Of(static_cast<EPadButton>(Asked)) == Number) { return ButtonNumber::Of(Buttons.Pressed[Asked]); }
		}
		return Number;
	}

	FTextIcons::FTextIcons(const FSpriteSheet& Interface, const FSpriteSheet& Items, const FButtonLayout& Layout,
		const FButtonSheets& Buttons)
		: Icons(static_cast<std::size_t>(IconCount))
	{
		for (std::vector<FTextIcon>& Font : Placed)
		{
			Font.resize(Icons.size());
		}
		for (int32 Number = 0; Number < FirstItemIcon; ++Number)
		{
			FIcon& Icon = Icons[static_cast<std::size_t>(Number)];
			Icon = ButtonIcon(Number, Interface, Layout, Buttons);
			for (std::size_t Font = 0; Font < Placed.size(); ++Font)
			{
				Placed[Font][static_cast<std::size_t>(Number)] = {PadPlaces[Font][0], PadPlaces[Font][1], 1.0f,
					PictureWidth(Icon)};
			}
		}
		for (const FItemIcon& Item : ItemIcons)
		{
			const bool bCoin = Item.X != 0.0f;
			FIcon& Icon = Icons[static_cast<std::size_t>(Item.Number)];
			Icon = {Items, Item.Animation, bCoin ? -1 : Item.Number == SecondGradeIcon ? 1 : 0};
			for (std::size_t Font = 0; Font < Placed.size(); ++Font)
			{
				const std::array<float, 2> Place = bCoin ? std::array<float, 2>{Item.X, Item.Y} : SignPlaces[Font];
				Placed[Font][static_cast<std::size_t>(Item.Number)] = {Place[0] * ItemIconScale, Place[1] * ItemIconScale,
					ItemIconScale, bCoin ? PictureWidth(Icon) : SignWidth};
			}
		}
	}
}
