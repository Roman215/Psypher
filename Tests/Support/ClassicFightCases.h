#pragma once

#include <array>
#include <string_view>

namespace Psypher::Tests
{
	/**
	 * Two of Classic's Gwendolyn against each other: their scripts, the options' words, how far apart they stand, their
	 * levels of life and strength, what comes to ail whom ("30:1:0:2": before step 30 the second is poisoned in the second
	 * degree), and the digest of the original's own run of it.
	 */
	struct FClassicFightCase
	{
		std::string_view Name;
		std::string_view First;
		std::string_view Second;
		std::string_view Words;
		float Apart;
		std::array<int, 2> Levels;
		std::string_view Ails;
		std::string_view Digest;
	};

	inline constexpr std::array ClassicFightCases = {
		FClassicFightCase{"a row of blows", "20 3:S 5 3:S 5 3:S 5 3:S 5 3:S 5 3:S 5 3:S 5 3:S 5 3:S 160",
			"90", "", 90.0f, {0, 0}, "", "afc4578166b4329a"},
		FClassicFightCase{"a row of blows taken", "90",
			"20 3:S+L 5 3:S 5 3:S 5 3:S 5 3:S 5 3:S 5 3:S 5 3:S 5 3:S 160", "", 90.0f, {0, 0}, "", "65105ed1c608f399"},
		FClassicFightCase{"blows on a guard", "20 3:S 6 3:S 6 3:S 6 3:S 6 3:S 6 3:S 6 3:S 6 3:S 6 3:S 200",
			"10 3:L 5 200:S", "", 90.0f, {0, 0}, "", "51710f565bcb2602"},
		FClassicFightCase{"upward", "20 5:U 3:U+S 80:U 20 3:S 10 3:U+S 80 60",
			"60", "", 70.0f, {0, 0}, "", "16d9f943c7e20e72"},
		FClassicFightCase{"low", "20 20:D 3:D+S 100:D 20 20:D 3:D+S 100 20:D 3:D+S 100",
			"60", "", 80.0f, {0, 0}, "", "f379856d813556f1"},
		FClassicFightCase{"dives", "20 3:X 22 3:X 20 3:S+D 100 3:X 22 3:X 50 3:S+R 100 60",
			"60", "", 100.0f, {0, 0}, "", "556646708e5c6215"},
		FClassicFightCase{"run into each other", "300:R",
			"300:L", "", 200.0f, {0, 0}, "", "cb12ed3403760702"},
		FClassicFightCase{"chance 1 and 2", "#1:1500",
			"#2:1500", "", 120.0f, {0, 0}, "", "0b2f91383cea85bb"},
		FClassicFightCase{"chance 3 and 4, near", "#3:1500",
			"#4:1500", "", 60.0f, {0, 0}, "", "7056b9b5ea0aa1fd"},
		FClassicFightCase{"chance 5 and 6, levels", "#5:1500",
			"#6:1500", "", 200.0f, {3, 5}, "", "4639de6c367ea8c2"},
		FClassicFightCase{"chance 7 and 8, plain", "#7:1500",
			"#8:1500", "1a8=0", 60.0f, {0, 0}, "", "45abd50adaea171a"},
		FClassicFightCase{"chance 9 and 10, short flashes", "#9:1500",
			"#10:1500", "1ae=0", 90.0f, {0, 0}, "", "ebf15e14dd0316b3"},
		FClassicFightCase{"chance 21 and 22, the other strong", "#21:1500",
			"#22:1500", "", 60.0f, {0, 9}, "", "773b1ccbbe0f283e"},
		FClassicFightCase{"chance 23 and 24, the other weak", "#23:1500",
			"#24:1500", "", 40.0f, {9, 0}, "", "31a91c66fe35f7ab"},
		FClassicFightCase{"chance 25 and 26, they stand through", "#25:1500",
			"#26:1500", "1ac=0", 80.0f, {0, 0}, "", "6ce6eb7b00371442"},
		FClassicFightCase{"chance 27 and 28, strikers unshaken", "#27:1500",
			"#28:1500", "1ad=0", 80.0f, {0, 0}, "", "731e1f46df024a54"},
		FClassicFightCase{"poison and flame", "400",
			"400", "", 200.0f, {0, 0}, "30:1:0:2 30:0:0:3", "97a13f77b526cae6"},
		FClassicFightCase{"frozen, both", "20 200 3:X 5 3:S 5 3:X 300",
			"600", "", 200.0f, {0, 0}, "30:1:1:1 30:0:1:1", "7f3b4a89b0aee818"},
		FClassicFightCase{"aflame, both", "20 60:R 60:L 3:X 60 300",
			"600", "", 200.0f, {0, 0}, "30:1:2:1 30:0:2:1", "b0df6a524d091b01"},
		FClassicFightCase{"frogs", "20 60:R 60:L 3:X 60 3:S 100 3:X 50 3:S+R 300",
			"600", "", 200.0f, {0, 0}, "30:1:3:1 30:0:3:2", "67c460d1f699febb"},
		FClassicFightCase{"paralysed, both", "20 60:R 3:S 60:L 3:X 60 300",
			"600", "", 200.0f, {0, 0}, "30:1:4:1 30:0:4:1", "0f916b1bc5a350b6"},
		FClassicFightCase{"dizzy, both", "20 60:R 3:S 60:L 3:X 60 300",
			"600", "", 200.0f, {0, 0}, "30:1:5:1 30:0:5:2", "6da72e178b5d9602"},
		FClassicFightCase{"cursed, the other", "20 60:R 3:S 60:L 3:X 60 300",
			"600", "", 200.0f, {0, 0}, "30:1:6:1", "7c250366481cd8e0"},
		FClassicFightCase{"cursed", "20 60:R 3:S 60:L 3:X 60 300",
			"600", "", 200.0f, {0, 0}, "30:0:6:1", "759739e7f6724cc8"},
		FClassicFightCase{"struck frozen", "20 3:S 5 3:S 5 3:S 5 3:S 200",
			"600", "", 90.0f, {0, 0}, "10:1:1:2", "fe43dee1ee08a305"},
		FClassicFightCase{"the other paralysed", "20 60:R 3:S 5 3:S 5 3:S 5 3:S 30 3:S 5 3:S 200",
			"600", "", 90.0f, {0, 0}, "30:1:4:2", "60fb21683a78e0b3"},
		FClassicFightCase{"paralysed, struck", "600",
			"20 60:L 3:S 5 3:S 5 3:S 5 3:S 30 3:S 5 3:S 200", "", 90.0f, {0, 0}, "30:0:4:1 100:1:4:1", "1121863d21049ab9"},
		FClassicFightCase{"chance 31 and 32, frogs and paralysis", "#31:1500",
			"#32:1500", "", 60.0f, {0, 0}, "30:1:3:1 200:0:3:3 900:1:4:1 950:0:4:1", "4d7773bf5f2012df"},
		FClassicFightCase{"chance 33 and 34, ice, fire, poison, dizzy", "#33:1500",
			"#34:1500", "", 60.0f, {0, 0}, "60:0:1:1 60:1:2:2 400:1:1:2 700:0:0:3 900:1:5:1 1100:0:5:2", "393bd7e973f975c1"},
		FClassicFightCase{"chance 35 and 36, frogs and flames", "#35:1500",
			"#36:1500", "", 60.0f, {4, 0}, "100:0:3:1 100:1:3:2 600:0:1:1 800:1:4:3 1000:0:2:3", "ad1b1a9a4d0e923f"},
		FClassicFightCase{"chance 37 and 38, paralysed, cursed", "#37:1500",
			"#38:1500", "", 60.0f, {6, 0}, "100:1:4:3 100:0:4:3 500:0:6:1 700:1:1:3 1000:1:0:1", "8beaec87a26f1491"},
		FClassicFightCase{"chance 41 and 42, small frogs", "#41:1500",
			"#42:1500", "", 60.0f, {9, 3}, "150:1:3:2 400:1:3:0 600:0:3:3 900:0:3:1 1200:1:2:1", "0a1786e362e85dae"},
		FClassicFightCase{"chance 43 and 44, paralysed, dizzy", "#43:1500",
			"#44:1500", "", 50.0f, {2, 9}, "200:1:4:2 700:0:4:2 900:0:5:3 900:1:5:3", "f60499853c745161"},
		FClassicFightCase{"chance 45 and 46, ice, frogs, poison", "#45:1500",
			"#46:1500", "", 50.0f, {9, 2}, "200:1:1:3 200:0:2:3 700:1:0:1 900:0:3:2 1000:0:1:1", "c41c570830927512"},
	};
}
