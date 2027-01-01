#include "Formats/BookScript.h"

#include <algorithm>
#include <array>
#include <string_view>

namespace Psypher
{
	namespace
	{
		constexpr std::array<uint8, 3> ByteOrderMark = {0xEF, 0xBB, 0xBF};
		constexpr std::string_view PageBegin = "PAGE_BEGIN";
		constexpr std::string_view ListExcluded = "Sample.txt";

		constexpr uint8 Tab = 9;
		constexpr uint8 LineFeed = 10;
		constexpr uint8 CarriageReturn = 13;
		constexpr uint8 Space = 32;

		/** The script as the game holds it: the file's bytes up to the first zero byte, and zeros past them. */
		class FScriptText
		{
		public:
			explicit FScriptText(std::span<const uint8> Bytes)
				: Text(Bytes.begin(), std::find(Bytes.begin(), Bytes.end(), uint8{0}))
			{
			}

			uint8 Peek(std::size_t Ahead = 0) const
			{
				return At + Ahead < Text.size() ? Text[At + Ahead] : 0;
			}

			uint8 Next()
			{
				const uint8 Value = Peek();
				++At;
				return Value;
			}

			void Skip(std::size_t Count)
			{
				At += Count;
			}

		private:
			std::span<const uint8> Text;
			std::size_t At = 0;
		};

		// The game reads on past the text's end when an argument list is never closed; no file of either release does.
		FError Overrun()
		{
			return MakeError("book script: an argument list runs past the script's end");
		}

		/** A command's arguments up to its `)`: split at commas, blanks dropped, `//` comments skipped to their lines' ends. */
		TResult<bool> ReadArguments(FScriptText& Text, std::vector<std::string>& Arguments)
		{
			std::string Word;
			while (true)
			{
				uint8 Value = 0;
				if (Text.Peek() == '/' && Text.Peek(1) == '/')
				{
					Text.Skip(2);
					do
					{
						Value = Text.Next();
					} while (Value != 0 && Value != LineFeed);
				}
				else
				{
					Value = Text.Next();
				}

				if (Value > ',')
				{
					Word.push_back(static_cast<char>(Value));
				}
				else if (Value == 0)
				{
					return Overrun();
				}
				else if (Value == Tab || Value == LineFeed || Value == CarriageReturn || Value == Space)
				{
					continue;
				}
				else if (Value == ')' || Value == ',')
				{
					Arguments.push_back(std::move(Word));
					Word.clear();
					if (Value == ')')
					{
						return true;
					}
				}
				else
				{
					Word.push_back(static_cast<char>(Value));
				}
			}
		}

		/** `TEXT` and `TITLE`: everything to the matching `)` as one argument. The first line break is dropped, which
		 * the files' authors relied on to start a text on the line after its `(`. */
		TResult<bool> ReadWholeArgument(FScriptText& Text, std::vector<std::string>& Arguments)
		{
			std::string Word;
			int32 Depth = 0;
			bool bFirstBreak = true;
			while (true)
			{
				const uint8 Value = Text.Next();
				if (Value == 0)
				{
					return Overrun();
				}
				if (Value == Tab || Value == CarriageReturn)
				{
					continue;
				}
				if (Value == LineFeed && bFirstBreak)
				{
					bFirstBreak = false;
					continue;
				}
				if (Value == '(')
				{
					++Depth;
				}
				else if (Value == ')')
				{
					if (Depth < 1)
					{
						Arguments.push_back(std::move(Word));
						return true;
					}
					--Depth;
				}
				Word.push_back(static_cast<char>(Value));
			}
		}

		/**
		 * One command after its `@`, to the end of its line or a `;`. Once its arguments are read the rest of the line
		 * is a comment, but for what the game still reads there: a comma or parenthesis adds what came before it as an
		 * argument, and after an `@` the command is named by what the line holds since its last argument. True when the
		 * command ended the script.
		 */
		TResult<bool> ReadCommand(FScriptText& Text, std::vector<FBookCommand>& Commands)
		{
			FBookCommand Command;
			std::string Word;
			bool bNamed = false;
			while (true)
			{
				const uint8 Value = Text.Next();
				if (Value == 0 || Value == LineFeed || Value == ';')
				{
					if (!bNamed)
					{
						Command.Name = std::move(Word);
					}
					Commands.push_back(std::move(Command));
					return Value == 0;
				}
				if (Value == Tab || Value == CarriageReturn || Value == Space)
				{
					continue;
				}
				if (Value == '(')
				{
					Command.Name = Word;
					const bool bWhole = Command.Name == "TEXT" || Command.Name == "TITLE";
					const TResult<bool> Read =
						bWhole ? ReadWholeArgument(Text, Command.Arguments) : ReadArguments(Text, Command.Arguments);
					if (!Read)
					{
						return Read.Error();
					}
					Word.clear();
					bNamed = true;
				}
				else if (Value == ')' || Value == ',')
				{
					Command.Arguments.push_back(std::move(Word));
					Word.clear();
					bNamed = true;
				}
				else if (Value == '@')
				{
					bNamed = false;
				}
				else
				{
					Word.push_back(static_cast<char>(Value));
				}
			}
		}

		std::span<const uint8> WithoutByteOrderMark(std::span<const uint8> Bytes)
		{
			const bool bMarked =
				Bytes.size() >= ByteOrderMark.size() && std::equal(ByteOrderMark.begin(), ByteOrderMark.end(), Bytes.begin());
			return bMarked ? Bytes.subspan(ByteOrderMark.size()) : Bytes;
		}
	}

	TResult<FBookScript> ReadBookScript(std::span<const uint8> Bytes)
	{
		FScriptText Text(WithoutByteOrderMark(Bytes));
		FBookScript Script;
		bool bComment = false;
		int32 Slashes = 0;
		while (true)
		{
			const uint8 Value = Text.Next();
			if (Value == '/')
			{
				bComment = bComment || Slashes >= 1;
				++Slashes;
				continue;
			}
			Slashes = 0;
			if (Value == 0)
			{
				break;
			}
			if (Value == LineFeed)
			{
				bComment = false;
			}
			else if (Value == '@' && !bComment)
			{
				const TResult<bool> Ended = ReadCommand(Text, Script.Commands);
				if (!Ended)
				{
					return Ended.Error();
				}
				if (*Ended)
				{
					break;
				}
			}
		}

		for (std::size_t Index = 0; Index < Script.Commands.size(); ++Index)
		{
			if (Script.Commands[Index].Name == PageBegin)
			{
				Script.Pages.push_back(Index);
			}
		}
		return Script;
	}

	std::vector<std::string> ReadBookshelfList(std::span<const uint8> Bytes)
	{
		std::vector<std::string> Names;
		std::string Name;
		for (const uint8 Value : Bytes)
		{
			if (Value == 0)
			{
				break;
			}
			if (Value == 0xEF || Value == 0xBB || Value == 0xBF || Value == '{' || Value == '}' || Value == CarriageReturn)
			{
				continue;
			}
			if (Value == LineFeed)
			{
				if (Name != ListExcluded)
				{
					Names.push_back(Name);
				}
				Name.clear();
			}
			else
			{
				Name.push_back(static_cast<char>(Value));
			}
		}
		return Names;
	}
}
