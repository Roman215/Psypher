#include "Games/ClassicSaves.h"

#include "Foundation/WholeFiles.h"

#include <algorithm>
#include <utility>

namespace Psypher
{
	using namespace Simulation;

	namespace
	{
		/** Where a game that lies apart goes on: the room, or a book. */
		uint8 WhereOf(const std::optional<int32>& Book) { return Book ? static_cast<uint8>(*Book + 1) : uint8{0}; }
	}

	FClassicSaves::FClassicSaves(std::filesystem::path InFolder) : Folder(std::move(InFolder)), Asides(Folder, Prefix)
	{
		uint32 Latest = 0;
		for (int32 Place = 0; Place < Places; ++Place)
		{
			FHeld& Held = Games[static_cast<std::size_t>(Place)];
			const auto Bytes = ReadWholeFile(FileOf(Place));
			if (Bytes && !Bytes->has_value()) { continue; }
			auto Game = Bytes ? FClassicSave::Read(**Bytes) : TResult<std::unique_ptr<FClassicSave>>(Bytes.Error());
			Held.bBroken = !Game;
			if (!Game) { continue; }
			Held.Game = std::move(*Game);
			if (Latest <= Held.Game->Order)
			{
				Latest = Held.Game->Order;
				LastPlace = Place;
			}
		}
	}

	bool FClassicSaves::HasAny() const
	{
		return std::ranges::any_of(Games, [](const FHeld& Held) { return Held.Game != nullptr; });
	}

	bool FClassicSaves::HasEnded() const
	{
		return std::ranges::any_of(Games, [](const FHeld& Held) { return Held.Game != nullptr && Held.Game->Flags.Bit(ClassicBit::Ended); });
	}

	std::optional<FError> FClassicSaves::Save(int32 Place, FClassicSave& Game, const FSaveDate& Now)
	{
		auto Kept = std::make_unique<FClassicSave>(Game);
		Kept->Saved = Now;
		if (auto Failed = Put(Place, std::move(Kept))) { return Failed; }
		Game.Saved = Now;
		Game.Order = At(Place)->Order;
		return std::nullopt;
	}

	std::optional<FError> FClassicSaves::SaveQuick(const FClassicSave& Game, std::optional<int32> Book, const FSaveDate& Now)
	{
		return Asides.Save(FAside::AtOnce, Game, WhereOf(Book), Now);
	}

	std::optional<FError> FClassicSaves::SaveOnItsOwn(const FClassicSave& Game, std::optional<int32> Book, const FSaveDate& Now, bool bWon)
	{
		return Asides.SaveNext(Game, WhereOf(Book), Now, bWon);
	}

	FClassicSaves::FQuick FClassicSaves::Aside(int32 Which) const
	{
		const FAside::FHeld& Held = Asides.At(Which);
		const int32 Book = Held.Where - 1;
		if (Held.Game == nullptr || FClassicSave::Books <= Book) { return {}; }
		return {std::make_unique<FClassicSave>(*Held.Game), 0 <= Book ? std::optional(Book) : std::nullopt};
	}

	std::optional<FError> FClassicSaves::Put(int32 Place, std::unique_ptr<FClassicSave> Game)
	{
		Game->Order = 0;
		for (const FHeld& Held : Games) { Game->Order = std::max(Game->Order, Held.Game ? Held.Game->Order + 1 : 0); }
		if (auto Failed = ReplaceWholeFile(FileOf(Place), Game->Write())) { return Failed; }
		Games[static_cast<std::size_t>(Place)] = {std::move(Game), false};
		LastPlace = Place;
		return std::nullopt;
	}

	TResult<bool> FClassicSaves::Add(const FClassicSave& Game, int32 Wanted)
	{
		const auto IsEmpty = [](const FHeld& Held) { return Held.Game == nullptr && !Held.bBroken; };
		const auto Own = Games.begin() + Wanted;
		const auto Empty = IsEmpty(*Own) ? Own : std::ranges::find_if(Games, IsEmpty);
		if (Empty == Games.end()) { return false; }
		const FClassicSave* const Played = At(LastPlace);
		const int32 Before = LastPlace;
		if (auto Failed = Put(static_cast<int32>(Empty - Games.begin()), std::make_unique<FClassicSave>(Game))) { return *Failed; }
		if (Played != nullptr)
		{
			if (auto Failed = Put(Before, std::make_unique<FClassicSave>(*Played))) { return *Failed; }
		}
		return true;
	}

	std::string FClassicSaves::NameOf(int32 Place) { return (Place < 9 ? "Classic0" : "Classic") + std::to_string(Place + 1) + ".save"; }
}
