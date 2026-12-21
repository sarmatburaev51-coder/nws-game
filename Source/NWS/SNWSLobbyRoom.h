#pragma once

#include "CoreMinimal.h"
#include "Styling/SlateBrush.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Text/STextBlock.h"

/** Connected lobby room: player list, readiness note and the host's start button. */
class SNWSLobbyRoom : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SNWSLobbyRoom) {}
		SLATE_ARGUMENT(FSlateBrush, BackdropBrush)
		SLATE_EVENT(FSimpleDelegate, OnStart)
		SLATE_EVENT(FSimpleDelegate, OnLeave)
		SLATE_EVENT(FSimpleDelegate, OnCopyInvite)
		SLATE_EVENT(FSimpleDelegate, OnUiClick)
		SLATE_EVENT(FSimpleDelegate, OnUiHover)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	void UpdateRoom(
		const FString& InLobbyName,
		int32 InMaxPlayers,
		const TArray<FString>& InPlayers,
		bool bInLocalIsHost,
		bool bInCountdownActive,
		int32 InCountdownSeconds,
		const FString& InInternetInvite,
		const FString& InInternetStatus);

private:
	TSharedRef<SWidget> MakeRoomButton(const FText& Label, FOnClicked OnClicked, float Width, float Height, float FontSize = 12.f);

	FSlateBrush BackdropBrush;
	FSimpleDelegate OnStart;
	FSimpleDelegate OnLeave;
	FSimpleDelegate OnCopyInvite;
	FSimpleDelegate OnUiClick;
	FSimpleDelegate OnUiHover;

	TSharedPtr<STextBlock> LobbyTitleText;
	TSharedPtr<STextBlock> PlayerCountText;
	TSharedPtr<STextBlock> CountdownText;
	TSharedPtr<STextBlock> StartHintText;
	TSharedPtr<SVerticalBox> PlayerListBox;
	TSharedPtr<SButton> StartButton;
	TSharedPtr<SBox> InviteSectionBox;
	TSharedPtr<SBox> InviteCopyBox;
	TSharedPtr<STextBlock> OnlineStatusText;
	TSharedPtr<STextBlock> InternetInviteText;

	FString LobbyName;
	TArray<FString> Players;
	int32 MaxPlayers = 2;
	int32 CountdownSeconds = 0;
	bool bLocalIsHost = false;
	bool bCountdownActive = false;
	bool bCanStart = false;
};
