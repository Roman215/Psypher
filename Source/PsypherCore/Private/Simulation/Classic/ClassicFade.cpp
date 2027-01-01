#include "Simulation/Classic/ClassicFade.h"

#include "Simulation/Math/SingleFloat.h"

namespace Psypher::Simulation
{
	namespace
	{
		uint8 Cut(float Value) { return static_cast<uint8>(TruncateToInt32(Value)); }
	}

	void FClassicFade::To(const std::array<uint8, 4>& Colour, int32 Steps)
	{
		for (std::size_t I = 0; I < 4; ++I)
		{
			Now[I] = Cut(static_cast<float>(From[I]) + Part * static_cast<float>(Goal[I] - From[I]));
		}
		const bool bUnseen = Now[3] == 0 && Colour[3] == 0;
		if (Steps < 1 || Now == Colour || bUnseen)
		{
			Now = Goal = From = Colour;
			Part = 1.0f;
			Length = 0;
			return;
		}
		From = Now;
		Goal = Colour;
		Part = 0.0f;
		Length = Steps;
	}

	void FClassicFade::Step(bool bHeld)
	{
		const float Rest = 1.0f - Part;
		for (std::size_t I = 0; I < 4; ++I)
		{
			Now[I] = Cut(Part * static_cast<float>(Goal[I]) + Rest * static_cast<float>(From[I]));
		}
		if (bHeld) { return; }
		Part = Length != 0 ? 1.0f / static_cast<float>(Length) + Part : 1.0f;
		if (1.0f <= Part) { Part = 1.0f; }
	}
}
