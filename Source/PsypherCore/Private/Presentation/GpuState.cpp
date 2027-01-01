#include "Presentation/GpuState.h"

namespace Psypher::Presentation
{
	FBlendState BlendForMode(int32 Mode)
	{
		constexpr FBlendEquation Over = {EBlendFactor::SourceAlpha, EBlendFunction::Add, EBlendFactor::OneMinusSourceAlpha};
		constexpr FBlendEquation OverByDestination = {
			EBlendFactor::DestinationAlpha, EBlendFunction::Add, EBlendFactor::OneMinusDestinationAlpha};
		FBlendState State;
		State.Enabled = true;
		switch (Mode)
		{
		case 0:
		case 6:
			State.Colour = Over;
			State.Alpha = Over;
			break;
		case 1:
			State.Colour = {EBlendFactor::SourceAlpha, EBlendFunction::Add, EBlendFactor::One};
			State.Alpha = Over;
			break;
		case 2:
			State.Colour = {EBlendFactor::SourceAlpha, EBlendFunction::ReverseSubtract, EBlendFactor::One};
			State.Alpha = {EBlendFactor::SourceAlpha, EBlendFunction::ReverseSubtract, EBlendFactor::OneMinusSourceAlpha};
			break;
		case 3:
			State.Colour = OverByDestination;
			State.Alpha = OverByDestination;
			break;
		case 4:
			State.Colour = {EBlendFactor::DestinationAlpha, EBlendFunction::Add, EBlendFactor::One};
			State.Alpha = OverByDestination;
			break;
		case 5:
			State.Colour = {EBlendFactor::DestinationAlpha, EBlendFunction::ReverseSubtract, EBlendFactor::One};
			State.Alpha = {
				EBlendFactor::DestinationAlpha, EBlendFunction::ReverseSubtract, EBlendFactor::OneMinusDestinationAlpha};
			break;
		default:
			return State;
		}
		State.SeparateAlpha = true;
		return State;
	}

	FBlendState BlendForText(int32 Mode)
	{
		constexpr FBlendEquation Over = {EBlendFactor::SourceAlpha, EBlendFunction::Add, EBlendFactor::OneMinusSourceAlpha};
		FBlendState State;
		State.Enabled = true;
		switch (Mode)
		{
		case 0:
			State.Colour = Over;
			State.Alpha = Over;
			break;
		case 1:
		case 2:
			return BlendForMode(Mode);
		default:
			break;
		}
		return State;
	}

	FBlendState BlendForShape(int32 Mode)
	{
		FBlendState State;
		State.Enabled = true;
		if (Mode == 2)
		{
			// The colour subtracted as the framework's mode 2 does it, the alpha's equation the other way round.
			State = BlendForMode(2);
			State.Alpha.Function = EBlendFunction::Subtract;
		}
		else if (Mode == 0 || Mode == 1)
		{
			State = BlendForMode(Mode);
		}
		return State;
	}
}
