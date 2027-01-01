#pragma once

#include "Simulation/Interface/ArtworksScreen.h"
#include "Simulation/Interface/BookReading.h"
#include "Simulation/Interface/InterfaceScreen.h"

#include <array>
#include <memory>
#include <optional>
#include <vector>

namespace Psypher
{
	struct FInventoryProgress;

	/**
	 * The shelf of the books she has found, in five kinds: it moves until the kind's place stands in the middle, and the book
	 * chosen steps out of it. One taken is read; the last kind is the game's artworks. Gone to from the attic and from the
	 * last battles behind the dark, out of a book's pause menu behind leaves of hers.
	 */
	class PSYPHERCORE_API FBookshelfScreen final : public FInterfaceScreen
	{
	public:
		static constexpr int32 Places = 163;
		/** A kind of books: its places, how many stand in a row, and how many are gone past with one step up or down. */
		struct FKind
		{
			int32 First, Last, Row;
		};
		static constexpr std::array<FKind, 5> Kinds{{{0, 5, 10}, {6, 31, 9}, {32, 54, 12}, {102, 161, 20}, {162, 162, 10}}};

		struct FOpening
		{
			/** The book it opens at (none: the first there is). */
			std::optional<int32> Place;
			/** Nothing else is to be heard once it closes. */
			bool bToSilence = false;
		};
		explicit FBookshelfScreen(const FOpening& InOpening) : Opened(InOpening) { Open(); }

		/** Whether a book is there, and has not been read since its last page was found. */
		static bool IsThere(const FInventoryProgress& Progress, int32 Place);
		static bool IsNew(const FInventoryProgress& Progress, int32 Place);
		/** Its script in the shelf's list: the one with as many pages of it as are found. */
		static int32 EntryOf(const FInventoryProgress& Progress, int32 Place);

		/** It waits for its sheet to be read; with that, its places are known. */
		bool WantsSheet() const { return !bSheet; }
		void SetSheet(const FSpriteAnimationSet* Set);

		int32 Kind() const { return Category; }
		int32 Chosen() const { return Place; }
		/** The book that has stepped out of the shelf (none: it still moves, or there is none). */
		std::optional<int32> StandsOut() const { return Out; }
		/** The point of the shelf that stands in the middle; and where a place's book stands on it. */
		const std::array<float, 2>& Middle() const { return At; }
		std::array<float, 2> PlaceOf(int32 Index) const { return Corners[static_cast<std::size_t>(Index)]; }
		bool Shown() const { return bShown; }
		/** It covers the menu it was opened from. */
		bool CoversMenu() const { return bCovers; }

		/** What names the books is put away while one is read. */
		bool Reads() const { return bReads; }
		enum class EButtons : uint8 { None, Shelf, Book, Artworks };
		EButtons Buttons() const;
		FBookReading* Reading() const { return Book.get(); }
		FArtworksScreen* Artworks() const { return Pictures.get(); }

	protected:
		void WhileOpening(FScreenFrame& Frame) override;
		void WhileRunning(FScreenFrame& Frame) override;
		void WhileClosing(FScreenFrame& Frame) override;
		void Carry(FScreenFrame& Frame) override;
		void FinishPictures() override;

	private:
		enum EStep : uint16 { Chooses = 0, Asks = 1, ReadsBook = 2, SeesArtworks = 3 };

		void Choose(FScreenFrame& Frame);
		void Read(FScreenFrame& Frame);
		void See(FScreenFrame& Frame);
		/** To the book so many places on or back, past empty ones; one place on goes round from either end. */
		bool Pass(const FInventoryProgress& Progress, int32 Ways, int32 By);
		void ToKind(const FInventoryProgress& Progress, int32 InKind);
		/** The kind's middle aimed at; and come nearer to, the book chosen stepping out once it stands there. */
		void Aim(const FScreenFrame& Frame);
		void Move(const FScreenFrame& Frame);
		void StepOut(const FInventoryProgress& Progress);
		const FKind& Books() const { return Kinds[static_cast<std::size_t>(Category)]; }

		FOpening Opened;
		bool bSheet = false, bOwnMusic = false, bBehindLeaves = false;
		/** Where each place's book stands, and after them the middle of each kind. */
		std::array<std::array<float, 2>, Places + Kinds.size()> Corners{};
		int32 Category = 0, Place = 0;
		std::optional<int32> Out;
		std::array<float, 2> At{}, To{};
		float Time = 1.0f;
		bool bShown = false, bCovers = false, bReads = false;
		std::unique_ptr<FBookReading> Book;
		std::unique_ptr<FArtworksScreen> Pictures;
	};

	/**
	 * The page of a text she has just found or been given, over the stage it was found on, which shows through as it comes and
	 * goes.
	 */
	class PSYPHERCORE_API FTextPageScreen final : public FInterfaceScreen
	{
	public:
		explicit FTextPageScreen(int32 InEntry) : Entry(InEntry) { Open(); }

		FBookReading* Reading() const { return Book.get(); }
		/** The page lies over the stage, its gauges put away. */
		bool Shown() const { return bShown; }

	protected:
		void WhileOpening(FScreenFrame& Frame) override;
		void WhileRunning(FScreenFrame& Frame) override;
		void WhileClosing(FScreenFrame& Frame) override;
		void Carry(FScreenFrame& Frame) override;
		void FinishPictures() override;

	private:
		int32 Entry;
		bool bShown = false;
		std::unique_ptr<FBookReading> Book;
	};
}
