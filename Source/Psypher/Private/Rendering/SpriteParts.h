#pragma once

#include "CoreMinimal.h"
#include "Presentation/FramePlan.h"
#include "RenderGraphResources.h"

class FGameTextures;

/** The parts drawn in order into a target's viewport, cut to the scissor; their art read as the original does, or sharper. */
void AddSpritePartsPass(FRDGBuilder& GraphBuilder, FRDGTextureRef Target, FRDGBufferSRVRef Vertices,
	const std::vector<Psypher::Presentation::FPlannedSprite>& Parts, const FIntRect& Viewport, const FIntRect& Scissor, const FGameTextures& Textures,
	bool bSharpArt);
