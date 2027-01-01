#pragma once

#include "CoreMinimal.h"
#include "Games/PictureShelf.h"
#include "Games/SceneResources.h"
#include "RendererInterface.h"
#include "RHIResources.h"

/**
 * The game's pictures on the GPU: each texture of a scene's picture sets uploaded once, in its own block format with its
 * mipmap levels, and found by the set and index a draw names. Uploaded from the game thread, read on the render thread.
 */
class PSYPHER_API FGameTextures final : public TSharedFromThis<FGameTextures, ESPMode::ThreadSafe>, public Psypher::IPictureShelf
{
public:
	virtual bool Upload(const Psypher::FScenePictures& Pictures) override;

	/** On the render thread: the texture, or none for a set or index past what was uploaded. */
	FRHITexture* Find(Psypher::Presentation::FTextureReference Reference) const;

	/** On the game thread, as is Upload. */
	virtual Psypher::Presentation::FTextureSize Size(Psypher::Presentation::FTextureReference Reference) const override { return Shelved.Size(Reference); }

	/** On the render thread: the picture last kept of a frame as it was drawn (none yet: null). */
	mutable TRefCountPtr<IPooledRenderTarget> Kept;

private:
	Psypher::FShelvedPictures Shelved;
	TArray<TArray<FTextureRHIRef>> Sets;
};
