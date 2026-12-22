#pragma once

#include "CoreMinimal.h"
#include "Styling/SlateBrush.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Text/STextBlock.h"

DECLARE_DELEGATE_TwoParams(FNWSProfileSaveRequested, const FString&, const FLinearColor&);
DECLARE_DELEGATE_TwoParams(FNWSGameJoltLoginRequested, const FString&, const FString&);
DECLARE_DELEGATE_OneParam(FNWSProfilePromoRequested, const FString&);

/**
 * Modal profile / GameJolt panel opened from the main menu.
 * Lets the player change their nickname and nickname colour, open the GameJolt
 * registration page and authenticate with a GameJolt username + Game Token.
 */
class SNWSProfilePanel : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SNWSProfilePanel) {}
		SLATE_EVENT(FSimpleDelegate, OnClose)
		SLATE_EVENT(FNWSProfileSaveRequested, OnSaveProfile)
		SLATE_EVENT(FNWSGameJoltLoginRequested, OnGameJoltLogin)
		SLATE_EVENT(FNWSProfilePromoRequested, OnRedeemPromo)
		SLATE_EVENT(FSimpleDelegate, OnGameJoltLogout)
		SLATE_EVENT(FSimpleDelegate, OnOpenGameJoltRegistration)
		SLATE_EVENT(FSimpleDelegate, OnOpenGameJoltSite)
		SLATE_ARGUMENT(FSlateBrush, BackdropBrush)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	void FocusNicknameBox() const;
	void SetCurrentProfile(const FString& InNickname, const FLinearColor& InColor);
	void SetStoredGameJoltCredentials(const FString& Username, const FString& Token);
	void SetProfileStatus(const FString& Message, bool bError);
	void SetGameJoltStatus(const FString& Message, bool bError);
	void SetGameJoltAccountState(const FString& Message, bool bSignedIn);
	void SetPromoState(int32 InRedeemedCount, int32 InPoints);
	void SetPromoStatus(const FString& Message, bool bError);
	void ClearPromoInput();
	void RefreshNicknamePreview();

private:
	FSimpleDelegate OnClose;
	FNWSProfileSaveRequested OnSaveProfile;
	FNWSGameJoltLoginRequested OnGameJoltLogin;
	FNWSProfilePromoRequested OnRedeemPromo;
	FSimpleDelegate OnGameJoltLogout;
	FSimpleDelegate OnOpenGameJoltRegistration;
	FSimpleDelegate OnOpenGameJoltSite;
	FSlateBrush BackdropBrush;

	FString NicknameInput;
	FString GameJoltUsernameInput;
	FString GameJoltTokenInput;
	FString PromoCodeInput;
	FLinearColor SelectedColor;
	int32 SelectedColorIndex = 0;

	TSharedPtr<SEditableTextBox> NicknameBox;
	TSharedPtr<SEditableTextBox> GameJoltUsernameBox;
	TSharedPtr<SEditableTextBox> GameJoltTokenBox;
	TSharedPtr<STextBlock> NicknamePreviewText;
	TSharedPtr<STextBlock> ProfileStatusText;
	TSharedPtr<STextBlock> GameJoltStatusText;
	TSharedPtr<STextBlock> GameJoltAccountText;
	TSharedPtr<SEditableTextBox> PromoCodeBox;
	TSharedPtr<STextBlock> PromoSummaryText;
	TSharedPtr<STextBlock> PromoStatusText;
};
