#include "Rendering/BlendStates.h"

#include "RHIStaticStates.h"

FRHIBlendState* BlendStateOf(int32 Mode)
{
	switch (Mode)
	{
	case 0:
	case 6:
		return TStaticBlendState<CW_RGBA, BO_Add, BF_SourceAlpha, BF_InverseSourceAlpha, BO_Add, BF_SourceAlpha,
			BF_InverseSourceAlpha>::GetRHI();
	case 1:
		return TStaticBlendState<CW_RGBA, BO_Add, BF_SourceAlpha, BF_One, BO_Add, BF_SourceAlpha,
			BF_InverseSourceAlpha>::GetRHI();
	case 2:
		return TStaticBlendState<CW_RGBA, BO_ReverseSubtract, BF_SourceAlpha, BF_One, BO_ReverseSubtract, BF_SourceAlpha,
			BF_InverseSourceAlpha>::GetRHI();
	case 3:
		return TStaticBlendState<CW_RGBA, BO_Add, BF_DestAlpha, BF_InverseDestAlpha, BO_Add, BF_DestAlpha,
			BF_InverseDestAlpha>::GetRHI();
	case 4:
		return TStaticBlendState<CW_RGBA, BO_Add, BF_DestAlpha, BF_One, BO_Add, BF_DestAlpha,
			BF_InverseDestAlpha>::GetRHI();
	case 5:
		return TStaticBlendState<CW_RGBA, BO_ReverseSubtract, BF_DestAlpha, BF_One, BO_ReverseSubtract, BF_DestAlpha,
			BF_InverseDestAlpha>::GetRHI();
	default:
		// Any other mode leaves blending on with every factor zero.
		return TStaticBlendState<CW_RGBA, BO_Add, BF_Zero, BF_Zero, BO_Add, BF_Zero, BF_Zero>::GetRHI();
	}
}

FRHIBlendState* TextBlendState(int32 Mode)
{
	return BlendStateOf(0 <= Mode && Mode <= 2 ? Mode : INDEX_NONE);
}

FRHIBlendState* ShapeBlendState(int32 Mode)
{
	if (Mode == 2)
	{
		return TStaticBlendState<CW_RGBA, BO_ReverseSubtract, BF_SourceAlpha, BF_One, BO_Subtract, BF_SourceAlpha,
			BF_InverseSourceAlpha>::GetRHI();
	}
	return TextBlendState(Mode);
}
