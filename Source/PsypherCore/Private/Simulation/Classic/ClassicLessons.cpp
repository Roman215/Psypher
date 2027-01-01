#include "Simulation/Classic/ClassicLessons.h"

namespace Psypher::Simulation
{
	namespace
	{
		constexpr uint8 MostCounted = 0xFF;

		template <std::size_t Count>
		void CountOn(std::array<uint8, Count>& Of, int32 Number, int32 By)
		{
			if (Number < 0 || Count <= static_cast<std::size_t>(Number)) { return; }
			uint8& Counted = Of[static_cast<std::size_t>(Number)];
			if (0 < By && Counted != MostCounted) { ++Counted; }
			if (By < 0 && Counted != 0) { --Counted; }
		}
	}

	void FClassicHolds::HoldBack(int32 Number) { CountOn(Held, Number, 1); }

	void FClassicHolds::LetGo(int32 Number) { CountOn(Held, Number, -1); }

	void FClassicLessons::Took(const FClassicActor& Thing)
	{
		if (Dropped != nullptr && Dropped != &Thing) { return; }
		Dropped = nullptr;
		Pass(ClassicLesson::TakesUp);
		Pass(ClassicLesson::TakesThing);
	}

	void FClassicLessons::BarPiece(int32 Number) { CountOn(Pieces, Number, 1); }

	void FClassicLessons::FreePiece(int32 Number) { CountOn(Pieces, Number, -1); }

	void FClassicLessons::FreeOnlyPhials(int32 Number)
	{
		if (!Phials.any()) { Phials.set(); }
		if (0 <= Number && static_cast<std::size_t>(Number) < Phials.size()) { Phials.reset(static_cast<std::size_t>(Number)); }
	}

	void FClassicLessons::FreeOnly(uint16 Item)
	{
		if (!Things.any()) { Things.set(); }
		if (Item < Things.size()) { Things.reset(Item); }
	}

	bool FClassicLessons::IsBarred(const FClassicCarried& What) const
	{
		if (What.IsPhial()) { return IsPhialBarred(What.MixesBy()); }
		return What.Item < Things.size() && Things[What.Item];
	}
}
