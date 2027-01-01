#include "Shell/GraphicsStart.h"

#include "HAL/FileManager.h"
#include "HAL/PlatformFileManager.h"
#include "Misc/App.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Paths.h"
#include "Play/PlayersProfile.h"
#include "PsypherLog.h"
#include "RHI.h"
#include "Shell/ProgramSettings.h"

namespace
{
	/** The processor runs a few frames ahead of the graphics card at most: with so many drawn, the card is at work. */
	constexpr int32 FirstFrames = 120;

	/** The name it is kept under, and DirectX 11's. */
	constexpr const TCHAR* Setting = TEXT("GraphicsApi");
	constexpr const TCHAR* Eleven = TEXT("DirectX11");

	int32 Frames = 0;
	bool bNoted = false;

	/** The editor and the tools choose for themselves. */
	bool IsGame() { return !GIsEditor && !IsRunningCommandlet() && FApp::CanEverRender(); }

	FString NoteFile() { return FPaths::Combine(PlayersProfile(), TEXT("DirectX12IsStarting")); }

	void WriteNote()
	{
		const TUniquePtr<IFileHandle> Note(FPlatformFileManager::Get().GetPlatformFile().OpenWrite(*NoteFile()));
		if (Note.IsValid())
		{
			// To the disk itself: the power may be cut before Windows gets to it.
			Note->Flush(true);
			bNoted = true;
		}
	}

	void DeleteNote()
	{
		IFileManager::Get().Delete(*NoteFile(), false, false, true);
		bNoted = false;
	}
}

void GraphicsStart::Choose()
{
	if (!IsGame())
	{
		return;
	}
	if (IFileManager::Get().FileExists(*NoteFile()))
	{
		UE_LOG(LogPsypher, Warning, TEXT("The last start with DirectX 12 never got through its first frames: DirectX 11 is taken from now on (Options, Language and Window, Graphics API)"));
		Keep(Psypher::EGraphicsApi::DirectX11);
		DeleteNote();
	}
	// The engine's own words for it, told anew at each start.
	GConfig->SetString(TEXT("D3DRHIPreference"), TEXT("PreferredRHI"), Chosen() == Psypher::EGraphicsApi::DirectX11 ? TEXT("dx11") : TEXT("dx12"), GGameUserSettingsIni);
}

Psypher::EGraphicsApi GraphicsStart::Chosen()
{
	return ProgramSettings::Read(Setting) == Eleven ? Psypher::EGraphicsApi::DirectX11 : Psypher::EGraphicsApi::DirectX12;
}

void GraphicsStart::Keep(Psypher::EGraphicsApi Api)
{
	ProgramSettings::Keep(Setting, Api == Psypher::EGraphicsApi::DirectX11 ? Eleven : TEXT("DirectX12"));
}

void GraphicsStart::CountFrame()
{
	if (FirstFrames <= Frames || !IsGame())
	{
		return;
	}
	if (Frames == 0 && RHIGetInterfaceType() == ERHIInterfaceType::D3D12)
	{
		WriteNote();
	}
	if (++Frames == FirstFrames && bNoted)
	{
		DeleteNote();
	}
}

void GraphicsStart::End()
{
	if (bNoted)
	{
		DeleteNote();
	}
}
