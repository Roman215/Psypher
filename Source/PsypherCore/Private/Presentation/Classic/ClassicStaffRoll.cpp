#include "Presentation/Classic/ClassicStaffRoll.h"

#include "Simulation/Classic/ClassicFade.h"
#include "Simulation/Classic/ClassicPad.h"

#include <algorithm>

namespace Psypher::Presentation
{
	using namespace Simulation;

	namespace
	{
		constexpr uint32 View = ClassicViews::Lines;
		constexpr std::array<uint8, 4> Black{0, 0, 0, 255}, Clear{0, 0, 0, 0};
		constexpr std::string_view Rolling = "staffroll", RightEndPlays = "FIN1_1", OtherEndPlays = "FIN2_1";
		constexpr int32 DarkTime = 60, EndStays = 2700;
		/** The last of its colours is the one it goes by. */
		constexpr std::size_t Whole = 2;
		constexpr FSpriteColour Unseen{255, 255, 255, 0};
	}

	FClassicStaffRoll::FClassicStaffRoll(const FClassicPen& InPen, const FClassicPen& InEndPen, bool bRight)
		: Pen(InPen), EndPen(InEndPen), EndPlays(bRight ? RightEndPlays : OtherEndPlays)
	{
	}

	void FClassicStaffRoll::Darken(FClassicFade& Light)
	{
		Light.To(Black, DarkTime);
		Phase = EPhase::Darkens;
	}

	void FClassicStaffRoll::Step(const FClassicPad& Pad, FClassicFade& Light)
	{
		const bool bLeft = Pad.Pressed(EClassicButton::Options);
		switch (Phase)
		{
		case EPhase::Begins:
			Light.To(Clear, 0);
			Names = Pen.Sprite(Rolling, View);
			Phase = EPhase::Rolls;
			break;
		case EPhase::Rolls:
			if (bLeft) { return Darken(Light); }
			if ((Names.Flags & SpriteFlags::Marked) == 0) { break; }
			Names = {};
			End = EndPen.Sprite(EndPlays, View);
			Told = ETells::NamesOver;
			Phase = EPhase::Ends;
			break;
		case EPhase::Ends:
			if (bLeft) { return Darken(Light); }
			if (EndStays < ++Steps)
			{
				Told = ETells::Stands;
				Phase = EPhase::Stands;
			}
			break;
		case EPhase::Darkens:
			if (!Light.Over()) { break; }
			Told = ETells::Left;
			Phase = EPhase::Gone;
			break;
		case EPhase::Stands:
			if (!bGoes) { break; }
			End.ColourTargets[Whole] = Unseen;
			End.ColourFades[Whole] = static_cast<int16>(std::max(GoesIn, 0));
			Phase = EPhase::Goes;
			break;
		case EPhase::Goes:
			if (End.ColourFades[Whole] == 0) { Phase = EPhase::Gone; }
			break;
		default: break;
		}
	}

	void FClassicStaffRoll::Draw(FDisplayList& List)
	{
		if (Phase == EPhase::Gone) { return; }
		if (Names.Set != nullptr) { Pen.Draw(List, Names); }
		if (End.Set != nullptr) { EndPen.Draw(List, End); }
	}
}
