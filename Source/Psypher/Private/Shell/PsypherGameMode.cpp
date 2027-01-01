#include "Shell/PsypherGameMode.h"

#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "Play/PlaySubsystem.h"
#include "PsypherLog.h"
#include "Shell/FolderDialog.h"
#include "Styling/CoreStyle.h"
#include "TimerManager.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	constexpr float LookAgainSeconds = 2.0f;
	/** The widest the notice's lines run before they wrap, in Slate's units. */
	constexpr float NoticeWidth = 1000.0f;
}

APsypherGameMode::APsypherGameMode()
{
	DefaultPawnClass = nullptr;
}

void APsypherGameMode::BeginPlay()
{
	Super::BeginPlay();
	// Nothing in the world moves by physics: its scene is never stepped.
	GetWorld()->bShouldSimulatePhysics = false;
	if (FSlateApplication::IsInitialized())
	{
		// The keys go to the game from the start.
		FSlateApplication::Get().SetAllUserFocusToGameViewport();
	}
	if (GetGameInstance()->GetSubsystem<UPlaySubsystem>()->Begin())
	{
		return;
	}
	UE_LOG(LogPsypher, Warning, TEXT("No release Psypher plays is in %s"), *UPlaySubsystem::GamesFolder());
	ShowNotice();
	GetWorldTimerManager().SetTimer(LookAgain, this, &APsypherGameMode::LookForGames, LookAgainSeconds, true);
}

void APsypherGameMode::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(LookAgain);
	HideNotice();
	Super::EndPlay(EndPlayReason);
}

void APsypherGameMode::LookForGames()
{
	UPlaySubsystem* Play = GetGameInstance()->GetSubsystem<UPlaySubsystem>();
	TellOf(Play->Begin());
}

void APsypherGameMode::TellOf(bool bPlays)
{
	if (bPlays)
	{
		GetWorldTimerManager().ClearTimer(LookAgain);
		HideNotice();
	}
	else if (Words.IsValid())
	{
		Words->SetText(FText::FromString(GetGameInstance()->GetSubsystem<UPlaySubsystem>()->Notice()));
	}
}

FReply APsypherGameMode::ChooseFolder()
{
	GetWorldTimerManager().PauseTimer(LookAgain);
	FolderDialog::Open(TEXT("Where are your games?"), UPlaySubsystem::GamesFolder(), [Weak = TWeakObjectPtr<APsypherGameMode>(this)](const FString& Folder)
	{
		if (APsypherGameMode* Mode = Weak.Get())
		{
			Mode->GetWorldTimerManager().UnPauseTimer(Mode->LookAgain);
			if (!Folder.IsEmpty()) { Mode->TellOf(Mode->GetGameInstance()->GetSubsystem<UPlaySubsystem>()->PlayFrom(Folder)); }
		}
	});
	return FReply::Handled();
}

void APsypherGameMode::ShowNotice()
{
	UGameViewportClient* Window = GetWorld()->GetGameViewport();
	if (Window == nullptr)
	{
		return;
	}
	const FSlateFontInfo Letters = FCoreStyle::GetDefaultFontStyle("Regular", 16);
	TSharedPtr<SButton> Button;
	Notice = SNew(SBorder)
		.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
		.BorderBackgroundColor(FLinearColor::Black)
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		.Cursor(EMouseCursor::Default)
		[
			SNew(SBox)
			.MaxDesiredWidth(NoticeWidth)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot()
				.AutoHeight()
				[
					SAssignNew(Words, STextBlock)
					.Text(FText::FromString(GetGameInstance()->GetSubsystem<UPlaySubsystem>()->Notice()))
					.Font(Letters)
					.ColorAndOpacity(FLinearColor::White)
					.AutoWrapText(true)
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				.HAlign(HAlign_Left)
				.Padding(0.0f, 24.0f, 0.0f, 0.0f)
				[
					SAssignNew(Button, SButton)
					.ContentPadding(FMargin(16.0f, 8.0f))
					.OnClicked_UObject(this, &APsypherGameMode::ChooseFolder)
					[
						SNew(STextBlock)
						.Text(FText::FromString(TEXT("Choose folder...")))
						.Font(Letters)
					]
				]
			]
		];
	Window->AddViewportWidgetContent(Notice.ToSharedRef());
	FSlateApplication::Get().SetAllUserFocus(Button);
}

void APsypherGameMode::HideNotice()
{
	if (UGameViewportClient* Window = GetWorld()->GetGameViewport(); Notice.IsValid() && Window != nullptr)
	{
		Window->RemoveViewportWidgetContent(Notice.ToSharedRef());
		FSlateApplication::Get().SetAllUserFocusToGameViewport();
	}
	Notice.Reset();
	Words.Reset();
}
