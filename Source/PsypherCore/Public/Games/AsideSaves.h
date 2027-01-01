#pragma once

#include "Foundation/Result.h"
#include "Foundation/WholeFiles.h"
#include "Simulation/Story/SaveDate.h"
#include "Simulation/Story/SavedGame.h"

#include <algorithm>
#include <array>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace Psypher
{
	/**
	 * A mode's games that lie apart from the places the player saves to: the one saved at once, and the last few that were saved on
	 * their own. Each is a file of its own, a byte that tells where it goes on and the game.
	 */
	template <typename TGame>
	class TAsideSaves
	{
	public:
		/** As many as are saved on their own; the one saved at once comes behind them. */
		static constexpr int32 OnTheirOwn = 5, AtOnce = OnTheirOwn, Count = OnTheirOwn + 1;

		struct FHeld
		{
			std::unique_ptr<TGame> Game;
			uint8 Where = 0;
			/** The order they were saved in since the program began (0: before). */
			uint32 Turn = 0;
		};

		/** Those in a folder, read; the names of the mode's files begin with its own. */
		TAsideSaves(std::filesystem::path InFolder, std::string InPrefix) : Folder(std::move(InFolder)), Prefix(std::move(InPrefix))
		{
			for (int32 Which = 0; Which < Count; ++Which)
			{
				const auto Bytes = ReadWholeFile(FileOf(Which));
				if (!Bytes || !Bytes->has_value() || (*Bytes)->empty()) { continue; }
				auto Game = TGame::Read(std::span<const uint8>(**Bytes).subspan(1));
				if (Game) { Held[static_cast<std::size_t>(Which)] = {std::move(*Game), (*Bytes)->front()}; }
			}
		}

		/** A file's bytes are those of such a game. */
		static bool Reads(std::span<const uint8> Bytes) { return !Bytes.empty() && static_cast<bool>(TGame::Read(Bytes.subspan(1))); }
		static std::string NameOf(const std::string& Prefix, int32 Which)
		{
			return Prefix + (Which == AtOnce ? std::string("Quick") : "Auto" + std::to_string(Which + 1)) + ".save";
		}

		const FHeld& At(int32 Which) const { return Held[static_cast<std::size_t>(Which)]; }

		/** A game saved as of now; why not, when it could not be: what was saved there before is then there still. */
		std::optional<FError> Save(int32 Which, const TGame& Game, uint8 Where, const FSaveDate& Now)
		{
			auto Kept = std::make_unique<TGame>(Game);
			Kept->Saved = Now;
			std::vector<uint8> Bytes = Kept->Write();
			Bytes.insert(Bytes.begin(), Where);
			if (auto Failed = ReplaceWholeFile(FileOf(Which), Bytes)) { return Failed; }
			Held[static_cast<std::size_t>(Which)] = {std::move(Kept), Where, ++Turns};
			return std::nullopt;
		}
		/** One saved on its own: in the place of the oldest; or, where no battle was won since the last of this play, in that one's. */
		std::optional<FError> SaveNext(const TGame& Game, uint8 Where, const FSaveDate& Now, bool bWon)
		{
			if (bWon || !Newest)
			{
				const auto Age = [](const FHeld& Of) { return std::pair(Of.Turn, Of.Game != nullptr ? Of.Game->Saved : FSaveDate{}); };
				Newest = static_cast<int32>(std::ranges::min_element(Held.begin(), Held.begin() + OnTheirOwn, {}, Age) - Held.begin());
			}
			return Save(*Newest, Game, Where, Now);
		}
		/** The last one saved on its own stays, whatever is saved next: another game is in play from now on, or the same as it once stood; or
		 * it is a chapter's beginning. */
		void LastStays() { Newest.reset(); }

		/** What there is to go on with, the game saved last first: these, and the last of those in the places. */
		template <typename TPlaces>
		std::vector<TSavedGame<TGame>> Latest(const TPlaces& Places) const
		{
			std::vector<TSavedGame<TGame>> Found;
			for (int32 Which = 0; Which < Count; ++Which)
			{
				if (At(Which).Game != nullptr) { Found.push_back({Which == AtOnce ? ESavedAs::AtOnce : ESavedAs::OnItsOwn, Which, At(Which).Game.get()}); }
			}
			std::ranges::sort(Found, std::ranges::greater{}, [this](const TSavedGame<TGame>& Of) { return std::pair(Of.Game->Saved, At(Of.Number).Turn); });
			TSavedGame<TGame> Last;
			for (int32 Place = 0; Place < TPlaces::Places; ++Place)
			{
				const TGame* const Game = Places.At(Place);
				const auto Age = [](const TGame& Of) { return std::pair(Of.Saved, Of.Order); };
				if (Game != nullptr && (Last.Game == nullptr || Age(*Last.Game) < Age(*Game))) { Last = {ESavedAs::InPlace, Place, Game}; }
			}
			if (Last.Game != nullptr)
			{
				Found.insert(std::ranges::find_if(Found, [&Last](const TSavedGame<TGame>& Of) { return Of.Game->Saved < Last.Game->Saved; }), Last);
			}
			return Found;
		}

	private:
		std::filesystem::path FileOf(int32 Which) const { return Folder / NameOf(Prefix, Which); }

		std::filesystem::path Folder;
		std::string Prefix;
		std::array<FHeld, Count> Held;
		uint32 Turns = 0;
		/** The last one saved on its own of the game in play. */
		std::optional<int32> Newest;
	};
}
