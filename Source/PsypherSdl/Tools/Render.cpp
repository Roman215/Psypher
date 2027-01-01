// Plays the game step by step without a window and saves what it draws as PNG files, for checking the frontend's drawing:
//
//   PsypherSdlRender -Games=folder -Out=folder [-Release=ps3|ps4|ps4jp|ps4us|ps4hk] [-Language=de] [-Size=WxH] [-Frames=n] [-Every=k] [-Script=...] [-PlainArt] [-Touch|-TouchStick] [-Achievements=file]
//     [-Round=path -Map=label [-Area=n] [-Entry=n] [-Character=n] [-Player=x,y]] [-Zone=file -Stage=n [-Book=n] [-Chapter=n] [-Act=n] [-Level=n]]
//
// With -Round a stage of Refined's is played as the editor's CaptureStage does it, with -Zone one of Classic's as its CaptureClassic does,
// so that the two frontends' pictures of a frame can be compared. With neither the game is played as the program plays it, from its title
// on, over saved games in the folder of the pictures.
// -Script presses the pad, "60:Right,30:+Right,40:-Right": so many frames after the last, tapped, held or let go; for a stage by the
// names of the game's inputs (Jump, Square, MenuRight), else by those of the pad's buttons (Options, Cross, L1), and for the whole game by
// those of the keys F5 and F9 besides. -Achievements names a file with a set as RetroAchievements gives it, for the Classic mode's page of
// them: whatever is asked to be typed there is "Player", and signs in. With -PlainArt the art is read as the original reads it, whatever the options say;
// with -Touch the pad of a touch screen is drawn over it, with -TouchStick the one that has a stick.

#include "Foundation/PathText.h"
#include "Foundation/WholeFiles.h"
#include "Games/ClassicGame.h"
#include "Games/GameFiles.h"
#include "Games/GameLibrary.h"
#include "Games/GamePlay.h"
#include "Games/WebPages.h"
#include "Games/GameSaves.h"
#include "Games/RefinedStageScene.h"
#include "Input/PlayersPad.h"
#include "Input/PlayersTyping.h"
#include "Input/TouchPad.h"
#include "Kit/Gpu/Gpu.h"
#include "Kit/Gpu/PictureFile.h"
#include "Presentation/FrameMotion.h"
#include "Presentation/HiddenParts.h"
#include "Rendering/GamePictures.h"
#include "Rendering/PlanRenderer.h"
#include "Rendering/TouchPadRenderer.h"
#include "Simulation/Classic/ClassicSave.h"
#include "Simulation/Player/LogicalInputs.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <charconv>
#include <cstdio>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

using namespace Psypher;
using namespace Psypher::Sdl;

namespace
{
	constexpr double StepSeconds = 1.0 / 60.0;

	struct FOptions
	{
		std::string Games, Out, Release, Language = "en", Script, Round, Map, Zone, Newest, Achievements;
		std::array<int32, 2> Size{1920, 1080};
		std::optional<std::array<int32, 2>> Player;
		int32 Frames = 1, Every = 1, Area = 1, Entry = 0, Character = 0, Stage = 1, Book = 0, Chapter = 0, Act = 0, Level = 0;
		bool bPlainArt = false, bTouch = false, bTouchStick = false;
	};

	std::optional<int32> Number(std::string_view Text)
	{
		int32 Value = 0;
		const auto [End, Error] = std::from_chars(Text.data(), Text.data() + Text.size(), Value);
		return Error == std::errc() && End == Text.data() + Text.size() ? std::optional(Value) : std::nullopt;
	}

	std::optional<std::array<int32, 2>> Pair(std::string_view Text, char Between)
	{
		const std::size_t At = Text.find(Between);
		if (At == std::string_view::npos)
		{
			return std::nullopt;
		}
		const std::optional<int32> First = Number(Text.substr(0, At)), Second = Number(Text.substr(At + 1));
		return First && Second ? std::optional(std::array{*First, *Second}) : std::nullopt;
	}

	std::optional<FOptions> ReadOptions(int Count, char** Arguments)
	{
		FOptions Options;
		for (int Each = 1; Each < Count; ++Each)
		{
			const std::string_view Argument = Arguments[Each];
			const std::size_t Equals = Argument.find('=');
			const std::string_view Name = Argument.substr(0, Equals), Value = Equals == std::string_view::npos ? "" : Argument.substr(Equals + 1);
			Options.bPlainArt |= Argument == "-PlainArt";
			Options.bTouchStick |= Argument == "-TouchStick";
			Options.bTouch |= Argument == "-Touch" || Options.bTouchStick;
			bool bTaken = Argument == "-PlainArt" || Argument == "-Touch" || Argument == "-TouchStick";
			for (const auto& [Known, Text] : {std::pair{"-Games", &Options.Games}, {"-Out", &Options.Out}, {"-Release", &Options.Release},
				{"-Language", &Options.Language}, {"-Script", &Options.Script}, {"-Round", &Options.Round}, {"-Map", &Options.Map},
				{"-Zone", &Options.Zone}, {"-Newest", &Options.Newest}, {"-Achievements", &Options.Achievements}})
			{
				if (Name == Known)
				{
					*Text = Value;
					bTaken = true;
				}
			}
			for (const auto& [Known, Whole] : {std::pair{"-Frames", &Options.Frames}, {"-Every", &Options.Every}, {"-Area", &Options.Area},
				{"-Entry", &Options.Entry}, {"-Character", &Options.Character}, {"-Stage", &Options.Stage}, {"-Book", &Options.Book},
				{"-Chapter", &Options.Chapter}, {"-Act", &Options.Act}, {"-Level", &Options.Level}})
			{
				if (const std::optional<int32> Given = Number(Value); Name == Known && Given)
				{
					*Whole = *Given;
					bTaken = true;
				}
			}
			if (const auto Given = Pair(Value, 'x'); Name == "-Size" && Given && 0 < (*Given)[0] && 0 < (*Given)[1])
			{
				Options.Size = *Given;
				bTaken = true;
			}
			if (const auto Given = Pair(Value, ','); Name == "-Player" && Given)
			{
				Options.Player = Given;
				bTaken = true;
			}
			if (!bTaken)
			{
				SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Not understood: %s", Arguments[Each]);
				return std::nullopt;
			}
		}
		if (Options.Games.empty() || Options.Out.empty() || Options.Every < 1)
		{
			SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Wanted: -Games=folder -Out=folder, and what Tools/Render.cpp tells of.");
			return std::nullopt;
		}
		return Options;
	}

	/** Presses so many frames after one another. */
	template<typename TInput>
	class TScript
	{
	public:
		using FNamed = std::pair<std::string_view, TInput>;

		/** None where it names what is no input. */
		static std::optional<TScript> Read(std::string_view Text, std::span<const FNamed> Names)
		{
			TScript Script;
			while (!Text.empty())
			{
				const std::size_t End = std::min(Text.find(','), Text.size()), Colon = Text.find(':');
				const std::optional<int32> Frames = Colon < End ? Number(Text.substr(0, Colon)) : std::nullopt;
				if (!Frames)
				{
					return std::nullopt;
				}
				std::string_view Name = Text.substr(Colon + 1, End - Colon - 1);
				FPress& Press = Script.Presses.emplace_back();
				Press.After = *Frames;
				if (Name.starts_with('+') || Name.starts_with('-'))
				{
					Press.Kind = Name[0] == '+' ? EKind::Hold : EKind::LetGo;
					Name.remove_prefix(1);
				}
				const auto Known = std::ranges::find(Names, Name, &FNamed::first);
				if (Known == Names.end())
				{
					return std::nullopt;
				}
				Press.Input = Known->second;
				Text.remove_prefix(std::min(End + 1, Text.size()));
			}
			return Script;
		}

		/** The next frame's, pressed and let go: both, for a tap. */
		template<typename FPressed, typename FLetGo>
		void Next(const FPressed& Pressed, const FLetGo& LetGo)
		{
			++Waited;
			for (; Current < Presses.size() && Presses[Current].After <= Waited; ++Current, Waited = 0)
			{
				const FPress& Press = Presses[Current];
				if (Press.Kind != EKind::LetGo) { Pressed(Press.Input); }
				if (Press.Kind != EKind::Hold) { LetGo(Press.Input); }
			}
		}

	private:
		enum class EKind : uint8 { Tap, Hold, LetGo };
		struct FPress
		{
			int32 After = 0;
			TInput Input{};
			EKind Kind = EKind::Tap;
		};

		std::vector<FPress> Presses;
		std::size_t Current = 0;
		int32 Waited = 0;
	};

	constexpr std::pair<std::string_view, ELogicalInput> StageInputs[]{
		{"Left", ELogicalInput::Left}, {"Right", ELogicalInput::Right}, {"Up", ELogicalInput::Up}, {"Down", ELogicalInput::Down},
		{"Jump", ELogicalInput::Jump}, {"Cross", ELogicalInput::Cross}, {"Square", ELogicalInput::Square}, {"Guard", ELogicalInput::Guard},
		{"Triangle", ELogicalInput::Triangle}, {"Circle", ELogicalInput::Circle}, {"Dash", ELogicalInput::Dash}, {"Absorb", ELogicalInput::Absorb},
		{"MenuConfirm", ELogicalInput::MenuConfirm}, {"MenuCancel", ELogicalInput::MenuCancel}, {"MenuTriangle", ELogicalInput::MenuTriangle},
		{"MenuUp", ELogicalInput::MenuUp}, {"MenuDown", ELogicalInput::MenuDown}, {"MenuLeft", ELogicalInput::MenuLeft},
		{"MenuRight", ELogicalInput::MenuRight}, {"Map", ELogicalInput::Map}, {"Pause", ELogicalInput::Pause}, {"SkillMenu", ELogicalInput::L1Held}};
	constexpr std::pair<std::string_view, EPadButton> PadButtons[]{
		{"Up", EPadButton::Up}, {"Down", EPadButton::Down}, {"Left", EPadButton::Left}, {"Right", EPadButton::Right},
		{"Triangle", EPadButton::Triangle}, {"Circle", EPadButton::Circle}, {"Cross", EPadButton::Cross}, {"Square", EPadButton::Square},
		{"Options", EPadButton::Options}, {"TouchPad", EPadButton::TouchPad}, {"L1", EPadButton::L1}, {"R1", EPadButton::R1},
		{"L2", EPadButton::L2}, {"R2", EPadButton::R2}, {"L3", EPadButton::L3}, {"R3", EPadButton::R3}};

	/** What draws the frames, and where they go. */
	class FPicturesOfPlay
	{
	public:
		FPicturesOfPlay(SDL_GPUDevice* InDevice, const FOptions& InOptions) : Device(InDevice), Options(InOptions),
			Renderer(FPlanRenderer::Create(InDevice, SdlKit::PictureFormat)), TouchRenderer(FTouchPadRenderer::Create(InDevice, SdlKit::PictureFormat))
		{
			Touch.SetCross(!Options.bTouchStick);
			Touch.Follow(static_cast<float>(Options.Size[0]) / static_cast<float>(Options.Size[1]), 1.0f);
		}

		/** The touch pad has the triggers the game has something for. */
		void ShowTriggers(bool bLeft, bool bRight) { Touch.SetTriggers(bLeft, bRight); }

		bool IsReady() const { return Renderer != nullptr && TouchRenderer != nullptr; }

		/** The frame of this number drawn and saved; false when it cannot be. */
		bool Save(int32 Frame, const Presentation::FFramePlan& Plan, FGamePictures& Pictures, bool bSharpArt)
		{
			char Name[32];
			std::snprintf(Name, sizeof(Name), "frame-%05d.png", Frame);
			const auto [Width, Height] = Options.Size;
			const bool bSaved = SdlKit::SavePicture(Device, Width, Height, [&](SDL_GPUCommandBuffer* Commands, SDL_GPUTexture* Target)
			{
				Renderer->Draw(Commands, Plan, Pictures, bSharpArt && !Options.bPlainArt, {Target, Width, Height});
				if (Options.bTouch) { TouchRenderer->Draw(Commands, Touch, static_cast<float>(FPortOptions().TouchStrength) / 100.0f, {Target, Width, Height}); }
			}, PathText(TextPath(Options.Out) / Name).c_str());
			if (!bSaved)
			{
				SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "%s was not saved: %s", Name, SDL_GetError());
			}
			return bSaved;
		}

	private:
		SDL_GPUDevice* Device;
		const FOptions& Options;
		std::unique_ptr<FPlanRenderer> Renderer;
		std::unique_ptr<FTouchPadRenderer> TouchRenderer;
		FPlayersPad Pad;
		FTouchPad Touch{Pad};
	};

	int Failed(const std::string& Why)
	{
		SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "%s", Why.c_str());
		return 1;
	}

	/** The release asked for, with Refined's archives bound. */
	TResult<FGameFiles> OpenFiles(const FOptions& Options)
	{
		const std::vector<FFoundRelease> Releases = FindReleases(TextPath(Options.Games));
		const FFoundRelease* const Release = FindNamed(Releases, Options.Release);
		if (Release == nullptr)
		{
			return FError{"No such release there."};
		}
		auto Files = FGameFiles::Open(*Release, LanguageToPlay(*Release, std::nullopt, Options.Language));
		if (Files)
		{
			if (const auto Why = Files->BindMode(EArchiveSet::Refined)) { return *Why; }
		}
		return Files;
	}

	/** So many steps of a game, each fed by Step after what it has come to read is loaded, and its pictures. */
	template<typename TGame, typename FGoesOn, typename FStep>
	int PlayOn(const FOptions& Options, SDL_GPUDevice* Device, FPicturesOfPlay& Saved, TGame& Game, const FGoesOn& GoesOn, const FStep& Step)
	{
		FGamePictures Pictures(Device);
		FKnownOpacities Opacities;
		const auto Sizes = [&](Presentation::FTextureReference Reference) { return Pictures.Size(Reference); };
		const auto Planned = [&](const Presentation::FDisplayFrame& Drawn)
		{
			Presentation::FFramePlan Plan = Presentation::FFramePlan::Of(Drawn, Sizes);
			Presentation::LeaveOutHidden(Plan, [&](const Presentation::FTextureReference& Reference) { return Opacities.Of(Game.Pictures(), Reference); });
			return Plan;
		};
		Presentation::FFrameMotion Motion;
		for (int32 Frame = 0; Frame < Options.Frames; ++Frame)
		{
			const uint32 Entered = Game.Entries();
			if (const std::optional<FError> Why = GoesOn())
			{
				return Failed(Why->Message);
			}
			if (Pictures.Upload(Game.Pictures()) || Game.Entries() != Entered)
			{
				Motion.Restart();
			}
			Motion.Take(Step());
			if ((Frame % Options.Every == 0 || Motion.Newest().KeepsPicture())
				&& !Saved.Save(Frame, Planned(Motion.Newest()), Pictures, Game.Options().Port.bSharpArt))
			{
				return 1;
			}
		}
		return 0;
	}

	int PlayStage(const FOptions& Options, SDL_GPUDevice* Device, FPicturesOfPlay& Saved)
	{
		auto Script = TScript<ELogicalInput>::Read(Options.Script, StageInputs);
		if (!Script)
		{
			return Failed("The script names what is no input of the game's.");
		}
		const auto Files = OpenFiles(Options);
		if (!Files)
		{
			return Failed(Files.Error().Message);
		}
		const EPlatform Platform = Files->Platform();
		FStageRound Round;
		Round.Character = Options.Character;
		Round.Number = Options.Area;
		Round.Entry = static_cast<uint32>(Options.Entry);
		auto Scene = FRefinedStageScene::LoadMapStage(*Files, Platform, Options.Round, Options.Map, Round);
		if (!Scene)
		{
			return Failed(Scene.Error().Message);
		}
		if (Options.Player)
		{
			const FInventoryProgress Save;
			const auto [X, Y] = *Options.Player;
			if (const auto Why = (*Scene)->AddPlayer(*Files, Platform, Options.Character, static_cast<float>(X), static_cast<float>(Y), 1.0f, &Save))
			{
				return Failed(Why->Message);
			}
		}
		(*Scene)->SetWindow(static_cast<float>(Options.Size[0]) / static_cast<float>(Options.Size[1]));
		Saved.ShowTriggers((*Scene)->Options().Uses(EPadButton::L2), (*Scene)->Options().Uses(EPadButton::R2));

		FLogicalInputs::FHeld Held;
		return PlayOn(Options, Device, Saved, **Scene, [&] { return (*Scene)->GoOn(*Files, Platform); }, [&]
		{
			FLogicalInputs::FHeld Tapped = Held;
			Script->Next([&](ELogicalInput Input) { Tapped.set(static_cast<std::size_t>(Input)); Held.set(static_cast<std::size_t>(Input)); },
				[&](ELogicalInput Input) { Held.reset(static_cast<std::size_t>(Input)); });
			return (*Scene)->Tick({{0.0f, 0.0f, 1.0f}, {}}, Tapped);
		});
	}

	int PlayClassicStage(const FOptions& Options, SDL_GPUDevice* Device, FPicturesOfPlay& Saved)
	{
		auto Script = TScript<EPadButton>::Read(Options.Script, PadButtons);
		if (!Script)
		{
			return Failed("The script names what is no button of the pad's.");
		}
		const auto Files = OpenFiles(Options);
		if (!Files)
		{
			return Failed(Files.Error().Message);
		}
		FGameSaves Saves(TextPath(Options.Out) / "SaveGames");
		auto Game = FClassicGame::Load(*Files, Saves, true);
		if (!Game)
		{
			return Failed(Game.Error().Message);
		}
		// The book goes on from its last saved game, which is made to stand where the stage begins.
		Simulation::FClassicSave& Played = (*Game)->Played();
		Played.Flags.SetBit(Simulation::ClassicBit::Asked, true);
		if (const auto Why = (*Game)->OpenRoom(*Files, false))
		{
			return Failed(Why->Message);
		}
		Simulation::FClassicKept& Last = Played.Of(Options.Book, Simulation::FClassicSave::EWhen::Last);
		Last.At.File = Options.Zone;
		Last.At.Stage = Options.Stage;
		Last.Chapter = Options.Chapter;
		Last.Act = Options.Act;
		Last.Her.emplace();
		// The bags a new game gives her.
		for (int32 Bag = 0; Bag < 2; ++Bag) { Last.Her->Bags.Add(8); }
		Last.Her->Life = std::numeric_limits<int16>::max();
		Last.Her->LifeLevel = Last.Her->StrengthLevel = Options.Level;
		(*Game)->OpenBook(Options.Book);
		(*Game)->SetWindow(static_cast<float>(Options.Size[0]) / static_cast<float>(Options.Size[1]));
		Saved.ShowTriggers(true, true);

		FPadState Pad;
		std::vector<EPadButton> Tapped;
		return PlayOn(Options, Device, Saved, **Game, [&] { return (*Game)->GoOn(*Files); }, [&]
		{
			auto Frame = (*Game)->Step(Pad);
			// What is pressed after so many frames is held from the next on, what is tapped in that one alone.
			Pad.StruckButton.reset();
			for (const EPadButton Button : std::exchange(Tapped, {})) { Pad.Hold(Button, false); }
			Script->Next([&](EPadButton Button) { Pad.Hold(Button); Pad.StruckButton = Button; }, [&](EPadButton Button)
			{
				if (Pad.StruckButton == Button) { Tapped.push_back(Button); }
				else { Pad.Hold(Button, false); }
			});
			return Frame;
		});
	}

	/** A web on which the port's newest version is the one given, and RetroAchievements lets anyone in and has the set of a file. */
	class FToldWeb final : public IWebPages
	{
	public:
		FToldWeb(std::string InNewest, std::string InSet) : Newest(std::move(InNewest)), Set(std::move(InSet)) {}

		virtual uint32 Ask(const FWebQuery& Query) override
		{
			const auto Is = [&Query](std::string_view Kind) { return ("&" + Query.Form + "&").find("&r=" + std::string(Kind) + "&") != std::string::npos; };
			Answers.push_back(Query.Form.empty() ? "{\"tag_name\": \"v" + Newest + "\"}" : Is("achievementsets") ? Set
				: Is("login2") ? R"({"Success":true,"User":"Player","Token":"Token","Score":0,"SoftcoreScore":0,"Messages":0})" : R"({"Success":true})");
			return static_cast<uint32>(Answers.size());
		}
		virtual std::optional<FWebAnswer> TakeAnswer(uint32 Number) override { return FWebAnswer{200, Answers[Number - 1]}; }
		virtual bool Open(const std::string&) override { return false; }

	private:
		const std::string Newest, Set;
		std::vector<std::string> Answers;
	};

	/** The program the game is played in, without a window or a sound. */
	class FUnseenProgram final : public IGameProgram
	{
	public:
		FUnseenProgram(SDL_GPUDevice* InDevice, std::string InLanguage, const std::string& Newest, const std::string& Achievements)
			: Device(InDevice), Language(std::move(InLanguage)), bTypes(!Achievements.empty())
		{
			auto Set = bTypes ? ReadWholeFile(TextPath(Achievements)) : TResult<std::optional<std::vector<uint8>>>(std::nullopt);
			if (!Newest.empty() || bTypes)
			{
				Told = std::make_unique<FToldWeb>(Newest, Set && *Set ? std::string((*Set)->begin(), (*Set)->end()) : std::string());
			}
		}

		virtual IPictureShelf& NewShelf() override { return *(Pictures = std::make_unique<FGamePictures>(Device)); }
		virtual void Hear(std::shared_ptr<FSoundQueue>) override {}
		virtual IGameWindow* Window() override { return nullptr; }
		virtual IWebPages* Web() override { return Told.get(); }
		virtual IGameTyping* Typing() override { return bTypes ? &Typed : nullptr; }
		virtual std::string Version() const override { return PSYPHER_VERSION; }
		virtual void Quit() override { bQuit = true; }
		virtual std::string ComputersLanguage() const override { return Language; }
		virtual void Tell(ETold, const std::string& Line) override { SDL_Log("%s", Line.c_str()); }

		std::unique_ptr<FGamePictures> Pictures;
		FPlayersTyping Typed;
		bool bQuit = false;

	private:
		SDL_GPUDevice* Device;
		const std::string Language;
		const bool bTypes;
		std::unique_ptr<FToldWeb> Told;
	};

	int PlayGame(const FOptions& Options, SDL_GPUDevice* Device, FPicturesOfPlay& Saved)
	{
		using FStruck = std::variant<EPadButton, FKeyNumber>;
		std::vector<TScript<FStruck>::FNamed> Names(std::begin(PadButtons), std::end(PadButtons));
		for (const std::string_view Key : {"F5", "F9"}) { Names.emplace_back(Key, KeyNamed(Key)); }
		auto Script = TScript<FStruck>::Read(Options.Script, Names);
		if (!Script)
		{
			return Failed("The script names what is no button of the pad's.");
		}
		const std::filesystem::path Out = TextPath(Options.Out);
		FUnseenProgram Program(Device, Options.Language, Options.Newest, Options.Achievements);
		FGamePlay Play({TextPath(Options.Games), Out / "Mods", Out / "Exports", Out / "SaveGames"}, Program);
		if (!Play.Begin())
		{
			return Failed(Play.Notice());
		}
		FPlayersPad Pad;
		for (int32 Frame = 0; Frame < Options.Frames && !Program.bQuit; ++Frame)
		{
			Script->Next([&](const FStruck& Which)
			{
				if (const EPadButton* const Button = std::get_if<EPadButton>(&Which)) { Pad.Press(*Button, EButtonStyle::PlayStation); }
				else { Pad.Press(std::get<FKeyNumber>(Which)); }
			}, [&](const FStruck& Which) { std::visit([&Pad](const auto& Each) { Pad.Release(Each); }, Which); });
			if (Program.Typed.IsAsked() && Program.Typed.Text().empty()) { Program.Typed.Add("Player"); }
			Play.Advance(StepSeconds, Pad, static_cast<float>(Options.Size[0]) / static_cast<float>(Options.Size[1]));
			const FGameRun* const Run = Play.Playing();
			if (Run != nullptr) { Saved.ShowTriggers(Run->Uses(EPadButton::L2), Run->Uses(EPadButton::R2)); }
			if (Run != nullptr && Run->Shown() != nullptr && Frame % Options.Every == 0
				&& !Saved.Save(Frame, *Run->Shown(), *Program.Pictures, Run->Options().Port.bSharpArt))
			{
				return 1;
			}
		}
		return Play.IsPlaying() || Program.bQuit ? 0 : Failed(Play.Notice());
	}
}

int main(int ArgumentCount, char** Arguments)
{
	const std::optional<FOptions> Options = ReadOptions(ArgumentCount, Arguments);
	if (!Options)
	{
		return 1;
	}
	// This driver opens no window: nothing appears on the desktop.
	SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
	SDL_GPUDevice* const Device = SDL_Init(SDL_INIT_VIDEO) ? SdlKit::CreateGpuDevice() : nullptr;
	if (Device == nullptr)
	{
		return Failed(std::string("Nothing draws here: ") + SDL_GetError());
	}
	int Result = 1;
	{
		FPicturesOfPlay Saved(Device, *Options);
		Result = !Saved.IsReady() ? Failed(std::string("The renderer cannot be made: ") + SDL_GetError())
			: !Options->Round.empty() ? PlayStage(*Options, Device, Saved)
			: !Options->Zone.empty() ? PlayClassicStage(*Options, Device, Saved) : PlayGame(*Options, Device, Saved);
	}
	SDL_DestroyGPUDevice(Device);
	SDL_Quit();
	return Result;
}
