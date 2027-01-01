#include "Simulation/Classic/ClassicCast.h"

#include "Simulation/Classic/ClassicEventActors.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Simulation/Data/ClassicCastData.h"

#include <algorithm>

namespace Psypher::Simulation
{
	namespace
	{
		constexpr FClassicArtFiles MemoryArt{"ONMEMORY.MBP", "ONMEMORY.FTP"};
		constexpr FClassicArtFiles MercedesArt{"MERCEDES_EVENT01.MBP", "MERCEDES_EVENT01.FTP"};
		constexpr uint8 ButterflyView = 0x23;

		char Lowered(char Letter) { return 'A' <= Letter && Letter <= 'Z' ? static_cast<char>(Letter - 'A' + 'a') : Letter; }
	}

	bool HasClassicName(std::string_view One, std::string_view Other) { return std::ranges::equal(One, Other, {}, Lowered, Lowered); }

	const FClassicCastEntry* FindClassicCast(std::string_view Name)
	{
		const auto Found = std::ranges::find_if(ClassicCastData::Cast, [Name](const FClassicCastEntry& Entry) { return HasClassicName(Entry.Name, Name); });
		return Found == std::end(ClassicCastData::Cast) ? nullptr : &*Found;
	}

	FClassicArtFiles ClassicCastArt(const FClassicCastEntry& Entry, int32 Variant)
	{
		return Variant != 0 && !Entry.SecondArt.Animations.empty() ? Entry.SecondArt : Entry.Art;
	}

	std::vector<FClassicArtFiles> ClassicCastArts(const FClassicCastEntry& Entry, int32 Variant)
	{
		std::vector<FClassicArtFiles> Arts;
		const auto Add = [&Arts](const FClassicArtFiles& Files)
		{
			if (!Files.Animations.empty() && std::ranges::find(Arts, Files) == Arts.end()) { Arts.push_back(Files); }
		};
		Add(ClassicCastArt(Entry, Variant));
		if (Entry.Part == EClassicPart::Mercedes) { Add(MercedesArt); }
		if (Entry.Part == EClassicPart::Mercedes || Entry.Part == EClassicPart::Frogger || Entry.Part == EClassicPart::CoinBearer
			|| Entry.Part == EClassicPart::Vendor)
		{
			Add(MemoryArt);
		}
		return Arts;
	}

	std::unique_ptr<FClassicActor> MakeClassicActor(FClassicWorld& World, const FClassicCastEntry& Entry, int32 Variant)
	{
		const FClassicArtFiles Files = ClassicCastArt(Entry, Variant);
		const FClassicArt Art = Files.Animations.empty() ? FClassicArt{} : World.FindArt(Files);
		std::unique_ptr<FClassicActor> Actor = MakeClassicMover(World, Entry, Art);
		if (Actor == nullptr) { Actor = MakeClassicBearer(World, Entry, Art, Variant); }
		if (Actor == nullptr) { Actor = std::make_unique<FClassicActor>(World); }
		Actor->UseArt(Art);
		Actor->bOtherWay = Entry.bOtherWay;
		Actor->bNoShadow = Entry.Part == EClassicPart::Cauldron || Entry.Part == EClassicPart::Figure;
		if (Entry.Part == EClassicPart::Figure)
		{
			Actor->SetAnimation(0);
			Actor->bUnlit = Variant == 1;
		}
		if (Entry.View != 0) { Actor->Layer = Entry.View; }
		else { Actor->SetLayer(Entry.Layer); }
		if (Entry.Part == EClassicPart::Butterfly && Variant == 1)
		{
			// Before the whole picture, wherever that looks.
			Actor->Layer = ButterflyView;
			Actor->bKeepsPlace = true;
		}
		return Actor;
	}
}
