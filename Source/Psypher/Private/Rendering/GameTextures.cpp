#include "Rendering/GameTextures.h"

#include "RHICommandList.h"
#include "RHITextureInitializer.h"
#include "RenderingThread.h"

namespace
{
	EPixelFormat PixelFormatOf(Psypher::ETextureFormat Format)
	{
		switch (Format)
		{
		case Psypher::ETextureFormat::Bc1: return PF_DXT1;
		case Psypher::ETextureFormat::Bc2: return PF_DXT3;
		case Psypher::ETextureFormat::Bc3: return PF_DXT5;
		default: return PF_R8G8B8A8;
		}
	}

	FTextureRHIRef CreateTexture(FRHICommandListBase& RHICmdList, const Psypher::FTexture& Given)
	{
		const Psypher::FTexture& Texture = Given.Instead ? *Given.Instead : Given;
		// The framework's samplers take no mipmap filter: the GPU reads a texture's first level however small it is
		// drawn, so the smaller levels the pictures carry are never seen.
		const int32 Levels = 1;
		const FRHITextureCreateDesc Desc = FRHITextureCreateDesc::Create2D(TEXT("GamePicture"),
			FIntPoint(static_cast<int32>(Texture.Width), static_cast<int32>(Texture.Height)), PixelFormatOf(Texture.Format))
			.SetNumMips(static_cast<uint8>(Levels))
			.SetFlags(ETextureCreateFlags::ShaderResource)
			.SetInitialState(ERHIAccess::SRVMask)
			.SetInitActionInitializer();
		FRHITextureInitializer Initializer = RHICmdList.CreateTextureInitializer(Desc);
		for (int32 Level = 0; Level < Levels && Level < static_cast<int32>(Texture.Levels.size()); ++Level)
		{
			const FRHITextureSubresourceInitializer Mip = Initializer.GetTexture2DSubresource(Level);
			const uint32 Across = Psypher::LevelElements(Texture.Format, Texture.Width, static_cast<uint32>(Level));
			const uint32 Down = Psypher::LevelElements(Texture.Format, Texture.Height, static_cast<uint32>(Level));
			const uint32 RowBytes = Across * Psypher::ElementBytes(Texture.Format);
			const std::vector<Psypher::uint8>& Bytes = Texture.Levels[static_cast<std::size_t>(Level)];
			for (uint32 Row = 0; Row < Down && (Row + 1) * RowBytes <= Bytes.size(); ++Row)
			{
				FMemory::Memcpy(static_cast<uint8*>(Mip.Data) + Row * Mip.Stride, Bytes.data() + Row * RowBytes, RowBytes);
			}
		}
		return Initializer.Finalize();
	}
}

bool FGameTextures::Upload(const Psypher::FScenePictures& Pictures)
{
	bool bReplaced = false;
	for (const std::size_t Index : Shelved.Take(Pictures, bReplaced))
	{
		const int32 Set = static_cast<int32>(Index);
		ENQUEUE_RENDER_COMMAND(UploadGamePictures)(
			[Self = AsShared(), Set, Textures = Pictures.Sets[Index]](FRHICommandListImmediate& RHICmdList)
			{
				if (!Self->Sets.IsValidIndex(Set))
				{
					Self->Sets.SetNum(Set + 1);
				}
				TArray<FTextureRHIRef>& Uploaded = Self->Sets[Set];
				Uploaded.Reset();
				for (const Psypher::FTexture& Texture : Textures)
				{
					Uploaded.Add(CreateTexture(RHICmdList, Texture));
				}
			});
	}
	return bReplaced;
}

FRHITexture* FGameTextures::Find(Psypher::Presentation::FTextureReference Reference) const
{
	if (!Sets.IsValidIndex(static_cast<int32>(Reference.Set)) || !Sets[Reference.Set].IsValidIndex(Reference.Index))
	{
		return nullptr;
	}
	return Sets[Reference.Set][Reference.Index];
}
