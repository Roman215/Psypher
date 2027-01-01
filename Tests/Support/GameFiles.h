#pragma once

#include "Games/GameLibrary.h"
#include "Support/Environment.h"

#include <catch_amalgamated.hpp>

#include <cstdio>
#include <cstdlib>
#include <optional>

namespace Psypher::Tests
{
	/** The release as found in a folder. */
	inline std::optional<FFoundRelease> FindTestRelease(EReleaseId Release, const std::filesystem::path& Folder)
	{
		for (FFoundRelease& Found : FindReleases(Folder))
		{
			if (Found.Release == Release)
			{
				return std::move(Found);
			}
		}
		return std::nullopt;
	}

	/** The release as found in the repository's Games folder, or else where PSYPHER_TEST_GAMES says. */
	inline std::optional<FFoundRelease> FindTestRelease(EReleaseId Release)
	{
		if (auto Found = FindTestRelease(Release, PSYPHER_GAMES_DIR)) { return Found; }
		const std::optional<std::string> Elsewhere = EnvironmentValue("PSYPHER_TEST_GAMES");
		return Elsewhere ? FindTestRelease(Release, *Elsewhere) : std::nullopt;
	}

	/**
	 * Ends the test as skipped, loudly. Catch2's SKIP needs exceptions, which the core's build has not, so the test's
	 * process reports the reason and exits with the code CTest takes as a skip (Catch.cmake's SKIP_RETURN_CODE): run the
	 * tests through CTest, which gives each its own process.
	 */
	[[noreturn]] inline void SkipTest(const char* Reason)
	{
		std::fprintf(stderr, "SKIPPED: %s\n", Reason);
		std::fflush(stderr);
		std::exit(4);
	}

	/** The found release's archive of a role, if it was found. */
	/** The PS4's release with a language: the European one, or that of its own country where a copy is at hand. */
	inline std::optional<FFoundRelease> ReleaseIn(ELanguage Language, const FFoundRelease& Europe)
	{
		switch (Language)
		{
		case ELanguage::Japanese: return FindTestRelease(EReleaseId::PlayStation4Japan);
		case ELanguage::Chinese: return FindTestRelease(EReleaseId::PlayStation4HongKong);
		default: return Europe;
		}
	}

	/** A file under another name too, by a link: a game's are too large to copy. */
	inline void LinkFile(const std::filesystem::path& File, const std::filesystem::path& At)
	{
		std::error_code Error;
		std::filesystem::create_hard_link(File, At, Error);
		// One disk's file cannot be linked so on another.
		if (Error) { std::filesystem::create_symlink(std::filesystem::absolute(File), At, Error); }
		INFO(Error.message());
		REQUIRE_FALSE(Error);
	}

	inline const FFoundArchive* FindArchive(const FFoundRelease& Release, EArchiveSet Set, ELanguage Language, uint8 Update = 0)
	{
		for (const FFoundArchive& Archive : Release.Archives)
		{
			if (Archive.Role.Set == Set && Archive.Role.Language == Language && Archive.Role.Update == Update)
			{
				return &Archive;
			}
		}
		return nullptr;
	}
}

/** Declares `Name`, the release's FFoundRelease, or skips the test, loudly, when the release is not found. */
#define PSYPHER_REQUIRE_RELEASE(Name, ReleaseId)                                                                  \
	const std::optional<::Psypher::FFoundRelease> Name##Found = ::Psypher::Tests::FindTestRelease(ReleaseId);     \
	if (!Name##Found)                                                                                              \
	{                                                                                                              \
		::Psypher::Tests::SkipTest("release not found in Games/: " #ReleaseId);                                   \
	}                                                                                                              \
	const ::Psypher::FFoundRelease& Name = *Name##Found
