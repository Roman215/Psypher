#pragma once

#include "Foundation/Result.h"
#include "Foundation/Types.h"

#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace Psypher::Cri
{
	/** A category cues belong to: their volume and limits are set by it. A cue sheet names it by its id. */
	struct FSoundCategory
	{
		std::string Name;
		uint32 Id = 0;
		uint16 Group = 0;
	};

	/** A name synths share, and the most voices of theirs that sound at once. */
	struct FVoiceLimitGroup
	{
		std::string Name;
		uint32 Limit = 0;
	};

	/** An effect on a bus: its kind and its parameters, as stored (big-endian floats). */
	struct FBusEffect
	{
		uint8 Type = 0;
		std::vector<float> Parameters;
	};

	/** A bus's send to another bus. */
	struct FBusSend
	{
		uint8 Type = 0;
		float Level = 0.0f;
		std::string Bus;
	};

	struct FSoundBus
	{
		uint16 Number = 0;
		std::string Name;
		float Volume = 0.0f;
		float PanVolume = 0.0f;
		float PanAngle = 0.0f;
		float PanDistance = 0.0f;
		std::vector<FBusEffect> Effects;
		std::vector<FBusSend> Sends;
	};

	/** A named set of the buses that a DSP setting's buses change to. */
	struct FBusSnapshot
	{
		std::string Name;
		std::vector<FSoundBus> Buses;
	};

	/** A DSP setting: its buses, and the snapshots that change them (its own buses first, under no name). */
	struct FDspSetting
	{
		std::string Name;
		std::vector<FSoundBus> Buses;
		std::vector<FBusSnapshot> Snapshots;
	};

	/** A control the game may give a value to, by name or id. */
	struct FAisacControl
	{
		std::string Name;
		uint16 Id = 0;
	};

	struct FGameVariable
	{
		std::string Name;
		float DefaultValue = 0.0f;
	};

	/**
	 * CRI's ADX2 configuration (`.acf`): the project's categories, voice limit groups, DSP settings with their buses,
	 * effects, sends and snapshots, AISAC controls and game variables, each a table (@UTF) in a column of the header's
	 * one row. Refused when a bus, effect, send or snapshot refers past its table.
	 */
	class FSoundConfiguration
	{
	public:
		PSYPHERCORE_API static TResult<FSoundConfiguration> Parse(std::span<const uint8> Bytes);

		const std::string& Name() const { return ConfigurationName; }
		uint32 Version() const { return ConfigurationVersion; }
		uint8 CategoriesPerPlayback() const { return PerPlayback; }
		/** By index; a category's id is its own. */
		const std::vector<FSoundCategory>& Categories() const { return CategoryList; }
		const std::vector<FVoiceLimitGroup>& VoiceLimitGroups() const { return GroupList; }
		const std::vector<FDspSetting>& DspSettings() const { return SettingList; }
		const std::vector<FAisacControl>& AisacControls() const { return ControlList; }
		const std::vector<FGameVariable>& GameVariables() const { return VariableList; }

		PSYPHERCORE_API const FSoundCategory* FindCategory(uint32 Id) const;
		PSYPHERCORE_API const FVoiceLimitGroup* FindVoiceLimitGroup(std::string_view Name) const;
		PSYPHERCORE_API const FDspSetting* FindDspSetting(std::string_view Name) const;

	private:
		FSoundConfiguration() = default;

		std::string ConfigurationName;
		uint32 ConfigurationVersion = 0;
		uint8 PerPlayback = 0;
		std::vector<FSoundCategory> CategoryList;
		std::vector<FVoiceLimitGroup> GroupList;
		std::vector<FDspSetting> SettingList;
		std::vector<FAisacControl> ControlList;
		std::vector<FGameVariable> VariableList;
	};
}
