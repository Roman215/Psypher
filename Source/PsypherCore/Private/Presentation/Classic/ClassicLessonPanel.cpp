#include "Presentation/Classic/ClassicLessonPanel.h"

#include "Presentation/Classic/ClassicShow.h"

#include <array>
#include <string>
#include <string_view>
#include <utility>

namespace Psypher::Presentation
{
	namespace
	{
		constexpr uint32 DarkView = 0x2D, PanelView = 0x31;
		/** The dark comes and goes by so much a step. */
		constexpr int32 Fades = 4;
		/** The marks of kinds 1 to 4: what tells how she stands, beside which they stand. */
		constexpr std::array<std::string_view, 4> Marks{"RED_MARK_1_00", "RED_MARK_4_00", "RED_MARK_2_00", "RED_MARK_3_00"};
		/** The pictures: one more each time so many steps are over, nine at most. */
		constexpr int32 PictureCount = 9, PicturesEvery = 0x2C;
	}

	FClassicLessonPanel::FClassicLessonPanel(const FClassicPen& InPen, int32 InKind) : Pen(InPen), Of(InKind)
	{
		if (1 <= Of && Of <= static_cast<int32>(Marks.size())) { Sprites.push_back(Pen.Sprite(Marks[static_cast<std::size_t>(Of - 1)], PanelView)); }
		if (Of != Pictures) { return; }
		for (int32 Picture = 1; Picture <= PictureCount; ++Picture)
		{
			Sprites.push_back(Pen.Sprite("MG_HELP_" + std::to_string(Picture), PanelView));
		}
	}

	void FClassicLessonPanel::Step()
	{
		if (bGone) { return; }
		if (Of != Dark)
		{
			if (bCloses)
			{
				bGone = true;
				return;
			}
			if (Of == Pictures && Phase + 1 < PictureCount && PicturesEvery < Steps)
			{
				++Phase;
				Steps = 0;
			}
			++Steps;
			return;
		}
		if (bCloses)
		{
			const int32 Was = Darkness;
			Darkness -= Fades;
			if (Was < Fades)
			{
				Darkness = 0;
				bGone = true;
			}
			return;
		}
		if (bRisen) { return; }
		Darkness = std::exchange(bFirst, false) ? Fades : Darkness + Fades;
		if (MostShade - 1 < Darkness)
		{
			Darkness = MostShade;
			bRisen = true;
		}
	}

	void FClassicLessonPanel::Draw(FDisplayList& List, bool bInterface, const std::array<float, 2>& Off)
	{
		if (bGone) { return; }
		if (Of == Dark)
		{
			DrawClassicFade(List, DarkView, {0, 0, 0, static_cast<uint8>(Darkness * 255 >> 7)});
			return;
		}
		if (Of == Pictures)
		{
			for (int32 Index = 0; Index < Shown(); ++Index) { Pen.Draw(List, Sprites[static_cast<std::size_t>(Index)]); }
			return;
		}
		if (!bInterface || Sprites.empty()) { return; }
		Sprites.front().Matrix.Rows[3] = {Off[0], Off[1], 0.0f, 1.0f};
		Pen.Draw(List, Sprites.front());
	}
}
