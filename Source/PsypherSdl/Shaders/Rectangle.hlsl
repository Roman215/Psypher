// The fills and copies (RectangleRules.ush) as SDL's GPU API draws them.

#include "SdlBindings.hlsli"

cbuffer FRectangleVertexConstants : register(b0, space1)
{
	float4 Rectangle;
	float4 SourceRectangle;
	float2 TargetSize;
};

SDL_PIXEL_TEXTURE(float4, Source, 0);

cbuffer FRectanglePixelConstants : register(b0, space3)
{
	float4 FillColour;
	float4 ToneCurves[16];
};

#include "RectangleRules.ush"
