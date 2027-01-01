#include "Games/UpdateCheck.h"

#include "Games/WebPages.h"

#include <array>
#include <charconv>
#include <optional>
#include <utility>

namespace Psypher
{
	namespace
	{
		/** A version's numbers, "0.1.6" or a release's tag "v0.1.6", the parts it leaves out 0. */
		using FVersionParts = std::array<uint16, 4>;

		std::optional<FVersionParts> ReadVersion(std::string_view Text)
		{
			if (Text.starts_with('v'))
			{
				Text.remove_prefix(1);
			}
			FVersionParts Parts{};
			for (uint16& Part : Parts)
			{
				const auto [End, Error] = std::from_chars(Text.data(), Text.data() + Text.size(), Part);
				if (Error != std::errc())
				{
					return std::nullopt;
				}
				Text.remove_prefix(static_cast<std::size_t>(End - Text.data()));
				if (Text.empty())
				{
					return Parts;
				}
				if (Text.front() != '.')
				{
					return std::nullopt;
				}
				Text.remove_prefix(1);
			}
			return std::nullopt;
		}

		/** The numbers as the port writes a version: three, and the fourth where there is one. */
		std::string VersionText(const FVersionParts& Parts)
		{
			const std::string Text = std::to_string(Parts[0]) + "." + std::to_string(Parts[1]) + "." + std::to_string(Parts[2]);
			return Parts[3] == 0 ? Text : Text + "." + std::to_string(Parts[3]);
		}

		/** The release's tag. Within the answer's texts a quote has a backslash before it, so the quoted key stands only where it is one. */
		std::string_view TagIn(std::string_view Body)
		{
			constexpr std::string_view Key = "\"tag_name\"", Blank = " \t\r\n";
			std::size_t At = Body.find(Key);
			if (At == std::string_view::npos)
			{
				return {};
			}
			At = Body.find_first_not_of(Blank, At + Key.size());
			if (At == std::string_view::npos || Body[At] != ':')
			{
				return {};
			}
			At = Body.find_first_not_of(Blank, At + 1);
			if (At == std::string_view::npos || Body[At] != '"')
			{
				return {};
			}
			const std::size_t End = Body.find('"', At + 1);
			return End == std::string_view::npos ? std::string_view() : Body.substr(At + 1, End - At - 1);
		}
	}

	FUpdateCheck::FUpdateCheck(IWebPages* InWeb, std::string InVersion, FLogged InLogged)
		: Web(InWeb), Version(std::move(InVersion)), Log(std::move(InLogged))
	{
	}

	void FUpdateCheck::Ask()
	{
		if (Web == nullptr || Known.State == EUpdateState::Asking)
		{
			return;
		}
		Asked = Web->Ask({std::string(ReleaseAddress)});
		Known = {Asked != 0 ? EUpdateState::Asking : EUpdateState::Failed};
	}

	void FUpdateCheck::Follow()
	{
		if (Known.State != EUpdateState::Asking)
		{
			return;
		}
		const std::optional<FWebAnswer> Answer = Web->TakeAnswer(Asked);
		if (!Answer)
		{
			return;
		}
		constexpr int32 Found = 200;
		Known = Answer->Status == Found ? Read(Answer->Body) : FUpdateNews{EUpdateState::Failed};
		switch (Known.State)
		{
		case EUpdateState::Newer: Log("Psypher " + Known.Version + " is out; this is " + Version); break;
		case EUpdateState::Current: Log("Psypher " + Version + " is up to date"); break;
		default: Log("GitHub does not tell of the newest version (status " + std::to_string(Answer->Status) + ")"); break;
		}
	}

	FUpdateNews FUpdateCheck::Read(const std::string& Body) const
	{
		const std::optional<FVersionParts> Newest = ReadVersion(TagIn(Body)), Runs = ReadVersion(Version);
		if (!Newest || !Runs)
		{
			return {EUpdateState::Failed};
		}
		return *Runs < *Newest ? FUpdateNews{EUpdateState::Newer, VersionText(*Newest)} : FUpdateNews{EUpdateState::Current};
	}

	void FUpdateCheck::OpenPage()
	{
		if (Web != nullptr)
		{
			(void)Web->Open(std::string(PageAddress));
		}
	}
}
