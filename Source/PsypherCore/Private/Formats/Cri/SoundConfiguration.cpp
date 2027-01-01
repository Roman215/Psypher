#include "Formats/Cri/SoundConfiguration.h"

#include "Formats/Cri/HeaderTables.h"
#include "Formats/Cri/UtfTable.h"
#include "Foundation/BigEndian.h"

#include <algorithm>
#include <bit>
#include <optional>

namespace Psypher::Cri
{
	namespace
	{
		constexpr uint64 NoIndex = 0xFFFF;

		/** The rows a start index and a count name, when they lie inside a table of Rows (none, from no index). */
		std::optional<std::pair<std::size_t, std::size_t>> Span(uint64 Start, uint64 Count, std::size_t Rows)
		{
			if (Start == NoIndex)
			{
				return Count == 0 ? std::optional(std::pair<std::size_t, std::size_t>(0, 0)) : std::nullopt;
			}
			if (Start + Count > Rows)
			{
				return std::nullopt;
			}
			return std::pair(static_cast<std::size_t>(Start), static_cast<std::size_t>(Count));
		}

		/** The buses, effects and sends of the DSP settings, read row by row from their three tables. */
		class FBusReader
		{
		public:
			FBusReader(FHeaderTables& InIn, const FUtfTable& InBuses, const std::optional<FUtfTable>& InEffects,
				const std::optional<FUtfTable>& InSends, const std::vector<std::string>& InNames)
				: In(InIn), Buses(InBuses), Effects(InEffects), Sends(InSends), Names(InNames)
			{
			}

			TResult<std::vector<FSoundBus>> Read(uint64 Start, uint64 Count)
			{
				const std::optional<std::pair<std::size_t, std::size_t>> Rows = Span(Start, Count, Buses.RowCount());
				if (!Rows)
				{
					return MakeError("sound configuration: buses past their table");
				}
				std::vector<FSoundBus> Out;
				for (std::size_t Row = Rows->first; Row < Rows->first + Rows->second; ++Row)
				{
					TResult<FSoundBus> Bus = ReadBus(Row);
					if (!Bus)
					{
						return Bus.Error();
					}
					Out.push_back(std::move(*Bus));
				}
				return Out;
			}

		private:
			TResult<FSoundBus> ReadBus(std::size_t Row)
			{
				FSoundBus Bus;
				Bus.Number = static_cast<uint16>(In.Integer(Buses, Row, "BusNo"));
				const std::optional<std::string> Name = BusName(In.Integer(Buses, Row, "BusNameIndex"));
				Bus.Volume = In.Float(Buses, Row, "Volume");
				Bus.PanVolume = In.Float(Buses, Row, "Pan3dVolume");
				Bus.PanAngle = In.Float(Buses, Row, "Pan3dAngle");
				Bus.PanDistance = In.Float(Buses, Row, "Pan3dDistance");
				const auto EffectRows = Span(In.Integer(Buses, Row, "StartFxIndex"), In.Integer(Buses, Row, "NumFxs"),
					Effects ? Effects->RowCount() : 0);
				const auto SendRows = Span(In.Integer(Buses, Row, "StartBusLinkIndex"), In.Integer(Buses, Row, "NumBusLinks"),
					Sends ? Sends->RowCount() : 0);
				if (!Name || !EffectRows || !SendRows)
				{
					return MakeError("sound configuration: a bus refers past its tables");
				}
				Bus.Name = *Name;
				for (std::size_t Effect = EffectRows->first; Effect < EffectRows->first + EffectRows->second; ++Effect)
				{
					const std::span<const uint8> Blob = In.Data(*Effects, Effect, "Parameters");
					FBusEffect Out{static_cast<uint8>(In.Integer(*Effects, Effect, "FxType")), {}};
					for (std::size_t At = 0; At + 4 <= Blob.size(); At += 4)
					{
						Out.Parameters.push_back(std::bit_cast<float>(BigEndian::ReadU32(Blob, At)));
					}
					Bus.Effects.push_back(std::move(Out));
				}
				for (std::size_t Send = SendRows->first; Send < SendRows->first + SendRows->second; ++Send)
				{
					const std::optional<std::string> Target = BusName(In.Integer(*Sends, Send, "BusNameIndex"));
					if (!Target)
					{
						return MakeError("sound configuration: a send names no bus");
					}
					Bus.Sends.push_back({static_cast<uint8>(In.Integer(*Sends, Send, "Type")), In.Float(*Sends, Send, "SendLevel"),
						*Target});
				}
				return Bus;
			}

			std::optional<std::string> BusName(uint64 Index) const
			{
				return Index < Names.size() ? std::optional(Names[static_cast<std::size_t>(Index)]) : std::nullopt;
			}

			FHeaderTables& In;
			const FUtfTable& Buses;
			const std::optional<FUtfTable>& Effects;
			const std::optional<FUtfTable>& Sends;
			const std::vector<std::string>& Names;
		};
	}

	TResult<FSoundConfiguration> FSoundConfiguration::Parse(std::span<const uint8> Bytes)
	{
		TResult<FUtfTable> Header = FUtfTable::Parse(Bytes);
		if (!Header || Header->RowCount() != 1)
		{
			return MakeError("sound configuration: no header table");
		}
		FHeaderTables In(*Header);
		const std::optional<FUtfTable> Categories = In.Table("CategoryTable");
		const std::optional<FUtfTable> CategoryNames = In.Table("CategoryNameTable");
		const std::optional<FUtfTable> Groups = In.Table("VoiceLimitGroupTable");
		const std::optional<FUtfTable> Settings = In.Table("DspSettingTable");
		const std::optional<FUtfTable> Snapshots = In.Table("DspSettingSnapshotTable");
		const std::optional<FUtfTable> Buses = In.Table("BusTable");
		const std::optional<FUtfTable> Effects = In.Table("DspFxTable");
		const std::optional<FUtfTable> Sends = In.Table("BusLinkTable");
		const std::optional<FUtfTable> BusNames = In.Table("BusNameTable");
		const std::optional<FUtfTable> Controls = In.Table("AisacControlNameTable");
		const std::optional<FUtfTable> Variables = In.Table("GameVariableTable");
		const std::optional<FUtfTable> VariableNames = In.Table("GameVariableNameTable");
		if (!Categories || !CategoryNames || !Settings || !Buses || !BusNames || In.bDamaged)
		{
			return MakeError("sound configuration: a table it needs is missing or damaged");
		}

		FSoundConfiguration Out;
		Out.ConfigurationName = In.Text(*Header, 0, "Name");
		Out.ConfigurationVersion = static_cast<uint32>(In.Integer(*Header, 0, "Version"));
		Out.PerPlayback = static_cast<uint8>(In.Integer(*Header, 0, "CategoriesParPlayback"));

		Out.CategoryList.resize(Categories->RowCount());
		for (std::size_t Row = 0; Row < Categories->RowCount(); ++Row)
		{
			Out.CategoryList[Row].Id = static_cast<uint32>(In.Integer(*Categories, Row, "Id"));
			Out.CategoryList[Row].Group = static_cast<uint16>(In.Integer(*Categories, Row, "GroupIndex"));
		}
		for (std::size_t Row = 0; Row < CategoryNames->RowCount(); ++Row)
		{
			const uint64 Index = In.Integer(*CategoryNames, Row, "Index");
			if (Index >= Out.CategoryList.size())
			{
				return MakeError("sound configuration: a category's name names no category");
			}
			Out.CategoryList[static_cast<std::size_t>(Index)].Name = In.Text(*CategoryNames, Row, "Name");
		}
		for (std::size_t Row = 0; Groups && Row < Groups->RowCount(); ++Row)
		{
			Out.GroupList.push_back({In.Text(*Groups, Row, "GroupName"), static_cast<uint32>(In.Integer(*Groups, Row, "MaxNumbers"))});
		}

		std::vector<std::string> Names;
		for (std::size_t Row = 0; Row < BusNames->RowCount(); ++Row)
		{
			Names.push_back(In.Text(*BusNames, Row, "StringValue"));
		}
		FBusReader BusReader(In, *Buses, Effects, Sends, Names);
		for (std::size_t Row = 0; Row < Settings->RowCount(); ++Row)
		{
			FDspSetting Setting;
			Setting.Name = In.Text(*Settings, Row, "Name");
			TResult<std::vector<FSoundBus>> Own = BusReader.Read(In.Integer(*Settings, Row, "StartIndex"),
				In.Integer(*Settings, Row, "NumBuses"));
			const auto SnapshotRows = Span(In.Integer(*Settings, Row, "SnapshotStartIndex"),
				In.Integer(*Settings, Row, "NumSnapshots"), Snapshots ? Snapshots->RowCount() : 0);
			if (!Own || !SnapshotRows)
			{
				return MakeError("sound configuration: a DSP setting refers past its tables");
			}
			Setting.Buses = std::move(*Own);
			for (std::size_t Snapshot = SnapshotRows->first; Snapshot < SnapshotRows->first + SnapshotRows->second; ++Snapshot)
			{
				TResult<std::vector<FSoundBus>> SnapshotBuses = BusReader.Read(In.Integer(*Snapshots, Snapshot, "StartIndex"),
					In.Integer(*Snapshots, Snapshot, "NumBuses"));
				if (!SnapshotBuses)
				{
					return SnapshotBuses.Error();
				}
				Setting.Snapshots.push_back({In.Text(*Snapshots, Snapshot, "Name"), std::move(*SnapshotBuses)});
			}
			Out.SettingList.push_back(std::move(Setting));
		}

		for (std::size_t Row = 0; Controls && Row < Controls->RowCount(); ++Row)
		{
			Out.ControlList.push_back({In.Text(*Controls, Row, "AisacControlName"),
				static_cast<uint16>(In.Integer(*Controls, Row, "AisacControlId"))});
		}
		for (std::size_t Row = 0; Variables && Row < Variables->RowCount(); ++Row)
		{
			Out.VariableList.push_back({"", In.Float(*Variables, Row, "DefaultValue")});
		}
		for (std::size_t Row = 0; VariableNames && Row < VariableNames->RowCount(); ++Row)
		{
			const uint64 Index = In.Integer(*VariableNames, Row, "Index");
			if (Index >= Out.VariableList.size())
			{
				return MakeError("sound configuration: a game variable's name names no variable");
			}
			Out.VariableList[static_cast<std::size_t>(Index)].Name = In.Text(*VariableNames, Row, "Name");
		}
		if (In.bDamaged)
		{
			return MakeError("sound configuration: a column it needs is missing");
		}
		return Out;
	}

	const FSoundCategory* FSoundConfiguration::FindCategory(uint32 Id) const
	{
		const auto Found = std::find_if(CategoryList.begin(), CategoryList.end(),
			[Id](const FSoundCategory& Category) { return Category.Id == Id; });
		return Found == CategoryList.end() ? nullptr : &*Found;
	}

	const FVoiceLimitGroup* FSoundConfiguration::FindVoiceLimitGroup(std::string_view Name) const
	{
		const auto Found = std::find_if(GroupList.begin(), GroupList.end(),
			[Name](const FVoiceLimitGroup& Group) { return Group.Name == Name; });
		return Found == GroupList.end() ? nullptr : &*Found;
	}

	const FDspSetting* FSoundConfiguration::FindDspSetting(std::string_view Name) const
	{
		const auto Found = std::find_if(SettingList.begin(), SettingList.end(),
			[Name](const FDspSetting& Setting) { return Setting.Name == Name; });
		return Found == SettingList.end() ? nullptr : &*Found;
	}
}
