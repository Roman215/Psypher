#include "Presentation/Classic/ClassicPrologue.h"

#include "Simulation/Classic/ClassicFade.h"
#include "Simulation/Classic/ClassicPad.h"

#include <algorithm>
#include <array>

namespace Psypher::Presentation
{
	using namespace Simulation;

	namespace
	{
		constexpr std::array<uint8, 4> Black{0, 0, 0, 255};
		constexpr std::array<std::string_view, 7> Pages{"VALKYRIE_1", "POOKA_1", "FAIRY_1", "BLACK_1", "FATE_1", "ENDING_1", "REEL_1"};
		/** The steps it cannot be left in. */
		constexpr int32 StaysFor = 20;
	}

	FClassicPrologue::FClassicPrologue(const FClassicPen& InPen, int32 InBook)
		: Pen(InPen), Book(std::min(static_cast<std::size_t>(std::max(InBook, 0)), Pages.size() - 1))
	{
	}

	void FClassicPrologue::Step(const FClassicPad& Pad, bool bMusicReady, FClassicFade& Light)
	{
		if (Phase == EPhase::Waits)
		{
			if (!bMusicReady) { return; }
			Phase = EPhase::Tells;
			Page = Pen.Sprite(Pages[Book], ClassicViews::Plate);
		}
		if (Phase == EPhase::Tells)
		{
			const bool bLeft = StaysFor < Steps++ && Pad.Pressed(EClassicButton::Options);
			if ((Page.Flags & SpriteFlags::Marked) == 0 && !bLeft) { return; }
			Light.To(Black, 0);
			Phase = EPhase::Darkens;
			return;
		}
		if (Phase == EPhase::Darkens && Light.Over()) { Phase = EPhase::Over; }
	}

	void FClassicPrologue::Draw(FDisplayList& List)
	{
		if (HasBegun()) { Pen.Draw(List, Page); }
	}
}
