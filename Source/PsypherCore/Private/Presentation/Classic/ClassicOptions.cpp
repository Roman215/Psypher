#include "Presentation/Classic/ClassicOptions.h"

#include "Simulation/Classic/ClassicPad.h"
#include "Simulation/GameOptions.h"
#include "Text/PortLines.h"

#include <algorithm>
#include <utility>

namespace Psypher::Presentation
{
	using namespace Simulation;

	namespace
	{
		using FRow = FClassicChoice::FRow;
		using EBeside = FClassicChoice::EBeside;

		constexpr int32 FirstRepeat = 15, NextRepeat = 4, SaysLong = 180;
		constexpr int32 TimerRow = 2, SaysHowHard = 0x52B, Hardest = 2, English = 0x81D, Japanese = 0x81E, Stereo = 0x501, Mono = 0x502;

		/** The rows of the sound's page. */
		constexpr int32 SpeakersRow = 0, VoicesRow = 5;
		constexpr std::array Volumes{&FGameOptions::Music, &FGameOptions::Effects, &FGameOptions::Voices, &FGameOptions::SceneVoices};

		/** The buttons each action may be given, so many of each. */
		constexpr std::size_t Actions = ClassicWord::Buttons, MostButtons = 9, Guard = 2;
		constexpr std::array<std::size_t, Actions> ButtonCounts{6, 6, 9, 8, 9, 9, 5, 6, 6};
		constexpr std::array<std::array<uint8, MostButtons>, Actions> ButtonLists{{{0, 1, 2, 3, 4, 5}, {0, 1, 2, 3, 4, 5}, {0, 1, 2, 3, 4, 5, 6, 7, 10},
			{0, 1, 2, 3, 4, 5, 6, 7}, {0, 1, 2, 3, 4, 5, 6, 7, 8}, {0, 1, 2, 3, 4, 5, 6, 7, 8}, {4, 5, 6, 7, 8}, {4, 5, 6, 7, 8, 9}, {4, 5, 6, 7, 8, 9}}};
		/** The words for each button; one that guards is held. */
		constexpr std::array<int32, 11> ButtonWords{0x82E, 0x82F, 0x830, 0x831, 0x832, 0x833, 0x834, 0x835, 0x838, 0x842, 0x843};
		constexpr std::array<int32, 11> HeldWords{0x839, 0x83A, 0x83B, 0x83C, 0x83D, 0x83E, 0x83F, 0x840, 0x841, 0x842, 0x843};
		constexpr std::array<uint8, 10> ButtonIcons{0, 1, 2, 3, 6, 4, 7, 5, 9, 0};
		/** The arrangements that are there ready, as places in the lists: that of the first release, and the one the game begins with. */
		constexpr std::array<std::array<int32, Actions>, 2> Arrangements{{{2, 1, 8, 5, 0, 3, 0, 2, 3}, {2, 1, 8, 5, 3, 4, 4, 2, 3}}};
		constexpr int32 SaysTwice = 0x844, AsksApply = 0x84A;
		constexpr std::array<uint8, 4> White{255, 255, 255, 255}, Red{255, 0, 0, 255};

		FClassicChoice::FAsked Titled(int32 Title, std::vector<FRow> Rows, int32 StandsOn)
		{
			FClassicChoice::FAsked Made;
			Made.Rows = std::move(Rows);
			Made.Title = Title;
			Made.StandsOn = StandsOn;
			return Made;
		}
	}

	std::array<uint8, ClassicWord::Buttons> ClassicButtons::Icons(const FClassicFlags& Flags, int32 Book)
	{
		std::array<uint8, Actions> Made{};
		for (std::size_t Action = 0; Action < Actions; ++Action)
		{
			int32 Button = Flags.Word(Action == Guard ? ClassicWord::GuardButton(Book) : ClassicWord::FirstButton + static_cast<int32>(Action));
			if (Button == ClassicWord::AsTheStrike) { Button = Flags.Word(ClassicWord::FirstButton); }
			if (0 <= Button && static_cast<std::size_t>(Button) < ButtonIcons.size()) { Made[Action] = ButtonIcons[static_cast<std::size_t>(Button)]; }
		}
		return Made;
	}

	FClassicOptions::FClassicOptions(const FClassicPen& InPen, FClassicFlags& InFlags, FGameOptions& InShared, int32 InBook, const FClassicPortParts& InPort,
		bool bInFromTitle)
		: Pen(InPen), Flags(InFlags), Book(InBook), bFromTitle(bInFromTitle), Shared(InShared), Rows(InPen, AskedOn(EPage::First)), Port(InPort)
	{
	}

	FClassicChoice::FAsked FClassicOptions::AskedOn(EPage Of) const
	{
		switch (Of)
		{
		case EPage::Game:
			return Titled(0x771, {{0x4F9, 0x509}, {0x4FA, 0x50A}, {0x4FC, 0x50C, EBeside::Tick}, {0x515, 0x516}}, GameRow);
		case EPage::Buttons:
		{
			constexpr int32 FirstLabel = 0x825, FirstReady = 0x848, GuardOfThird = 0x845;
			std::vector<FRow> Made;
			for (int32 Action = 0; Action < ClassicWord::Buttons; ++Action) { Made.push_back({FirstLabel + Action, 0, EBeside::Word}); }
			// What the guard's button does has another name for each of those who have a word of their own for it.
			if (2 <= Book) { Made[Guard].Label = GuardOfThird + Book - 2; }
			for (std::size_t Each = 0; Each < Arrangements.size(); ++Each) { Made.push_back({FirstReady + static_cast<int32>(Each), 0}); }
			FClassicChoice::FAsked Asks = Titled(0x772, std::move(Made), 0);
			Asks.bTakesNone = true;
			return Asks;
		}
		case EPage::Special:
		{
			constexpr int32 FirstLabel = 0x787, FirstHint = 0x79F;
			std::vector<FRow> Made;
			for (int32 Each = 0; Each < ClassicWord::Specials; ++Each) { Made.push_back({FirstLabel + Each, FirstHint + Each, EBeside::Tick}); }
			return Titled(0x773, std::move(Made), 0);
		}
		case EPage::Difficulty:
		{
			constexpr float WordsX = -50.0f;
			FClassicChoice::FAsked Asks = Titled(0x4F9, {{0x4FD, 0x505}, {0x4FE, 0x506}, {0x4FF, 0x507}}, std::min(Flags.Word(ClassicWord::Difficulty), Hardest));
			Asks.WordsFrom = WordsX;
			return Asks;
		}
		case EPage::Sound:
		{
			FClassicChoice::FAsked Asks = Titled(0x4FA, {{0x7B7, 0x7BC, EBeside::Word}, {0x7B8, 0x7BD, EBeside::LoudSlider},
				{0x7B9, 0x7BE, EBeside::LoudSlider}, {0x7BA, 0x7BF, EBeside::Slider}, {0x7BB, 0x7C0, EBeside::Slider}, {0x821, 0x822, EBeside::Word}}, 0);
			if (!HasVoicesRow()) { Asks.Rows.pop_back(); }
			return Asks;
		}
		case EPage::Colour:
		{
			constexpr float WordsX = -120.0f;
			FClassicChoice::FAsked Asks = Titled(0x515, {{0x517, 0x51C}, {0x518, 0x51D}, {0x519, 0x51E}, {0x51A, 0x51F}, {0x51B, 0x520}}, Shared.Balloons - 1);
			Asks.WordsFrom = WordsX;
			return Asks;
		}
		default:
		{
			const FRow OfPort{PortLine::PortSettings, PortLine::PortSettingsHelp, EBeside::Nothing, true};
			if (bFromTitle) { return Titled(0x770, {{0x4FA, 0x50A}, {0x515, 0x516}, OfPort}, FirstRow); }
			return Titled(0x770, {{0x771, 0x774}, {0x772, 0x775}, {0x773, 0x776}, OfPort}, FirstRow);
		}
		}
	}

	void FClassicOptions::Open(EPage Next)
	{
		Page = Next;
		if (Next == EPage::Left || Next == EPage::SaysDifficulty) { return; }
		if (Next == EPage::Port)
		{
			Ports.emplace(Pen, Rows, Shared.Port, Port);
			return;
		}
		Rows.Ask(AskedOn(Next));
		if (Next == EPage::Sound) { ShowSound(); }
		if (Next == EPage::Buttons) { ShowButtons(); }
		if (Next == EPage::Game) { Rows.Choice.SetTick(TimerRow, Flags.Word(ClassicWord::Timer) != 0); }
		if (Next == EPage::Special)
		{
			for (int32 Each = 0; Each < ClassicWord::Specials; ++Each) { Rows.Choice.SetTick(Each, Flags.Word(ClassicWord::FirstSpecial + Each) != 0); }
		}
	}

	void FClassicOptions::Take(int32 Row)
	{
		const bool bLeft = Row == FClassicChoice::LeftIt;
		switch (Page)
		{
		case EPage::First:
		{
			constexpr std::array Pages{EPage::Game, EPage::Buttons, EPage::Special, EPage::Port};
			constexpr std::array PagesOfTitle{EPage::Sound, EPage::Colour, EPage::Port};
			if (bLeft) { return Open(EPage::Left); }
			FirstRow = Row;
			const EPage Next = bFromTitle ? PagesOfTitle[static_cast<std::size_t>(Row)] : Pages[static_cast<std::size_t>(Row)];
			if (Next == EPage::Buttons)
			{
				for (std::size_t Action = 0; Action < Actions; ++Action)
				{
					const auto End = ButtonLists[Action].begin() + static_cast<std::ptrdiff_t>(ButtonCounts[Action]);
					const auto Found = std::find(ButtonLists[Action].begin(), End, Flags.Word(WordOf(Action)));
					Picked[Action] = Found != End ? static_cast<int32>(Found - ButtonLists[Action].begin()) : 0;
				}
			}
			return Open(Next);
		}
		case EPage::Game:
			if (bLeft) { return Open(EPage::First); }
			GameRow = Row;
			return Open(Row == 0 ? EPage::Difficulty : Row == 1 ? EPage::Sound : EPage::Colour);
		case EPage::Difficulty:
			if (bLeft) { return Open(EPage::Game); }
			Flags.SetWord(ClassicWord::Difficulty, Row);
			SaysFor = 0;
			return Open(EPage::SaysDifficulty);
		case EPage::Colour:
			if (!bLeft) { Shared.Balloons = static_cast<uint8>(Row + 1); }
			return Open(bFromTitle ? EPage::First : EPage::Game);
		case EPage::Sound: return Open(bFromTitle ? EPage::First : EPage::Game);
		default: return Open(EPage::First);
		}
	}

	void FClassicOptions::ShowSound()
	{
		Rows.Choice.SetWord(SpeakersRow, Shared.bMono ? Mono : Stereo);
		for (std::size_t Each = 0; Each < Volumes.size(); ++Each)
		{
			Rows.Choice.SetShare(static_cast<int32>(Each) + 1, static_cast<float>(Shared.*Volumes[Each]) / static_cast<float>(FGameOptions::Loudest));
		}
		if (HasVoicesRow()) { Rows.Choice.SetWord(VoicesRow, Flags.Word(ClassicWord::EnglishVoices) != 0 ? English : Japanese); }
	}

	void FClassicOptions::StepSound(const FClassicPad& Pad)
	{
		const int32 Row = Rows.Choice.Chosen();
		const bool bPressed = Pad.Pressed(EClassicButton::Left) || Pad.Pressed(EClassicButton::Right);
		if (Row == SpeakersRow) { Shared.bMono = Shared.bMono != bPressed; }
		else if (Row == VoicesRow)
		{
			if (bPressed) { Flags.SetWord(ClassicWord::EnglishVoices, Flags.Word(ClassicWord::EnglishVoices) == 0 ? 1 : 0); }
		}
		else
		{
			uint8& Volume = Shared.*Volumes[static_cast<std::size_t>(Row - 1)];
			const int32 Way = Pad.Repeats(EClassicButton::Left, FirstRepeat, NextRepeat) ? -1
				: Pad.Repeats(EClassicButton::Right, FirstRepeat, NextRepeat) ? 1 : 0;
			Volume = static_cast<uint8>(std::clamp(Volume + Way, 0, static_cast<int32>(FGameOptions::Loudest)));
		}
		ShowSound();
	}

	int32 FClassicOptions::WordOf(std::size_t Action) const
	{
		return Action == Guard ? ClassicWord::GuardButton(Book) : ClassicWord::FirstButton + static_cast<int32>(Action);
	}

	int32 FClassicOptions::ButtonOf(std::size_t Action) const { return ButtonLists[Action][static_cast<std::size_t>(Picked[Action])]; }

	bool FClassicOptions::IsTwice(std::size_t Action) const
	{
		const int32 Button = ButtonOf(Action);
		if (Button == ClassicButtons::Unassigned) { return false; }
		for (std::size_t Other = 0; Other < Actions; ++Other)
		{
			if (Other != Action && ButtonOf(Other) == Button) { return true; }
		}
		return false;
	}

	void FClassicOptions::ShowButtons()
	{
		bool bAnyTwice = false;
		for (std::size_t Action = 0; Action < Actions; ++Action) { bAnyTwice = bAnyTwice || IsTwice(Action); }
		for (std::size_t Action = 0; Action < Actions; ++Action)
		{
			const auto Button = static_cast<std::size_t>(ButtonOf(Action));
			const int32 Row = static_cast<int32>(Action);
			Rows.Choice.SetWord(Row, Action == Guard ? HeldWords[Button] : ButtonWords[Button]);
			Rows.Choice.SetInk(Row, IsTwice(Action) ? Red : White);
			Rows.Choice.SetDoes(Row, bAnyTwice ? SaysTwice : 0);
		}
	}

	int32 FClassicOptions::StepButtons(const FClassicPad& Pad)
	{
		const int32 Row = Rows.Choice.Chosen();
		bool bTakes = Pad.Pressed(EClassicButton::Take);
		if (Row < ClassicWord::Buttons)
		{
			const auto Action = static_cast<std::size_t>(Row);
			const int32 Way = (Pad.Pressed(EClassicButton::Right) ? 1 : 0) - (Pad.Pressed(EClassicButton::Left) ? 1 : 0);
			Picked[Action] = std::clamp(Picked[Action] + Way, 0, static_cast<int32>(ButtonCounts[Action]) - 1);
			for (std::size_t Each = 0; Each < Actions; ++Each) { bTakes = bTakes && !IsTwice(Each); }
		}
		ShowButtons();
		if (!bTakes) { return 0; }
		Ready = Row < ClassicWord::Buttons ? -1 : Row - ClassicWord::Buttons;
		Rows.Choice.Answer(Row);
		Asked.emplace(Pen, AsksApply, FClassicYesNo::EChoice::Yes);
		Page = EPage::AsksButtons;
		return ClassicSounds::Take;
	}

	void FClassicOptions::HearButtons()
	{
		const FClassicYesNo::EAnswer Answer = Asked->Answer();
		if (Answer == FClassicYesNo::EAnswer::None) { return; }
		if (Answer != FClassicYesNo::EAnswer::Yes) { return Open(EPage::Buttons); }
		if (0 <= Ready) { Picked = Arrangements[static_cast<std::size_t>(Ready)]; }
		for (std::size_t Action = 0; Action < Actions; ++Action) { Flags.SetWord(WordOf(Action), ButtonOf(Action)); }
		Open(EPage::First);
	}

	int32 FClassicOptions::Step(const FClassicPad& Pad)
	{
		if (Says) { Says->Step(); }
		int32 Sound = 0;
		if (Asked)
		{
			Sound = Asked->Step(FClassicAsks::Of(Pad));
			if (Page == EPage::AsksButtons) { HearButtons(); }
			else if (Asked->IsGone()) { Asked.reset(); }
		}
		if (Page == EPage::SaysDifficulty)
		{
			const int32 Message = SaysHowHard + Flags.Word(ClassicWord::Difficulty);
			if (Says) { Says->Ask(Message); }
			else { Says.emplace(Pen, Message, true); }
			if (SaysLong <= ++SaysFor) { Open(EPage::Game); }
		}
		else if (Says && Says->IsGone()) { Says.reset(); }
		if (Ports)
		{
			if (const int32 Heard = Ports->Step(Pad); Heard != 0) { Sound = Heard; }
			if (!Ports->IsOver()) { return Sound; }
			Ports.reset();
			Open(EPage::First);
			return Sound;
		}

		const bool bCanChoose = Rows.Choice.IsOpen();
		if (const int32 Heard = Rows.Step(FClassicAsks::Of(Pad)); Heard != 0) { Sound = Heard; }
		if (Page == EPage::SaysDifficulty || Page == EPage::AsksButtons || Page == EPage::Left) { return Sound; }
		if (Rows.IsOver())
		{
			Take(Rows.Choice.Answer());
			return Sound;
		}
		if (!bCanChoose || !Rows.Choice.IsOpen()) { return Sound; }
		const int32 Row = Rows.Choice.Chosen();
		const bool bTakes = Pad.Pressed(EClassicButton::Take);
		const auto Turn = [&](int32 Word)
		{
			Flags.SetWord(Word, Flags.Word(Word) == 0 ? 1 : 0);
			Rows.Choice.SetTick(Row, Flags.Word(Word) != 0);
		};
		if (Page == EPage::Game && bTakes && Row == TimerRow) { Turn(ClassicWord::Timer); }
		if (Page == EPage::Special && bTakes) { Turn(ClassicWord::FirstSpecial + Row); }
		if (Page == EPage::Sound) { StepSound(Pad); }
		if (Page == EPage::Buttons)
		{
			if (const int32 Heard = StepButtons(Pad); Heard != 0) { Sound = Heard; }
		}
		return Sound;
	}

	void FClassicOptions::Draw(FDisplayList& List)
	{
		Rows.Draw(List);
		if (Ports) { Ports->Draw(List); }
		if (Asked) { Asked->Draw(List); }
		if (Says) { Says->Draw(List); }
	}
}
