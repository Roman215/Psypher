#include "Presentation/Interface/ItemWidget.h"

#include "Presentation/Data/ItemIconAnimations.h"
#include "Simulation/ArrangementDrops.h"
#include "Simulation/Items/ItemUse.h"
#include "Simulation/PlayerInventory.h"

#include <algorithm>
#include <iterator>

namespace Psypher::Presentation
{
	namespace
	{
		constexpr int32 FilledPlate = 470, EmptyPlate = 690, WornMark = 691;
		constexpr float MarkPlace = 16.0f;
		constexpr std::array<uint8, 4> White{0xFF, 0xFF, 0xFF, 0xFF}, FullStack{0x96, 0xFF, 0xFF, 0xFF};
		/** The tracks of an item's picture that show its grade, one for each. */
		constexpr int32 FirstGradeTrack = 4, GradeTracks = 9;

		constexpr int32 NamePlateView = 62;
		constexpr float NamePlateScale = 0.8f, NameScale = 0.8f, MostNameWidth = 230.0f;
		constexpr std::array<float, 2> NamePlace{5.0f, 4.0f};
		/** The widest name each size of the plate holds, and its first size's picture; each size has two. */
		constexpr float PlateWidths[] = {30.0f, 70.0f, 100.0f, 140.0f, 170.0f, 210.0f, 240.0f};
		constexpr int32 FirstPlate = 665, PlateForms = 2, FirstAsidePlate = 680;
		/** From a side's third size on, the name stands a step further that way for each. */
		constexpr float AsideStep = 18.0f;
		/** The key of the plate's first track at which it stands open. */
		constexpr int32 OpenKey = 2;
		/** As it unfolds, when its name begins to come in, and over how long. */
		constexpr int32 NameAt = 3, NameOver = 5;
	}

	void FItemIcon::Show(int32 Item, int32 Grade, uint32 Clock)
	{
		const std::size_t Number = static_cast<std::size_t>(Item);
		Change(Number < std::size(ItemIconAnimations) ? ItemIconAnimations[Number] : -1);
		if (const int32 Steps = Length(); 0 < Steps)
		{
			StandAtTime(static_cast<float>(Clock % static_cast<uint32>(Steps)));
		}
		if (UsesAuthoredDropGrade(Item))
		{
			for (int32 Track = 0; Track < GradeTracks; ++Track)
			{
				ShowTrack(FirstGradeTrack + Track, Track == Grade);
			}
		}
	}

	FItemWidget::FItemWidget(const FInterfaceArtwork& Artwork)
		: Plate(Carry<FSpriteWidget>(Artwork, FilledPlate)), Item(Carry<FItemIcon>(Artwork)),
		Mark(Carry<FSpriteWidget>(Artwork, WornMark)), Count(Carry<FTextWidget>(Artwork, EGameFont::C))
	{
		Mark.Position = {MarkPlace, MarkPlace};
		Count.Across = Count.Down = ETextAlignment::Centre;
		Count.bShadow = true;
	}

	void FItemWidget::Show(const FInventoryItem* Record, bool bWorn, uint32 Clock, bool bFull)
	{
		const bool bStacks = Record != nullptr && FPlayerInventory::Stacks(*Record);
		// A stack with none left, or an item laid on a pallet, leaves its place empty.
		const bool bGone = Record != nullptr && (bStacks ? Record->Count < 1 : FPlayerInventory::OnPallet(*Record));
		Plate.Change(bGone ? EmptyPlate : FilledPlate);
		Plate.bHidden = Record == nullptr;
		Item.bHidden = Record == nullptr || bGone;
		Mark.bHidden = Item.bHidden || !bWorn;
		const bool bTogether = Record != nullptr && FPlayerInventory::LiesTogether(*Record);
		Count.bHidden = !(bStacks || bTogether) || bGone;
		if (Item.bHidden)
		{
			return;
		}
		Item.Show(Record->Item, Record->Grade, Clock);
		if (!Count.bHidden)
		{
			Count.Colour.FadeTo(bFull ? FullStack : White, 0);
			// Of those that lie together the ones laid on a pallet are gone, as one alone is.
			Count.SetText(std::to_string(bStacks ? Record->Count : std::clamp(Record->WorkingCount, 1, Record->Count)));
		}
	}

	int32 WholePortions(int32 ItemNumber)
	{
		if (13 <= ItemNumber && ItemNumber <= 15)
		{
			return 3;
		}
		if (22 <= ItemNumber && ItemNumber <= 24)
		{
			return 3;
		}
		return (9 <= ItemNumber && ItemNumber <= 12) || (25 <= ItemNumber && ItemNumber <= 38) ? 2 : 0;
	}

	std::string ItemLabel(int32 Item, const FInterfaceArtwork& Artwork)
	{
		const std::size_t Number = static_cast<std::size_t>(Item);
		std::string Label = Number < Artwork.ItemNames.size() ? Artwork.ItemNames[Number] : std::string();
		if (const int32 Whole = WholePortions(Item); 0 < Whole)
		{
			Label += " @c(10)@s(0.8)(" + std::to_string(PortionsLeft(Item)) + "/" + std::to_string(Whole) + ")@/s@/c";
		}
		return Label;
	}

	FNamePlate::FNamePlate(const FInterfaceArtwork& Artwork)
		: Plate(Carry<FSpriteWidget>(Artwork, -1)), Name(Carry<FTextWidget>(Artwork, EGameFont::A))
	{
		View = NamePlateView;
		SetScale(NamePlateScale);
		Name.SetScale(NameScale);
		Name.Position = NamePlace;
		Name.Across = Name.Down = ETextAlignment::Centre;
		Name.MostWidth = MostNameWidth;
	}

	void FNamePlate::SetName(std::string_view Text, bool bFacesLeft, EForm InForm)
	{
		if (Named == Text && bFacedLeft == bFacesLeft && Form == InForm)
		{
			return;
		}
		Named = Text;
		bFacedLeft = bFacesLeft;
		Form = InForm;
		Name.SetText(Text);
		const float Width = Name.Width() * NameScale;
		const int32 Size = static_cast<int32>(std::ranges::find_if(PlateWidths,
			[Width](float Most) { return Width <= Most; }) - std::begin(PlateWidths));
		Plate.Mirror(bFacesLeft);
		const bool bAside = Form == EForm::Aside;
		const float Further = bAside && 1 < Size ? static_cast<float>(Size - 1) * AsideStep : 0.0f;
		Name.Position = {NamePlace[0] + (bFacesLeft ? -Further : Further), NamePlace[1]};
		Plate.Restart(bAside ? FirstAsidePlate + Size : FirstPlate + Size * PlateForms);
		Plate.SetTrackKey(0, OpenKey);
		Plate.PauseTrack(0);
	}

	void FNamePlate::Unfold(uint8 InNameOpacity)
	{
		NameOpacity = InNameOpacity;
		Plate.Restart(Plate.Playing());
		Name.Colour.FadeAlphaTo(0, 0);
		Unfolding = 0;
	}

	void FNamePlate::StepOwn()
	{
		if (0 <= Unfolding && Unfolding <= NameAt && Unfolding++ == NameAt)
		{
			Name.Colour.FadeAlphaTo(NameOpacity, NameOver);
		}
	}
}
