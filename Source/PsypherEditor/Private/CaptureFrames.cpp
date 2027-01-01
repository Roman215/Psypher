#include "CaptureFrames.h"

#include "Engine/TextureRenderTarget2D.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "RenderingThread.h"
#include "TextureResource.h"

const Psypher::FFoundRelease* CaptureFrames::ChooseRelease(const std::vector<Psypher::FFoundRelease>& Releases, const FString& Wanted)
{
	return Psypher::FindNamed(Releases, TCHAR_TO_UTF8(*Wanted));
}

Psypher::FPlayersMods CaptureFrames::ReadMods(const FString& Params)
{
	FString Mods = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("CapturedMods"));
	FParse::Value(*Params, TEXT("Mods="), Mods);
	const FString Exports = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("CapturedExports"));
	return Psypher::FPlayersMods(std::filesystem::path(*FPaths::ConvertRelativePathToFull(Mods)),
		std::filesystem::path(*FPaths::ConvertRelativePathToFull(Exports)),
		[](const std::string& What) { UE_LOG(LogTemp, Error, TEXT("Mods: %s"), UTF8_TO_TCHAR(What.c_str())); });
}

Psypher::ELanguage CaptureFrames::ReadLanguage(const FString& Params, const Psypher::FFoundRelease& Release)
{
	FString Language;
	FParse::Value(*Params, TEXT("Language="), Language);
	return Psypher::LanguageToPlay(Release, std::nullopt, TCHAR_TO_UTF8(*Language));
}

void CaptureFrames::ReadInterface(const FString& Params, Psypher::FPortOptions& Into)
{
	if (FString Style; FParse::Value(*Params, TEXT("Style="), Style))
	{
		Into.Style = Style == TEXT("classic") ? Psypher::EStylePreset::Classic : Psypher::EStylePreset::Refined;
	}
	if (FString Buttons; FParse::Value(*Params, TEXT("Buttons="), Buttons))
	{
		Into.ButtonStyle = Buttons == TEXT("keyboard") ? Psypher::EButtonStyle::Keyboard
			: Buttons == TEXT("nintendo") ? Psypher::EButtonStyle::Nintendo : Psypher::EButtonStyle::Xbox;
	}
	if (FParse::Param(*Params, TEXT("CircleTakes"))) { Into.CrossTakes = false; }
	int32 HudArea = 0;
	FParse::Value(*Params, TEXT("HudArea="), HudArea);
	Into.HudArea = static_cast<Psypher::EHudArea>(FMath::Clamp(HudArea, 0, static_cast<int32>(Psypher::EHudArea::Count) - 1));
}

TArray<FColor> CaptureFrames::Draw(UTextureRenderTarget2D& Target, FPreparedDisplayFrame Prepared,
	const TSharedRef<FGameTextures, ESPMode::ThreadSafe>& Textures)
{
	FTextureRenderTargetResource* Resource = Target.GameThread_GetRenderTargetResource();
	const FIntPoint Size(Target.SizeX, Target.SizeY);
	ENQUEUE_RENDER_COMMAND(CaptureStageFrame)(
		[Resource, Size, Textures, Frame = MoveTemp(Prepared)](FRHICommandListImmediate& RHICmdList)
		{
			FRDGBuilder GraphBuilder(RHICmdList);
			FRDGTextureRef Output = RegisterExternalTexture(GraphBuilder, Resource->GetRenderTargetTexture(), TEXT("Capture"));
			const FIntRect Placed = Frame.PlaceIn(Size);
			if (Placed.Size() != Size)
			{
				AddClearRenderTargetPass(GraphBuilder, Output, FLinearColor::Black);
			}
			Frame.AddPasses(GraphBuilder, *Textures, Output, Placed);
			GraphBuilder.Execute();
		});
	FlushRenderingCommands();
	TArray<FColor> Pixels;
	Resource->ReadPixels(Pixels);
	for (FColor& Pixel : Pixels)
	{
		Pixel.A = 255;
	}
	return Pixels;
}

bool CaptureFrames::Write(const TArray<FColor>& Pixels, const FIntPoint& Size, const FString& Folder, int32 Number)
{
	TArray64<uint8> Png;
	FImageUtils::PNGCompressImageArray(Size.X, Size.Y, Pixels, Png);
	return FFileHelper::SaveArrayToFile(Png, *FPaths::Combine(Folder, FString::Printf(TEXT("frame-%05d.png"), Number)));
}
