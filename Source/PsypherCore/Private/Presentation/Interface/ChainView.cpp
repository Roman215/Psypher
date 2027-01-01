#include "Presentation/Interface/ChainView.h"

#include <algorithm>

namespace Psypher::Presentation
{
	namespace
	{
		constexpr int32 ChainView = 49, Plate = 226, Digit = 227;
		constexpr int32 MostShown = 999;
		/** Where it slides from as it begins, by the square of how far it has to go. */
		constexpr std::array<float, 2> SlidesFrom{-208.0f, 50.0f};
		/** The count leans a little, its digits so far apart. */
		constexpr std::array<float, 2> CountPlace{-15.0f, 10.0f};
		constexpr float CountTurn = -0.2617994f, DigitAcross = 30.0f;
		namespace Parameter
		{
			constexpr std::size_t Place = 6023;
		}
	}

	FChainView::FChainView(const FInterfaceArtwork& Artwork) : Group(Root.Carry<FWidget>()), Count((Group.Carry<FSpriteWidget>(Artwork, Plate),
		Group.Carry<FWidget>()))
	{
		Root.View = ChainView;
		Count.Position = CountPlace;
		Count.Turn = CountTurn;
		for (std::size_t Place = 0; Place < Digits.size(); ++Place)
		{
			Digits[Place] = &Count.Carry<FSpriteWidget>(Artwork, Digit);
			Digits[Place]->Position[0] = -DigitAcross * static_cast<float>(Place);
			Digits[Place]->bHidden = true;
		}
	}

	void FChainView::Follow(const FChainCounter& Counter, const FRefinedParameters& Parameters, float Beside)
	{
		const int32 Strikes = std::clamp(Counter.Strikes(), 0, MostShown);
		if (Strikes != Shown)
		{
			Shown = Strikes;
			const int32 Places = DigitCount(Strikes);
			int32 Left = Strikes;
			for (std::size_t Place = 0; Place < Digits.size(); ++Place)
			{
				FSpriteWidget& Shows = *Digits[Place];
				Shows.bHidden = Places <= static_cast<int32>(Place);
				if (!Shows.bHidden)
				{
					Shows.Restart(Digit);
					Shows.HideTracks();
					Shows.ShowTrack(Left % 10);
				}
				Left /= 10;
			}
		}
		// It waits past the original's picture, where a wider one would show it.
		Root.bHidden = Counter.Way() <= 0.0f;
		const float Way = Counter.Way() * Counter.Way();
		Root.Position = {Way * SlidesFrom[0], Way * SlidesFrom[1]};
		Root.Colour.Now[3] = Counter.Alpha();
		Group.Position = {Parameters.Float(Parameter::Place) + Beside, Parameters.Float(Parameter::Place + 1)};
	}
}
