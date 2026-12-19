#pragma once

#include "CoreMinimal.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"

class SBox;
class SImage;
class SProgressBar;
class STextBlock;

/**
 * Multiplayer-only HUD: role badge, objective statistics, interaction prompt
 * with a hold/interaction progress bar and the dark shadow-mode screen tint.
 */
class SNWSMatchHud : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SNWSMatchHud) : _RoleId(), _CharacterName() {}
		SLATE_ARGUMENT(FString, RoleId)
		SLATE_ARGUMENT(FString, CharacterName)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	void UpdateMatchStatus(
		const FString& ObjectiveLine,
		const FString& StatsLine,
		const FString& PromptLine,
		float Progress,
		bool bShowProgress,
		bool bShadowActive);

private:
	TSharedPtr<STextBlock> ObjectiveTextBlock;
	TSharedPtr<STextBlock> StatsTextBlock;
	TSharedPtr<STextBlock> PromptTextBlock;
	TSharedPtr<SProgressBar> InteractionBar;
	TSharedPtr<SBox> InteractionBarBox;
	TSharedPtr<SImage> ShadowTint;
};
