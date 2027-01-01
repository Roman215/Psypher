#include "CockpitGauges.h"

#include "Simulation/Objects/RefinedObjects.h"

#include <algorithm>

namespace Psypher::Presentation
{
	namespace
	{
		/** The bubble's forms: for each count of its lines, one for each step of its width; and the tail under all. */
		constexpr int32 FormsEach = 6, MostLines = 4, WidestForm = 5, Tail = 24;
		/** The width the narrowest form holds, and what each further one adds. */
		constexpr float Narrowest = 50.0f, WidthStep = 40.0f;
		constexpr float WordsScale = 0.5f, WordsMost = 260.0f;
		constexpr std::array<float, 2> WordsPlace{4.0f, 2.0f};

		/** The bubble's own animation before it first comes. */
		constexpr int32 Comes = 846;
	}

	FHintBubbles::FOne::FOne(const FInterfaceArtwork& Artwork, int32 Number)
		: Picture(Artwork, Comes), Words(Picture.Carry<FTextWidget>(Artwork, EGameFont::A))
	{
		Words.Position = WordsPlace;
		Words.Across = Words.Down = ETextAlignment::Centre;
		Words.bShadow = true;
		Words.SetScale(WordsScale);
		if (const std::size_t Line = static_cast<std::size_t>(Number); Line < Artwork.HintLines.size())
		{
			Words.SetText(Artwork.HintLines[Line]);
		}
	}

	void FHintBubbles::Follow(const FCockpitFrame& Frame)
	{
		const FRefinedObjects& Objects = Frame.Objects;
		FTimedWidget::Follow(!Objects.Settings.Options.bNoTips && ShownByPlay(Frame));
		bCovered = Frame.Screens.AnyUp();
		for (const auto& [Serial, One] : Bubbles)
		{
			One->bKept = false;
		}
		for (const std::unique_ptr<FHintBubble>& Bubble : Objects.Hints.Bubbles())
		{
			const std::optional<std::array<float, 2>> Place = Bubble->Place();
			if (!Place || Bubble->PanelAnimation() < 0)
			{
				continue;
			}
			std::unique_ptr<FOne>& Found = Bubbles[Bubble->Serial];
			if (Found == nullptr)
			{
				Found = std::make_unique<FOne>(Artwork, Bubble->Number);
			}
			FOne& One = *Found;
			One.bKept = true;
			One.Picture.Change(Bubble->PanelAnimation());
			const float Shrunk = 1.0f / Objects.Camera().Pose().Zoom;
			One.Picture.Position = {Objects.NearerTheView((*Place)[0]), (*Place)[1]};
			One.Picture.SetScale(Shrunk);
			One.Words.bHidden = !Bubble->ShowsWords();
			One.Words.MostWidth = Shrunk * WordsMost;
			const int32 Width = std::clamp(static_cast<int32>((One.Words.Width() * WordsScale - Narrowest) / WidthStep) + 1, 1, WidestForm);
			const int32 Lines = std::clamp(One.Words.LineCount(), 1, MostLines);
			One.Picture.HideTracks();
			One.Picture.ShowTrack((Lines - 1) * FormsEach + Width);
			One.Picture.ShowTrack(Tail);
		}
		std::erase_if(Bubbles, [](const auto& Each) { return !Each.second->bKept; });
	}

	void FHintBubbles::DrawOwn(FDisplayList& List, const FPlaced&)
	{
		if (bCovered)
		{
			return;
		}
		for (const auto& [Serial, One] : Bubbles)
		{
			One->Picture.Draw(List, this);
		}
	}

	void FHintBubbles::StepOwn()
	{
		FTimedWidget::StepOwn();
		for (const auto& [Serial, One] : Bubbles)
		{
			One->Picture.Step();
		}
	}
}
