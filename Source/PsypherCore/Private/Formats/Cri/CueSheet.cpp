#include "Formats/Cri/CueSheet.h"

#include "Formats/Cri/HeaderTables.h"
#include "Formats/Cri/UtfTable.h"
#include "Foundation/BigEndian.h"

#include <algorithm>
#include <bit>
#include <string_view>

namespace Psypher::Cri
{
	namespace
	{
		constexpr uint16 NoIndex = 0xFFFF;

		std::vector<uint16> BigEndianWords(std::span<const uint8> Bytes)
		{
			std::vector<uint16> Words(Bytes.size() / 2);
			for (std::size_t Index = 0; Index < Words.size(); ++Index)
			{
				Words[Index] = BigEndian::ReadU16(Bytes, 2 * Index);
			}
			return Words;
		}

		std::vector<uint16> LocalAisacsOf(const FUtfTable& Table, std::size_t Row)
		{
			return BigEndianWords(Table.Data(Row, "LocalAisacs").value_or(std::span<const uint8>{}));
		}

		bool Refers(ECueItem Kind, uint16 Index, std::size_t Waveforms, std::size_t Synths, std::size_t Sequences)
		{
			switch (Kind)
			{
			case ECueItem::Waveform:
				return Index < Waveforms;
			case ECueItem::Synth:
				return Index < Synths;
			case ECueItem::Sequence:
				return Index < Sequences;
			}
			return false;
		}
	}

	TResult<std::vector<FCueCommand>> FCueSheet::Commands(std::span<const uint8> List)
	{
		std::vector<FCueCommand> Out;
		std::size_t At = 0;
		while (At + 3 <= List.size())
		{
			const uint16 Code = BigEndian::ReadU16(List, At);
			const std::size_t Size = List[At + 2];
			if (At + 3 + Size > List.size())
			{
				return MakeError("cue sheet: a command runs past its list");
			}
			Out.push_back({Code, List.subspan(At + 3, Size)});
			At += 3 + Size;
		}
		return Out;
	}

	TResult<FCueSheet> FCueSheet::Parse(std::span<const uint8> Bytes)
	{
		TResult<FUtfTable> Header = FUtfTable::Parse(Bytes);
		if (!Header || Header->RowCount() != 1)
		{
			return MakeError("cue sheet: no header table");
		}
		FHeaderTables In(*Header);
		const std::optional<FUtfTable> Cues = In.Table("CueTable");
		const std::optional<FUtfTable> Names = In.Table("CueNameTable");
		const std::optional<FUtfTable> Sequences = In.Table("SequenceTable");
		const std::optional<FUtfTable> Tracks = In.Table("TrackTable");
		const std::optional<FUtfTable> Synths = In.Table("SynthTable");
		const std::optional<FUtfTable> Commands = In.Table("CommandTable");
		const std::optional<FUtfTable> Waveforms = In.Table("WaveformTable");
		const std::optional<FUtfTable> Loops = In.Table("WaveformExtensionDataTable");
		const std::optional<FUtfTable> Stream = In.Table("StreamAwbAfs2Header");
		const std::optional<FUtfTable> Strings = In.Table("StringValueTable");
		const std::optional<FUtfTable> Aisacs = In.Table("AisacTable");
		const std::optional<FUtfTable> Graphs = In.Table("GraphTable");
		if (!Cues || !Names || !Sequences || !Tracks || !Synths || !Waveforms || In.bDamaged)
		{
			return MakeError("cue sheet: a table it needs is missing or damaged");
		}

		FCueSheet Sheet;
		Sheet.SheetName = std::string(Header->Text(0, "Name").value_or(""));
		Sheet.SheetVersion = static_cast<uint32>(In.Integer(*Header, 0, "Version"));

		std::vector<std::string> CueNames(Cues->RowCount());
		for (std::size_t Row = 0; Row < Names->RowCount(); ++Row)
		{
			const uint64 Index = In.Integer(*Names, Row, "CueIndex");
			if (Index < CueNames.size())
			{
				CueNames[Index] = std::string(Names->Text(Row, "CueName").value_or(""));
			}
		}
		for (std::size_t Row = 0; Row < Cues->RowCount(); ++Row)
		{
			Sheet.CueList.push_back({static_cast<uint32>(In.Integer(*Cues, Row, "CueId")), std::move(CueNames[Row]),
				static_cast<ECueItem>(In.Integer(*Cues, Row, "ReferenceType")),
				static_cast<uint16>(In.Integer(*Cues, Row, "ReferenceIndex")),
				static_cast<uint32>(In.Integer(*Cues, Row, "Length")), std::string(Cues->Text(Row, "UserData").value_or(""))});
		}
		for (std::size_t Row = 0; Row < Sequences->RowCount(); ++Row)
		{
			std::vector<uint16> TrackIndices = BigEndianWords(In.Data(*Sequences, Row, "TrackIndex"));
			const uint64 Count = In.Integer(*Sequences, Row, "NumTracks");
			if (Count > TrackIndices.size())
			{
				return MakeError("cue sheet: a sequence names more tracks than it lists");
			}
			TrackIndices.resize(static_cast<std::size_t>(Count));
			std::vector<uint16> Weights = BigEndianWords(Sequences->Data(Row, "TrackValues").value_or(std::span<const uint8>{}));
			if (!Weights.empty() && Weights.size() != TrackIndices.size())
			{
				return MakeError("cue sheet: a sequence weighs other than its tracks");
			}
			Sheet.SequenceList.push_back({std::move(TrackIndices), static_cast<uint16>(In.Integer(*Sequences, Row, "CommandIndex")),
				static_cast<uint8>(In.Integer(*Sequences, Row, "Type")), std::move(Weights), LocalAisacsOf(*Sequences, Row)});
		}
		for (std::size_t Row = 0; Row < Tracks->RowCount(); ++Row)
		{
			Sheet.TrackList.push_back({static_cast<uint16>(In.Integer(*Tracks, Row, "EventIndex")),
				static_cast<uint16>(In.Integer(*Tracks, Row, "CommandIndex")), LocalAisacsOf(*Tracks, Row)});
		}
		for (std::size_t Row = 0; Row < Synths->RowCount(); ++Row)
		{
			const std::vector<uint16> Words = BigEndianWords(In.Data(*Synths, Row, "ReferenceItems"));
			FSynth Synth{{}, static_cast<uint16>(In.Integer(*Synths, Row, "CommandIndex")),
				static_cast<uint8>(In.Integer(*Synths, Row, "Type")),
				std::string(Synths->Text(Row, "VoiceLimitGroupName").value_or("")), LocalAisacsOf(*Synths, Row)};
			for (std::size_t Item = 0; Item + 1 < Words.size(); Item += 2)
			{
				Synth.Items.push_back({static_cast<ECueItem>(Words[Item]), Words[Item + 1]});
			}
			Sheet.SynthList.push_back(std::move(Synth));
		}
		for (std::size_t Row = 0; Commands && Row < Commands->RowCount(); ++Row)
		{
			const std::span<const uint8> List = In.Data(*Commands, Row, "Command");
			Sheet.CommandList.emplace_back(List.begin(), List.end());
		}
		for (std::size_t Row = 0; Row < Waveforms->RowCount(); ++Row)
		{
			Sheet.WaveformList.push_back({static_cast<uint16>(In.Integer(*Waveforms, Row, "MemoryAwbId")),
				static_cast<uint16>(In.Integer(*Waveforms, Row, "StreamAwbId")),
				static_cast<uint8>(In.Integer(*Waveforms, Row, "EncodeType")),
				In.Integer(*Waveforms, Row, "Streaming") != 0, static_cast<uint8>(In.Integer(*Waveforms, Row, "NumChannels")),
				static_cast<uint8>(In.Integer(*Waveforms, Row, "LoopFlag")),
				static_cast<uint16>(In.Integer(*Waveforms, Row, "SamplingRate")),
				static_cast<uint32>(In.Integer(*Waveforms, Row, "NumSamples")),
				static_cast<uint16>(In.Integer(*Waveforms, Row, "ExtensionData"))});
		}
		for (std::size_t Row = 0; Loops && Row < Loops->RowCount(); ++Row)
		{
			Sheet.LoopList.emplace_back(static_cast<uint32>(In.Integer(*Loops, Row, "LoopStart")),
				static_cast<uint32>(In.Integer(*Loops, Row, "LoopEnd")));
		}
		for (std::size_t Row = 0; Strings && Row < Strings->RowCount(); ++Row)
		{
			Sheet.StringList.push_back(In.Text(*Strings, Row, "StringValue"));
		}
		for (std::size_t Row = 0; Aisacs && Row < Aisacs->RowCount(); ++Row)
		{
			Sheet.AisacList.push_back({static_cast<uint16>(In.Integer(*Aisacs, Row, "ControlId")),
				static_cast<uint8>(In.Integer(*Aisacs, Row, "Type")), In.Float(*Aisacs, Row, "RandomRange"),
				static_cast<uint16>(In.Integer(*Aisacs, Row, "AutoModulationIndex")),
				BigEndianWords(In.Data(*Aisacs, Row, "GraphIndexes"))});
		}
		for (std::size_t Row = 0; Graphs && Row < Graphs->RowCount(); ++Row)
		{
			FCueGraph Graph{static_cast<uint16>(In.Integer(*Graphs, Row, "Type")), {}, {}};
			const std::span<const uint8> Controls = In.Data(*Graphs, Row, "Controls");
			for (std::size_t At = 0; At + 4 <= Controls.size(); At += 4)
			{
				Graph.Controls.push_back(std::bit_cast<float>(BigEndian::ReadU32(Controls, At)));
			}
			const std::span<const uint8> Destinations = In.Data(*Graphs, Row, "Destinations");
			for (std::size_t At = 0; At + 2 <= Destinations.size(); At += 2)
			{
				Graph.Destinations.push_back(BigEndian::ReadS16(Destinations, At));
			}
			if (Graph.Controls.size() != Graph.Destinations.size())
			{
				return MakeError("cue sheet: a graph has a value for other than each of its points");
			}
			Sheet.GraphList.push_back(std::move(Graph));
		}
		if (const std::optional<std::span<const uint8>> Memory = Header->Data(0, "AwbFile"); Memory && !Memory->empty())
		{
			TResult<FAfs2Archive> Archive = FAfs2Archive::Parse(*Memory);
			if (!Archive)
			{
				return Archive.Error();
			}
			Sheet.Memory.assign(Memory->begin(), Memory->end());
			Sheet.MemoryHeader = std::move(*Archive);
		}
		if (Stream && Stream->RowCount() == 1)
		{
			TResult<FAfs2Archive> Archive = FAfs2Archive::Parse(In.Data(*Stream, 0, "Header"));
			if (!Archive)
			{
				return Archive.Error();
			}
			Sheet.StreamHeader = std::move(*Archive);
		}
		if (In.bDamaged)
		{
			return MakeError("cue sheet: a column it needs is missing");
		}

		const std::size_t WaveformCount = Sheet.WaveformList.size();
		const std::size_t SynthCount = Sheet.SynthList.size();
		const std::size_t SequenceCount = Sheet.SequenceList.size();
		const std::size_t CommandCount = Sheet.CommandList.size();
		const auto CommandOk = [CommandCount](uint16 Index) { return Index == NoIndex || Index < CommandCount; };
		const auto AisacsOk = [&Sheet](const std::vector<uint16>& List)
		{
			return std::all_of(List.begin(), List.end(), [&](uint16 Index) { return Index < Sheet.AisacList.size(); });
		};
		for (const FCueAisac& Aisac : Sheet.AisacList)
		{
			if (std::any_of(Aisac.Graphs.begin(), Aisac.Graphs.end(), [&](uint16 Graph) { return Graph >= Sheet.GraphList.size(); }))
			{
				return MakeError("cue sheet: an AISAC refers past the graphs");
			}
		}
		for (const FCue& Cue : Sheet.CueList)
		{
			if (!Refers(Cue.Reference, Cue.ReferenceIndex, WaveformCount, SynthCount, SequenceCount))
			{
				return MakeError("cue sheet: a cue refers past its table");
			}
		}
		for (const FCueSequence& Sequence : Sheet.SequenceList)
		{
			if (!CommandOk(Sequence.Command) || !AisacsOk(Sequence.LocalAisacs) ||
				std::any_of(Sequence.Tracks.begin(), Sequence.Tracks.end(), [&](uint16 Track) { return Track >= Sheet.TrackList.size(); }))
			{
				return MakeError("cue sheet: a sequence refers past its tables");
			}
		}
		for (const FCueTrack& Track : Sheet.TrackList)
		{
			if (!CommandOk(Track.Event) || !CommandOk(Track.Command) || !AisacsOk(Track.LocalAisacs))
			{
				return MakeError("cue sheet: a track refers past the commands");
			}
		}
		for (const FSynth& Synth : Sheet.SynthList)
		{
			if (!CommandOk(Synth.Command) || !AisacsOk(Synth.LocalAisacs) || std::any_of(Synth.Items.begin(), Synth.Items.end(), [&](const FSynthItem& Item)
					{ return !Refers(Item.Kind, Item.Index, WaveformCount, SynthCount, SequenceCount); }))
			{
				return MakeError("cue sheet: a synth refers past its tables");
			}
		}
		for (const FWaveform& Waveform : Sheet.WaveformList)
		{
			const std::optional<FAfs2Archive>& Archive = Waveform.bStreamed ? Sheet.StreamHeader : Sheet.MemoryHeader;
			if ((Waveform.Extension != NoIndex && Waveform.Extension >= Sheet.LoopList.size()) || !Archive ||
				!Archive->Find(Waveform.bStreamed ? Waveform.StreamId : Waveform.MemoryId) ||
				(!Waveform.bStreamed && Archive->Find(Waveform.MemoryId)->End > Sheet.Memory.size()))
			{
				return MakeError("cue sheet: a waveform names a wave its archive lacks");
			}
		}
		return Sheet;
	}

	std::span<const uint8> FCueSheet::MemoryWave(const FWaveform& Waveform) const
	{
		if (Waveform.bStreamed || !MemoryHeader)
		{
			return {};
		}
		const FAfs2Wave* Wave = MemoryHeader->Find(Waveform.MemoryId);
		if (!Wave || Wave->End > Memory.size())
		{
			return {};
		}
		return std::span(Memory).subspan(static_cast<std::size_t>(Wave->Start), static_cast<std::size_t>(Wave->End - Wave->Start));
	}

	const FCue* FCueSheet::FindCue(uint32 Id) const
	{
		const auto Found = std::find_if(CueList.begin(), CueList.end(), [Id](const FCue& Cue) { return Cue.Id == Id; });
		return Found == CueList.end() ? nullptr : &*Found;
	}
}
