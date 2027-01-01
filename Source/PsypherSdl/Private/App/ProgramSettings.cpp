#include "App/ProgramSettings.h"

#include "Foundation/WholeFiles.h"

#include <SDL3/SDL_log.h>
#include <SDL3/SDL_platform_defines.h>

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <optional>
#include <span>
#include <vector>

namespace Psypher::Sdl
{
	namespace
	{
		/** The lines' names, and what those that are no numbers may say. */
		constexpr std::string_view ModeName = "WindowMode", WidthName = "WindowWidth", HeightName = "WindowHeight", DisplayName = "Display",
			SyncName = "VerticalSync", MostName = "MostFrames", LinesName = "MostLines", GamesName = "GamesFolder";
		constexpr std::string_view Windowed = "Windowed", FullScreen = "FullScreen", Yes = "Yes", No = "No";
		constexpr int32 LargestSide = 16384, LargestDisplay = 64, LargestRate = 1000;

		/** 0 for what is no number, or too large a one. */
		int32 NumberIn(std::string_view Text, int32 Largest)
		{
			int32 Value = 0;
			const auto [End, Error] = std::from_chars(Text.data(), Text.data() + Text.size(), Value);
			return Error == std::errc() && End == Text.data() + Text.size() && 0 <= Value && Value <= Largest ? Value : 0;
		}

		void Add(std::string& Text, std::string_view Name, std::string_view Value)
		{
			Text.append(Name).append("=").append(Value).append("\n");
		}
	}

	FWindowPace FProgramSettings::PaceAsNew()
	{
#if defined(SDL_PLATFORM_ANDROID) || defined(SDL_PLATFORM_IOS)
		return {.Most = 60, .MostLines = 1080};
#else
		return {};
#endif
	}

	FProgramSettings FProgramSettings::FromText(std::string_view Text)
	{
		FProgramSettings Made;
		while (!Text.empty())
		{
			const std::size_t End = std::min(Text.find('\n'), Text.size());
			std::string_view Line = Text.substr(0, End);
			Text.remove_prefix(std::min(End + 1, Text.size()));
			if (Line.ends_with('\r')) { Line.remove_suffix(1); }
			const std::size_t Equals = Line.find('=');
			if (Equals == std::string_view::npos)
			{
				continue;
			}
			const std::string_view Name = Line.substr(0, Equals), Value = Line.substr(Equals + 1);
			if (Name == ModeName) { Made.Mode = Value == Windowed ? EWindowMode::Windowed : EWindowMode::FullScreen; }
			else if (Name == WidthName) { Made.Size.Width = NumberIn(Value, LargestSide); }
			else if (Name == HeightName) { Made.Size.Height = NumberIn(Value, LargestSide); }
			else if (Name == DisplayName) { Made.Display = NumberIn(Value, LargestDisplay); }
			else if (Name == SyncName) { Made.Pace.bVerticalSync = Value != No; }
			else if (Name == MostName) { Made.Pace.Most = NumberIn(Value, LargestRate); }
			else if (Name == LinesName) { Made.Pace.MostLines = NumberIn(Value, LargestSide); }
			else if (Name == GamesName) { Made.GamesFolder = Value; }
		}
		if (Made.Size.Width == 0 || Made.Size.Height == 0)
		{
			Made.Size = {};
		}
		return Made;
	}

	std::string FProgramSettings::Text() const
	{
		std::string Text;
		Add(Text, ModeName, Mode == EWindowMode::Windowed ? Windowed : FullScreen);
		Add(Text, WidthName, std::to_string(Size.Width));
		Add(Text, HeightName, std::to_string(Size.Height));
		Add(Text, DisplayName, std::to_string(Display));
		Add(Text, SyncName, Pace.bVerticalSync ? Yes : No);
		Add(Text, MostName, std::to_string(Pace.Most));
		Add(Text, LinesName, std::to_string(Pace.MostLines));
		Add(Text, GamesName, GamesFolder);
		return Text;
	}

	FProgramSettings FProgramSettings::Read(const std::filesystem::path& File)
	{
		const auto Bytes = ReadWholeFile(File);
		if (!Bytes || !*Bytes)
		{
			return {};
		}
		return FromText({reinterpret_cast<const char*>((*Bytes)->data()), (*Bytes)->size()});
	}

	void FProgramSettings::Keep(const std::filesystem::path& File) const
	{
		const std::string Written = Text();
		if (const auto Failed = ReplaceWholeFile(File, {reinterpret_cast<const uint8*>(Written.data()), Written.size()}))
		{
			SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "The program's settings: %s", Failed->Message.c_str());
		}
	}
}
