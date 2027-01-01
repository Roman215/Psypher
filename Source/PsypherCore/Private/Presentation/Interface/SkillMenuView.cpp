#include "Presentation/Interface/SkillMenuView.h"

#include "Presentation/Interface/TextPanels.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/RefinedPlayer.h"
#include "Simulation/Player/Skills.h"

#include <algorithm>
#include <cstdio>

namespace Psypher::Presentation
{
	namespace
	{
		constexpr int32 MenuView = 61;
		/** The wheel's scale, which places its rows and sizes their words and icons. */
		constexpr float WheelScale = 0.85f;
		/** The wheel's frame as it opens and as it closes, and its plates: one look for Gwendolyn and Cornelius, the
		 * other for the rest. */
		constexpr std::array<int32, 2> FrameOpens{0x10F, 0x112}, FrameCloses{0x111, 0x114}, Plates{0x11A, 0x11C};
		constexpr std::array<uint8, 5> LookOf{0, 0, 1, 1, 1};
		/** The bar beside the wheel, and the plate of the buttons' help. */
		constexpr int32 BarAnimation = 0x118, KeyAnimation = 0x2B0;
		/** A plate's tracks: its own and chosen, a spell's and a strike's, and how the skill plays (none, then 1-3). */
		constexpr int32 PlainTrack = 0, ChosenTrack = 3, SpellTrack = 2, StrikeTrack = 1, FirstUseTrack = 4;
		/** Where a row's icon, name and cost stand from it, and their scales; the cost's place in the other languages
		 * (French, German, Italian, Spanish). */
		constexpr float IconRise = 8.0f, IconScale = 0.33f, ChosenIconGrowth = 0.2f, NameAcross = 80.0f;
		constexpr float WordsScale = 0.58f, CostAcross = 300.0f, CostDown = 5.0f, KeyScale = 0.63f, KeyWordsScale = 0.37f;
		constexpr std::array<float, 5> CostAcrossBy{300.0f, 316.0f, 326.0f, 330.0f, 316.0f};
		/** The darkening under it, about the view's middle. */
		constexpr std::array<float, 2> BackdropSize{1600.0f, 896.0f};
		/** A skill not usable now, and a cost she falls short of. */
		constexpr std::array<uint8, 3> Unusable{0x80, 0x80, 0x80}, Short{0xFF, 0x30, 0x30};
		/** The whole share of a POW cost. */
		constexpr float WholeGauge = 10000.0f;
		/** The shortcuts' frame as it opens and as it closes, a row's plate (the chosen one's only) and its mark for the
		 * air only. */
		constexpr int32 ShortcutFrameOpens = 0x115, ShortcutFrameCloses = 0x117, ShortcutPlate = 0x11E, AirMarkAnimation = 0x124;
		/** A shortcut's way and name: their scales and where the name stands; the mark stands so far before the way's
		 * words, and so high, at its own scale each way. */
		constexpr float WayScale = 0.65f, ShortcutNameScale = 0.46f, ShortcutNameAcross = 50.0f;
		constexpr float AirMarkGap = 18.0f, AirMarkRise = 10.0f;
		constexpr std::array<float, 2> AirMarkScale{0.45f, 0.65f};
		/** The one to add, its words' colour. */
		constexpr std::array<uint8, 3> AddColour{0x88, 0xFF, 0x88};
		/** The chooser: its frame open and closing, its mark, the cursor on a way; where they stand from it, and their
		 * scales; its ways' size, their words' scale, a way taken and the air only not chosen. */
		constexpr int32 ChooserOpens = 0x11F, ChooserCloses = 0x121, ChooserMarkAnimation = 3, WayCursorAnimation = 0x122;
		constexpr std::array<float, 2> ChooserFrameAt{70.0f, 20.0f}, ChooserMarkAt{90.0f, -50.0f};
		constexpr std::array<float, 2> TitleAt{-65.0f, -46.0f}, AirAt{115.0f, -46.0f}, WayCursorAt{-87.0f, -20.0f};
		constexpr float ChooserMarkScale = 0.75f, TitleScale = 0.46f, WayWordsScale = 0.8f;
		constexpr std::array<float, 2> WaySize{160.0f, 32.0f};
		constexpr std::array<uint8, 3> TakenWay{0x44, 0x44, 0x44}, AirOff{0x80, 0x80, 0x80};
		/** Lines: the one to add, a shortcut with no skill, the chooser's titles and its air only; each way's words, by
		 * its input from the first. */
		constexpr int32 AddLine = 0x1C4, UnboundLine = 0x1C5, FirstTenLine = 0x1C6, OtherTenLine = 0x1C7, AirOnlyLine = 0x1C8;
		constexpr std::array<int32, 20> WayLines{0x1DA, 0x1E1, 0x1E2, 0x1E3, 0x1DE, 0x1DF, 0x1E0, 0x1DB, 0x1DC, 0x1DD,
			0x1E4, 0x1E5, 0x1E6, 0x1E7, 0x1E8, 0x1E9, 0x1EA, 0x1EB, 0x1EC, 0x1ED};

		namespace Parameter
		{
			/** ABILITY.ABILITY_EXEC_UI_KEYHELP_DECIDE_OFFSET: the buttons' help from the chosen row. */
			constexpr std::size_t KeyOffset = 1776;
			/** ABILITY.ABILITY_EXEC_UI_KEYHELP_SC_ITEM_*: the shortcuts' help from the chosen row, its words' scale and its
			 * plate's. */
			constexpr std::size_t ShortcutKeyOffset = 1782, ShortcutKeyWords = 1784, ShortcutKeyScale = 1785;
			/** ABILITY.ABILITY_EXEC_UI_SHORTCUT_COMMAND_UI_*: where the chooser stands, and the skill it binds from it. */
			constexpr std::size_t ChooserAt = 1772, ChooserSkillAt = 1774;
		}

		std::string_view WayWords(const FInterfaceArtwork& Artwork, int32 Input)
		{
			const int32 Index = Input - static_cast<int32>(ELogicalInput::FirstSkillCall);
			return 0 <= Index && Index < static_cast<int32>(WayLines.size())
				? Artwork.Line(static_cast<std::size_t>(WayLines[static_cast<std::size_t>(Index)])) : std::string_view();
		}

		std::array<uint8, 4> Times(const std::array<uint8, 4>& Colour, const std::array<uint8, 4>& By)
		{
			return WidgetColourWithin(Colour, By);
		}
	}

	FSkillMenuView::FSkillMenuView(const FInterfaceArtwork& InArtwork) : Artwork(InArtwork)
	{
		Root.View = MenuView;
		Backdrop = &Root.Carry<FBoxWidget>(BackdropSize);
		Dial = &Root.Carry<FWidget>();
		WheelFrame = &Dial->Carry<FSpriteWidget>(Artwork, -1);
		Bar = &Dial->Carry<FSpriteWidget>(Artwork, BarAnimation);
		KeyPlate = &Dial->Carry<FSpriteWidget>(Artwork, KeyAnimation);
		KeyPlate->SetScale(KeyScale);
		KeyText = &Dial->Carry<FTextWidget>(Artwork, EGameFont::A);
		KeyText->SetScale(KeyWordsScale);
		KeyText->Down = ETextAlignment::Centre;
		for (FRowView& Row : Rows)
		{
			Row.Group = &Dial->Carry<FWidget>();
			Row.Plate = &Row.Group->Carry<FSpriteWidget>(Artwork, -1);
			Row.Icon = &Row.Group->Carry<FSpriteWidget>(Artwork.SkillIcons, -1);
			Row.Icon->Position = {0.0f, -IconRise};
			Row.Name = &Row.Group->Carry<FTextWidget>(Artwork, EGameFont::A);
			Row.Name->Position = {NameAcross, 0.0f};
			Row.Cost = &Row.Group->Carry<FTextWidget>(Artwork, EGameFont::C);
			for (FTextWidget* Words : {Row.Name, Row.Cost})
			{
				Words->Down = ETextAlignment::Centre;
				Words->SetScale(WheelScale * WordsScale);
			}
		}
		ShortcutDial = &Root.Carry<FWidget>();
		ShortcutFrame = &ShortcutDial->Carry<FSpriteWidget>(Artwork, ShortcutFrameOpens);
		ShortcutKeyPlate = &ShortcutDial->Carry<FSpriteWidget>(Artwork, KeyAnimation);
		ShortcutKeyText = &ShortcutDial->Carry<FTextWidget>(Artwork, EGameFont::A);
		ShortcutKeyText->Across = ShortcutKeyText->Down = ETextAlignment::Centre;
		for (FShortcutView& Row : Shortcuts)
		{
			Row.Group = &ShortcutDial->Carry<FWidget>();
			Row.Plate = &Row.Group->Carry<FSpriteWidget>(Artwork, ShortcutPlate);
			Row.Plate->SetScale(WheelScale);
			Row.AirMark = &Row.Group->Carry<FSpriteWidget>(Artwork, AirMarkAnimation);
			Row.AirMark->Scale = {AirMarkScale[0] * WheelScale, AirMarkScale[1] * WheelScale};
			Row.Way = &Row.Group->Carry<FTextWidget>(Artwork, EGameFont::C);
			Row.Way->Across = Row.Way->Down = ETextAlignment::Centre;
			Row.Way->SetScale(WayScale * WheelScale);
			Row.Name = &Row.Group->Carry<FTextWidget>(Artwork, EGameFont::A);
			Row.Name->Position = {ShortcutNameAcross, 0.0f};
			Row.Name->Down = ETextAlignment::Centre;
			Row.Name->SetScale(ShortcutNameScale * WheelScale);
		}
		Chooser = &Root.Carry<FWidget>();
		ChooserFrame = &Chooser->Carry<FSpriteWidget>(Artwork, ChooserOpens);
		ChooserFrame->Position = ChooserFrameAt;
		ChooserMark = &Chooser->Carry<FSpriteWidget>(Artwork, ChooserMarkAnimation);
		ChooserMark->Position = ChooserMarkAt;
		ChooserMark->SetScale(ChooserMarkScale);
		ChooserTitle = &Chooser->Carry<FTextWidget>(Artwork, EGameFont::A);
		ChooserTitle->Position = TitleAt;
		ChooserAir = &Chooser->Carry<FTextWidget>(Artwork, EGameFont::A);
		ChooserAir->Position = AirAt;
		for (FTextWidget* Words : {ChooserTitle, ChooserAir})
		{
			Words->SetScale(TitleScale);
		}
		ChooserSkill.Group = &Chooser->Carry<FWidget>();
		ChooserSkill.Plate = &ChooserSkill.Group->Carry<FSpriteWidget>(Artwork, -1);
		ChooserSkill.Icon = &ChooserSkill.Group->Carry<FSpriteWidget>(Artwork.SkillIcons, -1);
		ChooserSkill.Icon->Position = {0.0f, -IconRise};
		ChooserSkill.Icon->SetScale(IconScale);
		ChooserSkill.Name = &ChooserSkill.Group->Carry<FTextWidget>(Artwork, EGameFont::A);
		ChooserSkill.Name->Position = {NameAcross, 0.0f};
		ChooserSkill.Name->Down = ETextAlignment::Centre;
		ChooserSkill.Name->SetScale(WordsScale);
		ChooserSkill.Cost = &ChooserSkill.Group->Carry<FTextWidget>(Artwork, EGameFont::C);
		for (std::size_t Index = 0; Index < WayViews.size(); ++Index)
		{
			// Two to a row, from the chooser's place.
			FWayView& Way = WayViews[Index];
			Way.Group = &Chooser->Carry<FWidget>();
			Way.Group->Position = {static_cast<float>(Index % FShortcutChooser::Columns) * WaySize[0],
				static_cast<float>(Index / FShortcutChooser::Columns) * WaySize[1]};
			Way.Words = &Way.Group->Carry<FTextWidget>(Artwork, EGameFont::C);
			Way.Words->Across = Way.Words->Down = ETextAlignment::Centre;
			Way.Words->SetScale(WayWordsScale);
			Way.Cursor = &Way.Group->Carry<FSpriteWidget>(Artwork, WayCursorAnimation);
			Way.Cursor->Position = WayCursorAt;
		}
		Root.bHidden = true;
	}

	void FSkillMenuView::Write(FRowView& View, const FSkillMenuEntry& Entry, const FInterfaceFrame& Frame)
	{
		View.Shown = Entry.Skill;
		const FSkillRecord* Record = Entry.Record;
		const auto Look = LookOf[static_cast<std::size_t>(std::clamp(Frame.Player.Character, 0, 4))];
		View.Plate->Restart(Plates[Look]);
		if (Record == nullptr)
		{
			View.Icon->bHidden = true;
			View.Cost->bHidden = true;
			View.Name->SetText(Artwork.Line(static_cast<std::size_t>(FSkillMenu::NoneLine)));
			return;
		}
		View.Icon->bHidden = View.Cost->bHidden = false;
		View.Icon->Restart(Record->IconTrack);
		const auto Name = static_cast<std::size_t>(Record->Name);
		View.Name->SetText(Name < Artwork.AbilityLines.size() ? std::string_view(Artwork.AbilityLines[Name])
			: std::string_view());
		// A spell costs her phozon points; a strike its share of the gauge.
		char Cost[16] = {};
		if (0 < Record->PhozonCost)
		{
			std::snprintf(Cost, sizeof(Cost), "%2d", Record->PhozonCost);
		}
		else
		{
			std::snprintf(Cost, sizeof(Cost), "%d\xEF\xBC\x85",
				static_cast<int32>(static_cast<float>(Record->PowCost) / WholeGauge * 100.0f));
		}
		View.Cost->SetText(Cost);
		View.Cost->Position = {0 < Record->PhozonCost ? CostAcross : CostAcrossBy[Artwork.WordsPlace()], CostDown};
	}

	void FSkillMenuView::ShowRow(FRowView& View, const FSkillWheel::FRow& Row, bool bChosen, const FSkillMenu& Menu,
		const FInterfaceFrame& Frame)
	{
		const FSkillMenuEntry& Entry = Menu.Entries()[static_cast<std::size_t>(Row.Entry)];
		if (View.Shown != Entry.Skill)
		{
			Write(View, Entry, Frame);
		}
		View.Group->bHidden = false;
		View.Group->Position = {Row.Place[0] * WheelScale, Row.Place[1] * WheelScale};
		// The wheel's colour with the slot's alpha; the chosen row at its full brightness.
		std::array<uint8, 4> Colour = Times({0xFF, 0xFF, 0xFF, Row.Alpha}, Menu.WheelColour());
		if (bChosen)
		{
			Colour = {0xFF, 0xFF, 0xFF, Colour[3]};
		}
		View.Plate->Colour.Now = View.Icon->Colour.Now = Colour;
		View.Plate->HideTracks();
		View.Plate->ShowTrack(bChosen ? ChosenTrack : PlainTrack);
		const FSkillRecord* Record = Entry.Record;
		if (Record != nullptr)
		{
			View.Plate->ShowTrack(0 < Record->PhozonCost ? SpellTrack : StrikeTrack);
			View.Plate->ShowTrack(1 <= Record->Use && Record->Use <= 3 ? FirstUseTrack + Record->Use : FirstUseTrack);
		}
		View.Icon->SetScale((WheelScale + (bChosen ? ChosenIconGrowth : 0.0f)) * IconScale);
		const FSkillMenu::FEntryState& State = Menu.EntryStates()[static_cast<std::size_t>(Row.Entry)];
		const bool bNone = Record == nullptr;
		View.Name->Colour.Now = bNone || State.bUsable ? Colour : std::array<uint8, 4>{Unusable[0], Unusable[1], Unusable[2], Colour[3]};
		View.Cost->Colour.Now = !State.bShort ? Colour : std::array<uint8, 4>{Short[0], Short[1], Short[2], Colour[3]};
		// Held apart to be sorted, its name blinks: hidden two frames of five.
		const FSkillWheel& Wheel = *Menu.Wheel();
		View.Blinks = Wheel.Held == Row.Entry ? View.Blinks + 1 : 0;
		View.Name->bHidden = Wheel.Held == Row.Entry && View.Blinks % 5 < 2;
	}

	void FSkillMenuView::ShowShortcut(FShortcutView& View, const FSkillWheel::FRow& Row, bool bChosen, const FSkillMenu& Menu)
	{
		const std::vector<FSkillShortcut>& Entries = Menu.ShortcutEntries();
		if (Row.Entry < 0 || static_cast<int32>(Entries.size()) <= Row.Entry)
		{
			View.Group->bHidden = true;
			return;
		}
		const FSkillShortcut& Shortcut = Entries[static_cast<std::size_t>(Row.Entry)];
		const bool bBlank = Menu.Blank(Row.Entry);
		if (View.bBlank != bBlank || View.Shown.Skill != Shortcut.Skill || View.Shown.Input != Shortcut.Input
			|| View.Shown.bAirOnly != Shortcut.bAirOnly)
		{
			View.Shown = Shortcut;
			View.bBlank = bBlank;
			if (bBlank)
			{
				View.Way->SetText({});
				View.AirMark->bHidden = true;
				View.Name->SetText(Artwork.Line(static_cast<std::size_t>(AddLine)));
			}
			else
			{
				// Its way, its mark for the air only, and its skill's name by its first level (or none).
				View.Way->SetText(WayWords(Artwork, Shortcut.Input));
				View.AirMark->bHidden = !Shortcut.bAirOnly;
				const FSkillRecord* Record = Skills::LevelRecord(Shortcut.Skill, 1);
				const auto Name = Record != nullptr ? static_cast<std::size_t>(Record->Name) : Artwork.AbilityLines.size();
				View.Name->SetText(Name < Artwork.AbilityLines.size() ? std::string_view(Artwork.AbilityLines[Name])
					: Artwork.Line(static_cast<std::size_t>(UnboundLine)));
			}
		}
		View.Group->bHidden = false;
		View.Group->Position = {Row.Place[0] * WheelScale, Row.Place[1] * WheelScale};
		const std::array<uint8, 4> Colour = Times({0xFF, 0xFF, 0xFF, Row.Alpha}, Menu.ShortcutColour());
		View.Plate->bHidden = !bChosen;
		View.Plate->Colour.Now = View.AirMark->Colour.Now = View.Way->Colour.Now = Colour;
		View.AirMark->Position = {WayScale * WheelScale * View.Way->Width() * -0.5f - AirMarkGap, -AirMarkRise};
		View.Name->Colour.Now = bBlank ? std::array<uint8, 4>{AddColour[0], AddColour[1], AddColour[2], Colour[3]} : Colour;
	}

	void FSkillMenuView::FollowShortcuts(const FSkillMenu& Menu, const FInterfaceFrame& Frame)
	{
		ShortcutDial->bHidden = !Menu.ShortcutWheel();
		if (ShortcutDial->bHidden)
		{
			return;
		}
		const FSkillWheel& Wheel = *Menu.ShortcutWheel();
		ShortcutFrame->Change(Menu.Step() == ScreenStep::Closing ? ShortcutFrameCloses : ShortcutFrameOpens);
		ShortcutFrame->Colour.Now = Menu.ShortcutColour();
		const int32 Marked = Wheel.Marked();
		for (std::size_t Index = 0; Index < Shortcuts.size(); ++Index)
		{
			if (Index < Wheel.Rows().size())
			{
				ShowShortcut(Shortcuts[Index], Wheel.Rows()[Index], static_cast<int32>(Index) == Marked, Menu);
			}
			else
			{
				Shortcuts[Index].Group->bHidden = true;
			}
		}
		// The help by the chosen shortcut, as clear as it stands apart.
		const auto Chosen = static_cast<std::size_t>(Wheel.Shown());
		ShortcutKeyPlate->bHidden = ShortcutKeyText->bHidden = Wheel.Rows().size() <= Chosen;
		if (ShortcutKeyPlate->bHidden)
		{
			return;
		}
		const FSkillWheel::FRow& Row = Wheel.Rows()[Chosen];
		const FRefinedParameters& Parameters = Frame.Objects.Parameters();
		const std::array<float, 2> KeyAt{Row.Place[0] * WheelScale + Parameters.Float(Parameter::ShortcutKeyOffset),
			Row.Place[1] * WheelScale + Parameters.Float(Parameter::ShortcutKeyOffset + 1)};
		ShortcutKeyPlate->Position = ShortcutKeyText->Position = KeyAt;
		ShortcutKeyPlate->Scale = {Parameters.Float(Parameter::ShortcutKeyScale), Parameters.Float(Parameter::ShortcutKeyScale + 1)};
		ShortcutKeyText->SetScale(Parameters.Float(Parameter::ShortcutKeyWords));
		const auto KeyAlpha = static_cast<uint8>(static_cast<int32>(Row.Parting * 255.0f / Wheel.ChosenParting()));
		ShortcutKeyPlate->Colour.Now = ShortcutKeyText->Colour.Now = {0xFF, 0xFF, 0xFF, KeyAlpha};
		if (ShortcutKeyShown != Menu.ShortcutKeyLine())
		{
			ShortcutKeyShown = Menu.ShortcutKeyLine();
			ShortcutKeyText->SetText(0 <= ShortcutKeyShown ? Artwork.Line(static_cast<std::size_t>(ShortcutKeyShown))
				: std::string_view());
		}
	}

	void FSkillMenuView::FollowChooser(const FSkillMenu& Menu, const FInterfaceFrame& Frame)
	{
		Chooser->bHidden = !Menu.Chooser() || !Menu.Wheel();
		if (Chooser->bHidden)
		{
			return;
		}
		const FShortcutChooser& Ways = *Menu.Chooser();
		const FRefinedParameters& Parameters = Frame.Objects.Parameters();
		Chooser->Position = {Parameters.Float(Parameter::ChooserAt), Parameters.Float(Parameter::ChooserAt + 1)};
		Chooser->Colour.Now = Ways.Fade.Colour;
		ChooserFrame->Change(Ways.bLeaving ? ChooserCloses : ChooserOpens);
		const int32 Title = Ways.bFirstTen ? FirstTenLine : OtherTenLine;
		if (TitleShown != Title)
		{
			TitleShown = Title;
			ChooserTitle->SetText(Artwork.Line(static_cast<std::size_t>(Title)));
			ChooserAir->SetText(Artwork.Line(static_cast<std::size_t>(AirOnlyLine)));
		}
		ChooserAir->Colour.Now = Ways.bAirOnly ? std::array<uint8, 4>{0xFF, 0xFF, 0xFF, 0xFF}
			: std::array<uint8, 4>{AirOff[0], AirOff[1], AirOff[2], 0xFF};
		// The skill it binds, as a row of the wheel not chosen, with no cost.
		const int32 Choice = Menu.Wheel()->Choice();
		ChooserSkill.Group->bHidden = Choice < 0 || static_cast<int32>(Menu.Entries().size()) <= Choice;
		if (!ChooserSkill.Group->bHidden)
		{
			const FSkillMenuEntry& Entry = Menu.Entries()[static_cast<std::size_t>(Choice)];
			if (ChooserSkill.Shown != Entry.Skill)
			{
				Write(ChooserSkill, Entry, Frame);
			}
			ChooserSkill.Cost->bHidden = true;
			ChooserSkill.Group->Position = {Parameters.Float(Parameter::ChooserSkillAt),
				Parameters.Float(Parameter::ChooserSkillAt + 1)};
			ChooserSkill.Plate->HideTracks();
			ChooserSkill.Plate->ShowTrack(PlainTrack);
			if (const FSkillRecord* Record = Entry.Record; Record != nullptr)
			{
				ChooserSkill.Plate->ShowTrack(1 <= Record->Use && Record->Use <= 3 ? FirstUseTrack + Record->Use : FirstUseTrack);
			}
			const bool bUsable = Entry.Record == nullptr
				|| Menu.EntryStates()[static_cast<std::size_t>(Choice)].bUsable;
			ChooserSkill.Name->Colour.Now = bUsable ? std::array<uint8, 4>{0xFF, 0xFF, 0xFF, 0xFF}
				: std::array<uint8, 4>{Unusable[0], Unusable[1], Unusable[2], 0xFF};
		}
		// Its ways, those taken darkened; the cursor on the chosen.
		for (int32 Index = 0; Index < FShortcutChooser::Ways; ++Index)
		{
			FWayView& View = WayViews[static_cast<std::size_t>(Index)];
			const int32 Input = Ways.Input(Index);
			if (View.Input != Input)
			{
				View.Input = Input;
				View.Words->SetText(WayWords(Artwork, Input));
			}
			const std::array<uint8, 4> Colour = Ways.Taken(Index, Menu.ShortcutEntries())
				? std::array<uint8, 4>{TakenWay[0], TakenWay[1], TakenWay[2], 0xFF} : std::array<uint8, 4>{0xFF, 0xFF, 0xFF, 0xFF};
			View.Words->Colour.Now = View.Cursor->Colour.Now = Colour;
			View.Cursor->bHidden = Index != Ways.Choice;
		}
	}

	void FSkillMenuView::Follow(const FSkillMenu& Menu, const FInterfaceFrame& Frame, FFootHelp& Foot)
	{
		Root.bHidden = Menu.Closed();
		if (Root.bHidden)
		{
			return;
		}
		Backdrop->Colour.Now = Menu.Backdrop();
		FollowShortcuts(Menu, Frame);
		FollowChooser(Menu, Frame);
		if (const int32 Line = Menu.FootLine(); 0 <= Line)
		{
			Foot.Tell(Artwork.Line(static_cast<std::size_t>(Line)), 9, Frame.Objects.Parameters());
		}
		Dial->bHidden = !Menu.Wheel();
		if (Dial->bHidden)
		{
			return;
		}
		const FSkillWheel& Wheel = *Menu.Wheel();
		const auto Look = LookOf[static_cast<std::size_t>(std::clamp(Frame.Player.Character, 0, 4))];
		WheelFrame->Change(Menu.Step() == ScreenStep::Closing ? FrameCloses[Look] : FrameOpens[Look]);
		WheelFrame->Colour.Now = Menu.WheelColour();
		// The bar beside it, with six skills or more, stands at how far the window has come down.
		Bar->bHidden = Wheel.Count() < 6;
		Bar->Colour.Now = Menu.BarColour();
		const int32 Below = Wheel.Count() - static_cast<int32>(Wheel.Rows().size());
		Bar->StandAt(Below != 0 ? (static_cast<float>(Wheel.Top()) + static_cast<float>(Wheel.Turned()) / -10000.0f)
			/ static_cast<float>(Below) : 0.0f);
		const int32 Chosen = Wheel.Shown();
		for (std::size_t Index = 0; Index < Rows.size(); ++Index)
		{
			FRowView& View = Rows[Index];
			if (Index < Wheel.Rows().size())
			{
				ShowRow(View, Wheel.Rows()[Index], static_cast<int32>(Index) == Chosen, Menu, Frame);
			}
			else if (Index + 1 == Rows.size() && Wheel.Leaving() && Wheel.Turned() != 0)
			{
				ShowRow(View, *Wheel.Leaving(), false, Menu, Frame);
			}
			else
			{
				View.Group->bHidden = true;
			}
		}
		// The buttons' help beside the chosen row, as clear as the row stands apart.
		const FSkillWheel::FRow& Row = Wheel.Rows()[static_cast<std::size_t>(Chosen)];
		const FRefinedParameters& Parameters = Frame.Objects.Parameters();
		const std::array<float, 2> KeyAt{Row.Place[0] * WheelScale + Parameters.Float(Parameter::KeyOffset),
			Row.Place[1] * WheelScale + Parameters.Float(Parameter::KeyOffset + 1)};
		const auto KeyAlpha = static_cast<uint8>(static_cast<int32>(Row.Parting * 255.0f / Wheel.ChosenParting()));
		KeyPlate->Position = KeyText->Position = KeyAt;
		KeyPlate->Colour.Now = KeyText->Colour.Now = {0xFF, 0xFF, 0xFF, KeyAlpha};
		if (KeyLineShown != Menu.KeyLine())
		{
			KeyLineShown = Menu.KeyLine();
			KeyText->SetText(Artwork.Line(static_cast<std::size_t>(KeyLineShown)));
		}
		if (const int32 Help = Menu.Help(); 0 <= Help && static_cast<std::size_t>(Help) < Artwork.AbilityLines.size())
		{
			Foot.Tell(Artwork.AbilityLines[static_cast<std::size_t>(Help)], 9, Parameters);
		}
	}

	void FSkillMenuView::Draw(FDisplayList& List)
	{
		Root.Draw(List);
	}

	void FSkillMenuView::Step()
	{
		Root.Step();
	}
}
