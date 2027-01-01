#include "Formats/BookPages.h"

#include <algorithm>
#include <charconv>
#include <optional>
#include <string_view>

namespace Psypher
{
	namespace
	{
		/** A file of the books' art as it is named in the game's: in the interface's folder unless it has one, with what tells
		 * its kind before its name and the ending of that kind. */
		std::string ArtFile(std::string_view Named, std::string_view Before, std::string_view Ending)
		{
			const std::size_t Folder = Named.find_last_of('/');
			const std::string_view Path = Folder == std::string_view::npos ? "GUI/" : Named.substr(0, Folder + 1);
			const std::string_view Name = Folder == std::string_view::npos ? Named : Named.substr(Folder + 1);
			return std::string(Path) + std::string(Before) + std::string(Name.substr(0, Name.find_last_of('.'))) + std::string(Ending);
		}

		/** The commands read one after another into a page. */
		class FPageReader
		{
		public:
			FPageReader(FBookPages& InBook, const FBookLetters& InLetters) : Letters(InLetters), Book(InBook) {}

			std::optional<FError> Read(const FBookCommand& Command);
			FBookPage Page;
			FBookLetters Letters;

		private:
			FBookFrame& Frame()
			{
				const std::size_t Needed = static_cast<std::size_t>(Current) + 1;
				if (Page.Frames.size() < Needed)
				{
					Page.Frames.resize(Needed, {0, {}});
				}
				return Page.Frames[static_cast<std::size_t>(Current)];
			}
			FBookPart& Part(FBookPart::EKind Kind)
			{
				FBookPart& Made = Page.Parts.emplace_back();
				Made.Kind = Kind;
				Made.Frame = Current;
				return Made;
			}

			FBookPages& Book;
			int32 Current = 0;
			bool bInFrame = false;
		};

		std::optional<int32> Number(const FBookCommand& Command, std::size_t At)
		{
			int32 Value = 0;
			if (Command.Arguments.size() <= At)
			{
				return std::nullopt;
			}
			const std::string& Written = Command.Arguments[At];
			const auto [End, Wrong] = std::from_chars(Written.data(), Written.data() + Written.size(), Value);
			return Wrong == std::errc() && End != Written.data() ? std::optional(Value) : std::nullopt;
		}

		struct FSetting
		{
			std::string_view Name;
			int32 FBookLetters::*Value;
		};
		constexpr FSetting Settings[] = {{"FONT_SIZE_X", &FBookLetters::Across}, {"FONT_SIZE_Y", &FBookLetters::Down},
			{"FONT_PITCH_X", &FBookLetters::ApartAcross}, {"FONT_PITCH_Y", &FBookLetters::ApartDown},
			{"FONT_NUM_X", &FBookLetters::Letters}, {"FONT_NUM_Y", &FBookLetters::Lines}};

		std::optional<FError> FPageReader::Read(const FBookCommand& Command)
		{
			const std::string& Name = Command.Name;
			const std::vector<std::string>& Given = Command.Arguments;
			const auto Wrong = [&Name] { return MakeError("A book's " + Name + " is not as it should be"); };
			const auto Art = [&Given](std::size_t First)
			{
				return FBookArt{ArtFile(Given[First], "REHD_", ".mbs"), ArtFile(Given[First + 1], "HD_", ".ftx"), Given[First + 2]};
			};
			const auto Placed = [&Command](FBookPart& Part, std::size_t First)
			{
				const std::optional<int32> Across = Number(Command, First), Down = Number(Command, First + 1);
				if (Across && Down)
				{
					Part.Place = {static_cast<float>(*Across), static_cast<float>(*Down)};
				}
				return Across && Down;
			};

			if (const auto* Setting = std::ranges::find(Settings, Name, &FSetting::Name); Setting != std::end(Settings))
			{
				const std::optional<int32> Value = Number(Command, 0);
				if (!Value) { return Wrong(); }
				Letters.*(Setting->Value) = *Value;
				if (bInFrame) { Frame().Letters.*(Setting->Value) = *Value; }
			}
			else if (Name == "FONT_TYPE" || Name == "FONT_ALPHAMODE")
			{
				const std::optional<int32> Value = Number(Command, 0);
				if (!Value) { return Wrong(); }
				const auto Set = [&](FBookLetters& On)
				{
					if (Name == "FONT_TYPE") { On.bFirstFont = *Value == 1; }
					else { On.Blend = *Value == 1 || *Value == 2 ? *Value : 0; }
				};
				Set(Letters);
				if (bInFrame) { Set(Frame().Letters); }
			}
			else if (Name == "FRAME" || Name == "FRAMEPRIO" || Name == "KEEPFRAME" || Name == "ANNOTATION")
			{
				const std::optional<int32> Value = Number(Command, 0);
				if (!Value || *Value < 0) { return Wrong(); }
				if (Name == "FRAME")
				{
					Current = *Value;
					bInFrame = true;
					Frame().Letters = Letters;
				}
				else if (Name == "FRAMEPRIO") { Frame().Order = *Value; }
				else if (Name == "KEEPFRAME") { Page.Kept.push_back(*Value); }
				else { Part(FBookPart::EKind::Shadow).Track = *Value; }
			}
			else if (Name == "ALIGN")
			{
				if (Given.empty()) { return Wrong(); }
				Frame().Letters.bCentred = Given[0] == "CENTER" || (Frame().Letters.bCentred && Given[0] != "LEFT");
			}
			else if (Name == "TEXT")
			{
				if (Given.empty()) { return Wrong(); }
				FBookPart& Words = Part(FBookPart::EKind::Text);
				Words.Words = Given[0];
				Words.Letters = Frame().Letters;
			}
			else if (Name == "MONE_TEMPLATE")
			{
				if (Given.size() < 3) { return Wrong(); }
				if (Book.Paper.Sprites.empty()) { Book.Paper = Art(0); }
				Page.Paper = Given[2];
			}
			else if (Name == "MONE_TEMPLATE_ANIME_PAGENEXT" || Name == "MONE_TEMPLATE_ANIME_PAGEBACK")
			{
				if (Given.empty()) { return Wrong(); }
				(Name.ends_with("NEXT") ? Page.TurnOn : Page.TurnBack) = Given[0];
			}
			else if (Name == "MONE" || Name == "MONE_OVERLAP")
			{
				const bool bOver = Name == "MONE_OVERLAP";
				const std::size_t First = bOver ? 1 : 0;
				if (Given.size() < First + 5) { return Wrong(); }
				FBookPart& Shown = Part(bOver ? FBookPart::EKind::Overlap : FBookPart::EKind::Picture);
				Shown.Art = Art(First);
				Shown.bCutOut = bOver && Given[0] == "CUT2";
				if (!Placed(Shown, First + 3)) { return Wrong(); }
			}
			// What the books' own title was to be is empty in all of them, and only the game's makers turned pages by the clock.
			else if (Name != "TITLE" && Name != "AUTO_SKIP")
			{
				return MakeError("A book's command is not known: " + Name);
			}
			return std::nullopt;
		}
	}

	TResult<FBookPages> ReadBookPages(const FBookScript& Script)
	{
		FBookPages Book;
		const std::size_t Before = Script.Pages.empty() ? Script.Commands.size() : Script.Pages.front();
		FPageReader First(Book, {});
		for (std::size_t At = 0; At < Before; ++At)
		{
			if (auto Failed = First.Read(Script.Commands[At])) { return *Failed; }
		}
		for (std::size_t Page = 0; Page < Script.Pages.size(); ++Page)
		{
			FPageReader Reader(Book, First.Letters);
			const std::size_t End = Page + 1 < Script.Pages.size() ? Script.Pages[Page + 1] : Script.Commands.size();
			for (std::size_t At = Script.Pages[Page] + 1; At < End; ++At)
			{
				if (auto Failed = Reader.Read(Script.Commands[At])) { return *Failed; }
			}
			Book.Pages.push_back(std::move(Reader.Page));
		}
		if (!Book.Pages.empty())
		{
			// Turned back to, the first page names the paper's own.
			Book.Pages.front().Paper = Book.Paper.Animation;
		}
		return Book;
	}
}
