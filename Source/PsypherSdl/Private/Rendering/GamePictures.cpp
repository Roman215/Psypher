#include "Rendering/GamePictures.h"

#include "Formats/BlockPixels.h"
#include "Games/SceneResources.h"
#include "Kit/Gpu/GpuTextures.h"

#include <SDL3/SDL_log.h>

#include <span>

namespace Psypher::Sdl
{
	namespace
	{
		SDL_GPUTextureFormat FormatOf(ETextureFormat Format)
		{
			switch (Format)
			{
			case ETextureFormat::Bc1: return SDL_GPU_TEXTUREFORMAT_BC1_RGBA_UNORM;
			case ETextureFormat::Bc2: return SDL_GPU_TEXTUREFORMAT_BC2_RGBA_UNORM;
			case ETextureFormat::Bc3: return SDL_GPU_TEXTUREFORMAT_BC3_RGBA_UNORM;
			default: return SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
			}
		}

		SdlKit::FGpuTexture MakePicture(SDL_GPUDevice* Device, SDL_GPUCopyPass* Copy, const FTexture& Given)
		{
			const FTexture& Texture = Given.Instead ? *Given.Instead : Given;
			const int Width = static_cast<int>(Texture.Width), Height = static_cast<int>(Texture.Height);
			// The framework's samplers take no mipmap filter: the first level alone is ever read.
			if (Texture.Levels.empty() || Width <= 0 || Height <= 0)
			{
				return {};
			}
			const uint32 Element = ElementPixels(Texture.Format);
			const uint32 Across = LevelElements(Texture.Format, Texture.Width, 0), Down = LevelElements(Texture.Format, Texture.Height, 0);
			const std::vector<uint8>& Bytes = Texture.Levels.front();
			const SDL_GPUTextureFormat Format = FormatOf(Texture.Format);
			if (Bytes.size() < static_cast<std::size_t>(Across) * Down * ElementBytes(Texture.Format))
			{
				return {};
			}
			if (!SDL_GPUTextureSupportsFormat(Device, Format, SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREUSAGE_SAMPLER))
			{
				const std::vector<uint8> Plain = PlainPixels(Texture);
				return SdlKit::MakeFilledTexture(Device, Copy, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, Width, Height, std::as_bytes(std::span(Plain)));
			}
			SdlKit::FGpuTexture Made = SdlKit::MakeTexture(Device, Format, Width, Height, SDL_GPU_TEXTUREUSAGE_SAMPLER);
			const SdlKit::FGpuTransferBuffer Transfer = Made ? SdlKit::MakeFilledTransfer(Device, std::as_bytes(std::span(Bytes))) : SdlKit::FGpuTransferBuffer();
			if (!Transfer)
			{
				return {};
			}
			SDL_GPUTextureTransferInfo From{};
			From.transfer_buffer = Transfer.Get();
			// Whole blocks, also where the picture ends within one.
			From.pixels_per_row = Across * Element;
			From.rows_per_layer = Down * Element;
			SDL_GPUTextureRegion Whole{};
			Whole.texture = Made.Get();
			Whole.w = Texture.Width;
			Whole.h = Texture.Height;
			Whole.d = 1;
			SDL_UploadToGPUTexture(Copy, &From, &Whole, false);
			return Made;
		}
	}

	bool FGamePictures::Upload(const FScenePictures& Pictures)
	{
		bool bReplaced = false;
		const std::vector<std::size_t> New = Shelved.Take(Pictures, bReplaced);
		if (New.empty())
		{
			return bReplaced;
		}
		SDL_GPUCommandBuffer* const Commands = SDL_AcquireGPUCommandBuffer(Device);
		if (Commands == nullptr)
		{
			SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "The GPU takes no pictures: %s", SDL_GetError());
			return bReplaced;
		}
		SDL_GPUCopyPass* const Copy = SDL_BeginGPUCopyPass(Commands);
		for (const std::size_t Set : New)
		{
			if (Sets.size() <= Set)
			{
				Sets.resize(Set + 1);
			}
			Sets[Set].clear();
			for (const FTexture& Texture : Pictures.Sets[Set])
			{
				Sets[Set].push_back(MakePicture(Device, Copy, Texture));
				if (!Sets[Set].back())
				{
					SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "The picture %s cannot be drawn with: %s", Pictures.Paths[Set].c_str(), SDL_GetError());
				}
			}
		}
		SDL_EndGPUCopyPass(Copy);
		SDL_SubmitGPUCommandBuffer(Commands);
		return bReplaced;
	}

	SDL_GPUTexture* FGamePictures::Find(Presentation::FTextureReference Reference) const
	{
		if (Sets.size() <= Reference.Set || Reference.Index < 0 || Sets[Reference.Set].size() <= static_cast<std::size_t>(Reference.Index))
		{
			return nullptr;
		}
		return Sets[Reference.Set][static_cast<std::size_t>(Reference.Index)].Get();
	}
}
