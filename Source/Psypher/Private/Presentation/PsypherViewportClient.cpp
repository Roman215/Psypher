#include "Presentation/PsypherViewportClient.h"

#include "CanvasTypes.h"
#include "Engine/GameInstance.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/PlatformApplicationMisc.h"
#include "InputCoreTypes.h"
#include "Play/PlaySubsystem.h"
#include "Rendering/DisplayListRendering.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "RenderingThread.h"
#include "Shell/GraphicsStart.h"
#include "UnrealClient.h"

#include <string>
#include <string_view>

namespace
{
	UPlaySubsystem* PlayOf(const UGameViewportClient& Client)
	{
		const UGameInstance* Game = Client.GetGameInstance();
		return Game != nullptr ? Game->GetSubsystem<UPlaySubsystem>() : nullptr;
	}

	/** A key goes to the text that is asked for, but for its letter, which comes by itself. */
	void TypeKey(Psypher::FPlayersTyping& Typed, const FKey& Key)
	{
		if (Key == EKeys::Enter || Key == EKeys::Tab)
		{
			Typed.Close(Psypher::ETypingEnd::Done);
		}
		else if (Key == EKeys::Escape)
		{
			Typed.Close(Psypher::ETypingEnd::Cancelled);
		}
		else if (Key == EKeys::V)
		{
			// Without Alt: the two together type a letter of some keyboards.
			if (const FModifierKeysState Held = FSlateApplication::Get().GetModifierKeys(); (Held.IsControlDown() || Held.IsCommandDown()) && !Held.IsAltDown())
			{
				FString Copied;
				FPlatformApplicationMisc::ClipboardPaste(Copied);
				Typed.Add(std::string(TCHAR_TO_UTF8(*Copied)));
			}
		}
	}
}

void UPsypherViewportClient::Init(FWorldContext& WorldContext, UGameInstance* OwningGameInstance, bool bCreateNewAudioDevice)
{
	Super::Init(WorldContext, OwningGameInstance, bCreateNewAudioDevice);
	bDisableWorldRendering = true;
}

void UPsypherViewportClient::Draw(FViewport* InViewport, FCanvas* SceneCanvas)
{
	// Without world rendering this only clears the window and queues the engine's own overlays.
	Super::Draw(InViewport, SceneCanvas);
	SceneCanvas->Clear(FLinearColor::Black);
	GraphicsStart::CountFrame();
	const UPlaySubsystem* Play = PlayOf(*this);
	const Psypher::FGameRun* Run = Play != nullptr ? Play->Playing() : nullptr;
	if (Run == nullptr || Run->Shown() == nullptr)
	{
		return;
	}
	const FPreparedDisplayFrame Shown(Run->Shown(), Run->Options().Port.bSharpArt);
	ENQUEUE_RENDER_COMMAND(DrawGameFrame)(
		[InViewport, Frame = Shown, Pictures = Play->Pictures(), Placed = Shown.PlaceIn(InViewport->GetSizeXY())](FRHICommandListImmediate& RHICmdList)
		{
			const FTextureRHIRef& Window = InViewport->GetRenderTargetTexture();
			if (!Window.IsValid())
			{
				return;
			}
			FRDGBuilder GraphBuilder(RHICmdList, RDG_EVENT_NAME("PsypherGameFrame"));
			FRDGTextureRef Output = RegisterExternalTexture(GraphBuilder, Window, TEXT("GameWindow"));
			Frame.AddPasses(GraphBuilder, *Pictures, Output, Placed);
			GraphBuilder.Execute();
		});
}

bool UPsypherViewportClient::InputKey(const FInputKeyEventArgs& EventArgs)
{
	UPlaySubsystem* Play = PlayOf(*this);
	Psypher::FPlayersTyping* const Typed = Play != nullptr && Play->IsPlaying() ? Play->TextAsked() : nullptr;
	const bool bTyped = Typed != nullptr && !EventArgs.Key.IsGamepadKey() && !EventArgs.Key.IsMouseButton();
	if (Play == nullptr || !Play->IsPlaying() || (!bTyped && !FPadKeys::Knows(EventArgs.Key)))
	{
		return Super::InputKey(EventArgs);
	}
	if (TryToggleFullscreenOnInputKey(EventArgs.Key, EventArgs.Event))
	{
		return true;
	}
	// A key that was held as the typing began is let go in the game.
	if (bTyped && EventArgs.Event != IE_Released)
	{
		TypeKey(*Typed, EventArgs.Key);
		return true;
	}
	// A button pressed again quickly comes as a double click alone: it is a press like any other.
	if (EventArgs.Event == IE_Pressed || EventArgs.Event == IE_DoubleClick)
	{
		Play->Keys().Press(EventArgs.Key, EventArgs.InputDevice);
	}
	else if (EventArgs.Event == IE_Released)
	{
		Play->Keys().Release(EventArgs.Key);
	}
	return true;
}

bool UPsypherViewportClient::InputChar(FViewport* InViewport, int32 ControllerId, TCHAR Character)
{
	UPlaySubsystem* Play = PlayOf(*this);
	Psypher::FPlayersTyping* const Typed = Play != nullptr ? Play->TextAsked() : nullptr;
	if (Typed == nullptr)
	{
		return Super::InputChar(InViewport, ControllerId, Character);
	}
	if (Character == TEXT('\b'))
	{
		Typed->Erase();
		return true;
	}
	const FTCHARToUTF8 Bytes(&Character, 1);
	Typed->Add(std::string_view(reinterpret_cast<const char*>(Bytes.Get()), static_cast<std::size_t>(Bytes.Length())));
	return true;
}

bool UPsypherViewportClient::InputAxis(const FInputKeyEventArgs& EventArgs)
{
	UPlaySubsystem* Play = PlayOf(*this);
	if (Play == nullptr || !Play->IsPlaying() || !FPadKeys::Knows(EventArgs.Key))
	{
		return Super::InputAxis(EventArgs);
	}
	Play->Keys().Push(EventArgs.Key, EventArgs.AmountDepressed, EventArgs.InputDevice);
	return true;
}

void UPsypherViewportClient::LostFocus(FViewport* InViewport)
{
	Super::LostFocus(InViewport);
	// What is held is let go: its release then goes elsewhere.
	if (UPlaySubsystem* Play = PlayOf(*this))
	{
		Play->Keys().ReleaseAll();
	}
}
