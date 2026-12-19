#pragma once

#include "CoreMinimal.h"
#include "Input/Reply.h"
#include "Widgets/SCompoundWidget.h"

class SImage;
class SBox;
class STextBlock;

/**
 * Multiplayer role reveal: black screen for four seconds, then the player's
 * randomly assigned role, then a short fade into gameplay.
 */
class SNWSRoleReveal : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SNWSRoleReveal) : _RoleId(TEXT("Survivor")) {}
		SLATE_ARGUMENT(FString, RoleId)
		SLATE_EVENT(FSimpleDelegate, OnComplete)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;

private:
	FString RoleId;
	FSimpleDelegate OnComplete;
	TSharedPtr<SImage> BlackoutImage;
	TSharedPtr<SBox> RoleContentBox;
	TSharedPtr<STextBlock> RoleTextBlock;
	TSharedPtr<STextBlock> SmallCaptionText;
	double StartTime = 0.0;
	bool bRoleShown = false;
	bool bCompleted = false;
};
