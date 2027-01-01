#include "Games/RefinedStageScene.h"

#include "Formats/AbilityTree.h"
#include "Formats/MessageSheet.h"
#include "Games/ClassicArt.h"
#include "Games/RefinedStageObjects.h"
#include "Presentation/Interface/InterfaceArtwork.h"
#include "Presentation/Interface/InterfaceLines.h"
#include "Presentation/Interface/SkillScreenView.h"

#include <algorithm>
#include <cstdlib>
#include <iterator>
#include <map>
#include <utility>

namespace Psypher
{
	namespace
	{
		std::optional<FError> ReadLinesInto(std::vector<std::string>& Lines, const FGameFiles& Files, std::string_view Path)
		{
			auto Read = Files.ReadMessages(Path);
			if (!Read) { return Read.Error(); }
			Lines = std::move(*Read);
			return std::nullopt;
		}

		/** The pages a release's manual shows: the PS4's leave out its back cover, the European one the American's after it too. */
		int32 ManualPagesOf(EReleaseId Release)
		{
			return Release == EReleaseId::PlayStation3America ? 46 : Release == EReleaseId::PlayStation4America ? 45 : 44;
		}
	}

	std::optional<FError> FRefinedStageScene::PrepareInterface(const FGameFiles& Files)
	{
		Presentation::FInterfaceArtwork Artwork;
		Artwork.Letters = Files.Letters();
		struct FSheetFiles
		{
			Presentation::FSpriteSheet& Sheet;
			std::string_view Animations, Picture;
		};
		const FSheetFiles Sheets[] = {
			{Artwork.Sprites, "GUI/REHD_Interface.mbs", "GUI/HD_Interface.ftx"},
			{Artwork.Items, "OnMemory/REHD_OnMemory.mbs", "OnMemory/HD_OnMemory.ftx"},
			{Artwork.Effects, "OnMemory/REHD_Effect.mbs", "OnMemory/HD_Effect.ftx"},
			{Artwork.ItemBox, "character/REHD_ItemBox.mbs", "character/HD_ItemBox.ftx"},
			{Artwork.SkillIcons, "OnMemory/REHD_Skill_Icon.mbs", "OnMemory/HD_Skill_Icon.ftx"},
		};
		for (const FSheetFiles& Sheet : Sheets)
		{
			auto Sprites = Animations.Load(Files, Sheet.Animations, EKept::ForScene);
			if (!Sprites) { return Sprites.Error(); }
			auto Picture = ScenePictures.Load(Files, Sheet.Picture, EKept::ForScene);
			if (!Picture) { return Picture.Error(); }
			Sheet.Sheet = {*Sprites, *Picture, Heard()};
		}
		{
			const auto Classic = Files.OfMode(EArchiveSet::Classic);
			if (!Classic) { return Classic.Error(); }
			const auto Sprites = Animations.Load(*Classic, ClassicArtFile("INTERFACE.MBS"), EKept::ForScene);
			if (!Sprites) { return Sprites.Error(); }
			const auto Picture = ScenePictures.Load(*Classic, ClassicArtFile("INTERFACE.FTX"), EKept::ForScene);
			if (!Picture) { return Picture.Error(); }
			Artwork.Classic = {*Sprites, *Picture};
		}
		auto Edges = ScenePictures.Load(Files, "OnMemory/HD_Other.ftx", EKept::ForScene);
		if (!Edges) { return Edges.Error(); }
		Artwork.Edges = *Edges;
		StageObjects->SetPhozonGlow(*Edges);
		constexpr std::size_t RoundShadow = 1;
		if (const auto& Others = ScenePictures.Sets[*Edges]; RoundShadow < Others.size())
		{
			StageObjects->SetRoundShadow(*Edges, {Others[RoundShadow].Width, Others[RoundShadow].Height});
		}
		constexpr std::string_view FontPictures[] = {"HD_font_a.ftx", "HD_font_b.ftx", "HD_font_c.ftx"};
		for (std::size_t Font = 0; Font < std::size(FontPictures); ++Font)
		{
			auto FontPicture = ScenePictures.Load(Files, FontPictures[Font], EKept::ForScene);
			if (!FontPicture) { return FontPicture.Error(); }
			Artwork.Fonts[Font] = {&Artwork.Letters.Font(static_cast<EGameFont>(Font)), *FontPicture};
		}
		if (auto Error = ReadLinesInto(InterfaceLines, Files, "msgsheet/SystemMsg.fms")) { return Error; }
		if (auto Error = ReadLinesInto(ItemNames, Files, "msgsheet/ItemList.fms")) { return Error; }
		// The saved games are sent nowhere: their button for the consoles' network is not named.
		constexpr std::size_t SavesButtons = 0x325;
		if (SavesButtons < InterfaceLines.size())
		{
			InterfaceLines[SavesButtons] = Presentation::WithoutButton(InterfaceLines[SavesButtons], "@#(2)");
		}
		Artwork.Lines = InterfaceLines;
		if (auto Error = ReadLinesInto(ScoreNames, Files, "msgsheet/BattleScore.fms")) { return Error; }
		if (auto Error = ReadLinesInto(AbilityLines, Files, "msgsheet/Ability.fms")) { return Error; }
		if (auto Error = ReadLinesInto(EnemyNames, Files, "msgsheet/ObjName.fms")) { return Error; }
		if (auto Error = ReadLinesInto(HintLines, Files, "MsgSheet/InteriTips.fms")) { return Error; }
		Artwork.ItemNames = ItemNames;
		Artwork.ScoreNames = ScoreNames;
		Artwork.AbilityLines = AbilityLines;
		Artwork.EnemyNames = EnemyNames;
		Artwork.HintLines = HintLines;
		if (Saves != nullptr)
		{
			ReadTrophies(Files);
			TrophyLines = LinesOfTrophies(*Trophies, Saves->Trophies(), Files.Language());
			TrophiesListed = Saves->Trophies().Count();
			Artwork.TrophyLines = TrophyLines;
		}
		Artwork.Language = Files.Language();
		StageObjects->SetInterface(std::move(Artwork));
		Named.reset();
		FollowButtons();
		StageObjects->Objects().Screens.ManualPages = ManualPagesOf(Files.ReleaseId());
		StageObjects->Objects().Screens.TrophyCount = Saves != nullptr ? static_cast<int32>(Trophies->size()) : 0;
		if (Saves != nullptr)
		{
			const auto Sprites = Animations.Load(Files, "GUI/REHD_SAVE_UI.mbs", EKept::ForScene);
			if (!Sprites) { return Sprites.Error(); }
			const auto Picture = ScenePictures.Load(Files, "GUI/HD_SAVE_UI.ftx", EKept::ForScene);
			if (!Picture) { return Picture.Error(); }
			StageObjects->SetSavesSheet({*Sprites, *Picture, Heard()});
		}
		return std::nullopt;
	}

	void FRefinedStageScene::FollowButtons()
	{
		using namespace Presentation;
		const FPortOptions& Port = Round.Options.Port;
		FNamedButtons Now{Round.Options.Buttons, Port.TakesByCross(StageObjects->Settings().OwnWays), Named ? Named->Shown : FButtonsShown()};
		Now.Shown.Follow(Port, PlayedWith);
		if (Named == Now)
		{
			return;
		}
		StageObjects->NameButtons({Now.Codes, Now.bCrossTakes},
			ButtonPages.Of(Now.Shown, *StageObjects->InterfaceSheet().Sprites, ScenePictures));
		Named = Now;
	}

	std::optional<FError> FRefinedStageScene::ReadManual(const FGameFiles& Files)
	{
		if (!StageObjects)
		{
			return std::nullopt;
		}
		std::map<int32, uint32>& Pictures = StageObjects->ManualPictures();
		FManualScreen* Manual = StageObjects->Objects().Screens.Manual.get();
		std::erase_if(Pictures, [this, Manual](const auto& Read)
		{
			const bool bNear = Manual != nullptr && std::abs(Read.first - Manual->Page()) <= FManualScreen::KeptAside;
			if (!bNear)
			{
				ScenePictures.Drop(Read.second);
			}
			return !bNear;
		});
		if (Manual == nullptr)
		{
			return std::nullopt;
		}
		// One a frame, the nearest first.
		for (int32 Aside = 0; Aside <= FManualScreen::KeptAside; ++Aside)
		{
			for (const int32 Page : {Manual->Page() + Aside, Manual->Page() - Aside})
			{
				if (0 <= Page && Page < Manual->Pages() && !Pictures.contains(Page))
				{
					const std::string Number = std::to_string(Page);
					const auto Picture = ScenePictures.Load(Files,
						"OTHER/HD_M" + std::string(2 - std::min<std::size_t>(Number.size(), 2), '0') + Number + ".FTX");
					if (!Picture) { return Picture.Error(); }
					Pictures.emplace(Page, *Picture);
					return std::nullopt;
				}
			}
		}
		Manual->BeginShowing();
		return std::nullopt;
	}

	std::optional<FError> FRefinedStageScene::PrepareSkills(const FGameFiles& Files, EPlatform Platform, int32 Character)
	{
		constexpr std::string_view Names[] = {"GWENDLYN", "CORNELIUS", "MERCEDES", "OSWALD", "VELBET"};
		constexpr std::string_view Letters[] = {"G", "C", "M", "O", "V"};
		if (Character < 0 || static_cast<std::size_t>(Character) >= std::size(Names))
		{
			return std::nullopt;
		}
		const auto At = static_cast<std::size_t>(Character);
		auto Bytes = Files.Read("ABILITY/OSE_" + std::string(Names[At]) + "_P.OAB");
		if (!Bytes) { return Bytes.Error(); }
		auto Read = ReadAbilityTree(*Bytes, Platform);
		if (!Read) { return Read.Error(); }
		SkillTree = std::move(*Read);
		Presentation::FSkillScreenArtwork Art;
		FSkillScreenSheets Sheets;
		const auto LoadSheet = [&](Presentation::FSpriteSheet& Sheet, const std::string& Animated,
			const std::string& Picture) -> std::optional<FError>
		{
			auto Sprites = Animations.Load(Files, Animated, EKept::ForScene);
			if (!Sprites) { return Sprites.Error(); }
			auto Pictured = ScenePictures.Load(Files, Picture, EKept::ForScene);
			if (!Pictured) { return Pictured.Error(); }
			Sheet = {*Sprites, *Pictured, Heard()};
			return std::nullopt;
		};
		const std::string Letter(Letters[At]);
		if (auto Error = LoadSheet(Art.Common, "GUI/REHD_SKILL_COMMON.mbs", "GUI/HD_SKILL_COMMON.ftx")) { return Error; }
		if (auto Error = LoadSheet(Art.Skills[At], "GUI/REHD_SKILL_" + Letter + ".mbs", "GUI/HD_SKILL_" + Letter + ".ftx"))
		{
			return Error;
		}
		if (auto Error = LoadSheet(Art.Abilities[At], "GUI/REHD_VitalSkill_" + Letter + ".mbs",
			"GUI/HD_VitalSkill_" + Letter + ".ftx"))
		{
			return Error;
		}
		auto LightLine = ScenePictures.Load(Files, "GUI/HD_SKILL_LIGHTLINE.ftx", EKept::ForScene);
		if (!LightLine) { return LightLine.Error(); }
		auto NameFont = ScenePictures.Load(Files, "GUI/HD_Skill_Font.ftx", EKept::ForScene);
		if (!NameFont) { return NameFont.Error(); }
		Art.LightLine = *LightLine;
		Art.NameFont = *NameFont;
		Sheets.Common = Art.Common.Sprites;
		Sheets.Skills[At] = Art.Skills[At].Sprites;
		Sheets.Abilities[At] = Art.Abilities[At].Sprites;
		StageObjects->SetSkills(SkillTree, Sheets, Art);
		return std::nullopt;
	}
}
