#include "Text/PortLines.h"

#include "Presentation/Interface/TextIcons.h"
#include "Text/Data/PortLineData.h"

#include <map>
#include <string>
#include <vector>

namespace Psypher
{
	static_assert(std::size(PortLineData::Lines) == PortLine::End - PortLine::First);

	namespace
	{
		std::string Picture(int32 Icon) { return "@#(" + std::to_string(Icon) + ")"; }

		std::vector<std::string> WriteKeyLines()
		{
			std::vector<std::string> Lines;
			for (std::size_t Control = 0; Control < PadControl::Count; ++Control)
			{
				Lines.push_back(Picture(Presentation::KeyIcon(Control, 0)));
				Lines.push_back(Lines.back() + " " + Picture(Presentation::KeyIcon(Control, 1)));
			}
			return Lines;
		}

		std::vector<std::string> WriteButtonLines()
		{
			std::vector<std::string> Lines;
			for (std::size_t Button = 0; Button < FPadButtons::Count; ++Button)
			{
				Lines.push_back(Picture(Presentation::PadIcon(static_cast<EPadButton>(Button))));
			}
			return Lines;
		}

		/** The words that were given, by their lines and the other way round. */
		struct FGivenWords
		{
			std::map<std::string, int32, std::less<>> Lines;
			std::vector<const std::string*> Words;
		};
		FGivenWords& Given()
		{
			thread_local FGivenWords All;
			return All;
		}

		/** The words of a number, a size or a date, written as they are first asked for and there from then on. */
		std::string_view NumberWords(int32 Line)
		{
			if (Line < NumberLine::First) { return *Given().Words[static_cast<std::size_t>(Line - GivenLine::First)]; }
			thread_local std::map<int32, std::string> Written;
			std::string& Words = Written[Line];
			if (Words.empty())
			{
				if (Line < SizeLine::First) { return Words = std::to_string(Line - NumberLine::First); }
				if (Line < DateLine::First)
				{
					const FWindowSize Size = SizeLine::SizeOf(Line);
					return Words = std::to_string(Size.Width) + " x " + std::to_string(Size.Height);
				}
				const FSaveDate Date = DateLine::DateOf(Line);
				const auto Two = [](int32 Figure) { return (Figure < 10 ? "0" : "") + std::to_string(Figure); };
				Words = std::to_string(Date.Year) + "-" + Two(Date.Month) + "-" + Two(Date.Day) + "  " + Two(Date.Hour) + ":" + Two(Date.Minute);
			}
			return Words;
		}
	}

	int32 GivenLine::Of(std::string_view Words)
	{
		FGivenWords& All = Given();
		const auto Found = All.Lines.find(Words);
		if (Found != All.Lines.end()) { return Found->second; }
		const auto Added = All.Lines.emplace(Words, First + static_cast<int32>(All.Words.size() % (Most + 1))).first;
		if (All.Words.size() <= Most) { All.Words.push_back(&Added->first); }
		return Added->second;
	}

	std::string_view PortLineIn(ELanguage Language, int32 Line)
	{
		if (KeyLine::First <= Line && Line < KeyLine::End)
		{
			static const std::vector<std::string> Keys = WriteKeyLines();
			return Keys[static_cast<std::size_t>(Line - KeyLine::First)];
		}
		if (ButtonLine::First <= Line && Line < ButtonLine::End)
		{
			static const std::vector<std::string> Buttons = WriteButtonLines();
			return Buttons[static_cast<std::size_t>(Line - ButtonLine::First)];
		}
		if (GivenLine::First <= Line)
		{
			return NumberWords(Line);
		}
		return PortLine::First <= Line && Line < PortLine::End
			? PortLineData::Lines[Line - PortLine::First][static_cast<std::size_t>(Language)] : std::string_view();
	}
}
