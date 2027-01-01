#include "Presentation/Classic/ClassicPanels.h"
#include "Presentation/DisplayList.h"
#include "Presentation/Interface/TextIcons.h"
#include "Text/GameTables.h"
#include "Text/PortLines.h"

#include <catch_amalgamated.hpp>

#include <set>

using namespace Psypher;
using namespace Psypher::Presentation;

namespace
{
	/** A sheet like the game's, as far as the buttons ask: enough animations, all of one button that is pressed in the end. */
	FSpriteAnimationSet GameSheet()
	{
		FSpriteAnimationSet Set;
		Set.MostTracks = 1;
		Set.Keys = {{.Duration = 1}, {.Duration = 30}, {.Duration = 30, .Flags = 1}};
		Set.Sequences = {{.FirstKey = 0, .Keys = 3, .Duration = 61, .LoopTime = 1}};
		FSpriteAnimation Button;
		Button.Bounds = {0.0f, 0.0f, 20.0f, 20.0f};
		Button.Tracks = 1;
		Set.Animations.assign(300, Button);
		return Set;
	}

	/** Each picture is on the page, seen, and apart from the others. */
	void CheckPage(const FButtonPictures& Buttons)
	{
		const FSpriteAnimationSet& Set = Buttons.Sprites;
		const FTexture& Page = Buttons.Page;
		REQUIRE(Page.Levels.size() == 1);
		REQUIRE(Page.Levels[0].size() == static_cast<std::size_t>(Page.Width) * Page.Height * 4);
		REQUIRE(Set.Animations.size() == Set.TextureFans.size());
		std::vector<bool> Taken(static_cast<std::size_t>(Page.Width) * Page.Height);
		for (std::size_t Each = 0; Each < Set.Animations.size(); ++Each)
		{
			const FSpritePointFan& Fan = Set.TextureFans[Each];
			const auto Left = static_cast<uint32>(Fan[1].X), Top = static_cast<uint32>(Fan[1].Y);
			const auto Right = static_cast<uint32>(Fan[3].X), Bottom = static_cast<uint32>(Fan[3].Y);
			INFO("picture " << Each);
			REQUIRE(Right < Page.Width);
			REQUIRE(Bottom < Page.Height);
			uint64 Seen = 0;
			for (uint32 Row = Top; Row < Bottom; ++Row)
			{
				for (uint32 Column = Left; Column < Right; ++Column)
				{
					const std::size_t At = static_cast<std::size_t>(Row) * Page.Width + Column;
					REQUIRE_FALSE(Taken[At]);
					Taken[At] = true;
					Seen += Page.Levels[0][At * 4 + 3];
				}
			}
			CHECK(static_cast<uint64>(Right - Left) * (Bottom - Top) * 255 / 2 < Seen);
			// At rest one picture, then the same lower under its glow, in the steps of the game's own.
			const FSpriteSequence& Sequence = Set.Sequences[Set.Animations[Each].FirstSequence];
			REQUIRE(Sequence.Keys == 3);
			CHECK(Sequence.LoopTime == 1);
			CHECK(Set.Frames[Set.Keys[Sequence.FirstKey].Frame].Parts == 1);
			CHECK(Set.Keys[Sequence.FirstKey + 1u].Frame == Set.Keys[Sequence.FirstKey].Frame);
			CHECK(Set.Frames[Set.Keys[Sequence.FirstKey + 2u].Frame].Parts == 2);
			CHECK(Set.Keys[Sequence.FirstKey + 2u].Duration == 30);
		}
	}
}

TEST_CASE("The pads' buttons are drawn each once, and what a pad shares with the PlayStation's is left to the game's", "[Interface][Input]")
{
	const FSpriteAnimationSet Game = GameSheet();
	for (const EButtonStyle Style : {EButtonStyle::Xbox, EButtonStyle::Nintendo})
	{
		const FButtonPictures Buttons = DrawPadButtons(Style, Game, 6);
		CheckPage(Buttons);
		std::set<int16> Given;
		for (int32 Number = 0; Number < ButtonNumber::Count; ++Number)
		{
			INFO("number " << Number);
			const int16 Animation = Buttons.ByNumber[static_cast<std::size_t>(Number)];
			const bool bButton = Number <= ButtonNumber::R2 || Number == ButtonNumber::Options || Number == ButtonNumber::TouchPad
				|| Number == ButtonNumber::L3 || Number == ButtonNumber::R3;
			CHECK((0 <= Animation) == bButton);
			CHECK((!bButton || Given.insert(Animation).second));
		}
		CHECK(Given.size() == Buttons.Sprites.Animations.size());
	}
	// Of the PlayStation's the game has all but the sticks' own.
	const FButtonPictures Own = DrawPadButtons(EButtonStyle::PlayStation, Game, 6);
	CheckPage(Own);
	CHECK(Own.Sprites.Animations.size() == 2);
	CHECK(0 <= Own.ByNumber[ButtonNumber::L3]);
	CHECK(0 <= Own.ByNumber[ButtonNumber::R3]);
}

TEST_CASE("Classic's art and its words show the buttons of what is played with, as wide as they are", "[Interface][Input]")
{
	constexpr int32 CircleSmall = 5, Circle = 6, Triangle = 3, Options = 15, Hand = 109, Arrow = 115, L1 = 24;
	CHECK(ButtonShownBy(CircleSmall) == ButtonNumber::Circle);
	CHECK(ButtonShownBy(Circle) == ButtonNumber::Circle);
	CHECK(ButtonShownBy(Circle + 1) == ButtonNumber::Square);
	CHECK(ButtonShownBy(Triangle) == ButtonNumber::Triangle);
	CHECK(ButtonShownBy(Options) == ButtonNumber::Options);
	CHECK(ButtonShownBy(L1) == ButtonNumber::L1);
	for (const int32 Other : {-1, 0, Hand, Arrow, 400}) { CHECK(ButtonShownBy(Other) == -1); }

	const FSpriteAnimationSet Game = GameSheet();
	const FButtonPictures Xbox = DrawPadButtons(EButtonStyle::Xbox, Game, Circle), Keyed = DrawKeys({}, Game, Circle);
	FClassicDevice Device(EReleaseId::PlayStation4Europe, {&Game, 1});
	const auto Width = [&Device](std::size_t Icon) { return Device.Tables().Icons[Icon].Width; };
	constexpr std::size_t CircleIcon = 0, TouchIcon = 9, ArrowIcon = 42;
	CHECK(Device.Shows(Circle).Sheet == nullptr);
	CHECK(Width(CircleIcon) == 24.0f);
	const FButtonSheets AsXbox{.Device = {&Xbox, 7}, .Keys = {&Keyed, 8}};
	Device.Follow(AsXbox);
	CHECK(Device.Shows(CircleSmall).Animation == Xbox.ByNumber[ButtonNumber::Circle]);
	CHECK(Device.Shows(Arrow).Sheet == nullptr);
	CHECK(Width(CircleIcon) >= 24.0f);
	// The touch pad's own picture is a long one; a round one in its place leaves no gap.
	const float LongOne = GameClassicTextTables(EReleaseId::PlayStation4Europe).Icons[TouchIcon].Width;
	CHECK(40.0f < LongOne);
	CHECK(Width(TouchIcon) < 32.0f);
	// A key with a word on it is wider than a button.
	Device.Follow({.Device = {&Keyed, 8}, .Keys = {&Keyed, 8}});
	const FSpriteAnimation& Key = Keyed.Sprites.Animations[static_cast<std::size_t>(Keyed.ByNumber[ButtonNumber::TouchPad])];
	CHECK(Width(TouchIcon) >= Key.Bounds[2] - Key.Bounds[0] - 2.0f);
	CHECK(Width(ArrowIcon) == GameClassicTextTables(EReleaseId::PlayStation4Europe).Icons[ArrowIcon].Width);
	Device.Follow({});
	CHECK(Device.Shows(Circle).Sheet == nullptr);
	CHECK(Width(CircleIcon) == 24.0f);

	// A button given to another shows in its place, in the way that was asked for: the art's own on the pad it is of. The keyboard's
	// keys know nothing of that.
	const FButtonPictures PlayStation = DrawPadButtons(EButtonStyle::PlayStation, Game, Circle);
	FButtonSheets Given{.Device = {&PlayStation, 9}, .Keys = {&Keyed, 8}, .Pad = {&PlayStation, 9}};
	Given.Buttons.Give(EPadButton::Circle, EPadButton::L1);
	Given.Buttons.Give(EPadButton::Square, EPadButton::L3);
	Device.Follow(Given);
	CHECK(Device.Shows(CircleSmall).Sheet == nullptr);
	CHECK(Device.Shows(CircleSmall).Animation == L1 - 1);
	CHECK(Device.Shows(Circle).Animation == L1);
	CHECK(Width(CircleIcon) == Width(4));
	CHECK(Device.Shows(Triangle).Animation == -1);
	CHECK(Device.Shows(Circle + 1).Sheet->Picture == 9);
	Given.Device = {&Xbox, 7};
	Given.Pad = {&Xbox, 7};
	Device.Follow(Given);
	CHECK(Device.Shows(CircleSmall).Animation == Xbox.ByNumber[ButtonNumber::L1]);
	CHECK(Device.Shows(L1).Animation == Xbox.ByNumber[ButtonNumber::Circle]);
	Given.Device = Given.Keys;
	Device.Follow(Given);
	CHECK(Device.Shows(Circle).Animation == Keyed.ByNumber[ButtonNumber::Circle]);
	Device.Follow({});

	// A pen draws them so, wherever its buttons come from, and leaves the rest of its art alone.
	const std::vector<std::string> Messages{"nothing"};
	FClassicPen Pen(EReleaseId::PlayStation4Europe, {&Game, 1}, 0, Messages);
	// The port's lines stand in a menu as the game's own do, which are written for it.
	CHECK(Pen.Caption(0, true) == "nothing");
	CHECK(Pen.Caption(PortLine::Window, true) == "@s(1)LANGUAGE AND WINDOW");
	CHECK(Pen.Caption(PortLine::Window) == "@s(1)" + Pen.Message(PortLine::Window));
	Pen.SetDevice(Device);
	const auto DrawnBy = [](const FClassicPen& By, const FSpriteAnimationSet& Of, int32 Animation)
	{
		FDisplayList List;
		SetupClassicViews(List);
		Simulation::FSprite Sprite = By.Button(0);
		Sprite.Set = &Of;
		Sprite.SetAnimation(Animation, 0.0f, nullptr);
		By.Draw(List, Sprite);
		const FDisplayFrame Frame = List.FinishFrame();
		std::set<uint32> Sets;
		for (const FDisplayView& View : Frame.Views())
		{
			for (const FDisplayItem& Item : View.Items)
			{
				if (const auto* Drawn = std::get_if<FSpriteDrawItem>(&Item)) { Sets.insert(Drawn->Picture); }
			}
		}
		return Sets;
	};
	const auto PictureOf = [&](int32 Animation) { return DrawnBy(Pen, Game, Animation); };
	CHECK(PictureOf(Circle) == std::set<uint32>{});
	Device.Follow(AsXbox);
	CHECK(PictureOf(Circle) == std::set<uint32>{7});
	// Other art, the title's or a map's, has other things under the same numbers; the buttons among its words are the interface's.
	const FSpriteAnimationSet Title = GameSheet();
	FClassicPen OfTitle(EReleaseId::PlayStation4Europe, {&Title, 3}, 0, Messages);
	OfTitle.SetDevice(Device);
	CHECK(DrawnBy(OfTitle, Title, Circle) == std::set<uint32>{});
	CHECK(DrawnBy(OfTitle, Game, Circle) == std::set<uint32>{7});

	// The keys of a control stand among the words whatever is played with, both of them where it has two.
	const auto PicturesIn = [&Pen](int32 Message)
	{
		FDisplayList List;
		SetupClassicViews(List);
		FClassicPen::FWords Words = Pen.Letter(Pen.Message(Message), ClassicViews::Interface, true);
		Pen.Draw(List, Words, 0.0f, 0.0f);
		const FDisplayFrame Frame = List.FinishFrame();
		std::vector<uint32> Found;
		for (const FDisplayView& View : Frame.Views())
		{
			for (const FDisplayItem& Item : View.Items)
			{
				if (const auto* Drawn = std::get_if<FSpriteDrawItem>(&Item)) { Found.push_back(Drawn->Picture); }
			}
		}
		return Found;
	};
	const std::size_t Cross = PadControl::Of(EPadButton::Cross);
	CHECK(PicturesIn(KeyLine::Of(Cross, false)) == std::vector<uint32>{8});
	CHECK(PicturesIn(KeyLine::Of(Cross, true)) == std::vector<uint32>{8, 8});
	// And the pad's buttons, as they are given.
	CHECK(PicturesIn(ButtonLine::Of(EPadButton::Circle)) == std::vector<uint32>{});
	FButtonSheets Moved = AsXbox;
	Moved.Pad = Moved.Device;
	Device.Follow(Moved);
	CHECK(PicturesIn(ButtonLine::Of(EPadButton::Circle)) == std::vector<uint32>{7});
	// Of the two buttons in the menus' words, which is which is as the player has it.
	CHECK(Pen.Message(0) == "nothing");
	CHECK(Pen.Message(PortLine::CrossTakes) == "@#(1)");
	const auto TakesBy = [&Pen] { return Pen.Button(100).Animation; };
	const int32 ByCircle = TakesBy();
	Device.SetCrossTakes(true);
	CHECK(TakesBy() != ByCircle);
	CHECK(TakesBy() == Pen.Button(1).Animation);
}

TEST_CASE("The keys are drawn as bound, each way of a stick by its own number", "[Interface][Input]")
{
	const FSpriteAnimationSet Game = GameSheet();
	FKeyBindings Keys;
	Keys.Give(PadControl::Of(EPadButton::Square), KeyNamed("LeftMouseButton"));
	const FButtonPictures Drawn = DrawKeys(Keys, Game, 6);
	CheckPage(Drawn);
	const auto Number = [&Drawn](int32 Asked) { return Drawn.ByNumber[static_cast<std::size_t>(Asked)]; };
	const auto Key = [&Drawn](std::size_t Control, std::size_t Each = 0) { return Drawn.ByControl[Control][Each]; };
	CHECK(0 <= Key(PadControl::Of(EPadButton::Square), 1));
	CHECK(Key(PadControl::Of(EPadButton::Triangle), 1) == -1);
	CHECK(Key(PadControl::Of(EPadButton::L3)) == -1);
	CHECK(Number(ButtonNumber::Square) == Key(PadControl::Of(EPadButton::Square)));
	CHECK(Number(ButtonNumber::TouchPad) == Key(PadControl::Of(EPadButton::TouchPad)));
	// The left stick and the directional pad up, down, left, right; the right stick left, right, up, down.
	for (int32 Way = 0; Way < 4; ++Way)
	{
		CHECK(Number(8 + Way) == Key(PadControl::LeftStickUp + static_cast<std::size_t>(Way)));
		CHECK(Number(24 + Way) == Key(PadControl::Of(EPadButton::Up) + static_cast<std::size_t>(Way)));
	}
	CHECK(Number(15) == Key(PadControl::RightStickLeft));
	CHECK(Number(16) == Key(PadControl::RightStickRight));
	CHECK(Number(17) == Key(PadControl::RightStickUp));
	CHECK(Number(18) == Key(PadControl::RightStickDown));
	for (const int32 Several : {12, 13, 14, 19, 20, 21, 28, 29, 30})
	{
		CHECK(0 <= Number(Several));
	}
}

TEST_CASE("The texts' icons are the buttons of what is played with, where the configuration and cross taking put them", "[Interface][Input]")
{
	const FSpriteAnimationSet Game = GameSheet();
	const FSpriteSheet Interface{&Game, 1}, Items{&Game, 2};
	const FButtonPictures Xbox = DrawPadButtons(EButtonStyle::Xbox, Game, 6), Keyed = DrawKeys({}, Game, 6);
	static constexpr uint32 XboxPage = 3, KeyPage = 4;
	constexpr std::size_t Takes = 100, Cancels = 101, Jumps = 107, Attacks = 106;
	const auto Shown = [](const FTextIcons& Icons, std::size_t Number)
	{
		const FTextIcons::FIcon& Icon = Icons.All()[Number];
		return std::pair(Icon.Sheet.Picture, Icon.Animation);
	};

	// The game's own, when the device is its own; the keyboard's list has the keys all the same.
	FButtonLayout Layout;
	FButtonSheets Sheets{.Keys = {&Keyed, KeyPage}};
	const FTextIcons Own(Interface, Items, Layout, Sheets);
	CHECK(Shown(Own, Takes) == std::pair(1u, 6));
	CHECK(Shown(Own, Cancels) == std::pair(1u, 12));
	const std::size_t Jump = PadControl::Of(EPadButton::Cross);
	CHECK(Shown(Own, static_cast<std::size_t>(KeyIcon(Jump, 1))) == std::pair(KeyPage, static_cast<int32>(Keyed.ByControl[Jump][1])));

	Sheets.Device = {&Xbox, XboxPage};
	const auto OfXbox = [&Xbox](int32 Number) { return std::pair(XboxPage, static_cast<int32>(Xbox.ByNumber[static_cast<std::size_t>(Number)])); };
	const FTextIcons Pad(Interface, Items, Layout, Sheets);
	CHECK(Shown(Pad, Takes) == OfXbox(ButtonNumber::Circle));
	CHECK(Shown(Pad, Jumps) == OfXbox(ButtonNumber::Cross));
	// A stick is the game's own on every pad.
	CHECK(Shown(Pad, ButtonNumber::LeftStick).first == 1);
	// A text goes on past a picture by how wide it is.
	CHECK(Pad.Places(EGameFont::A)[Takes].Width > 20.0f);

	Layout.Buttons[ButtonAction::Attack] = 1;
	Layout.Buttons[ButtonAction::Jump] = 2;
	Layout.bCrossTakes = true;
	const FTextIcons Changed(Interface, Items, Layout, Sheets);
	CHECK(Shown(Changed, Takes) == OfXbox(ButtonNumber::Cross));
	CHECK(Shown(Changed, Cancels) == OfXbox(ButtonNumber::Circle));
	CHECK(Shown(Changed, Attacks) == OfXbox(ButtonNumber::Cross));
	CHECK(Shown(Changed, Jumps) == OfXbox(ButtonNumber::Square));
	CHECK(Shown(Changed, ButtonNumber::Circle) == OfXbox(ButtonNumber::Circle));

	// Where the player has given the pad's buttons anew, each is shown that is pressed now; its list has them with a keyboard too.
	Sheets.Pad = Sheets.Device;
	Sheets.Buttons.Give(EPadButton::Cross, EPadButton::R3);
	const FTextIcons Given(Interface, Items, Layout, Sheets);
	CHECK(Shown(Given, Takes) == OfXbox(ButtonNumber::R3));
	CHECK(Shown(Given, Cancels) == OfXbox(ButtonNumber::Circle));
	Sheets.Device = Sheets.Keys;
	const FTextIcons WithKeys(Interface, Items, Layout, Sheets);
	CHECK(Shown(WithKeys, Takes) == std::pair(KeyPage, static_cast<int32>(Keyed.ByNumber[ButtonNumber::Cross])));
	CHECK(Shown(WithKeys, static_cast<std::size_t>(PadIcon(EPadButton::Cross))) == OfXbox(ButtonNumber::R3));
	CHECK(Shown(WithKeys, static_cast<std::size_t>(PadIcon(EPadButton::Up))) == std::pair(1u, 30));
}
