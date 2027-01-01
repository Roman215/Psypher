#include "Input/ButtonStyle.h"
#include "Input/KeyBindings.h"

#include <catch_amalgamated.hpp>

#include <set>
#include <string_view>

using namespace Psypher;

TEST_CASE("Each key has a name and a picture's words of its own", "[Input]")
{
	std::set<std::string_view> Names, Labels;
	for (FKeyNumber Key = 1; Key < KeyNumbersEnd(); ++Key)
	{
		CAPTURE(KeyName(Key));
		CHECK(Names.insert(KeyName(Key)).second);
		CHECK_FALSE(KeyLabel(Key).empty());
		CHECK(KeyNamed(KeyName(Key)) == Key);
		Labels.insert(KeyLabel(Key));
	}
	CHECK(KeyNamed("Gamepad_FaceButton_Bottom") == NoKey);
	CHECK(KeyNamed("") == NoKey);
	// Files keep the numbers: those there are stay where they are.
	CHECK(KeyName(1) == "A");
	CHECK(KeyNamed("Z") == 26);
}

TEST_CASE("A key given to a control is its first; what it took the key from is never left without one", "[Input]")
{
	const auto Key = [](std::string_view Name)
	{
		const FKeyNumber Number = KeyNamed(Name);
		REQUIRE(Number != NoKey);
		return Number;
	};
	using FOwn = std::array<FKeyNumber, 2>;
	const std::size_t Circle = PadControl::Of(EPadButton::Circle), Square = PadControl::Of(EPadButton::Square);
	const FKeyBindings Usual;
	CHECK(Usual.Fits());
	REQUIRE(Usual.Keys[Circle] == FOwn{Key("K"), Key("BackSpace")});
	REQUIRE(Usual.Keys[Square] == FOwn{Key("J"), NoKey});

	// One nobody has: beside the only one, or in the second's place.
	FKeyBindings Keys;
	Keys.Give(Square, Key("Z"));
	CHECK(Keys.Keys[Square] == FOwn{Key("Z"), Key("J")});
	Keys.Give(Square, Key("X"));
	CHECK(Keys.Keys[Square] == FOwn{Key("X"), Key("Z")});
	// Its own again: the second comes first, the first stays.
	Keys.Give(Square, Key("Z"));
	CHECK(Keys.Keys[Square] == FOwn{Key("Z"), Key("X")});
	Keys.Give(Square, Key("Z"));
	CHECK(Keys.Keys[Square] == FOwn{Key("Z"), Key("X")});
	Keys.Give(Square, NoKey);
	CHECK(Keys.Keys[Square] == FOwn{Key("Z"), Key("X")});
	// One of two of another's: that keeps its other.
	Keys.Give(Square, Key("K"));
	CHECK(Keys.Keys[Square] == FOwn{Key("K"), Key("Z")});
	CHECK(Keys.Keys[Circle] == FOwn{Key("BackSpace"), NoKey});
	// Another's only one: it takes what this gives up.
	Keys.Give(Square, Key("BackSpace"));
	CHECK(Keys.Keys[Square] == FOwn{Key("BackSpace"), Key("K")});
	CHECK(Keys.Keys[Circle] == FOwn{Key("Z"), NoKey});
	CHECK(Keys.Fits());
	// Between two with one each, they change places.
	FKeyBindings Other;
	Other.Give(PadControl::LeftStickUp, Key("S"));
	CHECK(Other.Keys[PadControl::LeftStickUp] == FOwn{Key("S"), NoKey});
	CHECK(Other.Keys[PadControl::LeftStickDown] == FOwn{Key("W"), NoKey});
	CHECK(Other.Fits());

	// What does not fit: a key at two, one there is not, a control left with none.
	FKeyBindings Twice, Past, Without;
	Twice.Keys[Square][1] = Key("K");
	Past.Keys[Square][1] = KeyNumbersEnd();
	Without.Keys[Square] = {};
	CHECK_FALSE(Twice.Fits());
	CHECK_FALSE(Past.Fits());
	CHECK_FALSE(Without.Fits());
}

TEST_CASE("Enter goes with the button that takes and the backspace with the one that cancels, unless the player gave either away", "[Input]")
{
	using FOwn = std::array<FKeyNumber, 2>;
	const std::size_t Circle = PadControl::Of(EPadButton::Circle), Cross = PadControl::Of(EPadButton::Cross);
	const FKeyNumber K = KeyNamed("K"), Space = KeyNamed("SpaceBar"), Enter = KeyNamed("Enter"), Back = KeyNamed("BackSpace");
	FKeyBindings Keys;
	for (int32 Time = 0; Time < 2; ++Time)
	{
		Keys.LetEnterTake(true);
		CHECK(Keys == FKeyBindings::Usual());
		CHECK(Keys.Keys[Cross] == FOwn{Space, Enter});
		CHECK(Keys.Keys[Circle] == FOwn{K, Back});
	}
	for (int32 Time = 0; Time < 2; ++Time)
	{
		Keys.LetEnterTake(false);
		CHECK(Keys.Keys[Cross] == FOwn{Space, Back});
		CHECK(Keys.Keys[Circle] == FOwn{K, Enter});
		CHECK(Keys.Fits());
	}
	Keys.Give(PadControl::Of(EPadButton::Square), Enter);
	const FKeyBindings Given = Keys;
	Keys.LetEnterTake(true);
	CHECK(Keys == Given);
}

TEST_CASE("The keys held are the pad's buttons and its sticks pushed all the way", "[Input]")
{
	const FKeyBindings Keys;
	const auto Held = [&Keys](std::initializer_list<std::string_view> Names)
	{
		FPadState Pad;
		for (const std::string_view Name : Names)
		{
			Keys.Hold(KeyNamed(Name), Pad);
		}
		return Pad;
	};
	CHECK(Held({"J", "LeftShift"}).Held(EPadButton::Square));
	CHECK(Held({"J", "LeftShift"}).Held(EPadButton::R1));
	CHECK(Held({"Up"}).Held(EPadButton::Up));
	CHECK(Held({"W"}).Axis(EPadAxis::LeftY) == -1.0f);
	CHECK(Held({"S"}).Axis(EPadAxis::LeftY) == 1.0f);
	CHECK(Held({"A"}).Axis(EPadAxis::LeftX) == -1.0f);
	CHECK(Held({"D"}).Axis(EPadAxis::LeftX) == 1.0f);
	CHECK(Held({"A", "D"}).Axis(EPadAxis::LeftX) == 0.0f);
	CHECK(Held({"T"}).Axis(EPadAxis::RightY) == -1.0f);
	CHECK(Held({"H"}).Axis(EPadAxis::RightX) == 1.0f);
	CHECK(Held({"F8", "Nothing"}).Buttons.none());
}

TEST_CASE("A pad's family is told by its driver's name", "[Input]")
{
	CHECK(StyleOfPad("DualSense Wireless Controller") == EButtonStyle::PlayStation);
	CHECK(StyleOfPad("PS4Controller") == EButtonStyle::PlayStation);
	CHECK(StyleOfPad("Nintendo Switch Pro Controller") == EButtonStyle::Nintendo);
	CHECK(StyleOfPad("XInputController") == EButtonStyle::Xbox);
	CHECK(StyleOfPad("") == EButtonStyle::Xbox);
}
