#include "Simulation/Player/LogicalInputs.h"

#include "Formats/RefinedParameters.h"
#include "Simulation/Math/TableArctangent.h"

#include <cmath>
#include <limits>

namespace Psypher
{
	namespace
	{
		void CountUp(int32& Ticks)
		{
			if (Ticks != std::numeric_limits<int32>::max())
			{
				++Ticks;
			}
		}

		/** The bounds between the sectors, in degrees from the right toward down: right to down, down to left, left to
		 * up, up to right. */
		constexpr std::size_t SectorBounds[] = {6685, 6686, 6687, 6688};

		/** An input that says which way the pad, a stick or a menu points. */
		constexpr bool Points(std::size_t Input)
		{
			constexpr std::size_t LastPad = 0x12, FirstMenu = 0x1F, LastMenu = 0x28, LastWay = 0x4B;
			return (static_cast<std::size_t>(ELogicalInput::PadUp) <= Input && Input <= LastPad) || (FirstMenu <= Input && Input <= LastMenu)
				|| (static_cast<std::size_t>(ELogicalInput::Up) <= Input && Input <= LastWay)
				|| Input == static_cast<std::size_t>(ELogicalInput::MapGlance);
		}
	}

	void FLogicalInput::Advance(bool bPolledHeld, float PolledValue)
	{
		bWasHeld = bHeld;
		PreviousValue = Value;
		bHeld = false;
		Value = 0.0f;
		if (!bDisabled)
		{
			bHeld = bPolledHeld;
			Value = PolledValue;
			if (bHeld)
			{
				if (!bWasHeld)
				{
					LastReleasedTicks = ReleasedTicks;
				}
				ReleasedTicks = 0;
				CountUp(HeldTicks);
				CountUp(HeldRun);
				return;
			}
		}
		if (bWasHeld)
		{
			LastHeldTicks = HeldTicks;
		}
		HeldTicks = 0;
		HeldRun = 0;
		bSuppressed = false;
		CountUp(ReleasedTicks);
	}

	void FLogicalInputs::Advance(const FHeld& Held)
	{
		const auto Is = [&](ELogicalInput Input) { return Held.test(static_cast<std::size_t>(Input)) ? 1.0f : 0.0f; };
		std::array<FPolledInput, Count> Polled;
		for (std::size_t Index = 0; Index < Count; ++Index)
		{
			Polled[Index].bHeld = Held.test(Index);
			Polled[Index].Value = Polled[Index].bHeld ? 1.0f : 0.0f;
		}
		Advance(Polled, {Is(ELogicalInput::Right) - Is(ELogicalInput::Left), Is(ELogicalInput::Down) - Is(ELogicalInput::Up)});
	}

	void FLogicalInputs::Advance(const std::array<FPolledInput, Count>& Polled, std::array<float, 2> Pushed,
		std::array<float, 2> RightPushed)
	{
		RightVector = RightPushed;
		for (std::size_t Index = 0; Index < Count; ++Index)
		{
			const bool bDropped = Dropped.test(Index) && Polled[Index].bHeld;
			Dropped.set(Index, bDropped);
			Inputs[Index].Advance(Polled[Index].bHeld && !bDropped, bDropped ? 0.0f : Polled[Index].Value);
			Inputs[Index].Facing = Polled[Index].Facing;
			Inputs[Index].Rank = Polled[Index].Rank;
		}
		PushVector = Pushed;
		const auto [X, Y] = Pushed;
		const float Length = std::sqrt(X * X + Y * Y);
		DirectionVector = {};
		if (std::numeric_limits<float>::epsilon() <= Length)
		{
			const float Inverse = 1.0f / Length;
			DirectionVector = {X * Inverse, Y * Inverse};
		}
		KeepOneWay(ELogicalInput::Left, ELogicalInput::Right);
		KeepOneWay(ELogicalInput::Up, ELogicalInput::Down);
	}

	void FLogicalInputs::KeepOneWay(ELogicalInput First, ELogicalInput Second)
	{
		const int32 FirstRun = (*this)[First].HeldRun, SecondRun = (*this)[Second].HeldRun;
		if (0 < FirstRun && 0 < SecondRun)
		{
			LetGo(FirstRun < SecondRun ? Second : First);
		}
	}

	void FLogicalInputs::DropPresses(int32 Within)
	{
		for (std::size_t Index = 0; Index < Count; ++Index)
		{
			FLogicalInput& Record = Inputs[Index];
			// What went down only now was pressed for what comes after, and counts.
			if (Record.bHeld && 1 < Record.HeldTicks && Record.HeldTicks <= Within && !Points(Index))
			{
				// Neither held any more nor let go just now.
				Record.bHeld = Record.bWasHeld = false;
				Record.HeldTicks = Record.HeldRun = 0;
				Record.Value = 0.0f;
				Dropped.set(Index);
			}
		}
		DroppedWithin = Within;
	}

	void FLogicalInputs::LetGo(ELogicalInput Input)
	{
		FLogicalInput& Record = Inputs[static_cast<uint8>(Input)];
		Record.bHeld = false;
		Record.HeldTicks = 0;
		Record.Value = 0.0f;
	}

	EInputSector FLogicalInputs::Sector(const FRefinedParameters& Parameters) const
	{
		const auto [X, Y] = DirectionVector;
		const float Length = std::sqrt(X * X + Y * Y);
		if (Length < 0.3f)
		{
			return EInputSector::None;
		}
		const float Inverse = 1.0f / Length;
		const uint16 Angle = static_cast<uint16>(Simulation::TableArctangent(Inverse * Y, Inverse * X));
		const auto Bound = [&](std::size_t Index) { return (Parameters.Int(SectorBounds[Index]) << 16) / 360; };
		if (Angle < Bound(0))
		{
			return EInputSector::Right;
		}
		if (Angle < Bound(1))
		{
			return EInputSector::Down;
		}
		if (Angle < Bound(2))
		{
			return EInputSector::Left;
		}
		return Angle < Bound(3) ? EInputSector::Up : EInputSector::Right;
	}
}
