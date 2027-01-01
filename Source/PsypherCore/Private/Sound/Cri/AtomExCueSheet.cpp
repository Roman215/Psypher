#include "Sound/Cri/AtomExCueSheet.h"

#include "AtomCueLists.h"
#include "Formats/Cri/PlainWave.h"

#include <algorithm>

namespace Psypher::Cri
{
	namespace
	{
		/** Deeper than any sheet nests its items: a sheet whose items refer back to themselves finds no waveform. */
		constexpr uint32 MostDepth = 16;

		/** Goes over the waveforms an item plays, by their places, until one is the one wanted. */
		template <class FWanted>
		bool FindWaveform(const FCueSheet& Sheet, ECueItem Kind, uint16 Index, uint32 Depth, FWanted&& IsWanted)
		{
			if (Depth > MostDepth)
			{
				return false;
			}
			switch (Kind)
			{
			case ECueItem::Waveform:
				return Index < Sheet.Waveforms().size() && IsWanted(Index);
			case ECueItem::Synth:
				if (Index < Sheet.Synths().size())
				{
					for (const FSynthItem& Item : Sheet.Synths()[Index].Items)
					{
						if (FindWaveform(Sheet, Item.Kind, Item.Index, Depth + 1, IsWanted))
						{
							return true;
						}
					}
				}
				return false;
			case ECueItem::Sequence:
				if (Index < Sheet.Sequences().size())
				{
					for (const uint16 Track : Sheet.Sequences()[Index].Tracks)
					{
						const std::span<const uint8> Events = CueLists::ListOf(Sheet, Sheet.Tracks()[Track].Event);
						for (std::size_t At = 0; At + 3 <= Events.size(); At += 3 + Events[At + 2])
						{
							const uint16 Code = BigEndian::ReadU16(Events, At);
							if (Code == CueLists::EndOfList || Code == CueLists::EndTrack)
							{
								break;
							}
							if (Code != CueLists::PlayItem || Events[At + 2] < 4 || At + 7 > Events.size())
							{
								continue;
							}
							const auto ItemKind = static_cast<ECueItem>(BigEndian::ReadU16(Events, At + 3));
							if (FindWaveform(Sheet, ItemKind, BigEndian::ReadU16(Events, At + 5), Depth + 1, IsWanted))
							{
								return true;
							}
						}
					}
				}
				return false;
			}
			return false;
		}
	}

	FAtomExCueSheet::FAtomExCueSheet(const FCueSheet& Sheet, FByteSourcePtr Stream)
		: Source(&Sheet)
		, StreamArchive(std::move(Stream))
		, LastTracks(Sheet.Sequences().size(), -1)
	{
	}

	const FWaveform* FAtomExCueSheet::CueWaveform(uint32 CueId) const
	{
		const FCue* Cue = Source->FindCue(CueId);
		const FWaveform* First = nullptr;
		if (Cue)
		{
			(void)FindWaveform(*Source, Cue->Reference, Cue->ReferenceIndex, 0, [&](std::size_t Place)
			{
				First = &Source->Waveforms()[Place];
				return true;
			});
		}
		return First;
	}

	std::vector<std::size_t> FAtomExCueSheet::CueWaveforms(uint32 CueId) const
	{
		const FCue* Cue = Source->FindCue(CueId);
		std::vector<std::size_t> All;
		if (Cue)
		{
			(void)FindWaveform(*Source, Cue->Reference, Cue->ReferenceIndex, 0, [&All](std::size_t Place)
			{
				All.push_back(Place);
				return false;
			});
		}
		return All;
	}

	bool FAtomExCueSheet::CanPlay(const FWaveform& Waveform) const
	{
		if (!Waveform.bStreamed)
		{
			return true;
		}
		return StreamArchive && Source->StreamArchive() && Source->StreamArchive()->Find(Waveform.StreamId);
	}

	std::shared_ptr<FAtomExStreamWave> FAtomExCueSheet::StreamWave(const FWaveform& Waveform)
	{
		if (std::shared_ptr<FAtomExStreamWave> Playing = StreamWaves[Waveform.StreamId].lock())
		{
			return Playing;
		}
		if (!CanPlay(Waveform) || !Waveform.bStreamed)
		{
			return nullptr;
		}
		const FAfs2Wave& Place = *Source->StreamArchive()->Find(Waveform.StreamId);
		if (Place.End < Place.Start || StreamArchive->Size() < Place.End)
		{
			return nullptr;
		}
		auto Wave = std::make_shared<FAtomExStreamWave>(StreamArchive, Place.Start, Place.End - Place.Start);
		StreamWaves[Waveform.StreamId] = Wave;
		return Wave;
	}

	void FAtomExCueSheet::Replace(std::size_t Waveform, FRecording Recording)
	{
		Replacements[Waveform] = {std::move(Recording), {}, std::nullopt};
	}

	FAtomExCueSheet::FReplacement* FAtomExCueSheet::ReplacementOf(const FWaveform& Waveform)
	{
		const auto Found = Replacements.find(static_cast<std::size_t>(&Waveform - Source->Waveforms().data()));
		return Found != Replacements.end() ? &Found->second : nullptr;
	}

	std::shared_ptr<const std::vector<uint8>> FAtomExCueSheet::ReplacedWave(const FWaveform& Waveform)
	{
		constexpr uint32 MostRate = 48000;
		constexpr uint16 PlaysOnce = 0xFFFF;
		FReplacement* const Replacement = ReplacementOf(Waveform);
		if (Replacement == nullptr)
		{
			return nullptr;
		}
		if (std::shared_ptr<const std::vector<uint8>> Playing = Replacement->Wave.lock())
		{
			return Playing;
		}
		const std::optional<FWaveFile> Recorded = Replacement->Recording();
		if (!Recorded)
		{
			Replacements.erase(static_cast<std::size_t>(&Waveform - Source->Waveforms().data()));
			return nullptr;
		}
		auto Wave = std::make_shared<const std::vector<uint8>>(
			MakePlainWave(*Recorded, Waveform.Channels, MostRate, Waveform.Extension != PlaysOnce));
		Replacement->Wave = Wave;
		return Wave;
	}

	std::pair<uint32, uint32> FAtomExCueSheet::Length(const FWaveform& Waveform)
	{
		FReplacement* const Replacement = ReplacementOf(Waveform);
		if (Replacement != nullptr && !Replacement->Length)
		{
			const std::optional<FWaveFile> Recorded = Replacement->Recording();
			Replacement->Length = Recorded ? std::pair{static_cast<uint32>(Recorded->Frames()), Recorded->Rate}
				: std::pair{Waveform.Samples, uint32{Waveform.Rate}};
		}
		return Replacement != nullptr ? *Replacement->Length : std::pair{Waveform.Samples, uint32{Waveform.Rate}};
	}

	uint64 FAtomExCueSheet::ExchangeComboStart(uint16 List, uint64 Stored, uint64 Now)
	{
		const auto [Found, bNew] = ComboStarts.try_emplace(List, Stored);
		const uint64 Last = Found->second;
		Found->second = Now;
		return Last;
	}

	std::optional<uint32> FAtomExCueSheet::ClaimCueLimit(const FAtomCueLimit& Limit, uint32 Playback)
	{
		// A limit of none, or no slot, limits nothing.
		constexpr uint16 NoSlot = 0xFFFF;
		if (Limit.Limit == 0 || Limit.Slot == NoSlot)
		{
			return std::nullopt;
		}
		std::vector<uint32>& Places = CueLimitSlots[Limit.Slot];
		std::optional<uint32> Oldest;
		if (Places.size() >= Limit.Limit)
		{
			Oldest = Places.front();
			Places.erase(Places.begin());
		}
		Places.push_back(Playback);
		return Oldest;
	}

	void FAtomExCueSheet::ReleaseCueLimit(uint32 Playback)
	{
		for (auto& [Slot, Places] : CueLimitSlots)
		{
			std::erase(Places, Playback);
		}
	}
}
