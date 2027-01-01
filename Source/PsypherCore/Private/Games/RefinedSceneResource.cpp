#include "Games/RefinedSceneResource.h"

#include "Formats/ItemTree.h"
#include "Games/GameFiles.h"
#include "Games/Mods.h"

#include <algorithm>
#include <iterator>

namespace Psypher
{
	namespace
	{
		void RestoreWinterhornSpeech(FSceneScript& Script)
		{
			if (Script.Pages.empty()) { return; }
			auto& Tracks = Script.Pages.front().Tracks;
			const auto Player = std::ranges::find(Tracks, "player", &FSceneTrack::Actor);
			if (Player == Tracks.end()) { return; }
			struct FCue { uint16 Tick; std::string_view Pose, Command; };
			static constexpr FCue Cues[] = {
				{493,"E2_STAND_A_2","TALK_START"}, {535,"E2_STAND_A_1","TALK_END"},
				{593,"E2_STAND_A_2","TALK_START"}, {645,"E2_STAND_A_1","TALK_END"},
				{733,"E2_STAND_C_2","TALK_START"}, {796,"E2_STAND_C_1","TALK_END"},
				{850,"E2_STAND_C_2","TALK_START"}, {920,"E2_STAND_C_1","TALK_END"}
			};
			for (auto& Key : Player->Keys)
			{
				if (Key.Kind != ESceneKeyKind::Animate || Key.Length != 1 || !Key.NextAnimation.empty()) { continue; }
				const auto Cue = std::ranges::find(Cues, Key.Start, &FCue::Tick);
				if (Cue == std::end(Cues) || Cue->Pose != Key.Animation) { continue; }
				Key.Kind = ESceneKeyKind::Command;
				Key.Command = Cue->Command;
				Key.Fields = 0;
				Key.Animation.clear();
			}
		}
	}

	FMapStageResources MapStageResources(const FItemTree& Round, const FMapStageFields& Stage)
	{
		return {Round.ResourcePath(Stage.OsbResID).substr(0, 259), Round.ResourcePath(Stage.OebResID).substr(0, 259),
			Round.ResourcePath(Stage.DramaFmsResID).substr(0, 259)};
	}

	std::string_view CharacterScenePath(const FItemTree& Arrangement, const FCharacterFields& Character)
	{
		return Arrangement.ResourcePath(Character.OdbResID);
	}

	TResult<FRefinedSceneResource> LoadRefinedScene(const FGameFiles& Files, std::string_view StagePath, bool EnglishVoices,
		EWinterhornSpeech WinterhornSpeech)
	{
		FRefinedSceneResource Resource{std::string(StagePath), {}, false};
		if (EnglishVoices && Files.HasEnglishVoices())
		{
			constexpr std::string_view Directory = "EventTxt/";
			std::size_t Pos = 0;
			while ((Pos = Resource.Path.find(Directory, Pos)) != std::string::npos)
			{
				Pos += Directory.size();
				Resource.Path.insert(Pos, "US_");
				Pos += 3;
			}
		}
		auto Bytes = Files.Read(Resource.Path);
		if (!Bytes) { return Bytes.Error(); }
		auto Script = ReadSceneScript(*Bytes);
		if (!Script) { return Script.Error(); }
		Resource.Script = std::move(*Script);
		if (WinterhornSpeech == EWinterhornSpeech::RestoreTalkCommands &&
			FoldedPath(Resource.Path) == "EVENTTXT/US_C3_1_4.ODB")
		{
			RestoreWinterhornSpeech(Resource.Script);
		}
		Resource.HasPlayerTrack = std::ranges::any_of(Resource.Script.Pages, [](const FScenePage& Page) {
			return std::ranges::any_of(Page.Tracks, [](const FSceneTrack& Track) { return Track.Actor == "player"; });
		});
		return Resource;
	}

	const FScenePage* SelectRefinedScenePage(const FSceneScript& Script, EScenePageSource Source,
		int32 RequestedPage, bool SwitchScene, int32 SwitchPhase)
	{
		if (Source == EScenePageSource::SuppliedScript) { RequestedPage = 0; }
		else if (RequestedPage < 0) { RequestedPage = SwitchScene && SwitchPhase == 0 ? 1 : 0; }
		const auto Index = static_cast<std::size_t>(RequestedPage);
		return Index < Script.Pages.size() ? &Script.Pages[Index] : nullptr;
	}
}
