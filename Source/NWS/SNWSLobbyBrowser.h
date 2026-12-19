#pragma once

#include "CoreMinimal.h"
#include "Styling/SlateBrush.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Text/STextBlock.h"

struct FNWSLobbyListEntry;

DECLARE_DELEGATE_OneParam(FNWSLobbyJoinRequested, int32 /*EntryIndex*/);
DECLARE_DELEGATE_TwoParams(FNWSLobbyCreateRequested, const FString& /*LobbyName*/, int32 /*MaxPlayers*/);
DECLARE_DELEGATE_OneParam(FNWSLobbyDirectConnectRequested, const FString& /*Address*/);

/** LAN lobby browser: the list of discovered rooms plus create/direct-IP forms. */
class SNWSLobbyBrowser : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SNWSLobbyBrowser) {}
		SLATE_ARGUMENT(FSlateBrush, BackdropBrush)
		SLATE_ARGUMENT(FString, InitialLobbyName)
		SLATE_EVENT(FSimpleDelegate, OnBack)
		SLATE_EVENT(FSimpleDelegate, OnRefresh)
		SLATE_EVENT(FSimpleDelegate, OnUiClick)
		SLATE_EVENT(FSimpleDelegate, OnUiHover)
		SLATE_EVENT(FNWSLobbyJoinRequested, OnJoinLobby)
		SLATE_EVENT(FNWSLobbyCreateRequested, OnCreateLobby)
		SLATE_EVENT(FNWSLobbyDirectConnectRequested, OnDirectConnect)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	void SetLobbyList(const TArray<FNWSLobbyListEntry>& InEntries, bool bInSearching, const FString& InError);

private:
	TSharedRef<SWidget> MakeActionButton(const FText& Label, FOnClicked OnClicked, float Width, float Height, float FontSize = 13.f);
	TSharedRef<SWidget> MakeLobbyRow(int32 Index, const FNWSLobbyListEntry& Entry);
	void AdjustMaxPlayers(int32 Delta);
	void RefreshPlayerCountText();

	FSlateBrush BackdropBrush;
	FSimpleDelegate OnBack;
	FSimpleDelegate OnRefresh;
	FSimpleDelegate OnUiClick;
	FSimpleDelegate OnUiHover;
	FNWSLobbyJoinRequested OnJoinLobby;
	FNWSLobbyCreateRequested OnCreateLobby;
	FNWSLobbyDirectConnectRequested OnDirectConnect;

	TSharedPtr<SEditableTextBox> CreateNameBox;
	TSharedPtr<SEditableTextBox> DirectAddressBox;
	TSharedPtr<SVerticalBox> LobbyListBox;
	TSharedPtr<STextBlock> ListStatusText;
	TSharedPtr<STextBlock> PlayerCountText;
	FString LobbyNameInput;
	FString DirectAddressInput;
	int32 SelectedMaxPlayers = 2;
};
