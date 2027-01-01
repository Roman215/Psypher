#pragma once

#include "CoreMinimal.h"
#include "Presentation/FramePlan.h"
#include "RenderGraphResources.h"

class FGameTextures;

/** The pictures of a frame that are no file's, for what is drawn from them (null: none yet). */
struct FDrawnPictures
{
	/** The picture a snapshot kept, what was drawn into the stage's target, and the screen as it stands. */
	FRDGTextureRef Kept = nullptr;
	FRDGTextureRef Stage = nullptr;
	FRDGTextureRef Screen = nullptr;
};

/** The parts drawn in order into a target's viewport, cut to the scissor; the texts' letters read as the original does, or sharper. */
void AddMeshPartsPass(FRDGBuilder& GraphBuilder, FRDGTextureRef Target, FRDGBufferSRVRef Vertices,
	const std::vector<Psypher::Presentation::FPlannedMesh>& Parts, const FIntRect& Viewport, const FIntRect& Scissor, const FGameTextures& Textures,
	const FDrawnPictures& Drawn, bool bSharpArt);
