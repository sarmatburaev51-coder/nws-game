#pragma once

#include "CoreMinimal.h"
#include "Input/Reply.h"
#include "Styling/SlateBrush.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"

/** Modal in-game pause menu with resume, restart, main-menu and exit actions. */
class SNWSPauseMenu : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SNWSPauseMenu) : _RoleId(), _CharacterName() {}
		SLATE_ARGUMENT(FString, RoleId)
		SLATE_ARGUMENT(FString, CharacterName)
		SLATE_ARGUMENT(FSlateBrush, BackdropBrush)
		SLATE_EVENT(FSimpleDelegate, OnResume)
		SLATE_EVENT(FSimpleDelegate, OnRestart)
		SLATE_EVENT(FSimpleDelegate, OnReturnToMenu)
		SLATE_EVENT(FSimpleDelegate, OnExitGame)
		SLATE_EVENT(FSimpleDelegate, OnUiClick)
		SLATE_EVENT(FSimpleDelegate, OnUiHover)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override;

private:
	FSlateBrush BackdropBrush;
	FSimpleDelegate OnResume;
	FSimpleDelegate OnRestart;
	FSimpleDelegate OnReturnToMenu;
	FSimpleDelegate OnExitGame;
	FSimpleDelegate OnUiClick;
	FSimpleDelegate OnUiHover;
};
