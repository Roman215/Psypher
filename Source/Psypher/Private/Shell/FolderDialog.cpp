#include "Shell/FolderDialog.h"

#include "Async/Async.h"

#if PLATFORM_WINDOWS
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "GenericPlatform/GenericWindow.h"
#include "Misc/Paths.h"
#include "Widgets/SWindow.h"

#include "Windows/AllowWindowsPlatformTypes.h"
#include <shobjidl.h>
#include <wrl/client.h>
#include "Windows/HideWindowsPlatformTypes.h"

using Microsoft::WRL::ComPtr;

namespace
{
	/** The dialog keeps the keys and the mouse from the game's window while it is open. */
	HWND GameWindow()
	{
		const TSharedPtr<SWindow> Window = GEngine != nullptr && GEngine->GameViewport != nullptr ? GEngine->GameViewport->GetWindow() : nullptr;
		return Window.IsValid() && Window->GetNativeWindow().IsValid() ? static_cast<HWND>(Window->GetNativeWindow()->GetOSWindowHandle()) : nullptr;
	}

	FString Ask(const FString& Title, const FString& At, HWND Over)
	{
		ComPtr<IFileOpenDialog> Dialog;
		FILEOPENDIALOGOPTIONS Options = 0;
		if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&Dialog))) || FAILED(Dialog->GetOptions(&Options)))
		{
			return {};
		}
		Dialog->SetOptions(Options | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST);
		Dialog->SetTitle(*Title);
		FString Folder = At;
		FPaths::MakePlatformFilename(Folder);
		if (ComPtr<IShellItem> Shown; SUCCEEDED(SHCreateItemFromParsingName(*Folder, nullptr, IID_PPV_ARGS(&Shown))))
		{
			Dialog->SetFolder(Shown.Get());
		}
		ComPtr<IShellItem> Taken;
		PWSTR Path = nullptr;
		if (FAILED(Dialog->Show(Over)) || FAILED(Dialog->GetResult(&Taken)) || FAILED(Taken->GetDisplayName(SIGDN_FILESYSPATH, &Path)))
		{
			return {};
		}
		const FString Chosen(Path);
		CoTaskMemFree(Path);
		return Chosen;
	}
}
#endif

void FolderDialog::Open(const FString& Title, const FString& At, TFunction<void(const FString&)> Chosen)
{
#if PLATFORM_WINDOWS
	// It has a thread of its own, as Windows wants it, and the game's goes on.
	Async(EAsyncExecution::Thread, [Title, At, Over = GameWindow(), Chosen = MoveTemp(Chosen)]() mutable
	{
		FString Folder;
		if (SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE)))
		{
			Folder = Ask(Title, At, Over);
			CoUninitialize();
		}
		AsyncTask(ENamedThreads::GameThread, [Chosen = MoveTemp(Chosen), Folder = MoveTemp(Folder)] { Chosen(Folder); });
	});
#else
	Chosen({});
#endif
}
