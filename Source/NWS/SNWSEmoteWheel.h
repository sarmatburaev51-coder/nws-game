#pragma once

#include "CoreMinimal.h"
#include "Input/Reply.h"
#include "Styling/SlateBrush.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/Text/STextBlock.h"

DECLARE_DELEGATE_OneParam(FNWSEmoteSelected, const FString& /*EmoteId*/);

/**
 * Hold-B radial emote menu. The player hovers a dance with the mouse and
 * releases B to start it; releasing B without a selection cancels.
 */
class SNWSEmoteWheel : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SNWSEmoteWheel) : _EmotesAvailable(false) {}
		SLATE_ARGUMENT(bool, EmotesAvailable)
		SLATE_ARGUMENT(FSlateBrush, WheelBrush)
		SLATE_EVENT(FNWSEmoteSelected, OnSelect)
		SLATE_EVENT(FSimpleDelegate, OnCancel)
		SLATE_EVENT(FSimpleDelegate, OnUiClick)
		SLATE_EVENT(FSimpleDelegate, OnUiHover)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply OnKeyUp(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override;

private:
	TSharedRef<SWidget> MakeDanceTile();
	TSharedRef<SWidget> MakeEmptyTile();
	void SetHoveredEmote(const FString& EmoteId);
	void UpdateHubText();

	FSlateBrush WheelBrush;
	bool bEmotesAvailable = false;
	FString HoveredEmoteId;
	TSharedPtr<STextBlock> HubTitleText;
	TSharedPtr<STextBlock> HubHintText;

	FNWSEmoteSelected OnSelect;
	FSimpleDelegate OnCancel;
	FSimpleDelegate OnUiClick;
	FSimpleDelegate OnUiHover;
};
