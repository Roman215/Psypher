#include "Presentation/Classic/ClassicSendOff.h"

#include "Simulation/Classic/ClassicFade.h"
#include "Simulation/Classic/ClassicPad.h"
#include "Simulation/Math/SingleFloat.h"

#include <algorithm>
#include <cmath>
#include <string>

namespace Psypher::Presentation
{
	using namespace Simulation;

	namespace
	{
		constexpr uint32 View = ClassicViews::Plate;
		constexpr std::array<uint8, 4> Black{0, 0, 0, 255}, Clear{0, 0, 0, 0};
		constexpr int32 LightTime = 30, StaysOpen = 61, DarkTime = 60, FirstRepeat = 15, NextRepeat = 4;
		/** Whether one is to go is asked by their own words. */
		constexpr int32 AsksFirst = 0x482;
		constexpr float NamesDown = 30.0f, BooksEase = 0.1f, MarkEase = 0.5f;
		constexpr FSpriteColour SentInk{64, 64, 64, 64};
		constexpr std::string_view GroundOpens = "END_BG_B";

		std::string BookOf(int32 Whose, bool bOpens) { return "END_BOOK" + std::to_string(Whose + 1) + (bOpens ? "_B" : "_A"); }
		void PutAt(FSprite& Sprite, float X, float Y)
		{
			Sprite.Matrix.Rows[3][0] = X;
			Sprite.Matrix.Rows[3][1] = Y;
		}
	}

	FClassicSendOff::FClassicSendOff(const FClassicPen& InPen, const FClassicPen& InBooks, const std::array<bool, Count>& InMaySend)
		: Pen(InPen), BooksPen(InBooks), MaySend(InMaySend), Base(InPen.Sprite("END_BASE_00", View)), Ground(InBooks.Sprite("END_BG_A", View))
		, Glow(InBooks.Sprite("END_EFFECT", View)), Frame(InPen.Sprite("END_WINDOW_00", View)), Mark(InPen.Sprite("END_SELECT_00", View))
	{
		for (FSprite& Each : Books) { Each = BooksPen.Sprite(BookOf(Who, false), View); }
		for (std::size_t Each = 0; Each < Count; ++Each)
		{
			Names[Each] = Pen.Sprite("END_" + std::to_string(Each + 1) + "_00", View);
			PutAt(Names[Each], 0.0f, NamesDown * static_cast<float>(Each));
			if (!MaySend[Each]) { Names[Each].Colours[0] = SentInk; }
		}
	}

	void FClassicSendOff::Turn(int32 By)
	{
		Who = At(By);
		const bool bNext = 0 < By;
		Off = bNext ? Across : 0.0f;
		Goal = Across - Off;
		Shown = bNext ? std::array{At(-1), Who} : std::array{Who, At(1)};
	}

	int32 FClassicSendOff::Step(const FClassicPad& Pad, FClassicFade& Light)
	{
		int32 Sound = 0;
		switch (Phase)
		{
		case EPhase::Begins:
			Light.To(Clear, LightTime);
			Phase = EPhase::Chooses;
			[[fallthrough]];
		case EPhase::Chooses:
			if (Pad.Repeats(EClassicButton::Down, FirstRepeat, NextRepeat)) { Turn(1); }
			if (Pad.Repeats(EClassicButton::Up, FirstRepeat, NextRepeat)) { Turn(-1); }
			if (!Pad.Pressed(EClassicButton::Take) || !MaySend[static_cast<std::size_t>(Who)]) { break; }
			Asked.emplace(Pen, AsksFirst + Who);
			Phase = EPhase::Asks;
			break;
		case EPhase::Asks:
			Sound = Asked->Step(FClassicAsks::Of(Pad));
			if (Asked->Answer() == FClassicYesNo::EAnswer::None) { break; }
			if (Asked->Answer() == FClassicYesNo::EAnswer::Yes)
			{
				FClassicPen::Change(Book(), BookOf(Who, true));
				FClassicPen::Change(Ground, GroundOpens);
				Phase = EPhase::Opens;
			}
			else { Phase = EPhase::Chooses; }
			Asked.reset();
			break;
		case EPhase::Opens:
			if ((Book().Flags & SpriteFlags::Marked) != 0) { Phase = EPhase::Stays; }
			break;
		case EPhase::Stays:
			if (++Steps < StaysOpen) { break; }
			Light.To(Black, DarkTime);
			Phase = EPhase::Darkens;
			break;
		case EPhase::Darkens:
			if (Light.Over()) { Phase = EPhase::Over; }
			break;
		default: break;
		}
		return Sound;
	}

	void FClassicSendOff::Draw(FDisplayList& List)
	{
		MarkY = MarkY * MarkEase + static_cast<float>(Who) * NamesDown * MarkEase;
		PutAt(Mark, 0.0f, MarkY);
		const float Left = Off - Across;
		Off = Off * (1.0f - BooksEase) + Goal * BooksEase;
		for (std::size_t Each = 0; Each < Books.size(); ++Each)
		{
			constexpr float Whole = 255.0f, Half = 0.5f;
			const float X = Each == 0 ? Left : Left + Across;
			PutAt(Books[Each], X, 0.0f);
			const uint8 Lit = static_cast<uint8>(std::max(255 - TruncateToInt32(std::fabs(X) * Whole / Across + Half), 0));
			Books[Each].Colours[0] = {Lit, Lit, Lit, 255};
			if (Phase <= EPhase::Chooses) { FClassicPen::Change(Books[Each], BookOf(Shown[Each], false)); }
		}
		Pen.Draw(List, Base);
		for (FSprite* const Each : {&Ground, &Books[0], &Books[1], &Glow}) { BooksPen.Draw(List, *Each); }
		Pen.Draw(List, Frame);
		for (FSprite& Name : Names) { Pen.Draw(List, Name); }
		Pen.Draw(List, Mark);
		if (Asked) { Asked->Draw(List); }
	}
}
