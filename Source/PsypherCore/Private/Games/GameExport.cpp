#include "Games/GameExport.h"

#include "Formats/BlockPixels.h"
#include "Formats/Cri/CueSheet.h"
#include "Formats/Cri/HcaDecoder.h"
#include "Formats/Ftex.h"
#include "Formats/MessageText.h"
#include "Formats/Png.h"
#include "Formats/WaveFile.h"
#include "Foundation/WholeFiles.h"
#include "Games/Mods.h"
#include "Games/ReleaseSheets.h"
#include "Sound/Cri/AtomExCueSheet.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

namespace Psypher
{
	namespace
	{
		using FBytes = std::vector<uint8>;

		/** A file of the game's: where its archive has it, and the folder of the language whose own it is (empty: the release's first, or all). */
		struct FSource
		{
			const Cri::FCpkArchive* Archive = nullptr;
			const Cri::FCpkEntry* Entry = nullptr;
			EArchiveSet Set = EArchiveSet::Shared;
			std::filesystem::path In;
		};

		/** The files one of the game's gives, each with what goes into it, in the order they are written in. */
		using FMade = std::vector<std::pair<std::filesystem::path, FBytes>>;
		struct FTask
		{
			/** The last of them: where it is there already, so are all. */
			std::filesystem::path Last;
			std::function<TResult<FMade>()> Make;
		};
		/** One that gives a single file. */
		template <typename TMake>
		FTask TaskOf(std::filesystem::path Path, TMake Make)
		{
			auto Made = [Path, Make = std::move(Make)]() -> TResult<FMade>
			{
				TResult<FBytes> Bytes = Make();
				if (!Bytes) { return Bytes.Error(); }
				FMade One;
				One.emplace_back(Path, std::move(*Bytes));
				return One;
			};
			return {std::move(Path), std::move(Made)};
		}

		/** The game plays on beside it: half the processor's cores at the most, and no more than are worth it. */
		std::size_t Workers() { return std::clamp<std::size_t>(std::thread::hardware_concurrency() / 2, 1, 6); }

		bool EndsWith(const std::string& Path, std::string_view Ending) { return FoldedPath(Path).ends_with(Ending); }

		std::filesystem::path PathOf(std::string_view Utf8) { return std::filesystem::path(std::u8string(Utf8.begin(), Utf8.end())); }

		/** A cue's name as a file's may have it. */
		std::string Plainly(std::string Name)
		{
			std::erase_if(Name, [](char Letter) { return static_cast<unsigned char>(Letter) < ' ' || std::string_view("<>:\"/\\|?*").find(Letter) != std::string_view::npos; });
			return Name;
		}

		TResult<FBytes> Recorded(std::span<const uint8> Bytes)
		{
			const auto Header = Cri::FHcaHeader::Parse(Bytes);
			if (!Header) { return Header.Error(); }
			auto Decoder = Cri::FHcaDecoder::Create(*Header);
			if (!Decoder) { return Decoder.Error(); }
			Decoder->SetRange(Header->Delay, Header->Samples());
			FWaveFile Wave{Header->Channels, Header->Rate, {}, {}};
			Wave.Samples.reserve(static_cast<std::size_t>(Header->Samples()) * Header->Channels);
			std::vector<float> Subframe(std::size_t{Header->Channels} * Cri::HcaSubframeSamples);
			for (std::size_t At = Header->HeaderSize; At + Header->BlockSize <= Bytes.size() && !Decoder->IsEnded(); At += Header->BlockSize)
			{
				if (auto Failed = Decoder->Feed(Bytes.subspan(At, Header->BlockSize))) { return *Failed; }
				while (!Decoder->WantsBlock())
				{
					const auto Made = Decoder->Decode(Subframe);
					if (!Made) { return Made.Error(); }
					for (uint32 Frame = 0; Frame < *Made; ++Frame)
					{
						for (uint32 Channel = 0; Channel < Header->Channels; ++Channel)
						{
							const float Sample = Subframe[std::size_t{Channel} * Cri::HcaSubframeSamples + Frame] * Header->Volume;
							Wave.Samples.push_back(static_cast<int16>(std::lrint(std::clamp(Sample * 32768.0f, -32768.0f, 32767.0f))));
						}
					}
				}
			}
			if (Header->Loops())
			{
				const auto End = static_cast<uint32>(std::min<uint64>(Header->LoopEndSample(), Wave.Frames()));
				if (const auto First = static_cast<uint32>(Header->LoopStartSample()); First < End) { Wave.Loop = {First, End}; }
			}
			return WriteWaveFile(Wave);
		}

		class FExporter
		{
		public:
			FExporter(const FFoundRelease& InRelease, EExport InWhat, const std::filesystem::path& Folder)
				: Release(InRelease), What(InWhat), Into((InWhat == EExport::Files ? Folder / "Files" : Folder) / PathOf(FolderOf(InRelease.Release))) {}

			std::optional<FError> Gather()
			{
				// The later takes the place of the earlier: Classic's before Refined's, whose registers both modes are read with, an update's last.
				std::vector<const FFoundArchive*> Order;
				for (const FFoundArchive& Found : Release.Archives) { Order.push_back(&Found); }
				std::ranges::stable_sort(Order, {}, [](const FFoundArchive* Found) { return std::pair(Found->Role.Update, Found->Role.Set); });
				for (const FFoundArchive* const Found : Order)
				{
					auto Opened = OpenArchive(*Found);
					if (!Opened) { return Opened.Error(); }
					const auto& Archive = *Archives.emplace_back(std::make_unique<Cri::FCpkArchive>(std::move(*Opened)));
					const std::filesystem::path In = Found->Role.Language == FirstLanguage(Release.Release) ? std::filesystem::path() : PathOf(FolderOf(Found->Role.Language));
					for (const Cri::FCpkEntry& Entry : Archive.Entries())
					{
						Sources[{In, FoldedPath(Entry.Path)}] = {&Archive, &Entry, Found->Role.Set, In};
					}
				}
				for (const auto& [Key, Source] : Sources)
				{
					if (auto Failed = Plan(Source)) { return Failed; }
				}
				return std::nullopt;
			}

			TResult<FExported> Write(const FExportGoesOn& GoesOn) const
			{
				FExported Told;
				std::optional<FError> Trouble;
				std::size_t Next = 0;
				bool bStopped = false;
				std::mutex Guard;
				const auto Work = [&]
				{
					for (std::unique_lock Lock(Guard); !Trouble && !bStopped && Next < Tasks.size();)
					{
						if (GoesOn && !GoesOn(Next, Tasks.size()))
						{
							bStopped = true;
							return;
						}
						const FTask& Task = Tasks[Next++];
						Lock.unlock();
						FExported Own;
						std::optional<FError> Failed = Do(Task, Own);
						Lock.lock();
						Told.Written += Own.Written;
						Told.Kept += Own.Kept;
						if (Failed && !Trouble) { Trouble = std::move(Failed); }
					}
				};
				std::vector<std::thread> Beside;
				for (std::size_t Each = 1; Each < Workers(); ++Each) { Beside.emplace_back(Work); }
				Work();
				for (std::thread& Each : Beside) { Each.join(); }
				if (Trouble) { return *Trouble; }
				if (GoesOn && !bStopped) { (void)GoesOn(Tasks.size(), Tasks.size()); }
				return Told;
			}

		private:
			static std::optional<FError> Do(const FTask& Task, FExported& Told)
			{
				std::error_code Unknown;
				if (std::filesystem::exists(Task.Last, Unknown))
				{
					++Told.Kept;
					return std::nullopt;
				}
				const auto Made = Task.Make();
				if (!Made) { return Made.Error(); }
				for (const auto& [Path, Bytes] : *Made)
				{
					if (auto Failed = ReplaceWholeFile(Path, Bytes)) { return Failed; }
					++Told.Written;
				}
				return std::nullopt;
			}

			std::filesystem::path PlaceOf(const FSource& Source) const { return Into / Source.In / PathOf(Source.Entry->Path); }

			std::optional<FError> Plan(const FSource& Source)
			{
				const std::string& Path = Source.Entry->Path;
				switch (What)
				{
				case EExport::Pictures:
					if (EndsWith(Path, ".FTX")) { PlanPictures(Source); }
					break;
				case EExport::Music:
				case EExport::Sounds:
					if (EndsWith(Path, ".ACB") && (EndsWith(Path, "/BGM.ACB") == (What == EExport::Music))) { return PlanWaves(Source); }
					break;
				case EExport::Texts:
					if (EndsWith(Path, ".FMS") || (EndsWith(Path, ".TXT") && Source.Set == EArchiveSet::Classic)) { PlanText(Source); }
					// Refined's others are texts as they are.
					else if (EndsWith(Path, ".TXT")) { PlanWhole(Source); }
					break;
				default:
					PlanWhole(Source);
					break;
				}
				return std::nullopt;
			}

			void PlanWhole(const FSource& Source)
			{
				Tasks.push_back(TaskOf(PlaceOf(Source), [Source] { return Source.Archive->Read(*Source.Entry); }));
			}

			void PlanPictures(const FSource& Source)
			{
				const std::filesystem::path Folder = PlaceOf(Source);
				Tasks.push_back({Folder / "0.png", [Source, Folder]() -> TResult<FMade>
				{
					const auto Bytes = Source.Archive->Read(*Source.Entry);
					if (!Bytes) { return Bytes.Error(); }
					const auto Read = ReadFtex(*Bytes);
					if (!Read) { return MakeError(Source.Entry->Path + ": " + Read.Error().Message); }
					FMade Made;
					for (std::size_t Number = Read->size(); Number-- != 0;)
					{
						const FTexture& Picture = (*Read)[Number];
						Made.emplace_back(Folder / (std::to_string(Number) + ".png"), WritePng(Picture.Width, Picture.Height, PlainPixels(Picture)));
					}
					return Made;
				}});
			}

			void PlanText(const FSource& Source)
			{
				Tasks.push_back(TaskOf(PlaceOf(Source) / "text.txt", [this, Source]() -> TResult<FBytes>
				{
					const auto Bytes = Source.Archive->Read(*Source.Entry);
					if (!Bytes) { return Bytes.Error(); }
					const auto Lines = ReadSheetLines(Release.Release, Source.Entry->Path, *Bytes);
					if (!Lines) { return MakeError(Source.Entry->Path + ": " + Lines.Error().Message); }
					const std::string Text = WriteMessageText(*Lines);
					return FBytes(Text.begin(), Text.end());
				}));
			}

			std::optional<FError> PlanWaves(const FSource& Source)
			{
				const std::string& Path = Source.Entry->Path;
				const auto Bytes = Source.Archive->Read(*Source.Entry);
				if (!Bytes) { return Bytes.Error(); }
				auto Parsed = Cri::FCueSheet::Parse(*Bytes);
				if (!Parsed) { return MakeError(Path + ": " + Parsed.Error().Message); }
				FByteSourcePtr Stream;
				if (const auto Beside = Sources.find({Source.In, FoldedPath(Path.substr(0, Path.size() - 4) + ".awb")}); Beside != Sources.end())
				{
					auto Opened = Beside->second.Archive->OpenStored(*Beside->second.Entry);
					if (!Opened) { return Opened.Error(); }
					Stream = std::move(*Opened);
				}
				const auto Cues = std::make_shared<const Cri::FCueSheet>(std::move(*Parsed));
				const auto Loaded = std::make_shared<Cri::FAtomExCueSheet>(*Cues, std::move(Stream));
				// Its streams are looked up in what it has open.
				const auto Reading = std::make_shared<std::mutex>();
				std::map<std::size_t, std::string> Names;
				for (const Cri::FCue& Cue : Cues->Cues())
				{
					for (const std::size_t Wave : Loaded->CueWaveforms(Cue.Id)) { Names.try_emplace(Wave, Plainly(Cue.Name)); }
				}
				for (std::size_t Number = 0; Number < Cues->Waveforms().size(); ++Number)
				{
					if (!Loaded->CanPlay(Cues->Waveforms()[Number])) { continue; }
					const auto Named = Names.find(Number);
					const std::string Name = std::to_string(Number) + (Named != Names.end() && !Named->second.empty() ? " " + Named->second : std::string()) + ".wav";
					Tasks.push_back(TaskOf(PlaceOf(Source) / PathOf(Name), [Cues, Loaded, Reading, Number]() -> TResult<FBytes>
					{
						const Cri::FWaveform& Wave = Cues->Waveforms()[Number];
						std::unique_lock Lock(*Reading);
						const auto Streamed = Wave.bStreamed ? Loaded->StreamWave(Wave) : nullptr;
						if (Streamed != nullptr && !Streamed->ReadAll()) { return MakeError("a streamed wave cannot be read"); }
						Lock.unlock();
						return Recorded(Streamed != nullptr ? Streamed->Bytes() : Cues->MemoryWave(Wave));
					}));
				}
				return std::nullopt;
			}

			const FFoundRelease& Release;
			EExport What;
			std::filesystem::path Into;
			std::vector<std::unique_ptr<Cri::FCpkArchive>> Archives;
			std::map<std::pair<std::filesystem::path, std::string>, FSource> Sources;
			std::vector<FTask> Tasks;
		};
	}

	TResult<FExported> ExportGame(const FFoundRelease& Release, EExport What, const std::filesystem::path& Folder, const FExportGoesOn& GoesOn)
	{
		FExporter Exporter(Release, What, Folder);
		if (auto Failed = Exporter.Gather()) { return *Failed; }
		return Exporter.Write(GoesOn);
	}
}
