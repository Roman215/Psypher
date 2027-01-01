#include "Presentation/Interface/NumberWidget.h"

namespace Psypher::Presentation
{
	FNumberWidget::FNumberWidget(const FInterfaceArtwork& Artwork, int32 Picture, int32 InDigits) : Digits(InDigits)
	{
		for (FSpriteWidget*& Place : Places)
		{
			Place = &Carry<FSpriteWidget>(Artwork, Picture);
			Place->bHidden = true;
		}
	}

	void FNumberWidget::Show(int32 Value)
	{
		constexpr int32 DigitTrack = 0;
		const int32 Shown = Digits != 0 ? Digits : DigitCount(Value);
		for (std::size_t Index = 0; Index < Places.size(); ++Index)
		{
			FSpriteWidget& Place = *Places[Index];
			Place.bHidden = Shown <= static_cast<int32>(Index);
			Place.Position[0] = -Across * static_cast<float>(Index);
			Place.SetTrackKey(DigitTrack, Value % 10);
			Value /= 10;
		}
	}
}
