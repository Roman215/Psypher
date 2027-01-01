#include "Presentation/Interface/StaffRollView.h"

#include "Presentation/Classic/ClassicShow.h"
#include "Presentation/Interface/SceneCardView.h"
#include "Presentation/SpriteSubmission.h"

#include <algorithm>

namespace Psypher::Presentation
{
	using namespace Simulation;

	namespace
	{
		constexpr uint32 View = FSceneCardView::View;
		/** The roll's animations: the first that decorates a line, the ground, what stands before the lines, the first picture
		 * beside them. */
		constexpr int32 FirstDecoration = 7, GroundPicture = 20, FrontPicture = 23, FirstBeside = 24;
		constexpr int32 FirstLetter = 0x20;
		/** How far apart two lines are, and where they come in below and go out above. */
		constexpr float LineHeight = 40.0f, Edge = 288.0f;
		/** How long the ending's picture stands, the whole one's and the first's. */
		constexpr int32 WholeHold = 2400, FirstHold = 1800;
		constexpr int32 DarkensIn = 30;
	}

	TResult<FStaffRollView> FStaffRollView::Make(const FSpriteSheet& Roll, const FSpriteSheet& Ending, std::span<const std::string> Words,
		bool bWhole, int32 Steps, bool bMayLeave)
	{
		const auto Fonts = MeasureStaffRollFonts(*Roll.Sprites);
		if (!Fonts) { return Fonts.Error(); }
		FStaffRollView Made;
		Made.RollPicture = Roll.Picture;
		Made.EndingPicture = Ending.Picture;
		Made.bWholeOne = bWhole;
		Made.bMay = bMayLeave;
		Made.Length = std::max(Steps, 1);
		for (std::size_t Index = 0; Index < Sprites; ++Index)
		{
			FSprite& Sprite = Made.Pictures[Index];
			Sprite.Set = Index == Last ? Ending.Sprites : Roll.Sprites;
			Sprite.Flags |= SpriteFlags::Playing;
			Sprite.DisplayList = View;
		}
		Made.Pictures[Ground].SetAnimation(GroundPicture, 0.0f, nullptr);
		Made.Pictures[Front].SetAnimation(FrontPicture, 0.0f, nullptr);
		for (const std::string& Each : Words)
		{
			auto Laid = LayOutStaffRollLine(Each, *Fonts);
			if (!Laid) { return Laid.Error(); }
			FLine& Line = Made.Lines.emplace_back();
			Line.Laid = std::move(*Laid);
			if (0 <= Line.Laid.Decoration)
			{
				FSprite& Sprite = Line.Decoration.emplace();
				Sprite.Set = Roll.Sprites;
				Sprite.Flags |= SpriteFlags::Playing;
				Sprite.DisplayList = View;
			}
		}
		return Made;
	}

	void FStaffRollView::ComeIn(FLine& Line)
	{
		Line.bIn = true;
		if (0 <= Line.Laid.Picture) { Pictures[Beside].SetAnimation(FirstBeside + Line.Laid.Picture, 0.0f, nullptr); }
		if (Line.Decoration) { Line.Decoration->SetAnimation(FirstDecoration + Line.Laid.Decoration, 0.0f, nullptr); }
		if (Line.Laid.bEnding)
		{
			Pictures[Last].SetAnimation(0, 0.0f, nullptr);
			Holds = bWholeOne ? WholeHold : FirstHold;
		}
	}

	bool FStaffRollView::Step(bool bLeaves)
	{
		const float Come = static_cast<float>(Now) / static_cast<float>(Length);
		const float Whole = static_cast<float>(Lines.size() * static_cast<std::size_t>(LineHeight));
		for (std::size_t Index = 0; Index < Lines.size(); ++Index)
		{
			FLine& Line = Lines[Index];
			Line.Down = static_cast<float>(Index) * LineHeight + Edge - Whole * Come;
			if (Line.Down <= Edge && !Line.bIn) { ComeIn(Line); }
		}
		++Now;

		if (Part == EPart::Darkens)
		{
			Dark.Step(false);
			bOver = Dark.Over();
			return false;
		}
		if (Part == EPart::Rolls && Length <= Now)
		{
			// Seen to the end of its lines, it may be left by anyone.
			Part = EPart::Stands;
			bMay = true;
		}
		const bool bLeft = bMay && bLeaves;
		if (bLeft || (Part == EPart::Stands && Holds == 0))
		{
			Ends = bLeft ? EEnd::Left : EEnd::Seen;
			Part = EPart::Darkens;
			Dark.To({0, 0, 0, 255}, DarkensIn);
		}
		return bLeft;
	}

	void FStaffRollView::DrawLine(FDisplayList& List, const FLine& Line)
	{
		FSprite& Letter = Pictures[Letters];
		for (const FStaffRollLetter& Each : Line.Laid.Letters)
		{
			if (Each.Character < FirstLetter) { continue; }
			Letter.SetAnimation(static_cast<int32>(Each.Font), static_cast<float>(Each.Character - FirstLetter), nullptr);
			Letter.Matrix.Rows[0][0] = Letter.Matrix.Rows[1][1] = Each.Scale;
			Letter.Matrix.Rows[3][0] = Each.X - Line.Laid.Centre;
			Letter.Matrix.Rows[3][1] = Line.Down;
			Letter.Pose();
			QueueSpriteDraws(List, Letter, {}, RollPicture);
		}
	}

	void FStaffRollView::Draw(FDisplayList& List)
	{
		const auto Show = [&](FSprite& Sprite, uint32 Picture)
		{
			if (Sprite.Animation < 0) { return; }
			Sprite.Pose();
			QueueSpriteDraws(List, Sprite, {}, Picture);
		};
		Show(Pictures[Ground], RollPicture);
		for (FLine& Line : Lines)
		{
			if (Line.Down < -Edge || Edge < Line.Down) { continue; }
			DrawLine(List, Line);
			if (Line.Decoration)
			{
				Line.Decoration->Matrix.Rows[3][1] = Line.Down;
				Show(*Line.Decoration, RollPicture);
			}
		}
		Show(Pictures[Beside], RollPicture);
		Show(Pictures[Front], RollPicture);
		Show(Pictures[Last], EndingPicture);
		DrawClassicFade(List, View, Dark.Colour());
	}

	void FStaffRollView::Finish()
	{
		for (FSprite& Sprite : Pictures) { Sprite.Step(nullptr); }
		for (FLine& Line : Lines)
		{
			if (Line.Decoration) { Line.Decoration->Step(nullptr); }
		}
		Holds -= 0 < Holds ? 1 : 0;
	}

	std::size_t FStaffRollView::LinesIn() const
	{
		return static_cast<std::size_t>(std::ranges::count_if(Lines, &FLine::bIn));
	}
}
