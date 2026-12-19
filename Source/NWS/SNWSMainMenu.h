#pragma once

#include "CoreMinimal.h"
#include "Styling/SlateBrush.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/Text/STextBlock.h"

class SButton;

/**
 * Code-only Slate main menu. No UMG assets are required.
 */
class SNWSMainMenu : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SNWSMainMenu) {}
		SLATE_EVENT(FSimpleDelegate, OnPlay)
		SLATE_EVENT(FSimpleDelegate, OnMultiplayer)
		SLATE_EVENT(FSimpleDelegate, OnStory)
		SLATE_EVENT(FSimpleDelegate, OnProfile)
		SLATE_EVENT(FSimpleDelegate, OnExit)
		SLATE_EVENT(FSimpleDelegate, OnHoverSound)
		SLATE_ARGUMENT(FSlateBrush, BackdropBrush)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	/** Gives keyboard focus to the PLAY button so Enter/Space works immediately. */
	void FocusPlayButton() const;

	/** Updates the nickname / colour / GameJolt line shown above the buttons. */
	void SetProfileDisplay(const FString& InNickname, const FLinearColor& InColor, const FString& InGameJoltLabel);

private:
	FSimpleDelegate OnPlay;
	FSimpleDelegate OnMultiplayer;
	FSimpleDelegate OnStory;
	FSimpleDelegate OnProfile;
	FSimpleDelegate OnExit;
	FSimpleDelegate OnHoverSound;
	FSlateBrush BackdropBrush;

	TSharedPtr<SButton> PlayButton;
	TSharedPtr<SImage> NicknameSwatch;
	TSharedPtr<STextBlock> NicknameLineText;
	TSharedPtr<STextBlock> GameJoltLineText;
};
