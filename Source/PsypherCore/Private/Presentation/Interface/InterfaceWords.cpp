#include "Presentation/Interface/TextWidget.h"

#include <iterator>

namespace Psypher::Presentation
{
	namespace
	{
		/** The lines that name the words, and those they are replaced by. */
		constexpr std::size_t FirstWord = 0, WordCount = 21, FirstMeaning = 21;
		/** The actions `$$(n)` asks for, and the lines that tell a button of two together or one held by its number. */
		constexpr EPadAction AskedActions[] = {EPadAction::PowerUp, EPadAction::Absorb, EPadAction::Release};
		constexpr int32 FirstTold = 8, LastTold = 24, ToldByNone = 21;
		constexpr std::size_t FirstTelling = 43;

		std::string_view Telling(const FInterfaceArtwork& Artwork, int32 Button)
		{
			if (Button < FirstTold || LastTold < Button || Button == ToldByNone)
			{
				return {};
			}
			// The touch pad alone is told by no line of these.
			return Artwork.Line(FirstTelling + static_cast<std::size_t>(Button - FirstTold - (ToldByNone < Button ? 1 : 0)));
		}

		/** What the word at a place of a text is replaced by; nothing where there is none. Length is the word's. */
		std::string_view Meaning(std::string_view Rest, const FInterfaceArtwork& Artwork, std::size_t& Length)
		{
			if (Rest.starts_with("##("))
			{
				for (std::size_t Word = 0; Word < WordCount; ++Word)
				{
					const std::string_view Name = Artwork.Line(FirstWord + Word);
					if (!Name.empty() && Rest.starts_with(Name))
					{
						Length = Name.size();
						return Artwork.Line(FirstMeaning + Word);
					}
				}
			}
			if (Rest.starts_with("$$(") && 5 <= Rest.size() && Rest[4] == ')')
			{
				const std::size_t Asked = static_cast<std::size_t>(Rest[3] - '0');
				if (Asked < std::size(AskedActions))
				{
					Length = 5;
					return Telling(Artwork, Artwork.Layout.Button(AskedActions[Asked]));
				}
			}
			return {};
		}
	}

	std::string ReplaceWords(std::string_view Text, const FInterfaceArtwork& Artwork)
	{
		std::string Replaced(Text);
		// A meaning may hold words of its own, which are read in their turn; a word that led back to itself would not end.
		int32 Left = 64;
		for (std::size_t At = 0; At < Replaced.size() && 0 < Left;)
		{
			std::size_t Length = 0;
			const std::string_view Meant = Meaning(std::string_view(Replaced).substr(At), Artwork, Length);
			if (Meant.empty())
			{
				++At;
				continue;
			}
			Replaced.replace(At, Length, Meant);
			--Left;
		}
		return Replaced;
	}
}
