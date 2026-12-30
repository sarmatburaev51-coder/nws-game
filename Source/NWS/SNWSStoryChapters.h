#pragma once

#include "CoreMinimal.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"

DECLARE_DELEGATE_OneParam(FNWSStoryChapterSelected, int32);

class SImage;

/** Chapter picker for story mode. Ten chapters are listed; chapters I and II are available. */
class SNWSStoryChapters : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SNWSStoryChapters) {}
		SLATE_EVENT(FNWSStoryChapterSelected, OnChapterSelected)
		SLATE_EVENT(FSimpleDelegate, OnBack)
		SLATE_EVENT(FSimpleDelegate, OnUiHover)
		SLATE_EVENT(FSimpleDelegate, OnUiClick)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	void SetTransitionAlpha(float Alpha);

private:
	FNWSStoryChapterSelected OnChapterSelected;
	FSimpleDelegate OnBack;
	FSimpleDelegate OnUiHover;
	FSimpleDelegate OnUiClick;
	TSharedPtr<SImage> FadeOverlay;
};
