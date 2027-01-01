#include "Simulation/Classic/ClassicPad.h"

#include <algorithm>
#include <cmath>

namespace Psypher::Simulation
{
	namespace
	{
		/** How far the stick is pushed to be read in the place of the directional pad, and for one of its ways to count as held. */
		constexpr float StickLeans = 0.3f, StickHolds = 0.6f;
		constexpr std::size_t FirstWay = static_cast<std::size_t>(EPadButton::Count);
		constexpr std::size_t Ways = 4;
		static_assert(static_cast<std::size_t>(EPadButton::Right) == Ways - 1);
		/** What a press counts for, and the steps up, or held, after which they are all forgotten. */
		constexpr int32 PressCounts = 13, PressesLast = 20;
	}

	void FClassicPad::TakeButtons(const FClassicFlags& Flags)
	{
		for (std::size_t Action = 0; Action < Given.size(); ++Action)
		{
			Given[Action] = Flags.Word(ClassicWord::FirstButton + static_cast<int32>(Action));
		}
	}

	std::size_t FClassicPad::GivenTo(std::size_t Action) const
	{
		static constexpr EPadButton ByNumber[] = {EPadButton::Circle, EPadButton::Cross, EPadButton::Square, EPadButton::Triangle,
			EPadButton::L1, EPadButton::R1, EPadButton::L2, EPadButton::R2, EPadButton::TouchPad};
		const std::size_t Number = static_cast<std::size_t>(Given[Action] == ClassicWord::AsTheStrike ? Given[0] : Given[Action]);
		return Number < std::size(ByNumber) ? static_cast<std::size_t>(ByNumber[Number]) : Sources;
	}

	void FClassicPad::Advance(const FPadState& Pad, bool bCrossTakes)
	{
		bCrossTakesNow = bCrossTakes;
		KeyStruck = Pad.Struck;
		ButtonStruck = Pad.StruckButton;
		Right = {Pad.Axis(EPadAxis::RightX), Pad.Axis(EPadAxis::RightY)};
		const float Across = Pad.Axis(EPadAxis::LeftX), Down = Pad.Axis(EPadAxis::LeftY);
		std::array<bool, 2 * Ways> Stick{Down < -StickHolds, StickHolds < Down, Across < -StickHolds, StickHolds < Across};
		for (std::size_t Each = 0; Each < Ways; ++Each) { Stick[Ways + Each] = Pad.bByFinger && Pad.Points == static_cast<EPadButton>(Each); }
		bFinger = Pad.bByFinger;
		BackSteps = Pad.bGoesBack ? BackSteps + 1 : 0;
		bBackIgnored = bBackIgnored && Pad.bGoesBack;
		bool bPadsWay = false;
		for (std::size_t Source = 0; Source < Sources; ++Source)
		{
			const bool bHeld = Source < FirstWay ? Pad.Buttons.test(Source) : Stick[Source - FirstWay];
			Steps[Source] = bHeld ? Steps[Source] + 1 : 0;
			StepsUp[Source] = bHeld ? 0 : StepsUp[Source] + 1;
			if (PressesLast <= std::max(Steps[Source], StepsUp[Source])) { Presses[Source] = 0; }
			else if (Steps[Source] == 1) { Presses[Source] += PressCounts; }
			else if (!bHeld) { Presses[Source] = std::max(Presses[Source] - 1, 0); }
			Ignored[Source] = Ignored[Source] && bHeld;
			bPadsWay = bPadsWay || (Source < Ways && bHeld);
		}
		bStick = (bStick || !bPadsWay) && (StickLeans <= std::fabs(Across) || StickLeans <= std::fabs(Down));
		for (std::size_t Button = 0; Button < Barred.size(); ++Button)
		{
			const std::size_t Source = SourceOf(static_cast<EClassicButton>(Button));
			if (Source < Sources && 0 < StepsUp[Source]) { Barred.reset(Button); }
		}
	}

	std::size_t FClassicPad::SourceOf(EClassicButton Button, bool bInMenu) const
	{
		const auto Of = [](EPadButton On) { return static_cast<std::size_t>(On); };
		const auto Way = [this, Of, bInMenu](EPadButton On) { return Of(On) + (bInMenu && bFinger ? FirstWay + Ways : bStick ? FirstWay : 0); };
		switch (Button)
		{
		case EClassicButton::Options:
		case EClassicButton::Pause: return Of(EPadButton::Options);
		case EClassicButton::TouchPad:
		case EClassicButton::MixingToo:
		case EClassicButton::StatsToo: return Of(EPadButton::TouchPad);
		case EClassicButton::Up: return Way(EPadButton::Up);
		case EClassicButton::Down: return Way(EPadButton::Down);
		case EClassicButton::Left: return Way(EPadButton::Left);
		case EClassicButton::Right: return Way(EPadButton::Right);
		case EClassicButton::Triangle: return Of(EPadButton::Triangle);
		case EClassicButton::Cross: return Of(EPadButton::Cross);
		case EClassicButton::Square:
		case EClassicButton::Speak: return Of(EPadButton::Square);
		case EClassicButton::Circle: return Of(EPadButton::Circle);
		case EClassicButton::Strike: return GivenTo(0);
		case EClassicButton::Jump: return GivenTo(1);
		case EClassicButton::StrikeHeld: return GivenTo(2);
		case EClassicButton::Stone: return GivenTo(3);
		case EClassicButton::Bag: return GivenTo(4);
		case EClassicButton::Ring: return GivenTo(5);
		case EClassicButton::ZoneMap: return GivenTo(6);
		case EClassicButton::Stats: return GivenTo(7);
		case EClassicButton::Mixing: return GivenTo(8);
		case EClassicButton::MercedesHolds: return GivenTo(9);
		case EClassicButton::OswaldHolds: return GivenTo(10);
		case EClassicButton::VelvetHolds: return GivenTo(11);
		case EClassicButton::NextPage: return Of(EPadButton::R1);
		case EClassicButton::PageBefore: return Of(EPadButton::L1);
		case EClassicButton::Take: return Of(bCrossTakesNow ? EPadButton::Cross : EPadButton::Circle);
		case EClassicButton::Cancel: return Of(bCrossTakesNow ? EPadButton::Circle : EPadButton::Cross);
		default: return Sources;
		}
	}

	bool FClassicPad::IsRefused(EClassicButton Button) const
	{
		switch (Button)
		{
		case EClassicButton::Strike:
		case EClassicButton::StrikeHeld:
		case EClassicButton::MercedesHolds:
		case EClassicButton::OswaldHolds:
		case EClassicButton::VelvetHolds:
		case EClassicButton::Jump:
		case EClassicButton::Ring:
			if (bAtHome) { return true; }
			break;
		default: break;
		}
		return Barred[static_cast<std::size_t>(Button)] || Refused[static_cast<std::size_t>(Button)];
	}

	int32 FClassicPad::HeldFor(EClassicButton Button, bool bInMenu) const
	{
		const std::size_t Source = SourceOf(Button, bInMenu);
		if (Sources <= Source || bWithheld || IsRefused(Button)) { return 0; }
		const bool bBack = (Button == EClassicButton::Cancel || Button == EClassicButton::Pause) && !bBackIgnored;
		return std::max(Ignored[Source] ? 0 : Steps[Source], bBack ? BackSteps : 0);
	}

	bool FClassicPad::Released(EClassicButton Button, int32 For) const
	{
		const std::size_t Source = SourceOf(Button);
		return Source < Sources && For <= StepsUp[Source];
	}

	int32 FClassicPad::Haste(EClassicButton Button) const
	{
		const std::size_t Source = SourceOf(Button);
		return Source < Sources && !bWithheld && !IsRefused(Button) ? Presses[Source] : 0;
	}

	void FClassicPad::ForgetPresses(EClassicButton Button)
	{
		if (const std::size_t Source = SourceOf(Button); Source < Sources) { Presses[Source] = 0; }
	}

	void FClassicPad::Ignore(EClassicButton Button) { Barred.set(static_cast<std::size_t>(Button)); }

	bool FClassicPad::AnyPressed() const
	{
		if (bWithheld) { return false; }
		for (const EClassicButton Way : {EClassicButton::Up, EClassicButton::Down, EClassicButton::Left, EClassicButton::Right})
		{
			if (Pressed(Way)) { return true; }
		}
		for (const EPadButton Button : {EPadButton::Triangle, EPadButton::Circle, EPadButton::Cross, EPadButton::Square,
			EPadButton::L1, EPadButton::R1, EPadButton::L2, EPadButton::R2})
		{
			const std::size_t Source = static_cast<std::size_t>(Button);
			if (Steps[Source] == 1 && !Ignored[Source]) { return true; }
		}
		return false;
	}

	bool FClassicPad::Rests() const
	{
		return BackSteps == 0 && std::ranges::all_of(Steps, [](int32 Held) { return Held == 0; });
	}

	bool FClassicPad::Held(EClassicButton Button, int32 For) const { return 0 < For && For <= HeldFor(Button); }

	bool FClassicPad::Repeats(EClassicButton Button, int32 First, int32 Then) const
	{
		const int32 Gone = HeldFor(Button, true) - 1;
		return Gone == 0 || (First <= Gone && (Gone - First) % Then == 0);
	}

	void FClassicPad::IgnoreHeld()
	{
		for (std::size_t Source = 0; Source < Sources; ++Source) { Ignored[Source] = 0 < Steps[Source]; }
		bBackIgnored = 0 < BackSteps;
	}
}
