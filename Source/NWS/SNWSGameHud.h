#pragma once

#include "CoreMinimal.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"

/** Minimal, non-interactive gameplay HUD: current role, character and pause hint. */
class SNWSGameHud : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SNWSGameHud) : _RoleId(), _CharacterName(), _ShowPauseHint(true) {}
		SLATE_ARGUMENT(FString, RoleId)
		SLATE_ARGUMENT(FString, CharacterName)
		SLATE_ARGUMENT(bool, ShowPauseHint)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
};
