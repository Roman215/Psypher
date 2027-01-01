#include "Presentation/Classic/ClassicTips.h"

#include "Presentation/Classic/ClassicLabels.h"
#include "Simulation/Classic/ClassicCharacter.h"
#include "Simulation/Classic/ClassicPad.h"
#include "Simulation/Classic/ClassicSave.h"

#include <array>
#include <string_view>

namespace Psypher::Presentation
{
	using namespace Simulation;

	namespace
	{
		constexpr int32 FirstTold = 0x39B, FirstMessage = 0x755;
		constexpr int32 WaitsFor = 30, OpensFor = 30, ClosesFor = 15;
		/** Where the map's button is the left or the right stick, its own words tell of it; of a fall another message does. */
		constexpr int32 MapButton = ClassicWord::FirstButton + 6, LeftStick = 11, RightStick = 12, ByLeftStick = 0x81A, ByRightStick = 0x81B;
		constexpr int32 TellsFall = 10;

		constexpr int32 Rows = 5, RowsOfFrog = 6;
		constexpr float WindowY = -80.0f, FrogLower = 12.0f;
		constexpr std::array<float, 2> HeadingAt{-280.0f, -169.0f};
		constexpr float PressY = -6.0f, PressSize = 0.75f, ButtonY = -27.0f;
		constexpr std::string_view Circle = "BUTTON01_1", Cross = "BUTTON03_1";
	}

	FClassicTips::ETip FClassicTips::Of(EClassicAilment Which)
	{
		using enum ETip;
		static constexpr std::array<ETip, 7> Tips{Poisoned, Frozen, Burns, IsFrog, Poisoned, Dizzy, Cursed};
		return Tips[static_cast<std::size_t>(Which)];
	}

	FClassicTips::FClassicTips(const FClassicPen& InPen, ELanguage InLanguage, FClassicSave& InGame)
		: Pen(InPen), Language(InLanguage), Game(InGame)
	{
	}

	bool FClassicTips::WasTold(ETip Which) const { return Game.Flags.Bit(FirstTold + static_cast<int32>(Which)); }

	void FClassicTips::Ask(ETip Which)
	{
		if (WasTold(Which) || Holds()) { return; }
		Tip = Which;
		Go(EPhase::Waits, 0);
	}

	void FClassicTips::Go(EPhase To, int32 From)
	{
		Phase = To;
		Steps = From;
	}

	int32 FClassicTips::Message() const
	{
		if (Tip == ETip::Falls) { return TellsFall; }
		const int32 Opens = Game.Flags.Word(MapButton);
		if (Tip == ETip::HasMap && (Opens == LeftStick || Opens == RightStick)) { return Opens == LeftStick ? ByLeftStick : ByRightStick; }
		return FirstMessage + static_cast<int32>(Tip);
	}

	void FClassicTips::Open()
	{
		Window.emplace(Pen, Message(), false, WindowY, ClassicViews::Interface);
		Window->BeOfRows(Tip == ETip::IsFrog ? RowsOfFrog : Rows);
	}

	void FClassicTips::Prompt(const FClassicPad& Pad)
	{
		const FClassicLabels& Labels = FClassicLabels::Of(Language);
		const float Lower = Tip == ETip::IsFrog ? FrogLower : 0.0f;
		Heading.emplace(Pen, ClassicViews::Interface, HeadingAt, 1.0f);
		Heading->Set(Labels.Tutorial);
		Press.emplace(Pen, ClassicViews::Interface, std::array{Labels.PressX, PressY + Lower}, PressSize);
		Press->Set(Labels.Press);
		Button = Pen.Sprite(Pad.CrossTakes() ? Cross : Circle, ClassicViews::OverInterface);
		Button.Matrix.Rows[3] = {Labels.PressButtonX, ButtonY + Lower, 0.0f, 1.0f};
	}

	void FClassicTips::Step(const FClassicPad& Pad, bool bFree)
	{
		// It comes into the next phase with the next step; to open, at once.
		constexpr int32 NextStep = -1;
		if (Phase == EPhase::Waits && WaitsFor < Steps && bFree && !Window) { Go(EPhase::Opens, 0); }
		switch (Phase)
		{
		case EPhase::Opens:
			if (Steps == 0) { Open(); }
			if (OpensFor < Steps) { Go(EPhase::Stands, NextStep); }
			break;
		case EPhase::Stands:
			if (Steps == 0) { Prompt(Pad); }
			if (Pad.Pressed(EClassicButton::Take) || !Window) { Go(EPhase::Closes, NextStep); }
			break;
		case EPhase::Closes:
			if (Steps == 0)
			{
				Heading.reset();
				Press.reset();
				if (Window) { Window->Close(); }
			}
			if (ClosesFor < Steps && !Window)
			{
				// A game that is begun again from before does not forget it.
				for (FClassicFlags* const Of : {&Game.Flags, &Game.KeptFlags}) { Of->SetBit(FirstTold + static_cast<int32>(Tip), true); }
				Go(EPhase::Rests, 0);
			}
			break;
		default: break;
		}
		++Steps;
		if (!Window) { return; }
		Window->Step();
		if (Window->IsGone()) { Window.reset(); }
	}

	void FClassicTips::Draw(FDisplayList& List)
	{
		if (Window) { Window->Draw(List); }
		if (!Heading || !Press) { return; }
		Heading->Draw(List);
		Press->Draw(List);
		Pen.Draw(List, Button);
	}
}
