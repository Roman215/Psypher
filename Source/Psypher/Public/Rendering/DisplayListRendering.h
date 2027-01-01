#pragma once

#include "CoreMinimal.h"
#include "Presentation/FramePlan.h"
#include "RenderGraphResources.h"

#include <memory>

class FGameTextures;

/** A frame's plan as the engine draws it. It owns everything it draws from, so the frame it came from may go. */
class PSYPHER_API FPreparedDisplayFrame
{
public:
	/** Its art read by the display's own pixels, crisper than the original's sampler has it, or as the original does. */
	FPreparedDisplayFrame(std::shared_ptr<const Psypher::Presentation::FFramePlan> InPlan, bool bInSharpArt)
		: Plan(MoveTemp(InPlan)), bSharpArt(bInSharpArt) {}

	/** The frame's plan made, by the sizes of the pictures there are. */
	static FPreparedDisplayFrame Prepare(const Psypher::Presentation::FDisplayFrame& Frame, const FGameTextures& Textures);

	void SetSharpArt(bool bSharp) { bSharpArt = bSharp; }

	/** The game's screen as large as a window holds it, in its middle. */
	FIntRect PlaceIn(FIntPoint Window) const;

	/** Items the renderer does not draw, counted by the frame. */
	int32 UndrawnItems() const { return Plan->Undrawn; }

	/**
	 * Draws the frame into Output's Viewport, the game's screen scaled to it: cleared to black first, then each view's
	 * clear and items in order. What of the screen nothing is shown in stays black.
	 */
	void AddPasses(FRDGBuilder& GraphBuilder, const FGameTextures& Textures, FRDGTextureRef Output, const FIntRect& Viewport) const;

private:
	std::shared_ptr<const Psypher::Presentation::FFramePlan> Plan;
	bool bSharpArt = false;
};
