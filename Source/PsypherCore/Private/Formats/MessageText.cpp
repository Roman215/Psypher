#include "Formats/MessageText.h"

#include "Foundation/Types.h"

#include <charconv>

namespace Psypher
{
	namespace
	{
		/** The number a line names a message by. */
		std::optional<std::size_t> NumberOf(std::string_view Line)
		{
			if (Line.size() < 3 || Line.front() != '[' || Line.back() != ']') { return std::nullopt; }
			std::size_t Number = 0;
			const char* const End = Line.data() + Line.size() - 1;
			const auto [Past, Failed] = std::from_chars(Line.data() + 1, End, Number);
			return Failed == std::errc() && Past == End ? std::optional(Number) : std::nullopt;
		}
	}

	std::string WriteMessageText(std::span<const std::string> Messages)
	{
		std::string Text;
		for (std::size_t Number = 0; Number < Messages.size(); ++Number)
		{
			Text += "[" + std::to_string(Number) + "]\n" + Messages[Number] + "\n\n";
		}
		return Text;
	}

	std::optional<FError> ReadMessageText(std::string_view Text, std::vector<std::string>& Messages)
	{
		constexpr std::string_view Mark = "\xEF\xBB\xBF";
		if (Text.starts_with(Mark)) { Text.remove_prefix(Mark.size()); }
		std::vector<std::pair<std::size_t, std::string>> Told;
		while (!Text.empty())
		{
			const std::size_t End = Text.find('\n');
			std::string_view Line = Text.substr(0, End);
			Text.remove_prefix(End == std::string_view::npos ? Text.size() : End + 1);
			if (Line.ends_with('\r')) { Line.remove_suffix(1); }
			if (const std::optional<std::size_t> Number = NumberOf(Line))
			{
				if (Messages.size() <= *Number) { return MakeError("there is no message " + std::to_string(*Number)); }
				Told.emplace_back(*Number, std::string());
			}
			else if (!Told.empty())
			{
				Told.back().second += std::string(Line) + '\n';
			}
		}
		for (auto& [Number, Message] : Told)
		{
			// Its last line's end, and the empty line after it.
			for (int32 Each = 0; Each < 2 && Message.ends_with('\n'); ++Each) { Message.pop_back(); }
			Messages[Number] = std::move(Message);
		}
		return std::nullopt;
	}
}
