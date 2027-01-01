#include "Games/RefinedStageTalk.h"

#include "Formats/BalloonLayouts.h"
#include "Formats/MessageSheet.h"
#include "Games/GameFiles.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/RefinedView.h"

#include <algorithm>

namespace Psypher
{
	namespace
	{
		constexpr std::string_view WorldSheet = "msgsheet/DramaMsg_GLOBAL.fms";

		/** A merchant's scene that is no story's own (those numbered G6), or one on a stage without lines. */
		bool SpeaksByWorldSheet(const FStageTalkScene& Scene, std::string_view StageSheet)
		{
			return Scene.bMerchants && (StageSheet.empty() || Scene.Path.find("G6") != std::string::npos);
		}

	}

	TResult<Presentation::FStageTalkFiles> LoadStageTalk(const FGameFiles& Files, EReleaseId Release,
		const FRefinedParameters& Parameters, std::string_view SheetPath, std::span<const FStageTalkScene> Scenes,
		bool bEnglishVoices, EWinterhornSpeech WinterhornSpeech)
	{
		const EPlatform Platform = ReleasePlatform(Release);
		Presentation::FStageTalkFiles Talk;
		Talk.Letters = Files.Letters();
		Talk.Style = Presentation::FSceneBalloonStyle::Read(Parameters);
		auto GameLines = Files.ReadMessages("msgsheet/SystemMsg.fms");
		if (!GameLines) { return GameLines.Error(); }
		Talk.GameLines = std::move(*GameLines);
		if (!SheetPath.empty())
		{
			auto Lines = Files.ReadMessages(SheetPath);
			if (!Lines) { return Lines.Error(); }
			Talk.Lines = std::move(*Lines);
		}
		const bool bWorldLines = std::ranges::any_of(Scenes,
			[SheetPath](const FStageTalkScene& Scene) { return SpeaksByWorldSheet(Scene, SheetPath); });
		if (bWorldLines)
		{
			auto Lines = Files.ReadMessages(WorldSheet);
			if (!Lines) { return Lines.Error(); }
			Talk.WorldLines = std::move(*Lines);
		}
		FBalloonLayouts Layouts;
		constexpr std::string_view LayoutsFile = "Other/EventMsgInfo_RE.bin";
		// The Japanese release has none: its balloons stand where their scenes' own keys put them.
		if ((!SheetPath.empty() || bWorldLines) && Files.Has(LayoutsFile))
		{
			auto LayoutBytes = Files.Read(LayoutsFile);
			if (!LayoutBytes) { return LayoutBytes.Error(); }
			auto Read = ReadBalloonLayouts(*LayoutBytes, Platform);
			if (!Read) { return Read.Error(); }
			Layouts = std::move(*Read);
		}
		for (const FStageTalkScene& Named : Scenes)
		{
			const std::string& Path = Named.Path;
			if (Path.empty() || Talk.Scripts.contains(Path))
			{
				continue;
			}
			auto Scene = LoadRefinedScene(Files, Path, bEnglishVoices, WinterhornSpeech);
			if (!Scene) { return Scene.Error(); }
			Presentation::FStageTalkScript Script{std::move(*Scene), {}, SpeaksByWorldSheet(Named, SheetPath)};
			const std::string_view Sheet = Script.bWorldLines ? WorldSheet : SheetPath;
			if (!Sheet.empty() && !Script.Scene.Script.Pages.empty())
			{
				auto Lines = Presentation::PrepareSceneBalloonPlacements(Layouts, Sheet, Script.Scene.Script.Pages.front());
				if (!Lines) { return Lines.Error(); }
				Script.Lines = std::move(*Lines);
			}
			Talk.Scripts.emplace(Path, std::move(Script));
		}
		return Talk;
	}
}
