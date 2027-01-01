// The framework's shaders for texts and shapes (MeshRules.ush) as SDL's GPU API draws them. A picture or mask a list is without is a
// white one.

#include "SdlBindings.hlsli"

SDL_VERTEX_BUFFER(float4, Vertices, 0);

cbuffer FMeshVertexConstants : register(b0, space1)
{
	float4 Transform0;
	float4 Transform1;
	float4 Transform2;
	float4 Transform3;
	float4 MaskRectangle;
	float2 TexelScale;
	uint FirstVertex;
};

SDL_PIXEL_TEXTURE(float4, Picture, 0);
SDL_PIXEL_TEXTURE(float4, Mask, 1);

cbuffer FMeshPixelConstants : register(b0, space3)
{
	float TextureAlpha;
};

#define TEXTURED 1
#define MASKED 1

#include "MeshRules.ush"
