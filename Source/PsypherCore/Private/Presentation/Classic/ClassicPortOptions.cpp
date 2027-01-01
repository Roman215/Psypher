#include "Presentation/Classic/ClassicPortOptions.h"

#include "Simulation/Classic/ClassicPad.h"
#include "Simulation/Interface/GameUpdates.h"
#include "Text/PortLines.h"

#include <algorithm>
#include <array>
#include <utility>

namespace Psypher::Presentation
{
	using namespace Simulation;

	namespace
	{
		using FRow = FClassicChoice::FRow;
		using EBeside = FClassicChoice::EBeside;
		using EPage = FPortList::EPage;

		constexpr int32 FirstRepeat = 15, NextRepeat = 4;

		/** The pages' names in their order, each one's help the line after; what those from the second on list. */
		constexpr std::array<int32, 6> PagesNamed{PortLine::Window, PortLine::Controls, PortLine::Enhancements, PortLine::Balance, PortLine::Trophies,
			PortLine::Achievements};
		constexpr std::array Lists{EPage::Controls, EPage::Enhancements, EPage::Balance};
	}

	FClassicPortOptions::FClassicPortOptions(const FClassicPen& InPen, FClassicToldChoice& InRows, FPortOptions& InShared, const FClassicPortParts& InParts)
		: Pen(InPen), Rows(InRows), Shared(InShared), Parts(InParts)
	{
		AskWhich();
	}

	void FClassicPortOptions::AskWhich()
	{
		Pages.reset();
		Window.reset();
		Trophies.reset();
		Updates.reset();
		Achievements.reset();
		Offered = {EKind::Window, EKind::Controls, EKind::Enhancements, EKind::Balance};
		if (Parts.TrophyLines) { Offered.push_back(EKind::Trophies); }
		if (Parts.Achievements != nullptr && Parts.Typing != nullptr) { Offered.push_back(EKind::Achievements); }
		if (Parts.Updates != nullptr && Parts.Updates->MayAsk()) { Offered.push_back(EKind::Updates); }
		FClassicChoice::FAsked Asks;
		for (const EKind Kind : Offered)
		{
			const int32 Name = Kind == EKind::Updates ? FUpdateList::NameOf(*Parts.Updates) : PagesNamed[static_cast<std::size_t>(Kind)];
			Asks.Rows.push_back({Name, Name + 1, EBeside::Nothing, true});
		}
		Asks.Title = PortLine::PortSettings;
		Asks.StandsOn = Which;
		Rows.Ask(Asks);
		Phase = EPhase::Chooses;
	}

	void FClassicPortOptions::AskPage(int32 StandsOn)
	{
		FClassicChoice::FAsked Asks;
		Asks.Rows = RowsNow();
		Asks.Title = Page()->Title();
		Asks.StandsOn = StandsOn;
		Asks.bTakesNone = true;
		Rows.Ask(Asks);
		Show(StandsOn);
		Phase = EPhase::Chooses;
	}

	std::vector<FRow> FClassicPortOptions::RowsNow() const
	{
		const IPortRows& Now = *Page();
		std::vector<FRow> Made;
		for (int32 Place = 0; Place < Now.Count(); ++Place)
		{
			const FListValue::EShown Shown = Now.Value(Place).Shown;
			Made.push_back({Now.LineOf(Place), Now.HelpOf(Place),
				Shown == FListValue::EShown::Words ? EBeside::Word : Shown == FListValue::EShown::Told ? EBeside::Told : EBeside::Nothing,
				Pages && Pages->OpenedBy(Place) != nullptr});
		}
		return Made;
	}

	void FClassicPortOptions::Show(int32 StandsOn)
	{
		const FPortList::FWaits* const Waits = Phase == EPhase::Strikes ? FPortList::WaitsAs(Pages->ItemAt(StandsOn)) : nullptr;
		std::vector<FRow> Made = RowsNow();
		if (Waits != nullptr) { Made[static_cast<std::size_t>(StandsOn)].Does = Waits->Help; }
		Rows.Choice.Relist(std::move(Made), StandsOn);
		for (int32 Place = 0; Place < Page()->Count(); ++Place)
		{
			const int32 Line = Waits != nullptr && Place == StandsOn ? Waits->Line : Page()->Value(Place).Line;
			Rows.Choice.SetWord(Place, 0 <= Line ? Line : 0);
		}
	}

	void FClassicPortOptions::Go(int32 Row)
	{
		const bool bLeft = Row == FClassicChoice::LeftIt;
		if (Page() == nullptr)
		{
			if (bLeft)
			{
				Phase = EPhase::Over;
				return;
			}
			Which = Row;
			switch (const EKind Kind = Offered[static_cast<std::size_t>(Row)])
			{
			case EKind::Window: Window.emplace().Read(Parts.Window, Shared, Parts.Languages); break;
			case EKind::Trophies: Trophies.emplace(Parts.TrophyLines(), Parts.ForgetsTrophies); break;
			case EKind::Achievements: Achievements.emplace(*Parts.Achievements, Parts.Languages.Now); break;
			case EKind::Updates: Updates.emplace().Read(*Parts.Updates, Shared); break;
			default:
				Pages.emplace(Lists[static_cast<std::size_t>(Kind) - 1]).Read(Shared, Parts.OwnWays, Parts.bTrophyStyles, Parts.Window != nullptr && Parts.Window->IsTouched(), false);
				break;
			}
			return AskPage(0);
		}
		const FPortList::FBehind* const Behind = Pages ? Pages->Behind() : nullptr;
		if (!bLeft) { AskPage(Pages->Turn(Pages->OpenedBy(Row)->Page)); }
		else if (Behind != nullptr) { AskPage(Pages->Turn(Behind->Front)); }
		else { AskWhich(); }
	}

	void FClassicPortOptions::Warn(int32 Row, int32 Message)
	{
		Rows.Choice.Answer(Row);
		Asked.emplace(Pen, Message, FClassicYesNo::EChoice::No);
		Phase = EPhase::Warns;
	}

	int32 FClassicPortOptions::Choose(const FClassicPad& Pad)
	{
		IPortRows& Now = *Open();
		int32 Row = Rows.Choice.Chosen(), Sound = 0;
		if (Window) { Window->Follow(); }
		const int32 Side = (Pad.Repeats(EClassicButton::Right, FirstRepeat, NextRepeat) ? 1 : 0) - (Pad.Repeats(EClassicButton::Left, FirstRepeat, NextRepeat) ? 1 : 0);
		if (Side != 0 && (Trophies || Achievements))
		{
			Row = std::clamp(Row + Side * FClassicPanel::MostRows, 0, Now.Count() - 1);
			Sound = ClassicSounds::Move;
		}
		else if (Side != 0) { Now.Change(Row, Side); }
		if (Pad.Pressed(EClassicButton::Take))
		{
			const FPortList::FBehind* const Opened = Pages ? Pages->OpenedBy(Row) : nullptr;
			if (Now.IsLast(Row) && (Trophies || (Achievements && !Achievements->IsSignedOut())))
			{
				Warn(Row, Trophies ? PortLine::AsksToForgetClassic : PortLine::AsksToSignOut);
				return ClassicSounds::Take;
			}
			if (const std::string* const Text = Achievements ? Achievements->TextOf(Row) : nullptr; Text != nullptr)
			{
				TextBefore = *Text;
				Parts.Typing->Start(*Text, Achievements->IsSecret(Row));
				Achievements->SetTyped(Row);
				Phase = EPhase::Types;
				Show(Row);
				return ClassicSounds::Take;
			}
			if (Now.MayTake(Row))
			{
				const bool bLast = Now.IsLast(Row);
				Now.Take(Row);
				// Set back, the page may have fewer rows.
				if (bLast) { Row = Now.Count() - 1; }
				Sound = ClassicSounds::Take;
			}
			else if (Opened != nullptr)
			{
				if (Opened->bWarns) { Warn(Row, PortLine::AsksToTellAhead); }
				else { Rows.Choice.Answer(Row); }
				return ClassicSounds::Take;
			}
			else if (Pages && Pages->Waits(Row))
			{
				Phase = EPhase::Strikes;
				Sound = ClassicSounds::Take;
			}
		}
		Now.Hand(Shared);
		Show(Row);
		return Sound;
	}

	int32 FClassicPortOptions::Strike(const FClassicPad& Pad)
	{
		const int32 Row = Rows.Choice.Chosen();
		int32 Sound = 0;
		if (Pages->Give(Row, Pad.Struck(), Pad.StruckButton()))
		{
			Pages->Hand(Shared);
			Sound = ClassicSounds::Take;
		}
		else if (Pad.Pressed(EClassicButton::Take) || Pad.Pressed(EClassicButton::Cancel) || Pad.Pressed(EClassicButton::Options)) { Sound = ClassicSounds::Cancel; }
		else { return 0; }
		// What was struck means nothing to the page besides, also as the button it has just become.
		Phase = EPhase::LetsGo;
		Show(Row);
		return Sound;
	}

	int32 FClassicPortOptions::Type(const FClassicPad& Pad)
	{
		const int32 Row = Rows.Choice.Chosen();
		std::string& Text = *Achievements->TextOf(Row);
		if (Text != Parts.Typing->Text())
		{
			Text = Parts.Typing->Text();
			Show(Row);
		}
		const ETypingEnd End = Parts.Typing->End();
		const bool bDone = End == ETypingEnd::Done || Pad.Pressed(EClassicButton::Take);
		if (!bDone && End == ETypingEnd::None && !Pad.Pressed(EClassicButton::Cancel)) { return 0; }
		if (!bDone) { Text = TextBefore; }
		TextBefore.clear();
		Parts.Typing->Stop();
		Achievements->SetTyped(std::nullopt);
		Phase = EPhase::LetsGo;
		// The next is what is typed or taken next.
		Show(bDone ? Row + 1 : Row);
		return bDone ? ClassicSounds::Take : ClassicSounds::Cancel;
	}

	void FClassicPortOptions::Hear()
	{
		const FClassicYesNo::EAnswer Answer = Asked->Answer();
		if (Answer == FClassicYesNo::EAnswer::None) { return; }
		const int32 Row = Rows.Choice.Answer();
		const bool bMay = Answer == FClassicYesNo::EAnswer::Yes;
		if (bMay && Pages) { return Go(Row); }
		if (bMay && Achievements)
		{
			Achievements->SetBack();
			(void)Achievements->Follow();
			return AskPage(0);
		}
		if (bMay)
		{
			Trophies->SetBack();
			Trophies.emplace(Parts.TrophyLines(), Parts.ForgetsTrophies);
		}
		AskPage(Row);
	}

	int32 FClassicPortOptions::Step(const FClassicPad& Pad)
	{
		int32 Sound = 0;
		if (Asked)
		{
			Sound = Asked->Step(FClassicAsks::Of(Pad));
			if (Phase == EPhase::Warns) { Hear(); }
			else if (Asked->IsGone()) { Asked.reset(); }
		}
		const bool bCanChoose = Rows.Choice.IsOpen(), bChooses = Phase == EPhase::Chooses;
		if (const int32 Heard = Rows.Step(bChooses ? FClassicAsks::Of(Pad) : FClassicAsks()); Heard != 0) { Sound = Heard; }
		if (Phase == EPhase::Strikes)
		{
			if (const int32 Heard = Strike(Pad); Heard != 0) { Sound = Heard; }
		}
		else if (Phase == EPhase::Types)
		{
			if (const int32 Heard = Type(Pad); Heard != 0) { Sound = Heard; }
		}
		else if (Phase == EPhase::LetsGo)
		{
			if (Pad.Rests()) { Phase = EPhase::Chooses; }
		}
		else if (bChooses && Rows.IsOver()) { Go(Rows.Choice.Answer()); }
		// They may come, or the sign-in be answered, while the page is up: it is asked again where it has other rows then.
		else if (const std::size_t Had = Rows.Choice.RowCount(); bChooses && bCanChoose && Achievements && Achievements->Follow())
		{
			if (Achievements->Count() == static_cast<int32>(Had)) { Show(Rows.Choice.Chosen()); }
			else { AskPage(0); }
		}
		else if (bChooses && bCanChoose && Rows.Choice.IsOpen() && Page() != nullptr)
		{
			if (const int32 Heard = Choose(Pad); Heard != 0) { Sound = Heard; }
		}
		return Sound;
	}

	void FClassicPortOptions::Draw(FDisplayList& List)
	{
		if (Asked) { Asked->Draw(List); }
	}
}
