#pragma once

#include "CoreMinimal.h"
#include "Styling/SlateBrush.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/Layout/SWidgetSwitcher.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/Text/STextBlock.h"

DECLARE_DELEGATE_TwoParams(
	FNWSPlayStartRequested, const FString& /*RoleId*/, const FString& /*CharacterId*/);

/**
 * Modal play setup shown after pressing PLAY in the main menu.
 * Stage 0: choose a role.
 * Stage 1: choose one of nine survivors.
 * Stage 2: choose the killer (Sarmat).
 */
class SNWSPlaySetupPanel : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SNWSPlaySetupPanel) : _SelectedSurvivor() {}
		SLATE_ARGUMENT(FString, SelectedSurvivor)
		SLATE_ARGUMENT(FSlateBrush, BackdropBrush)
		SLATE_ARGUMENT(FSlateBrush, KillerCardBrush)
		SLATE_EVENT(FSimpleDelegate, OnBack)
		SLATE_EVENT(FNWSPlayStartRequested, OnStartGame)
		SLATE_EVENT(FSimpleDelegate, OnUiClick)
		SLATE_EVENT(FSimpleDelegate, OnUiHover)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	TSharedRef<SWidget> BuildRoleStage();
	TSharedRef<SWidget> BuildSurvivorStage();
	TSharedRef<SWidget> BuildKillerStage();
	void SelectSurvivor(int32 Index);

	TSharedPtr<SWidgetSwitcher> StageSwitcher;
	TSharedPtr<STextBlock> SelectionText;

	FSimpleDelegate OnBack;
	FNWSPlayStartRequested OnStartGame;
	FSimpleDelegate OnUiClick;
	FSimpleDelegate OnUiHover;

	FSlateBrush BackdropBrush;
	FSlateBrush KillerCardBrush;

	int32 SelectedSurvivorIndex = 0;
	FString SelectedSurvivorId;
};
