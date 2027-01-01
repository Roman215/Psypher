#pragma once

#include "Games/PictureShelf.h"
#include "Kit/Gpu/GpuResource.h"

#include <vector>

namespace Psypher::Sdl
{
	/** The game's pictures on the GPU: each texture of a scene's picture sets uploaded once, in its own block format where the GPU reads
	 * that, and found by the set and index a draw names. */
	class FGamePictures final : public IPictureShelf
	{
	public:
		/** The device outlasts it. */
		explicit FGamePictures(SDL_GPUDevice* InDevice) : Device(InDevice) {}

		virtual bool Upload(const FScenePictures& Pictures) override;
		virtual Presentation::FTextureSize Size(Presentation::FTextureReference Reference) const override { return Shelved.Size(Reference); }

		/** Null for a set or index past what was uploaded. */
		SDL_GPUTexture* Find(Presentation::FTextureReference Reference) const;

		/** The picture last kept of a frame as it was drawn (none yet: empty), and its size. */
		SdlKit::FGpuTexture Kept;
		int KeptWidth = 0, KeptHeight = 0;

	private:
		SDL_GPUDevice* Device;
		FShelvedPictures Shelved;
		std::vector<std::vector<SdlKit::FGpuTexture>> Sets;
	};
}
