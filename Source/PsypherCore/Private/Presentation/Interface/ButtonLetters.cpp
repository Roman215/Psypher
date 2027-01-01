#include "Presentation/Interface/ButtonLetters.h"

#include "Foundation/Types.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <string_view>

namespace Psypher::Presentation
{
	namespace
	{
		/**
		 * A letter's strokes, a space between them: each point two digits, across and down, in twelfths of a capital's height
		 * (from ten on a, b, c and so on), with a ~ before one that is a corner to go round.
		 */
		struct FDrawn
		{
			char Letter;
			std::string_view Strokes;
		};

		constexpr FDrawn Drawn[] = {
			{'A', "0c408c 1878"}, {'B', "0c00~70~7606 06~86~8c0c"}, {'C', "83~80~00~0c~8c89"}, {'D', "00~80~8c0c00"},
			{'E', "70000c7c 0666"}, {'F', "70000c 0666"}, {'G', "83~80~00~0c~8c8757"}, {'H', "000c 808c 0686"}, {'I', "000c"},
			{'J', "60~6c~0c08"}, {'K', "000c 8007 258c"}, {'L', "000c7c"}, {'M', "0c0058a0ac"}, {'N', "0c008c80"},
			{'O', "06~00~80~8c~0c06"}, {'P', "0c00~80~8707"}, {'Q', "06~00~80~8c~0c06 598d"}, {'R', "0c00~80~8606 468c"},
			{'S', "82~80~00~06~86~8c~0c0a"}, {'T', "0080 404c"}, {'U', "00~0c~8c80"}, {'V', "004c80"}, {'W', "003c629cc0"},
			{'X', "008c 800c"}, {'Y', "004680 464c"}, {'Z', "00800c8c"},
			{'0', "06~00~70~7c~0c06"}, {'1', "03303c"}, {'2', "03~00~70~750c7c"}, {'3', "02~00~70~7636 36~76~7c~0c0a"},
			{'4', "5c500888"}, {'5', "700005~75~7c~0c0a"}, {'6', "72~70~00~0c~7c~75~0508"}, {'7', "00702c"},
			{'8', "36~06~00~70~7636 36~06~0c~7c~7636"}, {'9', "0a~0c~7c~70~00~07~7774"},
			{'+', "3339 0666"}, {'-', "0656"}, {'*', "3339 0468 6408"}, {'/', "0c60"}, {'\\', "006c"}, {'.', "0c0c"}, {',', "1b0e"},
			{';', "1515 1b0e"}, {':', "0505 0b0b"}, {'\'', "0003"}, {'`', "0023"}, {'=', "0474 0878"}, {'[', "30000c3c"},
			{']', "00303c0c"}, {'!', "0008 0c0c"}, {'?', "03~00~70~76~3639 3c3c"},
			{'u', "404c 044084"}, {'d', "404c 084c88"}, {'l', "06c6 42064a"}, {'r', "06c6 82c68a"}, {' ', "0c0c"}};

		constexpr float Capital = 12.0f;
		/** How far from its corner a stroke leaves its way to go round, and the straight pieces of the round. */
		constexpr float Round = 4.0f;
		constexpr int32 RoundPieces = 6;

		struct FCorner
		{
			float X = 0.0f, Y = 0.0f;
			bool bRound = false;
		};

		std::vector<std::array<float, 2>> Follow(std::string_view Told)
		{
			const auto Digit = [](char Letter) { return static_cast<float>(Letter <= '9' ? Letter - '0' : Letter - 'a' + 10); };
			std::vector<FCorner> Corners;
			while (!Told.empty())
			{
				const bool bRound = Told.front() == '~';
				Told.remove_prefix(bRound ? 1 : 0);
				Corners.push_back({Digit(Told[0]), Digit(Told[1]), bRound});
				Told.remove_prefix(2);
			}
			std::vector<std::array<float, 2>> Points;
			const auto Add = [&Points](float X, float Y) { Points.push_back({X / Capital, Y / Capital}); };
			for (std::size_t Each = 0; Each < Corners.size(); ++Each)
			{
				const FCorner& Here = Corners[Each];
				if (!Here.bRound)
				{
					Add(Here.X, Here.Y);
					continue;
				}
				const FCorner &Before = Corners[Each - 1], &After = Corners[Each + 1];
				// Two corners beside each other share the way between them.
				const auto Reach = [&Here](const FCorner& Other)
				{
					return std::hypot(Other.X - Here.X, Other.Y - Here.Y) * (Other.bRound ? 0.5f : 1.0f);
				};
				const float Off = std::min({Round, Reach(Before), Reach(After)});
				const auto Toward = [&Here, Off](const FCorner& Other)
				{
					const float Share = Off / std::hypot(Other.X - Here.X, Other.Y - Here.Y);
					return std::array{Here.X + (Other.X - Here.X) * Share, Here.Y + (Other.Y - Here.Y) * Share};
				};
				const std::array<float, 2> From = Toward(Before), Onto = Toward(After);
				// Nearer a circle than the corner's own curve, which would cut it short.
				constexpr float Pull = 0.5523f;
				for (int32 Piece = 0; Piece <= RoundPieces; ++Piece)
				{
					const float T = static_cast<float>(Piece) / static_cast<float>(RoundPieces), S = 1.0f - T;
					const auto Along = [&](float A, float Corner, float B)
					{
						const float First = A + (Corner - A) * Pull, Second = B + (Corner - B) * Pull;
						return S * S * S * A + 3.0f * S * S * T * First + 3.0f * S * T * T * Second + T * T * T * B;
					};
					Add(Along(From[0], Here.X, Onto[0]), Along(From[1], Here.Y, Onto[1]));
				}
			}
			return Points;
		}

		FButtonLetter Read(const FDrawn& Letter)
		{
			FButtonLetter Made;
			constexpr float SpaceWidth = 3.0f / Capital;
			if (Letter.Letter == ' ')
			{
				Made.Width = SpaceWidth;
				return Made;
			}
			for (std::string_view Left = Letter.Strokes; !Left.empty();)
			{
				const std::size_t End = std::min(Left.find(' '), Left.size());
				Made.Strokes.push_back(Follow(Left.substr(0, End)));
				Left.remove_prefix(std::min(End + 1, Left.size()));
				for (const std::array<float, 2>& Point : Made.Strokes.back())
				{
					Made.Width = std::max(Made.Width, Point[0]);
				}
			}
			return Made;
		}
	}

	const FButtonLetter& ButtonLetter(char Letter)
	{
		static const std::map<char, FButtonLetter> Letters = []
		{
			std::map<char, FButtonLetter> Made;
			for (const FDrawn& Each : Drawn)
			{
				Made.emplace(Each.Letter, Read(Each));
			}
			return Made;
		}();
		const auto Found = Letters.find(Letter);
		return (Found != Letters.end() ? Found : Letters.find('?'))->second;
	}
}
