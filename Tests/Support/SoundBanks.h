#pragma once

#include "Formats/Cri/CueSheet.h"
#include "Foundation/ByteSource.h"
#include "Games/GameFiles.h"
#include "Support/GameFiles.h"

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <optional>
#include <string>
#include <vector>

namespace Psypher::Tests
{
	/** A sound bank of a release: its cue sheet, and its stream archive read in place where it has one. */
	struct FTestBank
	{
		Cri::FCueSheet Sheet;
		FByteSourcePtr Stream;

		/** Where a waveform's wave lies in its archive. */
		Cri::FAfs2Wave Place(const Cri::FWaveform& Waveform) const
		{
			const std::optional<Cri::FAfs2Archive>& Archive = Waveform.bStreamed ? Sheet.StreamArchive() : Sheet.MemoryArchive();
			REQUIRE(Archive);
			const Cri::FAfs2Wave* Entry = Archive->Find(Waveform.bStreamed ? Waveform.StreamId : Waveform.MemoryId);
			REQUIRE(Entry);
			return *Entry;
		}

		/** A waveform's wave, from the sheet or the stream archive: whole, or its first bytes up to Limit. */
		std::vector<uint8> Wave(const Cri::FWaveform& Waveform, uint64 Limit = ~uint64{0}) const
		{
			const Cri::FAfs2Wave Entry = Place(Waveform);
			const uint64 Size = std::min(Entry.End - Entry.Start, Limit);
			if (!Waveform.bStreamed)
			{
				const std::span<const uint8> Bytes = Sheet.MemoryWave(Waveform).first(static_cast<std::size_t>(Size));
				return {Bytes.begin(), Bytes.end()};
			}
			REQUIRE(Stream);
			TResult<std::vector<uint8>> Bytes = ReadBytes(*Stream, Entry.Start, Size);
			REQUIRE(Bytes);
			return std::move(*Bytes);
		}
	};

	/** The game's sound banks, by their names. */
	inline const char* const SoundBankNames[] = {"all_or", "all_re", "bgm", "event", "event_us", "npc_or", "npc_re"};

	inline FTestBank OpenTestBank(const FFoundRelease& Release, const std::string& Name)
	{
		TResult<FGameFiles> Files = FGameFiles::Open(Release, ELanguage::English);
		REQUIRE(Files);
		TResult<std::vector<uint8>> Bytes = Files->Read("Sound/" + Name + ".acb");
		REQUIRE(Bytes);
		TResult<Cri::FCueSheet> Sheet = Cri::FCueSheet::Parse(*Bytes);
		REQUIRE(Sheet);
		FByteSourcePtr Stream;
		if (const std::optional<FGameFile> Archive = Files->Find("Sound/" + Name + ".awb"))
		{
			TResult<FByteSourcePtr> Opened = Archive->Archive->OpenStored(*Archive->Entry);
			REQUIRE(Opened);
			Stream = std::move(*Opened);
		}
		return {std::move(*Sheet), std::move(Stream)};
	}

	/** The PS4's release, or the PS3's (their sound files are the same), or the test skipped, loudly. */
	inline FFoundRelease RequireSoundRelease()
	{
		for (const EReleaseId Id : {EReleaseId::PlayStation4Europe, EReleaseId::PlayStation3America})
		{
			if (std::optional<FFoundRelease> Release = FindTestRelease(Id))
			{
				return std::move(*Release);
			}
		}
		SkipTest("no release found in Games/");
	}
}
