#include "Presentation/Classic/ClassicSpellRingView.h"

#include "Presentation/Classic/ClassicShow.h"
#include "Presentation/Classic/ClassicWindows.h"
#include "Presentation/ShapeDraw.h"
#include "Presentation/SpriteSubmission.h"
#include "Simulation/Classic/ClassicPlayer.h"
#include "Simulation/Classic/ClassicWorld.h"

#include <algorithm>
#include <cmath>
#include <string>

namespace Psypher::Presentation
{
	using namespace Simulation;

	namespace
	{
		using EState = FClassicSpellRing::EState;
		using FPoint = std::array<float, 2>;

		constexpr uint32 View = ClassicViews::Cockpit, DarkView = 0x2D;
		/** The dark behind it as it opens, and the steps it comes and goes in. */
		constexpr std::array<uint8, 4> Darkened{0, 0, 0, 0x40}, Clear{0, 0, 0, 0};
		constexpr int32 DarkComes = 0x14, DarkGoes = 0x1E;

		/** The ring stands about a place off the screen's left, over its left from an eighth of a round to three quarters; the
		 * circle that opens about her goes all the way round. Each band has so many pieces, and is so clear inside and out. */
		constexpr FPoint Middle{300.0f, -124.0f};
		constexpr float BandsBegin = 0.7853982f, BandsEnd = 4.712389f, WholeRound = 6.2831855f;
		constexpr int32 Pieces = 50;
		constexpr uint8 OuterAlpha = 0x7F;
		constexpr std::array<uint8, 3> Blue{0x40, 0x40, 0x80}, Red{0x80, 0x40, 0x40};

		/** The spells stand so far from the middle, coming in from so much farther as it opens; each so far round from the one
		 * before. */
		constexpr float SpellsAt = 510.0f, SpellsComeFrom = 710.0f, SpellsCome = 200.0f, SpellsApart = 0.08726646f;
		/** A spell's name begins so far from it, its shadow a little farther. */
		constexpr FPoint NameOff{64.0f, -13.0f};
		constexpr float ShadowOff = 1.0f;
		constexpr FSpriteColour White{255, 255, 255, 255}, Grey{0xA0, 0xA0, 0xA0, 0xFF};
		constexpr std::array<uint8, 4> WhiteWords{255, 255, 255, 255}, GreyWords{0xA0, 0xA0, 0xA0, 0xFF}, Shadow{0, 0, 0, 0xFF};
		/** What a spell costs, by the hundreds of phozons stored. */
		constexpr int32 PhozonsOfCost = 100;

		/** The share of a way gone, quick at first and slow at the end. */
		float Eased(float Share) { return Share * Share + (Share + Share) * (1.0f - Share); }

		bool ShowsSpells(const FClassicSpellRing::FDrawn& Drawn)
		{
			return Drawn.State == EState::Chooses || (Drawn.State == EState::Opens && FClassicSpellRing::ShowsFrom <= Drawn.Step);
		}
	}

	FClassicSpellRingView::FClassicSpellRingView(const FClassicPen& InPen)
		: Pen(InPen), Frame(InPen.Sprite("SYPHER_A", View)), Cost(InPen.Sprite("SYP_1", View)), Cursor(InPen.Sprite("SYPHER_SELECT_A", View))
	{
	}

	void FClassicSpellRingView::Step(const FClassicPlayer& She, FClassicWindows& Windows)
	{
		const FClassicSpellRing& Ring = She.SpellRing();
		const FClassicSpellRing::FDrawn& Drawn = Ring.Drawn();
		if (Drawn.State != Was)
		{
			if (Drawn.State == EState::Opens)
			{
				Behind.To(Darkened, DarkComes);
				Her.reset();
				const bool bFirst = ClassicSpellsLookFirst(static_cast<uint8>(She.Character()));
				(void)FClassicPen::Change(Frame, bFirst ? "SYPHER_A" : "SYPHER_B");
				(void)FClassicPen::Change(Cursor, bFirst ? "SYPHER_SELECT_A" : "SYPHER_SELECT_B");
				Names.clear();
				for (const int32 Spell : Ring.Spells()) { Names.push_back(Pen.Letter(Pen.Message(FindClassicSpell(Spell)->Name), View, true)); }
			}
			else if (Drawn.State == EState::Closes) { Behind.To(Clear, DarkGoes); }
			Was = Drawn.State;
		}
		Behind.Step(false);
		if (const FClassicSpellRecord* Chosen = ShowsSpells(Drawn) ? FindClassicSpell(Ring.Spell()) : nullptr) { Windows.Hint(Chosen->Tells); }
	}

	void FClassicSpellRingView::DrawBand(FDisplayList& List, const FBand& Band, int32 Step, bool bBlue) const
	{
		if (Step < Band.First || Band.First + Band.Steps < Step) { return; }
		float Radius = Band.To;
		if (0 < Band.Steps) { Radius = (Band.To - Band.From) * Eased(static_cast<float>(Step - Band.First) / static_cast<float>(Band.Steps)) + Band.From; }
		// Clear at the inner edge, half seen at the outer; the inner edge at a whole distance, never past the middle.
		const float Inside = Band.Width * -0.5f + Radius;
		const float Outside = Inside + Band.Width;
		const float Inner = std::max(0.0f, static_cast<float>(static_cast<int32>(Inside)));
		const std::array<uint8, 3>& Colour = bBlue ? Blue : Red;
		std::vector<FShapeVertex> Strip;
		Strip.reserve(static_cast<std::size_t>(Band.Pieces + 1) * 2);
		for (int32 Piece = 0; Piece <= Band.Pieces; ++Piece)
		{
			const float Angle = static_cast<float>(Piece) * ((Band.Ends - Band.Begins) / static_cast<float>(Band.Pieces)) + Band.Begins;
			const float Across = std::cos(Angle), Down = std::sin(Angle);
			Strip.push_back({{Across * Inner + Band.About[0], Down * Inner + Band.About[1], 0.0f}, {Colour[0], Colour[1], Colour[2], 0}, {}});
			Strip.push_back({{Across * Outside + Band.About[0], Down * Outside + Band.About[1], 0.0f}, {Colour[0], Colour[1], Colour[2], OuterAlpha}, {}});
		}
		FShapeDrawItem Item;
		Item.Kind = static_cast<uint32>(EShapeKind::TriangleStrip);
		Item.Vertices = Strip;
		List.Queue(View, 0, 0, Item);
	}

	void FClassicSpellRingView::DrawSpells(FDisplayList& List, const FClassicPlayer& She, const FClassicSpellRing::FDrawn& Drawn, float Radius)
	{
		const FClassicSpellRing& Ring = She.SpellRing();
		const int32 CanPay = She.Stock() / PhozonsOfCost;
		const std::vector<int32>& Spells = Ring.Spells();
		const auto At = [&List, this](FSprite Sprite, float X, float Y)
		{
			Sprite.Matrix.Rows[3] = {X, Y, 0.0f, 1.0f};
			Pen.Draw(List, Sprite);
		};
		for (std::size_t Index = 0; Index < Spells.size() && Index < Names.size(); ++Index)
		{
			const float Angle = static_cast<float>(Index) * -SpellsApart + Drawn.Turn;
			const float X = Middle[0] - Radius * std::sin(Angle), Y = Radius * std::cos(Angle) + Middle[1];
			const FClassicSpellRecord& Spell = *FindClassicSpell(Spells[Index]);
			const bool bDear = CanPay < Spell.Cost;
			if (0 < Spell.Cost)
			{
				(void)FClassicPen::Change(Cost, "SYP_" + std::to_string(Spell.Cost));
				Cost.Colours[0] = bDear ? Grey : White;
				At(Cost, X, Y);
			}
			FClassicPen::FWords& Name = Names[Index];
			Name.Box.Colour = Shadow;
			Pen.Draw(List, Name, X + NameOff[0] + ShadowOff, Y + NameOff[1] + ShadowOff);
			Name.Box.Colour = bDear ? GreyWords : WhiteWords;
			Pen.Draw(List, Name, X + NameOff[0], Y + NameOff[1]);
			At(Frame, X, Y);
			if (static_cast<int32>(Index) == Ring.Place()) { At(Cursor, X, Y); }
		}
		Frame.Step(nullptr);
	}

	void FClassicSpellRingView::Draw(FDisplayList& List, const FClassicWorld& World, const FClassicPlayer& She)
	{
		DrawClassicFade(List, DarkView, Behind.Colour());
		const FClassicSpellRing::FDrawn& Drawn = She.SpellRing().Drawn();
		if (Drawn.State == EState::Shut) { return; }
		if (!Her) { Her = TransformPoint(List.Settings[She.Layer].View, World.Around(She.Place[0]), She.Place[1]); }
		// The bands are blue for two of those who are played, red for the others.
		const bool bBlue = (She.Character() | 0x10) == 0x16;
		const auto Band = [](float From, float To, int32 First, int32 Steps, float Width) { return FBand{From, To, First, Steps, Pieces, Width, BandsBegin, BandsEnd, Middle}; };
		switch (Drawn.State)
		{
			case EState::Opens:
				DrawBand(List, {0.0f, 600.0f, 0, FClassicSpellRing::OpensFor, Pieces, 20.0f, 0.0f, WholeRound, *Her}, Drawn.Step, bBlue);
				DrawBand(List, Band(700.0f, 500.0f, 10, 20, 20.0f), Drawn.Step, bBlue);
				DrawBand(List, Band(720.0f, 520.0f, 10, 20, -20.0f), Drawn.Step, bBlue);
				if (ShowsSpells(Drawn))
				{
					const float Share = static_cast<float>(Drawn.Step - FClassicSpellRing::ShowsFrom) / 20.0f;
					DrawSpells(List, She, Drawn, Eased(Share) * -SpellsCome + SpellsComeFrom);
				}
				break;
			case EState::Chooses:
				DrawBand(List, Band(0.0f, 500.0f, 0, 0, 20.0f), Drawn.Step, bBlue);
				DrawBand(List, Band(20.0f, 520.0f, 0, 0, -20.0f), Drawn.Step, bBlue);
				DrawSpells(List, She, Drawn, SpellsAt);
				break;
			case EState::Closes: DrawBand(List, Band(500.0f, 1000.0f, 0, FClassicSpellRing::ClosesFor, 20.0f), Drawn.Step, bBlue); break;
			default: break;
		}
	}
}
