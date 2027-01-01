#include "Presentation/Interface/InterfaceLines.h"

#include "Simulation/Data/EquipmentData.h"
#include "Simulation/Interface/MagicMix.h"
#include "Simulation/Items/WorldItem.h"
#include "Simulation/PlayerInventory.h"

#include <algorithm>
#include <cstdio>
#include <iterator>
#include <vector>

namespace Psypher::Presentation
{
	namespace
	{
		constexpr int32 MaterialKind = 3, AccessoryKind = 4, PotionKind = 6;
		/** The line of the items' sheet that describes the first item, and the one before the first of an accessory's
		 * effects. */
		constexpr std::size_t FirstDescription = 846, EffectsBefore = 2588;
		/** An accessory's effect that is none. */
		constexpr int32 NoEffect = 30;
		/** The materials that are mixed into and have no grade of their own. */
		constexpr int32 FirstUngraded = 401, LastUngraded = 403;
		constexpr int32 Grades = 9;

		std::string_view ItemLine(const FInterfaceArtwork& Artwork, std::size_t Number)
		{
			return Number < Artwork.ItemNames.size() ? std::string_view(Artwork.ItemNames[Number]) : std::string_view();
		}

		/** The next filling for an opening, which is spent: of its kind, or whichever is left (none: null). */
		const FLineFilling* TakeFilling(std::span<const FLineFilling> Fillings, std::vector<bool>& Spent, bool bName)
		{
			std::size_t Taken = Fillings.size();
			for (std::size_t Each = Fillings.size(); Each-- != 0;)
			{
				const bool bFits = std::holds_alternative<std::string_view>(Fillings[Each]) == bName;
				const bool bTakenFits = Taken < Fillings.size() && std::holds_alternative<std::string_view>(Fillings[Taken]) == bName;
				if (!Spent[Each] && (bFits || !bTakenFits)) { Taken = Each; }
			}
			if (Taken == Fillings.size()) { return nullptr; }
			Spent[Taken] = true;
			return &Fillings[Taken];
		}

		std::string Written(const FLineFilling& Filling)
		{
			if (const std::string_view* Name = std::get_if<std::string_view>(&Filling))
			{
				return std::string(*Name);
			}
			if (const int32* Count = std::get_if<int32>(&Filling))
			{
				return std::to_string(*Count);
			}
			char Text[32];
			const int Length = std::snprintf(Text, sizeof(Text), "%g", static_cast<double>(*std::get_if<float>(&Filling)));
			return std::string(Text, static_cast<std::size_t>(std::max(Length, 0)));
		}

		/** A measure (a count as one) with so many places after its point, rounded as the game's own formatting does. */
		std::string WrittenFixed(const FLineFilling& Filling, std::size_t Decimals)
		{
			double Value = 0.0;
			if (const float* Measure = std::get_if<float>(&Filling))
			{
				Value = static_cast<double>(*Measure);
			}
			else if (const int32* Count = std::get_if<int32>(&Filling))
			{
				Value = static_cast<double>(*Count);
			}
			char Text[64];
			const int Length = std::snprintf(Text, sizeof(Text), "%.*f", static_cast<int>(Decimals), Value);
			return std::string(Text, static_cast<std::size_t>(std::max(Length, 0)));
		}

		/** An accessory's effects, a line each, with their values. */
		std::string EffectLines(const EquipmentData::FAccessory& Accessory, const FInterfaceArtwork& Artwork)
		{
			std::string Text;
			for (std::size_t Effect = 0; Effect < std::size(Accessory.Kinds); ++Effect)
			{
				const std::string Line = BonusLine(Accessory.Kinds[Effect], Accessory.Values[Effect], Artwork);
				if (Line.empty())
				{
					continue;
				}
				Text += Text.empty() ? "" : "\n";
				Text += Line;
			}
			return Text;
		}
	}

	std::string FillLine(std::string_view Line, std::span<const FLineFilling> Fillings)
	{
		std::string Text;
		std::vector<bool> Spent(Fillings.size());
		for (std::size_t At = 0; At < Line.size(); ++At)
		{
			if (Line[At] != '%' || At + 1 == Line.size())
			{
				Text += Line[At];
				continue;
			}
			// The places an opening takes at least, as %4d.
			const std::size_t Sign = At;
			std::size_t Places = 0;
			while (At + 2 < Line.size() && '0' <= Line[At + 1] && Line[At + 1] <= '9')
			{
				Places = Places * 10 + static_cast<std::size_t>(Line[++At] - '0');
			}
			// And the places after a measure's point, as %.f (none) or %.2f.
			std::optional<std::size_t> Decimals;
			if (At + 2 < Line.size() && Line[At + 1] == '.')
			{
				++At;
				Decimals = 0;
				while (At + 2 < Line.size() && '0' <= Line[At + 1] && Line[At + 1] <= '9')
				{
					Decimals = *Decimals * 10 + static_cast<std::size_t>(Line[++At] - '0');
				}
			}
			const char Opening = Line[++At];
			if (Opening == 's' || Opening == 'd' || Opening == 'g' || (Opening == 'f' && Decimals))
			{
				const FLineFilling* const Filling = TakeFilling(Fillings, Spent, Opening == 's');
				const std::string Filled = Filling == nullptr ? std::string()
					: Opening == 'f' ? WrittenFixed(*Filling, *Decimals) : Written(*Filling);
				Text.append(Places - std::min(Places, Filled.size()), ' ');
				Text += Filled;
			}
			else if (Sign + 1 < At)
			{
				Text += Line.substr(Sign, At + 1 - Sign);
			}
			else
			{
				// A doubled sign is one; any other is the line's own.
				Text += Opening == '%' ? "" : "%";
				Text += Opening;
			}
		}
		return Text;
	}

	std::string WithoutButton(std::string_view Line, std::string_view Button)
	{
		const std::size_t First = Line.find(Button);
		if (First == std::string_view::npos)
		{
			return std::string(Line);
		}
		constexpr std::string_view AnyButton = "@#(";
		const std::size_t Next = Line.find(AnyButton, First + Button.size());
		return std::string(Line.substr(0, First)) + std::string(Next == std::string_view::npos ? std::string_view() : Line.substr(Next));
	}

	std::string PaddedNumber(int32 Number, std::size_t Places)
	{
		const std::string Digits = std::to_string(Number);
		return std::string(Places - std::min(Digits.size(), Places), ' ') + Digits;
	}

	std::string BonusLine(int32 Kind, float Value, const FInterfaceArtwork& Artwork)
	{
		if (Kind < 0 || Kind == NoEffect)
		{
			return {};
		}
		const FLineFilling Filling = Value;
		return FillLine(ItemLine(Artwork, EffectsBefore + static_cast<std::size_t>(Kind)), {&Filling, 1});
	}

	FItemDescription DescribeItem(const FInventoryItem& Record, const FInterfaceArtwork& Artwork)
	{
		FItemDescription Told;
		const int32 Kind = ItemKind(Record.Item);
		const std::string_view Line = ItemLine(Artwork, FirstDescription + static_cast<std::size_t>(Record.Item));
		if (Kind == AccessoryKind)
		{
			const std::size_t Index = static_cast<std::size_t>(Record.Item - EquipmentData::FirstItem);
			if (Index < std::size(EquipmentData::Accessories))
			{
				Told.Text = EffectLines(EquipmentData::Accessories[Index], Artwork);
				Told.Resistance = EquipmentData::Accessories[Index].Resistance;
			}
			return Told;
		}
		if (Kind != MaterialKind && Kind != PotionKind)
		{
			Told.Text = FillLine(Line, {});
			return Told;
		}
		const int32 Grade = std::clamp<int32>(Record.Grade, 0, Grades - 1);
		std::array<FLineFilling, 3> Figures{0.0f, 0.0f, 0.0f};
		const auto Potion = std::ranges::find(EquipmentData::Potions, Record.Item, &EquipmentData::FPotion::Item);
		if (Potion != std::end(EquipmentData::Potions))
		{
			std::ranges::copy(Potion->Grades[Grade], Figures.begin());
		}
		Told.Text = FillLine(Line, Figures);
		if (Record.Item < FirstUngraded || LastUngraded < Record.Item)
		{
			Told.Grade = Grade;
			const int32 Needed = Mixing::PointsThrough(Grade + 1) - Mixing::PointsThrough(Grade);
			Told.Progress = Needed != 0 ? static_cast<float>(Record.SortDetail) / static_cast<float>(Needed) : 0.0f;
		}
		return Told;
	}
}
