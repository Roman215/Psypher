#pragma once

#include "Simulation/Classic/ClassicActor.h"
#include "Simulation/Classic/ClassicItems.h"

#include <array>
#include <functional>
#include <optional>

namespace Psypher::Simulation
{
	class FClassicFlags;
	class FClassicPad;
	class FClassicWorld;

	/**
	 * The board on which she puts her bags in order: each lies there with the strip of its places, the first at the bottom. She
	 * picks a thing up, or a whole bag, and what she points at next changes places with it. A bag laid into another becomes a thing
	 * there and is a bag no more until it is opened again. Its drawings set its time.
	 */
	class PSYPHERCORE_API FClassicBagBoard
	{
	public:
		using FPoint = std::array<float, 2>;

		/** A place on it: a bag, and one of its places or the bag itself. */
		struct FAt
		{
			static constexpr int32 Itself = -1;

			std::size_t Bag = 0;
			int32 Place = Itself;

			friend bool operator==(const FAt&, const FAt&) = default;
		};
		/** What is drawn of a bag: the strip of its places, and itself beside it. */
		struct FRow
		{
			FClassicPicture Strip, Bag;
		};
		/** Whose bags they are, and what is asked of them. */
		struct FHers
		{
			FClassicBags& Bags;
			const FClassicPad& Pad;
			const FClassicFlags& Flags;
			FClassicWorld& World;
			/** What falls out of a bag, taken out of it already; and a thing that is a bag is opened. */
			std::function<void(const FClassicCarried&)> Falls;
			std::function<void(const FClassicCarried&)> Opens;
		};

		/** It comes with its next step, the open bag chosen on it. */
		void Open(const FClassicBags& Hers);
		void Step(const FHers& Of);

		/** Nothing of it is there; its bags are drawn; it lies open for her. */
		bool IsGone() const { return State == EState::Gone; }
		bool IsSeen() const { return bSeen; }
		bool IsOpen() const { return State == EState::Hears; }
		bool IsClosing() const { return State == EState::Closes; }
		const FAt& Chosen() const { return At; }
		/** What she has picked up (nothing: none). */
		const std::optional<FAt>& Picked() const { return Held; }
		const FRow& Row(std::size_t Bag) const { return Rows[Bag]; }
		/** Where a bag lies among so many, from the middle of the screen; and a place, so far to the right of it. */
		static FPoint PlaceOf(const FAt& Which, std::size_t Count);

	private:
		/** It comes, its strips are unrolled, she is heard, they are rolled up again. */
		enum class EState : uint8 { Gone, Comes, Hears, Closes };
		/** A strip, or a bag: it lies there, opens, is open, shuts, is shut again. */
		enum class ERolls : uint8 { Lies, Opens, IsOpen, Shuts, IsShut };
		/** What comes of it once its animation is over. */
		static ERolls GoesTo(ERolls Now) { return Now == ERolls::Opens ? ERolls::IsOpen : Now == ERolls::Shuts ? ERolls::IsShut : Now; }

		void Run(const FHers& Of, bool bDraws);
		void Hear(const FHers& Of);
		/** What she has picked up goes where she points now; laid on its own place again, a bag is opened. */
		void Lays(const FHers& Of, const FAt& What, bool bPlacesKept);
		/** The bag she points at stands open, the others shut. */
		void Turn(std::size_t Count);
		void Draw(const FHers& Of);
		/** The last place she may point at: the first free one, or any where each thing keeps its place. */
		static int32 LastPlace(const FClassicBag& Bag, bool bPlacesKept);

		EState State = EState::Gone;
		/** It has begun on what it does now. */
		bool bEntered = false;
		bool bSeen = false;
		int32 Clock = 0;
		FAt At;
		std::optional<FAt> Held;
		std::array<FRow, FClassicBags::Most> Rows;
		std::array<ERolls, FClassicBags::Most> Strips{}, Stands{};
	};
}
