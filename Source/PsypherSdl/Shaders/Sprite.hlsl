// The framework's sprite shaders (SpriteRules.ush) as SDL's GPU API draws them. A picture or mask a part is without is a white one, and
// what the pixels go through is told by the part's constants.

#include "SdlBindings.hlsli"

SDL_VERTEX_BUFFER(float4, Vertices, 0);

cbuffer FSpriteVertexConstants : register(b0, space1)
{
	float4 Transform0;
	float4 Transform1;
	float4 Transform2;
	float4 Transform3;
	float4 Weights;
	float4 MaterialColour;
	float4 MaskRectangle;
	float2 InverseTextureSize;
	uint FirstVertex;
};

SDL_PIXEL_TEXTURE(float4, Picture, 0);
SDL_PIXEL_TEXTURE(float4, Mask, 1);

cbuffer FSpritePixelConstants : register(b0, space3)
{
	float4 FogColour;
	float4 ColourMatrix[3];
	float4 ToneCurves[16];
	float GreyRate;
	uint Features;
};

#if POSES_2
#define POSES 2
#elif POSES_4
#define POSES 4
#else
#define POSES 1
#endif
#define TEXTURED 1
#define MASKED 1
#define FOG ((Features & 1) != 0)
#define COLOUR_MATRIX ((Features & 2) != 0)
#define GREY ((Features & 4) != 0)
#define TONE ((Features & 8) != 0)

#include "SpriteRules.ush"
