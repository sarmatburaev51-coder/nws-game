#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

/** End-of-match result banner with a return-to-main-menu button. */
class SNWSMatchResult : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SNWSMatchResult)
		: _WinnerTeam(TEXT("Survivor")), _LocalRoleId(TEXT("Survivor")), _LocalIsDead(false), _EndReason() {}
		SLATE_ARGUMENT(FString, WinnerTeam)
		SLATE_ARGUMENT(FString, LocalRoleId)
		SLATE_ARGUMENT(bool, LocalIsDead)
		SLATE_ARGUMENT(FString, EndReason)
		SLATE_EVENT(FSimpleDelegate, OnLeaveToMenu)
		SLATE_EVENT(FSimpleDelegate, OnUiClick)
		SLATE_EVENT(FSimpleDelegate, OnUiHover)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	virtual bool SupportsKeyboardFocus() const override { return true; }

private:
	FSimpleDelegate OnLeaveToMenu;
	FSimpleDelegate OnUiClick;
	FSimpleDelegate OnUiHover;
};
