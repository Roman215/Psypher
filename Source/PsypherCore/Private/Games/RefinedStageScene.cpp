#include "Games/RefinedStageScene.h"

#include "Games/RefinedSceneResource.h"
#include "Games/RefinedSpriteResource.h"
#include "Games/SceneryResources.h"
#include "Presentation/RefinedViews.h"
#include "Presentation/SpriteSubmission.h"
#include "Presentation/StageCameraViews.h"
#include "Simulation/Enemies/EnemyFactory.h"
#include "Simulation/Props/StageGrowth.h"
#include "Simulation/Props/StagePiece.h"
#include "Simulation/StageGeometry.h"
#include "Simulation/StageItems.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <map>
#include <utility>

namespace Psypher
{
	namespace
	{
		/** The signs that stand on the radar beside a body's shapes: what they stand beside, and their files. */
		struct FOtherSign
		{
			std::string_view Beside;
			ERadarSign Which;
			std::string_view Shapes, Drawn;
		};
		constexpr FOtherSign OtherSigns[] = {
			{"Icon_RE/REHD_OnMemory_Icon_RE.mbs", ERadarSign::Mark,
				"Icon_EX/REHD_OnMemory_Icon_EX.mbs", "Icon_EX/HD_OnMemory_Icon_EX.ftx"},
			{"Icon_RE/REHD_LeavanthanEgg_Icon_RE.mbs", ERadarSign::Mark,
				"Icon_EX/REHD_LeavanthanEgg_Icon_EX.mbs", "Icon_EX/HD_LeavanthanEgg_Icon_EX.ftx"},
			{"Icon_RE/REHD_LeavanthanEgg_Icon_RE.mbs", ERadarSign::Broken,
				"Icon_RE/REHD_LeavanthanEgg_Icon_RE_NC.mbs", "Icon_RE/HD_LeavanthanEgg_Icon_RE_NC.ftx"},
		};

		Presentation::FSpriteLook SceneryLook(const Presentation::FStageScenerySprite& Scenery)
		{
			Presentation::FSpriteLook Look;
			Look.FogColours[0] = {Scenery.Fog.Red, Scenery.Fog.Green, Scenery.Fog.Blue, 255};
			Look.FogAmount = Scenery.Fog.Alpha;
			Look.FogColours[1] = {Scenery.AreaFog.Red, Scenery.AreaFog.Green, Scenery.AreaFog.Blue, 255};
			Look.FogBlend = Scenery.AreaFog.Alpha;
			Look.FogSwitch = Scenery.bFogs ? 1 : 0;
			return Look;
		}

		/** What a list's screen shows of the stage in one of its views. */
		FStageCameraBounds LaneSeen(const Presentation::FDisplayList& Views, std::size_t View)
		{
			return Presentation::StageLaneBounds(Simulation::Invert(Views.Settings[View].Pixels), Views.Screen.Width,
				Presentation::RefinedScreenHeight);
		}
	}

	TResult<std::unique_ptr<FRefinedStageScene>> FRefinedStageScene::Load(const FGameFiles& Files, EPlatform Platform,
		std::string_view StagePath, uint16 DisplayGroups)
	{
		std::unique_ptr<FRefinedStageScene> Scene(new FRefinedStageScene());
		if (auto Failed = Scene->BindStage(Files, Platform, StagePath, DisplayGroups)) { return *Failed; }
		return Scene;
	}

	std::optional<FError> FRefinedStageScene::BindStage(const FGameFiles& Files, EPlatform Platform,
		std::string_view StagePath, uint16 DisplayGroups)
	{
		auto Bytes = Files.Read(StagePath);
		if (!Bytes) { return Bytes.Error(); }
		auto Read = ReadItemTree(*Bytes, Platform);
		if (!Read) { return MakeError(std::string(StagePath) + ": " + Read.Error().Message); }

		Fixtures.reset();
		Layers.reset();
		Tree = std::make_unique<FItemTree>(std::move(*Read));
		StageNumber = StageFileNumber(StagePath);
		// A map's stage shows the map's display groups, and stands as its rules have left it.
		Layers = std::make_unique<FStageLayers>(*Tree, Map, static_cast<uint32>(StageIndex));
		if (Map == nullptr)
		{
			Layers->SetDisplayGroups(DisplayGroups);
		}
		else if (auto Restored = Layers->Restore(RoundMemory.Progress); !Restored)
		{
			return MakeError(std::string(StagePath) + ": " + Restored.Error().Message);
		}
		auto Layout = BuildStageGeometry(*Layers);
		if (!Layout) { return Layout.Error(); }
		CameraLayout = std::move(*Layout);
		Fixtures = std::make_unique<FStageFixtures>(*Layers, CameraLayout);
		Fixtures->CameraMiddle = [this](int32 View) { return CameraMiddle(static_cast<std::size_t>(View)); };
		Lanes.clear();
		Lanes.resize(CameraLayout.Lanes.size());
		FarLanes = {};
		Presentation::SetupRefinedViews(List);
		Presentation::SetupRefinedViews(Measured);
		if (auto Failed = ReadRadar(Files)) { return Failed; }

		for (const Presentation::FStageSceneryItem& Item : Presentation::StageSceneryItems(*Tree))
		{
			const FSceneryResources Resources = SceneryResources(*Tree, Item.Fields.Sprite);
			if (Resources.Animation.empty() || Resources.Picture.empty()) { continue; }
			auto Animation = Animations.Load(Files, Resources.Animation);
			if (!Animation) { return Animation.Error(); }
			auto Picture = ScenePictures.Load(Files, Resources.Picture);
			if (!Picture) { return Picture.Error(); }
			FStageFixtures::FScenery Scenery;
			Scenery.Picture = *Picture;
			if (Scenery.Sprite.Bind(Item, **Animation, *Layers))
			{
				Fixtures->Scenery.push_back(std::move(Scenery));
			}
		}
		return ReadPieces(Files);
	}

	std::optional<FError> FRefinedStageScene::ReadPieces(const FGameFiles& Files)
	{
		VisitStageItems(*Tree, [this](const FItem& Node, FStageItemAssignment Assignment)
		{
			if (const auto* Fields = std::get_if<FStageCharacterFields>(&Node.Fields))
			{
				Fixtures->Pieces.push_back({.Fields = *Fields, .ItemIndex = Assignment.Index, .View = Assignment.View});
			}
		});
		for (FStageFixtures::FPiece& Piece : Fixtures->Pieces)
		{
			const auto Read = [&](std::string_view Animation, std::string_view Picture, const FSpriteAnimationSet*& Sprites,
				uint32& Held) -> std::optional<FError>
			{
				auto Set = Animations.Load(Files, Animation);
				if (!Set) { return Set.Error(); }
				auto Loaded = ScenePictures.Load(Files, Picture);
				if (!Loaded) { return Loaded.Error(); }
				Sprites = *Set;
				Held = *Loaded;
				return std::nullopt;
			};
			const FSceneryResources Resources = SceneryResources(*Tree, Piece.Fields.Sprite);
			if (auto Failed = Read(Resources.Animation, Resources.Picture, Piece.Sprites, Piece.Picture)) { return Failed; }
			// Of all that breaks only the fruit has a sign on the radar.
			if (Tree->ResourcePath(Piece.Fields.Sprite.MbsResID).ends_with("FRUIT00.MBS"))
			{
				if (auto Failed = Read("Icon_RE/REHD_Fruit00_Icon_RE.mbs", "Icon_RE/HD_Fruit00_Icon_RE.ftx", Piece.Sign,
					Piece.SignPicture)) { return Failed; }
			}
		}
		return std::nullopt;
	}

	std::optional<FError> FRefinedStageScene::ReadRadar(const FGameFiles& Files)
	{
		Radar = {};
		const auto* Cut = std::get_if<FStageTreeFields>(&Tree->Root.Fields);
		const auto Stage = std::ranges::find_if(Tree->Root.Children, [](const FItem& Item)
		{
			return std::holds_alternative<FStageFields>(Item.Fields);
		});
		if (Cut == nullptr || Stage == Tree->Root.Children.end())
		{
			return std::nullopt;
		}
		const FStageFields& Fields = std::get<FStageFields>(Stage->Fields);
		Radar.Cut = *Cut;
		Radar.Least = Fields.CamLimitMin;
		Radar.Most = Fields.CamLimitMax;
		// Told of by its name alone; the Refined picture is another.
		constexpr std::string_view Folder = "Radar/";
		const std::string_view Told = Tree->ResourcePath(Fields.RadarFtxResID);
		if (!Told.starts_with(Folder))
		{
			return std::nullopt;
		}
		const std::string Path = std::string(Folder) + "HD_R" + std::string(Told.substr(Folder.size()));
		if (!Files.Has(Path))
		{
			return std::nullopt;
		}
		auto Picture = ScenePictures.Load(Files, Path);
		if (!Picture) { return Picture.Error(); }
		Radar.Picture = *Picture;
		return std::nullopt;
	}

	TResult<Presentation::FSpriteSheet> FRefinedStageScene::LoadBody(const FGameFiles& Files,
		const FRefinedActorAssets& Assets, EKept Kept)
	{
		auto Body = Animations.Load(Files, Assets, Kept);
		if (!Body) { return Body.Error(); }
		auto Picture = ScenePictures.Load(Files, Assets.Picture, Kept);
		if (!Picture) { return Picture.Error(); }
		if (auto Failed = LoadSign(Files, Assets, **Body, Kept)) { return *Failed; }
		return Presentation::FSpriteSheet{*Body, *Picture};
	}

	std::optional<FError> FRefinedStageScene::LoadSign(const FGameFiles& Files, const FRefinedActorAssets& Assets,
		const FSpriteAnimationSet& Body, EKept Kept)
	{
		const auto Load = [&](std::string_view Shapes, std::string_view Drawn, ERadarSign Which) -> std::optional<FError>
		{
			// Not every file that is named exists: such a body has no sign.
			if (!Files.Has(Shapes) || !Files.Has(Drawn))
			{
				return std::nullopt;
			}
			auto Sign = Animations.Load(Files, Shapes, Kept);
			if (!Sign) { return Sign.Error(); }
			auto Picture = ScenePictures.Load(Files, Drawn, Kept);
			if (!Picture) { return Picture.Error(); }
			StageObjects->SetRadarSign(Body, {*Sign, *Picture}, Which);
			return std::nullopt;
		};
		if (auto Failed = Load(Assets.IconAnimation, Assets.IconPicture, ERadarSign::Shape)) { return Failed; }
		for (const FOtherSign& Other : OtherSigns)
		{
			if (Other.Beside != Assets.IconAnimation) { continue; }
			if (auto Failed = Load(Other.Shapes, Other.Drawn, Other.Which)) { return Failed; }
		}
		return std::nullopt;
	}

	std::optional<FError> FRefinedStageScene::LoadSummoned(const FGameFiles& Files, int32 Type)
	{
		for (const auto& [SummonedType, SummonedVariant] : SummonedCharacters(Type))
		{
			FCharacterFields Summoned;
			Summoned.ObjType = SummonedType;
			Summoned.VariType = SummonedVariant;
			const FRefinedActorAssets* Assets = RefinedActorAssets(Summoned);
			if (Assets == nullptr)
			{
				return MakeError("No character " + std::to_string(SummonedType) + "/" + std::to_string(SummonedVariant));
			}
			auto Body = LoadBody(Files, *Assets);
			if (!Body) { return Body.Error(); }
			StageObjects->AddSummonedBody(SummonedType, SummonedVariant, *Body->Sprites, Body->Picture);
		}
		for (const FShotSprites& Shots : RefinedShotSprites(Type))
		{
			auto Sprites = LoadBody(Files, Shots.Assets);
			if (!Sprites) { return Sprites.Error(); }
			StageObjects->AddShotSprites(Type, Shots.Variant, *Sprites->Sprites, Sprites->Picture);
		}
		return std::nullopt;
	}

	std::optional<FError> FRefinedStageScene::PrepareObjects(const FGameFiles& Files, EPlatform Platform)
	{
		if (StageObjects)
		{
			return std::nullopt;
		}
		if (!Tuning)
		{
			// The C library's rand is the build's own: the PS3's shuffled generator, the PS4's wide one.
			LibraryRandom = Simulation::FLibraryRand(Platform == EPlatform::PlayStation3 ? Simulation::ELibraryRand::Shuffled
				: Simulation::ELibraryRand::Wide);
			auto Registry = Files.Read("DbReg/DbReg.drg");
			if (!Registry) { return Registry.Error(); }
			auto Read = ReadRefinedParameters(*Registry, Platform);
			if (!Read) { return Read.Error(); }
			Tuning = std::make_unique<FRefinedParameters>(std::move(*Read));
		}
		StageObjects = FRefinedStageObjects::Make(*Tuning, CameraLayout, Random, LibraryRandom);
		StageObjects->Objects().Fixtures = Fixtures.get();
		StageObjects->Objects().Archive = &Archive;
		StageObjects->Settings().Options = Round.Options;
		StageObjects->Settings().TakePortOptions();
		StageObjects->Settings().OwnWays = WaysOf(Files.Copy());
		StageObjects->Settings().Languages = Files.Languages();
		StageObjects->Settings().bHasEnglishVoices = Files.HasEnglishVoices();
		StageObjects->Objects().Screens.Places = Places.get();
		StageObjects->Objects().Screens.Window = Window;
		StageObjects->Objects().Screens.Mods = Mods;
		StageObjects->Objects().Screens.Updates = Updates;
		if (bHeard)
		{
			if (auto Failed = PrepareSound(Files)) { return Failed; }
			StageObjects->SetSounds(Sound->Stage(), Sound->Music());
		}
		// The stage's draw pass measures its character lane from the views the camera has just published (with the
		// player on the stage; without her, the views as the capture's camera last left them).
		StageObjects->SetLaneMeasure([this](const FStageCameraViews& Views)
		{
			if (Player() != nullptr)
			{
				Presentation::PublishStageCameraViews(Measured, CameraLayout, Views);
			}
			return CharacterLaneCorners();
		});
		// Its lanes go round with her: those kept with the character lane or the stage's loop by its width, the others by
		// her shift at their own rate.
		StageObjects->SetLaneWrap([this](float Shift)
		{
			const float Synced = Shift > 0.0f ? CameraLayout.StageWidth : -CameraLayout.StageWidth;
			for (std::size_t Index = 0; Index < Lanes.size() && Index < CameraLayout.Lanes.size(); ++Index)
			{
				const FLaneFields& Lane = CameraLayout.Lanes[Index];
				Lanes[Index].Wrap(Lane, Lane.SyncCharaLane || Lane.SyncMasterLoop ? Synced : Shift);
			}
		});
		// The common effects, which shots are dressed in unless their owner's class says otherwise.
		auto Effects = Animations.Load(Files, "OnMemory/REHD_Effect.mbs", EKept::ForScene);
		if (!Effects) { return Effects.Error(); }
		auto EffectsPicture = ScenePictures.Load(Files, "OnMemory/HD_Effect.ftx", EKept::ForScene);
		if (!EffectsPicture) { return EffectsPicture.Error(); }
		StageObjects->SetEffects(**Effects, *EffectsPicture);
		// The on-memory sprite: the items and chests the stage's objects drop and scatter.
		auto Items = Animations.Load(Files, "OnMemory/REHD_OnMemory.mbs", EKept::ForScene);
		if (!Items) { return Items.Error(); }
		auto ItemsPicture = ScenePictures.Load(Files, "OnMemory/HD_OnMemory.ftx", EKept::ForScene);
		if (!ItemsPicture) { return ItemsPicture.Error(); }
		StageObjects->SetItems(**Items, *ItemsPicture);
		if (auto Error = PrepareInterface(Files)) { return Error; }
		if (auto Failed = LoadSign(Files, {.IconAnimation = "Icon_RE/REHD_Effect_Icon_RE.mbs",
			.IconPicture = "Icon_RE/HD_Effect_Icon_RE.ftx"}, **Effects, EKept::ForScene)) { return Failed; }
		if (auto Failed = LoadSign(Files, {.IconAnimation = "Icon_RE/REHD_OnMemory_Icon_RE.mbs",
			.IconPicture = "Icon_RE/HD_OnMemory_Icon_RE.ftx"}, **Items, EKept::ForScene)) { return Failed; }
		// The bodies any stage may come to need: the common frog, which a curse may change anyone into, the two items'
		// shots are dressed in, the elemental (a circle's sparks) and the dwarf (the bombs), and the ooze a potion pours out.
		constexpr int32 Frog = 85, Elemental = 66, Dwarf = 82, Ooze = 62;
		for (const int32 Type : {Frog, Elemental, Dwarf, Ooze})
		{
			FCharacterFields Common;
			Common.ObjType = Type;
			Common.VariType = 0;
			const FRefinedActorAssets* Assets = RefinedActorAssets(Common);
			if (Assets == nullptr)
			{
				return MakeError("No common body of character type " + std::to_string(Type));
			}
			auto Body = LoadBody(Files, *Assets, EKept::ForScene);
			if (!Body) { return Body.Error(); }
			StageObjects->AddSummonedBody(Type, 0, *Body->Sprites, Body->Picture);
		}
		return std::nullopt;
	}

	std::optional<FError> FRefinedStageScene::PrepareSound(const FGameFiles& Files)
	{
		if (!Sound)
		{
			auto Made = FRefinedStageSound::Load(Files, *Tuning, List,
				bHeard ? EStageHearing::Whole : EStageHearing::VoicesOnly);
			if (!Made) { return Made.Error(); }
			Sound = std::move(*Made);
			Sound->ReadOptions(Round.Options);
		}
		return std::nullopt;
	}

	std::array<float, 2> FRefinedStageScene::CameraMiddle(std::size_t View) const
	{
		const FStageCameraPose& Seen = StageObjects ? StageObjects->Objects().Camera().Views().Pose : Pose;
		const std::array<float, 2> Middle{Seen.X, Seen.Y};
		if (View == static_cast<std::size_t>(FStageTints::StageView) || Measured.Settings.size() <= View)
		{
			return Middle;
		}
		return Presentation::ConvertViewPoint(Middle, Measured.Settings[static_cast<std::size_t>(FStageTints::StageView)].Pixels,
			Simulation::Invert(Measured.Settings[View].Pixels), Simulation::EMultiplyAdd::Rounded);
	}

	std::optional<FStageCameraBounds> FRefinedStageScene::CharacterLaneCorners() const
	{
		if (!CameraLayout.CharacterView || *CameraLayout.CharacterView >= Measured.Settings.size())
		{
			return std::nullopt;
		}
		return LaneSeen(Measured, *CameraLayout.CharacterView);
	}

	void FRefinedStageScene::SetWindow(float WidthOverHeight) { WindowWidth = Presentation::ScreenWidthOf(WidthOverHeight); }

	void FRefinedStageScene::FitScreen()
	{
		const bool bOnStage = !IsAway() || Away == EAway::Sign;
		const float Width = bOnStage && Round.Options.Port.bWideView ? WindowWidth : Presentation::RefinedScreenWidth;
		if (List.Screen.Width != Width)
		{
			Presentation::SetupRefinedViews(List, Width);
			Presentation::FSceneCardView::SetUpView(List);
		}
		// A stage seen by itself has none who play on it.
		if (FSkillScreen* Skills = StageObjects != nullptr ? StageObjects->Objects().Screens.Skills.get() : nullptr)
		{
			Skills->SetWider(List.Screen.Across(1.0f));
		}
	}

	void FRefinedStageScene::PublishViews(const FStageCameraViews& Views, bool bStageActive, bool bHorizontalWall)
	{
		Presentation::PublishStageCameraViews(Measured, CameraLayout, Views);
		FStageCameraViews Drawn = Views;
		if (List.Screen.IsWide())
		{
			constexpr float Usual = 800.0f;
			const FWidenedCamera Wide = WidenStageCamera(Views.Pose, CameraLayout, bStageActive, bHorizontalWall, List.Screen.Across(Usual));
			Drawn.Pose = Wide.Pose;
			List.Screen.Shown = Wide.Shown * Presentation::RefinedScreenWidth / Usual;
		}
		Presentation::PublishStageCameraViews(List, CameraLayout, Drawn);
		if (StageObjects)
		{
			StageObjects->SetWideLane(List.Screen.IsWide() && CameraLayout.CharacterView && *CameraLayout.CharacterView < List.Settings.size()
				? std::optional(LaneSeen(List, *CameraLayout.CharacterView)) : std::nullopt);
		}
	}

	void FRefinedStageScene::PublishViews()
	{
		const FStageCameraTask& Camera = StageObjects->Objects().Camera();
		PublishViews(Camera.Views(), Camera.StageActive, Camera.HorizontalWall);
	}

	std::optional<FError> FRefinedStageScene::MakePlayer(const FGameFiles& Files, int32 Form, float X, float Y, float Facing,
		const FInventoryProgress* Save)
	{
		// The player is type 2 of the factory, her form its variant.
		FCharacterFields Fields;
		Fields.ObjType = 2;
		Fields.VariType = Form;
		const FRefinedActorAssets* Assets = RefinedActorAssets(Fields);
		if (Assets == nullptr)
		{
			return MakeError("No player character " + std::to_string(Form));
		}
		auto Body = LoadBody(Files, *Assets, EKept::ForScene);
		if (!Body) { return Body.Error(); }
		if (auto Failed = StageObjects->AddPlayer(Form, *Body->Sprites, Body->Picture, X, Y, Facing, Save)) { return Failed; }
		if (Form == PlayerCharacter::Velvet)
		{
			const auto Links = ScenePictures.Load(Files, "character/HD_Velbet_Chain.ftx", EKept::ForScene);
			if (!Links) { return Links.Error(); }
			StageObjects->SetChainLinks(*Links);
		}
		FollowOutfit(Files);
		return std::nullopt;
	}

	int32 FRefinedStageScene::FormOf(int32 Character) const
	{
		return PlayerCharacter::FormOf(Character, Map != nullptr && Map->PlayerVariType != 0);
	}

	std::optional<FError> FRefinedStageScene::TakeForm(const FGameFiles& Files)
	{
		const FRefinedPlayer& Player = *StageObjects->Player();
		const int32 Form = FormOf(Player.Character);
		if (Form == Player.Variant)
		{
			return std::nullopt;
		}
		const FPlayerRecord Had = Player.Record();
		if (auto Failed = MakePlayer(Files, Form, 0.0f, 0.0f, 1.0f, &Had.Progress)) { return Failed; }
		StageObjects->Player()->TakeBack(Had, false);
		return std::nullopt;
	}

	std::optional<FError> FRefinedStageScene::AddPlayer(const FGameFiles& Files, EPlatform Platform, int32 Character,
		float X, float Y, float Facing, const FInventoryProgress* Save)
	{
		if (auto Failed = PrepareObjects(Files, Platform)) { return Failed; }
		if (auto Failed = PrepareMapStage(Files, Platform)) { return Failed; }
		if (auto Failed = PrepareArrangement(Files)) { return Failed; }
		if (auto Failed = PrepareLessonFoes(Files)) { return Failed; }
		if (auto Failed = MakePlayer(Files, FormOf(Character), X, Y, Facing, Save)) { return Failed; }
		if (auto Failed = PrepareSkills(Files, Platform, Character)) { return Failed; }
		StageObjects->Objects().Tips.BeginRound(StageObjects->Objects());
		EnterMusic();
		EnterStage(true);
		TellLesson();
		return std::nullopt;
	}

	std::optional<int32> FRefinedStageScene::LessonBefore(std::size_t Stage) const
	{
		const FMapStageFields* Fields = RoundStages->Stages()[Stage].Fields;
		if (Visit || !Lesson::TurnsAsideIn(Round.Number) || Fields == nullptr || Fields->TutorialIndex == 0)
		{
			return std::nullopt;
		}
		// Not for one played already, nor with the enemies made tough.
		const int32 Number = Fields->TutorialIndex - 1;
		if (!Lesson::Playable(Number) || Lesson::StageOf(Number).empty() || FLessons::Done(*StageObjects->Player(), Number)
			|| StageObjects->Settings().bSecondGame)
		{
			return std::nullopt;
		}
		return Number;
	}

	void FRefinedStageScene::TellLesson()
	{
		if (!Visit || Round.Number != Lesson::Round || Map == nullptr)
		{
			return;
		}
		FRefinedObjects& Objects = StageObjects->Objects();
		if (!Visit->bBegun)
		{
			// Marked done as it begins: one left unfinished is not played again.
			Visit->bBegun = true;
			StageObjects->Player()->Progress.TutorialsDone.set(static_cast<std::size_t>(Visit->Lesson));
			Objects.Lessons.Start(Objects, Visit->Lesson, true);
		}
		if (const FItem* Item = RoundStages->Stages()[StageIndex].Item)
		{
			Objects.Lessons.EnteredStage(Item->Label);
		}
	}

	void FRefinedStageScene::EnterStage(bool bRecord)
	{
		// The stage's camera entered at her place, its views published: what was left on the stage, what grows on it and its
		// arrangement come in.
		FRefinedObjects& Objects = StageObjects->Objects();
		PublishViews();
		for (const FStageFixtures::FPiece& Piece : Fixtures->Pieces)
		{
			StageObjects->AddArrangedBody(*Piece.Sprites, Piece.Picture);
			if (Piece.Sign != nullptr)
			{
				StageObjects->SetRadarSign(*Piece.Sprites, {Piece.Sign, Piece.SignPicture});
			}
		}
		Objects.SetDownPieces();
		if (Map != nullptr)
		{
			constexpr int32 HighestLevel = 98;
			RoundMemory.Progress.VisitStage(Round.Character, Round.Number, StageIndex);
			if (bRecord)
			{
				const FRefinedPlayer& Player = *StageObjects->Player();
				Entered.emplace(RoundMemory, Player.Record(),
					FGameSave::FPlace{Round.Number, StageIndex, Player.Body.Motion.Position, Player.Facing()});
			}
			RoundMemory.Return(Objects, StageIndex, std::clamp(Level.First - 1 + Map->LevelOffset, 0, HighestLevel));
			if (!Growth.empty() && RoundMemory.GrowsNow(StageIndex))
			{
				GrowStage(Objects, *Map, Growth, Round.Character);
			}
		}
		Fixtures->Enter();
		StageObjects->SetRadarStage(Radar);
		StageObjects->EnterArrangement(CharacterLaneCorners());
		if (Map != nullptr)
		{
			EnterStory();
		}
		TellArchive();
	}

	std::optional<FError> FRefinedStageScene::AddEnemy(const FGameFiles& Files, EPlatform Platform, int32 Type,
		int32 Variant, float X, float Y, float Facing, std::optional<int32> DropTable, const FEnemyEntrance& Entrance)
	{
		if (auto Failed = PrepareObjects(Files, Platform)) { return Failed; }
		FCharacterFields Character;
		Character.ObjType = Type;
		Character.VariType = Variant;
		const FRefinedActorAssets* Assets = RefinedActorAssets(Character);
		if (Assets == nullptr)
		{
			return MakeError("No character " + std::to_string(Type) + "/" + std::to_string(Variant));
		}
		auto Body = LoadBody(Files, *Assets);
		if (!Body) { return Body.Error(); }
		if (auto Failed = LoadSummoned(Files, Type)) { return Failed; }
		return StageObjects->AddEnemy(Type, Variant, *Body->Sprites, Body->Picture, X, Y, Facing, DropTable, Entrance);
	}

	Presentation::FDisplayFrame FRefinedStageScene::TickAway(const FStageControls& Controls)
	{
		if (Away == EAway::Story)
		{
			Presentation::FDisplayFrame Shown = StoryPlay->Tick(StageObjects->PollInputs(Controls));
			if (Sound)
			{
				Sound->Step({});
			}
			MixStep();
			return Shown;
		}
		if (Away == EAway::Card)
		{
			(void)StageObjects->PollInputs(Controls);
			if (Sound)
			{
				Sound->Step({});
			}
			DrawCard();
			MixStep();
			return List.FinishFrame();
		}
		if (Away == EAway::Sign)
		{
			return TickHeld(Controls);
		}
		StageObjects->SetDrawnViews(List);
		StageObjects->AdvanceAway(Controls);
		FollowOptions();
		if (Sound)
		{
			Sound->Step({Pose.X, CameraLayout.Loop, CameraLayout.StageWidth, CameraLayout.FloorReach});
		}
		StageObjects->DrawAway(List);
		if (Passing)
		{
			Passing->Draw(List);
			Passing->Step();
		}
		StageObjects->FinishAway();
		MixStep();
		return List.FinishFrame();
	}

	Presentation::FDisplayFrame FRefinedStageScene::Tick(const FStageSceneCamera& Camera, const FStageControls& Controls)
	{
		CountTime();
		FitScreen();
		if (const FPadState* Pad = std::get_if<FPadState>(&Controls))
		{
			PlayedWith = Pad->Device;
		}
		if (IsAway())
		{
			++AwayFor;
		}
		else if (AwayFor != 0 && StageObjects)
		{
			StageObjects->DropPresses(std::exchange(AwayFor, 0));
		}
		Presentation::FDisplayFrame Drawn = IsAway() ? TickAway(Controls) : TickOnStage(Camera, Controls);
		TakeTrophies();
		Notices.Show(Drawn, StageObjects ? &StageObjects->Artwork() : nullptr);
		Shake();
		return Drawn;
	}

	void FRefinedStageScene::Shake()
	{
		const FRefinedPlayer* const Her = IsAway() ? nullptr : Player();
		const uint8 Beats = Heart.Step(Her != nullptr ? Her->Gauge.Power : 0.0f, Her != nullptr ? Her->Gauge.MaxPower : 0.0f);
		Shaking = Round.Options.Port.bVibration && PlayedWith != EButtonStyle::Keyboard ? Beats : 0;
	}

	Presentation::FDisplayFrame FRefinedStageScene::TickOnStage(const FStageSceneCamera& Camera, const FStageControls& Controls)
	{
		using namespace Presentation;
		if (StageObjects)
		{
			StageObjects->SetDrawnViews(List);
			StageObjects->Advance(Controls);
		}
		else
		{
			Fixtures->Logic(nullptr, Fixtures->Progress());
		}
		if (Player() != nullptr)
		{
			// With the player on the stage the camera is the stage's own, which the objects' frame moved; the views are
			// published as it left them.
			PublishViews();
			Pose = StageObjects->Objects().Camera().Views().Pose;
			// The character lane's corners as this frame leaves them, which the next frame's placements read.
			StageObjects->SetLaneCorners(CharacterLaneCorners());
		}
		else
		{
			Pose = ConstrainStageCamera(Camera.Target, CameraLayout, true, false);
			PublishViews({Pose, Camera.DrawOffset, std::nullopt}, true, false);
		}
		FollowOptions();
		// What sounded last frame is placed by this one's view, behind the stage's logic.
		if (Sound)
		{
			Sound->Step({Pose.X, CameraLayout.Loop, CameraLayout.StageWidth, CameraLayout.FloorReach});
		}

		// A menu holds the stage's own items as they are, drawn; a hit's stop holds the scenery's play and the rules' clocks.
		const bool bRuns = !StageObjects || StageObjects->Objects().FixturesRun();
		DrawScenery(bRuns);
		if (bRuns)
		{
			Fixtures->AdvanceTimers();
		}
		if (StageObjects)
		{
			if (CameraLayout.CharacterView)
			{
				StageObjects->Draw(List, *CameraLayout.CharacterView);
			}
			if (PlaceCard)
			{
				DrawCard();
			}
			if (ArchivesRoll)
			{
				DrawArchivesRoll();
			}
			StageObjects->Finish();
		}
		MixStep();
		return FinishOnStage();
	}

	Presentation::FDisplayFrame FRefinedStageScene::TickHeld(const FStageControls& Controls)
	{
		(void)StageObjects->PollInputs(Controls);
		PublishViews();
		Pose = StageObjects->Objects().Camera().Views().Pose;
		if (Sound)
		{
			Sound->Step({Pose.X, CameraLayout.Loop, CameraLayout.StageWidth, CameraLayout.FloorReach});
		}
		DrawScenery(false);
		if (CameraLayout.CharacterView)
		{
			StageObjects->Draw(List, *CameraLayout.CharacterView);
		}
		Passing->Draw(List);
		Passing->Step();
		MixStep();
		return FinishOnStage();
	}

	Presentation::FDisplayFrame FRefinedStageScene::FinishOnStage()
	{
		Presentation::FDisplayFrame Frame = List.FinishFrame();
		if (!List.Screen.IsWide())
		{
			return Frame;
		}
		std::vector<const Presentation::FStageScenerySprite*> Scenery;
		for (const FStageFixtures::FScenery& Entry : Fixtures->Scenery)
		{
			Scenery.push_back(&Entry.Sprite);
		}
		FarLanes.Follow(CameraLayout, *Layers, Scenery);
		FarLanes.Extend(Frame);
		for (uint32 View = static_cast<uint32>(CameraLayout.Lanes.size()) + 1; View < Presentation::DisplayViewCount; ++View)
		{
			Frame.RunOn(View);
		}
		return Frame;
	}

	void FRefinedStageScene::FollowOptions()
	{
		if (!StageObjects)
		{
			return;
		}
		if (Game != nullptr && StageObjects->Objects().Screens.Settings != nullptr)
		{
			// The difficulty is the game's own, and may be set among the options.
			Round.Difficulty = Game->Difficulty = StageObjects->Settings().Difficulty;
		}
		if (Round.Options != StageObjects->Settings().Options)
		{
			Round.Options = StageObjects->Settings().Options;
			StageObjects->Settings().TakePortOptions();
			if (Sound)
			{
				Sound->ReadOptions(Round.Options);
			}
		}
		FollowButtons();
		if (Saves != nullptr)
		{
			FollowTrophies();
		}
	}

	void FRefinedStageScene::DrawScenery(bool bRuns)
	{
		using namespace Presentation;
		const auto BoundsBy = [this](const FDisplayList& Views)
		{
			std::vector<FStageCameraBounds> Bounds(CameraLayout.Lanes.size());
			for (std::size_t Lane = 0; Lane < Bounds.size(); ++Lane)
			{
				Bounds[Lane] = LaneSeen(Views, Lane + 1);
			}
			return Bounds;
		};
		const std::vector<FStageCameraBounds> LaneBounds = BoundsBy(Measured);
		const std::vector<FStageCameraBounds> WideBounds = List.Screen.IsWide() ? BoundsBy(List) : std::vector<FStageCameraBounds>();

		// The pieces that break are drawn in their place among it.
		const std::vector<FStageFixtures::FPiece>& Pieces = Fixtures->Pieces;
		auto Piece = Pieces.begin();
		const auto DrawPieces = [&](int32 Before)
		{
			for (; Piece != Pieces.end() && Piece->ItemIndex < Before; ++Piece)
			{
				FStagePiece* Body = StageObjects && Fixtures->Shows(Piece->ItemIndex)
					? StageObjects->Objects().PieceOf(Piece->ItemIndex) : nullptr;
				if (Body != nullptr)
				{
					StageObjects->DrawBody(List, static_cast<uint32>(Piece->View), *Body);
				}
			}
		};
		for (FStageFixtures::FScenery& Entry : Fixtures->Scenery)
		{
			FStageScenerySprite& Item = Entry.Sprite;
			DrawPieces(Item.Item.ItemIndex);
			const bool bDriven = Fixtures->Drives(Entry);
			Item.SynchronizeToCamera(Pose.X, bDriven, false, Layers.get());
			const std::size_t Lane = static_cast<std::size_t>(Item.Item.View - 1);
			if (Lane >= Lanes.size()) { continue; }
			const FSceneryCopies Copies = Lanes[Lane].Select(CameraLayout.Lanes[Lane], LaneBounds[Lane], Item,
				{.ExternallyDriven = bDriven}, Layers.get());
			const FSceneryCopies Seen = WideBounds.empty() ? Copies : Lanes[Lane].Select(CameraLayout.Lanes[Lane], WideBounds[Lane], Item,
				{.ExternallyDriven = bDriven, .EveryCopy = true}, Layers.get());
			const FSpriteLook Look = SceneryLook(Item);
			const auto Place = [&Item](Simulation::FSprite& Sprite, float X)
			{
				Sprite.Matrix = Item.DrawMatrix;
				Sprite.Matrix.Rows[3][0] = X;
				Sprite.Pose();
			};
			// It stays where its last copy was drawn: the floors it carries are there too, so a lane that repeats brings
			// them along with its picture. Where a wider picture shows others, it stays where the original's has it last.
			const bool bOthers = Seen.Draws != Copies.Draws || Seen.TranslationX != Copies.TranslationX;
			if (bOthers)
			{
				Simulation::FSprite Beyond = Item.Sprite;
				for (uint8 Copy = 0; Copy < Seen.Draws; ++Copy)
				{
					Place(Beyond, Seen.TranslationX[Copy]);
					QueueSpriteDraws(List, Beyond, Look, Entry.Picture);
				}
			}
			for (uint8 Copy = 0; Copy < Copies.Draws; ++Copy)
			{
				Place(Item.Sprite, Copies.TranslationX[Copy]);
				if (!bOthers)
				{
					QueueSpriteDraws(List, Item.Sprite, Look, Entry.Picture);
				}
			}
			if ((Copies.Step || Seen.Step) && bRuns)
			{
				Entry.Voice.Step(Heard(), Item.Sprite, &Item.Events, {});
			}
		}
		DrawPieces(std::numeric_limits<int32>::max());
	}
}
