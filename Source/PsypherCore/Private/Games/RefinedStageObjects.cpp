#include "Games/RefinedStageObjects.h"

#include "Presentation/PhozonView.h"
#include "Presentation/RefinedViews.h"
#include "Presentation/SpriteSubmission.h"
#include "Presentation/StageConversations.h"
#include "Presentation/ThrownChainView.h"
#include "Simulation/Enemies/EnemyFactory.h"
#include "Simulation/MirrorFloors.h"
#include "Simulation/StageCamera.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace Psypher
{
	namespace
	{
		/** An effect's sprite's draws at its place, or moved across a looping stage by a shift to its copy nearer the
		 * camera: a copy of it posed there, the sprite itself left as it is (the effect places it anew as it draws). */
		void QueueAcross(Presentation::FDisplayList& List, const Simulation::FSprite& Sprite,
			const Presentation::FSpriteLook& Look, uint32 Picture, float Shift)
		{
			if (std::fabs(Shift) < 1.1920929e-07f)
			{
				Presentation::QueueSpriteDraws(List, Sprite, Look, Picture);
				return;
			}
			Simulation::FSprite Across = Sprite;
			Across.Matrix.Rows[3][0] = Shift + Across.Matrix.Rows[3][0];
			Across.Pose();
			Presentation::QueueSpriteDraws(List, Across, Look, Picture);
		}

		/** A body's sprite under the stage's fog, its flashes and its ills over it, some of its parts hidden. */
		Presentation::FSpriteLook LookOf(const FItemColour& Fog, const FBodyFlashes::FShade& Shade, uint16 HiddenParts)
		{
			Presentation::FSpriteLook Look;
			Look.HiddenLayers = HiddenParts;
			Look.FogSwitch = 1;
			Look.FogColours[0] = {Fog.Red, Fog.Green, Fog.Blue, 255};
			Look.FogAmount = Fog.Alpha;
			Look.FogBlend = Shade.Cover;
			Look.FogColours[1] = Shade.Colour;
			return Look;
		}

		/** What a fade lays over the whole screen, in its view's units about the middle. */
		void DrawFade(Presentation::FDisplayList& List, const FScreenFade& Fade)
		{
			if (Fade.Opacity() == 0)
			{
				return;
			}
			const uint8 Shade = Fade.Shade() == FScreenFade::EShade::White ? 255 : 0;
			const std::array<uint8, 4> Colour{Shade, Shade, Shade, Fade.Opacity()};
			const float Half = List.Screen.Across(400.0f);
			const std::array<Presentation::FShapeVertex, 2> Corners{{
				{{-Half, -224, 0}, Colour, {}}, {{Half, 224, 0}, Colour, {}}
			}};
			Presentation::FShapeDrawItem Rectangle;
			Rectangle.Kind = static_cast<uint32>(Presentation::EShapeKind::Rectangles);
			Rectangle.Vertices = Corners;
			List.Queue(Fade.ShownView(), 0, 0, Rectangle);
		}
	}

	/** The picture before kept, and laid over the screen as it goes. */
	void FRefinedStageObjects::DrawCrossFade(Presentation::FDisplayList& List)
	{
		const FScreenCrossFade& Fade = Manager->Screens.CrossFade;
		if (const uint8 Opacity = Fade.Shown(); Opacity != 0)
		{
			const std::array<uint8, 4> Colour{255, 255, 255, Opacity};
			const float Half = Presentation::FScreenSpan{KeptWidth, KeptWidth}.Across(400.0f);
			const std::array<Presentation::FShapeVertex, 2> Corners{{
				{{-Half, -224, 0}, Colour, {0.0f, 0.0f}}, {{Half, 224, 0}, Colour, {1.0f, 1.0f}}
			}};
			Presentation::FShapeDrawItem Kept;
			Kept.Kind = static_cast<uint32>(Presentation::EShapeKind::Rectangles);
			Kept.Flags = Presentation::ShapeDrawFlags::Bilinear | Presentation::ShapeDrawFlags::Normalized
				| Presentation::ShapeDrawFlags::OpaqueTexture;
			Kept.Vertices = Corners;
			Kept.Texture = Presentation::KeptPicture;
			List.Queue(FScreenCrossFade::View, 0, 0, Kept);
		}
		if (Fade.KeepsPicture())
		{
			KeptWidth = List.Screen.Width;
			const std::array<int16, 4> WholeScreen{0, 0, static_cast<int16>(KeptWidth), static_cast<int16>(Presentation::RefinedScreenHeight)};
			List.Queue(FScreenCrossFade::View, 0, 0, Presentation::FSnapshotItem{Presentation::KeptPicture, WholeScreen});
		}
	}

	FRefinedStageObjects::FRefinedStageObjects() = default;
	FRefinedStageObjects::~FRefinedStageObjects()
	{
		// A conversation under way ends with its speakers still standing.
		Talk.reset();
		if (Manager)
		{
			Manager->Conversations = nullptr;
		}
	}

	std::unique_ptr<FRefinedStageObjects> FRefinedStageObjects::Make(const FRefinedParameters& Parameters,
		FStageCameraLayout& Stage, Simulation::FMersenneTwister& Random, Simulation::FLibraryRand& LibraryRandom)
	{
		std::unique_ptr<FRefinedStageObjects> Objects(new FRefinedStageObjects());
		Objects->Parameters = &Parameters;
		Objects->Manager = std::make_unique<FRefinedObjects>(Stage, Parameters, Random, LibraryRandom);
		return Objects;
	}

	float FRefinedStageObjects::FloorBelow(float X, float Y) const
	{
		const FStageCameraLayout& Stage = Manager->Stage();
		const float Floor = Stage.Floors ? Stage.Floors->HeightAt(X, Y) : Y;
		return Floor < 100000.0f ? Floor : Y;
	}

	std::optional<FError> FRefinedStageObjects::AddPlayer(int32 Form, const FSpriteAnimationSet& Body, uint32 Picture,
		float X, float Y, float Facing, const FInventoryProgress* Save)
	{
		Manager->DropPlayer();
		StagePlayer = MakeRefinedPlayer(Form, Body, *Parameters, Manager->Random());
		if (!StagePlayer)
		{
			return FError{"No player class for character " + std::to_string(Form)};
		}
		// She is made with the save loaded: her entrance lists the skills it holds.
		if (Save != nullptr)
		{
			StagePlayer->Progress = *Save;
		}
		Pictures[&Body] = Picture;
		Manager->Add(*StagePlayer);
		// The menus read the same inputs.
		Manager->MenuInputs = &Inputs;
		StagePlayer->Enter(X, FloorBelow(X, Y), Facing);
		StagePlayer->Renew();
		// The stage's start enters the camera at her place.
		StagePlayer->EnterCamera(Manager->Camera());
		Manager->CameraMoved();
		return std::nullopt;
	}

	std::optional<FError> FRefinedStageObjects::AddEnemy(int32 Type, int32 Variant, const FSpriteAnimationSet& Body,
		uint32 Picture, float X, float Y, float Facing, std::optional<int32> DropTable, const FEnemyEntrance& Entrance)
	{
		std::unique_ptr<FRefinedEnemy> Enemy = MakeRefinedEnemy(Type, Variant, Body, *Parameters, Manager->Random());
		if (!Enemy)
		{
			return FError{"No enemy class for character type " + std::to_string(Type)};
		}
		Manager->Add(*Enemy);
		Enemy->bAlternateGrowth = !Manager->Settings.bRoundFlag0;
		Pictures[&Body] = Picture;
		// Its body is the stage's for its type: the shots dressed in a character's body (the elemental's sparks, the
		// dwarf's bombs) find it there.
		Manager->SetBodyAnimations(Type, Body);
		Enemy->Enter(X, Entrance.Mode == 0 ? FloorBelow(X, Y) : Y, Facing, 0, Manager->Settings.Difficulty, Entrance);
		if (DropTable)
		{
			Enemy->Body.Drops.Table = *DropTable;
		}
		Enemies.push_back(std::move(Enemy));
		return std::nullopt;
	}

	void FRefinedStageObjects::AddSummonedBody(int32 Type, int32 Variant, const FSpriteAnimationSet& Body,
		uint32 Picture)
	{
		Manager->SetBodyAnimations(Type, Body);
		Manager->SetBodyAnimations(Type, Variant, Body);
		Pictures[&Body] = Picture;
	}

	void FRefinedStageObjects::AddShotSprites(int32 Type, int32 Variant, const FSpriteAnimationSet& Sprites,
		uint32 Picture)
	{
		Manager->SetBodyAnimations(Type, Variant, Sprites);
		Pictures[&Sprites] = Picture;
	}

	void FRefinedStageObjects::AddArrangedBody(const FSpriteAnimationSet& Body, uint32 Picture)
	{
		Pictures[&Body] = Picture;
	}

	void FRefinedStageObjects::Arrange(FArrangementEncounter Arrangement, FStageEncounterSetting Setting,
		FCharacterBodies Bodies)
	{
		Encounter = std::make_unique<FStageEncounter>(*Manager, std::move(Arrangement), std::move(Setting),
			std::move(Bodies));
		Manager->Encounter = Encounter.get();
	}

	void FRefinedStageObjects::SetTalk(std::unique_ptr<Presentation::FStageConversations> InTalk)
	{
		Talk = std::move(InTalk);
		Talk->SetInputs(&Inputs);
		Manager->Conversations = Talk.get();
	}

	void FRefinedStageObjects::SetDrawnViews(const Presentation::FDisplayList& List)
	{
		if (Talk)
		{
			Talk->SetViews(List);
		}
		if (Interface)
		{
			Interface->Views.Take(List);
		}
	}

	void FRefinedStageObjects::EnterArrangement(const std::optional<FStageCameraBounds>& LaneCorners)
	{
		SetLaneCorners(LaneCorners);
		if (Encounter)
		{
			Encounter->Enter();
		}
	}

	void FRefinedStageObjects::EmptyStage()
	{
		// A conversation ends with its speakers still standing.
		Talk.reset();
		Manager->Conversations = nullptr;
		Manager->EmptyStage();
		Encounter.reset();
		Enemies.clear();
	}

	void FRefinedStageObjects::ForgetAnimations(const FSpriteAnimationSet& Set)
	{
		Pictures.erase(&Set);
		if (Interface)
		{
			Interface->Radar().Signs.erase(&Set);
		}
		Manager->ForgetBodyAnimations(Set);
	}

	void FRefinedStageObjects::SetSounds(const FStageSounds* Sounds, FStageMusic* Music)
	{
		Manager->SetSounds(Sounds, Music);
	}

	void FRefinedStageObjects::SetEffects(const FSpriteAnimationSet& Animations, uint32 Picture)
	{
		Manager->SetEffectAnimations(&Animations);
		CommonEffects = {&Animations, Picture, Manager->Sounds()};
		Pictures[&Animations] = Picture;
	}

	void FRefinedStageObjects::SetItems(const FSpriteAnimationSet& Animations, uint32 Picture)
	{
		Manager->SetItemAnimations(&Animations);
		Pictures[&Animations] = Picture;
	}

	void FRefinedStageObjects::SetInterface(Presentation::FInterfaceArtwork Artwork)
	{
		Manager->Screens.SetAnimations(Artwork.Sprites.Sprites);
		// What it raises over the stage is drawn from the same sheet.
		Pictures[Artwork.Sprites.Sprites] = Artwork.Sprites.Picture;
		// Her chain is counted where its counter stands.
		Manager->Screens.Chain.bStands = true;
		Interface = std::make_unique<Presentation::FStageInterface>(std::move(Artwork));
		Interface->SetEffects(CommonEffects);
		Manager->Tips.RevealEnd = [this](int32 Message) { return Interface->AsideRevealEnd(Message); };
		Manager->Lessons.RevealEnd = Manager->Tips.RevealEnd;
		Manager->Lessons.HelpRevealEnd = [this](int32 Message) { return Interface->HelpRevealEnd(Message); };
	}

	void FRefinedStageObjects::SetSkills(const FAbilityTree& Tree, const FSkillScreenSheets& Sheets,
		const Presentation::FSkillScreenArtwork& Art)
	{
		Manager->Screens.SkillTree = &Tree;
		Manager->Screens.SkillSheets = Sheets;
		Interface->SetSkills(Art);
	}

	void FRefinedStageObjects::SetRoundMap(std::unique_ptr<Presentation::FRoundMapSource> Source)
	{
		if (Interface)
		{
			Interface->SetRoundMap(Source ? std::make_unique<Presentation::FRoundMapView>(Interface->Artwork, std::move(*Source))
				: nullptr);
		}
	}

	void FRefinedStageObjects::EnterMapStage(std::size_t Stage)
	{
		if (Interface)
		{
			Interface->EnterStage(Stage);
		}
	}

	void FRefinedStageObjects::SetRadarStage(const Presentation::FRadarStage& Stage)
	{
		if (Interface)
		{
			Interface->Radar().Enter(Stage);
		}
	}

	void FRefinedStageObjects::SetRadarSign(const FSpriteAnimationSet& Body, const Presentation::FSpriteSheet& Sign,
		ERadarSign Which)
	{
		if (Interface)
		{
			Interface->Radar().Signs[&Body][Which] = Sign;
		}
	}

	void FRefinedStageObjects::SetKitchen(const Presentation::FSpriteSheet& Menu, const Presentation::FSpriteSheet& Dishes,
		const Presentation::FSpriteSheet& CafeDishes)
	{
		Manager->Screens.Cook.SetKitchen(Menu.Sprites);
		Manager->SetDishAnimations(Dishes.Sprites, CafeDishes.Sprites);
		Pictures[Dishes.Sprites] = Dishes.Picture;
		Pictures[CafeDishes.Sprites] = CafeDishes.Picture;
		if (Interface)
		{
			Interface->SetKitchen(Menu);
		}
	}

	const FLogicalInputs& FRefinedStageObjects::PollInputs(const FStageControls& Controls)
	{
		if (const FPadState* Pad = std::get_if<FPadState>(&Controls))
		{
			const FGameOptions& Options = Manager->Settings.Options;
			if (const std::pair By{Options.Buttons, Options.Port.TakesByCross(Manager->Settings.OwnWays)}; !Bindings || BoundBy != By)
			{
				Bindings.emplace(*Parameters, By.first, By.second);
				BoundBy = By;
			}
			Bindings->Advance(*Pad, Inputs);
		}
		else
		{
			Inputs.Advance(std::get<FLogicalInputs::FHeld>(Controls));
		}
		return Inputs;
	}

	void FRefinedStageObjects::DropPresses(int32 Within)
	{
		if (Manager->Settings.Options.Port.Mends(EPortFix::MenuPresses))
		{
			Inputs.DropPresses(Within);
		}
	}

	void FRefinedStageObjects::AdvanceInputs(const FStageControls& Controls)
	{
		PollInputs(Controls);
		if (StagePlayer && StagePlayer->HoldsUpReward())
		{
			// A find to be held up: she only jumps, dashes and draws phozons in until it is, and the game is not paused.
			using enum ELogicalInput;
			constexpr uint8 EightWays[] = {0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49, 0x4A, 0x4B};
			for (const ELogicalInput Input : {Square, Talk, Guard, Triangle, L1Held, Tap, Charge, DownSquare, DownSquareAfter,
				Up, Down, Left, Right, KeepEating, Pause})
			{
				Inputs.LetGo(Input);
			}
			for (const uint8 Input : EightWays)
			{
				Inputs.LetGo(static_cast<ELogicalInput>(Input));
			}
			Inputs.LetGoSkillCalls();
		}
		if (Manager->LetsNoSkills())
		{
			Inputs.LetGo(ELogicalInput::Triangle);
			Inputs.LetGoSkillCalls();
		}
		if (StagePlayer && StagePlayer->FliesThrough())
		{
			Inputs.LetGo(ELogicalInput::DownSquare);
		}
		// What the lesson refused her in its last frame.
		const std::bitset<128> Refused = Manager->Lessons.TakeRefused();
		for (std::size_t Input = 0; Input < Refused.size(); ++Input)
		{
			if (Refused.test(Input))
			{
				Inputs.LetGo(static_cast<ELogicalInput>(Input));
			}
		}
	}

	void FRefinedStageObjects::Advance(const FStageControls& Controls)
	{
		// A mixing under way leaves the inputs as they were.
		if (!Manager->Screens.bInputsHeld)
		{
			AdvanceInputs(Controls);
		}
		if (StagePlayer)
		{
			StagePlayer->SetFrame({&Inputs, true});
			// The stage's menus read the same inputs.
		}
		Manager->Advance();
		if (Interface && StagePlayer)
		{
			Interface->Update(*StagePlayer, *Manager, Manager->Stage().CharacterView.value_or(0));
		}
	}

	void FRefinedStageObjects::DrawBody(Presentation::FDisplayList& List, uint32 View, FRefinedObject& Object)
	{
		const std::optional<FReflectedBody> Mirrored = WideLane || Object.PosedToDraw() ? Object.Reflection() : std::nullopt;
		const auto CutTo = [&](const Presentation::FScissorItem& Reflected, const Presentation::FScissorItem& Own)
		{
			if (Mirrored->Cut)
			{
				List.Queue(Mirrored->View, FReflectedBody::Layer, Mirrored->Depth, Reflected);
			}
			if (Mirrored->BodyCut)
			{
				List.Queue(static_cast<uint32>(Object.ShownView()), Object.DrawLayer, Mirrored->Depth, Own);
			}
		};
		if (Mirrored)
		{
			CutTo(Mirrored->Cut.value_or(Presentation::FScissorItem{}), Mirrored->BodyCut.value_or(Presentation::FScissorItem{}));
			for (const FReflectedBody::FPart& Part : Mirrored->Parts)
			{
				if (const auto Found = Pictures.find(Part.Sprite.Set); Found != Pictures.end())
				{
					Presentation::QueueSpriteDraws(List, Part.Sprite, LookOf(Mirrored->Fog, Part.Shade, Part.HiddenParts),
						Found->second);
				}
			}
		}
		DrawSprites(List, View, Object);
		if (FRefinedObject* Held = Object.DrawnHeld())
		{
			DrawSprites(List, View, *Held);
		}
		if (const std::optional<Simulation::FSprite> Front = Object.FrontOfHold(); Front && !Object.HiddenFromView())
		{
			if (const auto Found = Pictures.find(Front->Set); Found != Pictures.end())
			{
				Presentation::QueueSpriteDraws(List, *Front,
					LookOf(Object.FogOfStage(), Object.ShadeOver(Object.Sprite()), Object.HiddenParts()), Found->second);
			}
		}
		if (Mirrored)
		{
			CutTo({}, {});
		}
	}

	void FRefinedStageObjects::DrawSprites(Presentation::FDisplayList& List, uint32 View, FRefinedObject& Object)
	{
		if (const Simulation::FSprite* Carried = Object.CarriedSprite())
		{
			if (const auto Worn = Pictures.find(Carried->Set); Worn != Pictures.end())
			{
				Presentation::QueueSpriteDraws(List, *Carried, {}, Worn->second);
			}
		}
		if (const std::optional<FThrownChain> Chain = ChainLinks ? Object.ChainAfter() : std::nullopt)
		{
			Presentation::QueueChain(List, static_cast<uint32>(Object.SceneView.value_or(View)), *Chain, *Manager, *ChainLinks);
		}
		// Each body draws with its animations' picture (a shot with its owner's, or the common effects'), its extra
		// sprites in their order about it.
		const auto Found = Pictures.find(Object.SpriteForDrawing().Set);
		if (Found == Pictures.end())
		{
			return;
		}
		Object.DrawBeside(List, View, Found->second);
		if (Object.HiddenFromView())
		{
			return;
		}
		const uint32 Picture = Found->second;
		std::vector<Simulation::FSprite> Beyond;
		if (WideLane && !Object.PosedToDraw())
		{
			Beyond = Object.SpritesBeyondView();
		}
		const std::vector<Simulation::FSprite*> Sprites = Object.SpritesForDrawing();
		for (std::size_t Index = 0; Index < Sprites.size(); ++Index)
		{
			const Simulation::FSprite& Sprite = Beyond.empty() ? *Sprites[Index] : Beyond[Index];
			Presentation::QueueSpriteDraws(List, Sprite,
				LookOf(Object.FogOfStage(), Object.ShadeOver(*Sprites[Index]), Object.HiddenParts()), Picture);
		}
	}

	void FRefinedStageObjects::Draw(Presentation::FDisplayList& List, uint32 View)
	{
		if (StagePlayer && StagePlayer->FilmsFitted())
		{
			// Her finishing art's films, as their frame has them laid over the picture.
			constexpr std::size_t FilmView = 43;
			const FRefinedPlayer::FFilmFit& Fit = *StagePlayer->FilmsFitted();
			Simulation::FMatrix44 Matrix = Simulation::FMatrix44::Identity();
			Matrix.Rows[0][0] = Matrix.Rows[1][1] = Fit.Scale;
			Matrix.Rows[3][0] = Fit.Offset[0];
			Matrix.Rows[3][1] = Fit.Offset[1];
			Presentation::SetView(List.Settings[FilmView], Matrix);
		}
		for (FRefinedObject* Object : Manager->Objects())
		{
			// What is held is its holder's to draw.
			if (!Object->DrawnByStage() && Object->HeldBy() == nullptr)
			{
				DrawBody(List, View, *Object);
			}
		}
		Shadows.Draw(List, View, *Manager, Pictures);
		// Then the effects of both managers, each in its own layer and order of the stage's view.
		for (const FStageEffects* Effects : {&Manager->Effects(), &Manager->HitEffects()})
		{
			for (const std::shared_ptr<FStageEffect>& Effect : Effects->All())
			{
				Simulation::FSprite& Sprite = Effect->SpriteForDrawing();
				if (Effect->Ended() || Effect->Step() == 0 || (Effect->Flags & StageEffectFlags::Hidden) != 0)
				{
					continue;
				}
				if (Effect->View == FStageEffect::StageView)
				{
					Sprite.DisplayList = static_cast<int16>(View);
				}
				Effect->DrawShapes(List);
				const auto Found = Pictures.find(Sprite.Set);
				if (Found == Pictures.end())
				{
					continue;
				}
				// In a stage's view it is measured as it is drawn: not drawn wholly beyond the character lane, and drawn
				// at its copy nearer the camera across a looping stage's seam.
				float Shift = 0.0f;
				const int32 Shown = Sprite.DisplayList;
				if (((1 <= Shown && Shown <= 37) || Shown == 39 || Shown == 46)
					&& (WideLane ? FRefinedObject::ViewSidesOf(Sprite, *Manager, *WideLane, Shift)
						: FRefinedObject::ViewSidesOf(Sprite, Manager.get(), Shift)) != 0)
				{
					continue;
				}
				const bool bDark = (Effect->Flags & StageEffectFlags::DarkShape) != 0;
				Presentation::FSpriteLook Look = LookOf({}, bDark ? FBodyFlashes::FShade{0xFF, FlashColour::Unseen}
					: FBodyFlashes::FShade{}, 0);
				Look.Blend = Effect->Blend;
				QueueAcross(List, Sprite, Look, Found->second, Shift);
			}
		}
		Presentation::QueuePhozons(List, View, *Manager, PhozonGlow);
		DrawDarkness(List, View);
		if (Talk)
		{
			Talk->DrawMarks(List);
			Talk->DrawBalloons(List);
		}
		if (Interface && StagePlayer)
		{
			Interface->Draw(List);
		}
		DrawFade(List, Manager->Screens.Fade);
		DrawCrossFade(List);
	}

	void FRefinedStageObjects::DrawDarkness(Presentation::FDisplayList& List, uint32 View)
	{
		if (!Manager->Settings.bDarkStage)
		{
			Darkness.reset();
			return;
		}
		if (!Darkness)
		{
			Darkness.emplace();
		}
		Darkness->Draw(List, *Manager);
		if (!Manager->HeldForMenu())
		{
			Darkness->Step(List, View, *Manager, Presentation::FStageLights::LightsOf(*Manager));
		}
	}

	void FRefinedStageObjects::Finish()
	{
		Manager->Finish();
		if (Interface && StagePlayer)
		{
			Interface->Step(Manager->Screens);
		}
		std::erase_if(Enemies, [](const std::unique_ptr<FRefinedEnemy>& Enemy) { return Enemy->Ended(); });
		if (Encounter)
		{
			Encounter->CollectEnded();
		}
	}

	void FRefinedStageObjects::OpenWorldMap(FStory& Story, const Presentation::FSpriteSheet& Sheet)
	{
		FStageScreens& Screens = Manager->Screens;
		// The dark the round was left in is gone: the map's own frame opens over it.
		Screens.Fade = {};
		Screens.World = std::make_unique<FWorldMapScreen>(Story, Sheet.Sprites);
		Screens.World->Open();
		Interface->World = std::make_unique<Presentation::FWorldMapView>(Interface->Artwork, Sheet);
	}

	void FRefinedStageObjects::CloseWorldMap()
	{
		Manager->Screens.World.reset();
		Interface->World.reset();
	}

	void FRefinedStageObjects::AskDifficulty(bool bWithHardest, const Presentation::FSpriteSheet& Sheet)
	{
		// It comes up out of the dark by itself.
		Manager->Screens.Fade = {};
		Manager->Screens.Difficulty = std::make_unique<FDifficultyScreen>(bWithHardest, Sheet.Sprites);
		Interface->Difficulty = std::make_unique<Presentation::FDifficultyView>(Sheet, *Manager->Screens.Difficulty);
	}

	void FRefinedStageObjects::CloseDifficulty()
	{
		Manager->Screens.Difficulty.reset();
		Interface->Difficulty.reset();
	}

	void FRefinedStageObjects::AskFighter(const FLastBattles& Battles, const Presentation::FSpriteSheet& Sheet)
	{
		Manager->Screens.Fade = {};
		Manager->Screens.Fighter = std::make_unique<FFighterScreen>(Battles);
		Interface->Fighter = std::make_unique<Presentation::FFighterView>(Interface->Artwork, Sheet, *Manager->Screens.Fighter);
	}

	void FRefinedStageObjects::CloseFighter()
	{
		Manager->Screens.Fighter.reset();
		Interface->Fighter.reset();
	}

	const Presentation::FSpriteSheet& FRefinedStageObjects::InterfaceSheet() const { return Interface->Artwork.Sprites; }

	void FRefinedStageObjects::NameButtons(const Presentation::FButtonLayout& Layout, const Presentation::FButtonSheets& Sheets)
	{
		Interface->Artwork.NameButtons(Layout, Sheets);
	}

	void FRefinedStageObjects::SetSavesSheet(const Presentation::FSpriteSheet& Sheet) { Interface->SavesSheet = Sheet; }

	std::map<int32, uint32>& FRefinedStageObjects::ManualPictures() { return Interface->ManualPictures; }

	void FRefinedStageObjects::ShowTrophy(std::optional<uint32> Picture, bool bEarned)
	{
		Interface->TrophyShown.reset();
		if (Picture)
		{
			Interface->TrophyShown = {*Picture, bEarned};
		}
	}

	Presentation::FBooksView& FRefinedStageObjects::Books() { return Interface->Books; }

	const Presentation::FArchiveView* FRefinedStageObjects::StoryArchive() const { return Interface->StoryArchive(); }

	void FRefinedStageObjects::OpenTitle(ISavePlaces& Places, const Presentation::FSpriteSheet& Sheet, uint32 Letters,
		const Presentation::FSpriteSheet& SavesSheet, uint32 Mark)
	{
		Manager->Screens.Fade = {};
		Manager->Screens.Title = std::make_unique<FTitleScreen>(Places, Sheet.Sprites);
		Interface->Title = std::make_unique<Presentation::FTitleView>(Sheet, Interface->Artwork.Letters.Names(), Letters, Settings().Languages.Now);
		Interface->SavesSheet = SavesSheet;
		Interface->Mark.reset();
		Interface->MarkPictures = Mark;
	}

	void FRefinedStageObjects::CloseTitle()
	{
		Manager->Screens.Title.reset();
		Interface->Title.reset();
		Interface->Mark.reset();
	}

	bool FRefinedStageObjects::OpenSkillsInTurn()
	{
		FScreenFrame Frame{Manager->Screens, *Manager, *StagePlayer, Inputs};
		FSkillScreen* Skills = Manager->Screens.MakeSkills(Frame, true);
		if (Skills == nullptr)
		{
			return false;
		}
		// The dark the stage was left in is gone: what is told before her tree comes up stands over nothing.
		Manager->Screens.Fade = {};
		Skills->Open();
		return true;
	}

	void FRefinedStageObjects::AdvanceAway(const FStageControls& Controls)
	{
		AdvanceInputs(Controls);
		Manager->AdvanceAway();
		Interface->UpdateAway(*StagePlayer, *Manager);
	}

	void FRefinedStageObjects::DrawAway(Presentation::FDisplayList& List)
	{
		Interface->DrawAway(List);
		DrawFade(List, Manager->Screens.Fade);
		DrawCrossFade(List);
	}

	void FRefinedStageObjects::FinishAway()
	{
		Manager->FinishAway();
		Interface->StepAway();
	}
}
