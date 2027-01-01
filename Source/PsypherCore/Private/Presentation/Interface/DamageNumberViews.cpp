#include "Presentation/Interface/DamageNumberViews.h"

#include "Presentation/Interface/ItemRingView.h"
#include "Simulation/Objects/RefinedObjects.h"

#include <algorithm>

namespace Psypher::Presentation
{
	namespace
	{
		/** Each digit's animation, from the one of 0; the keyframes it opens from and closes from. */
		constexpr int32 FirstDigit = 131, OpensFrom = 13, ClosesFrom = 19;
		/** Each digit opens so long after the one after it, the last first; and stands so wide at its scale. */
		constexpr int32 DigitDelay = 4;
		constexpr float DigitWidth = 16.0f;
		/** The view of the stage's bodies the numbers stand in, and the still one over it. */
		constexpr int32 NumbersView = 44, StillView = 45;
		constexpr std::size_t HoldFrames = 5680;

		struct FLook
		{
			float Scale;
			std::array<uint8, 4> Colour;
		};

		FLook LookOf(FDamageNumber::EKind Kind)
		{
			switch (Kind)
			{
			case FDamageNumber::EKind::ToPlayer: return {1.5f, {0xFF, 0x99, 0x33, 0xFF}};
			case FDamageNumber::EKind::Healed: return {1.5f, {0x00, 0xFF, 0x64, 0xFF}};
			default: return {1.2f, {0xFF, 0xFF, 0xFF, 0xFF}};
			}
		}
	}

	FRisingDigit::FRisingDigit(const FInterfaceArtwork& Artwork, int32 InDigit, int32 InDelay, int32 InHold)
		: FSpriteWidget(Artwork, -1), Digit(InDigit), Delay(InDelay), Hold(InHold)
	{
	}

	void FRisingDigit::Follow()
	{
		switch (Step)
		{
		case EStep::Waiting:
			if (0 < Delay && --Delay != 0)
			{
				return;
			}
			Step = EStep::Opening;
			Restart(FirstDigit + Digit);
			SetTracksKey(OpensFrom);
			[[fallthrough]];
		case EStep::Opening:
			if (Over())
			{
				Step = EStep::Holding;
			}
			return;
		case EStep::Holding:
			if (0 < Hold)
			{
				--Hold;
			}
			if (Hold == 0)
			{
				Step = EStep::Closing;
				Restart(FirstDigit + Digit);
				SetTracksKey(ClosesFrom);
			}
			return;
		case EStep::Closing:
			if (Over())
			{
				Step = EStep::Gone;
				Restart(-1);
			}
			return;
		default:
			return;
		}
	}

	void FRisingDigit::StepOwn()
	{
		// It stands still while it holds.
		if (Step != EStep::Holding)
		{
			FSpriteWidget::StepOwn();
		}
	}

	FDamageNumberViews::FDamageNumberViews(const FInterfaceArtwork& InArtwork) : Artwork(InArtwork)
	{
	}

	int32 FDamageNumberViews::HoldsFor(const FRefinedParameters& Parameters) { return static_cast<int32>(Parameters.Float(HoldFrames)); }

	void FDamageNumberViews::Raise(const FDamageNumber& Number, int32 View, int32 Hold)
	{
		const FLook Look = LookOf(Number.Kind);
		auto Made = std::make_unique<FRising>();
		Made->Root.View = View;
		Made->Root.Colour.FadeTo(Look.Colour, 0);
		Made->bOnScreen = Number.bOnScreen;
		Made->Place = Number.Place;
		Made->Scale = Look.Scale;
		int32 Value = std::max(Number.Value, -Number.Value);
		int32 Delay = 0;
		do
		{
			FRisingDigit& Digit = Made->Root.Carry<FRisingDigit>(Artwork, Value % 10, Delay, Hold);
			Digit.SetScale(Look.Scale);
			Made->Digits.push_back(&Digit);
			Value /= 10;
			Delay += DigitDelay;
		}
		while (Value != 0);
		Numbers.push_back(std::move(Made));
	}

	void FDamageNumberViews::Follow(const FDamageNumbers& Raised, const FInterfaceFrame& Frame)
	{
		for (FDamageNumber Number : Raised.All())
		{
			if (Number.bOnScreen)
			{
				Number.Place = Frame.Views.Carry(Number.Place, NumbersView, StillView);
			}
			Raise(Number, Number.bOnScreen ? StillView : NumbersView, HoldsFor(Frame.Objects.Parameters()));
		}
		Advance([&Frame](float X) { return Frame.Objects.NearerTheView(X); });
	}

	void FDamageNumberViews::Advance(const std::function<float(float)>& NearerX)
	{
		std::erase_if(Numbers, [](const std::unique_ptr<FRising>& Number)
		{
			return std::ranges::all_of(Number->Digits, [](const FRisingDigit* Digit) { return Digit->Gone(); });
		});
		for (const std::unique_ptr<FRising>& Number : Numbers)
		{
			if (Number->Root.bHidden)
			{
				continue;
			}
			// It rises from the frame after it was raised, its digits in a row about it, the first on the left.
			if (!std::exchange(Number->bFresh, false))
			{
				Number->Place[1] -= 1.0f;
			}
			const float Width = DigitWidth * Number->Scale;
			float Left = Number->Place[0] - Width * static_cast<float>(Number->Digits.size()) * 0.5f;
			for (auto Digit = Number->Digits.rbegin(); Digit != Number->Digits.rend(); ++Digit)
			{
				(*Digit)->Follow();
				const float Middle = Left + Width * 0.5f;
				(*Digit)->Position = {Number->bOnScreen ? Middle : NearerX(Middle), Number->Place[1]};
				Left += Width;
			}
		}
	}

	void FDamageNumberViews::Hold(bool bHold)
	{
		for (const std::unique_ptr<FRising>& Number : Numbers)
		{
			Number->Root.bHidden = bHold;
		}
	}

	void FDamageNumberViews::Draw(FDisplayList& List)
	{
		for (const std::unique_ptr<FRising>& Number : Numbers)
		{
			Number->Root.Draw(List);
		}
	}

	void FDamageNumberViews::Step()
	{
		for (const std::unique_ptr<FRising>& Number : Numbers)
		{
			Number->Root.Step();
		}
	}
}
