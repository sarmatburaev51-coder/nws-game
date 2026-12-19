#pragma once

#include "CoreMinimal.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SLeafWidget.h"

class ANWSStoryPlayerController;

/** Code-painted first-person story HUD: crosshair, target outline, F prompt, kill button, ending. */
class SNWSStoryHud : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SNWSStoryHud) {}
		SLATE_ARGUMENT(TWeakObjectPtr<ANWSStoryPlayerController>, Controller)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	virtual int32 OnPaint(
		const FPaintArgs& Args,
		const FGeometry& AllottedGeometry,
		const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements,
		int32 LayerId,
		const FWidgetStyle& InWidgetStyle,
		bool bParentEnabled) const override;
	virtual FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const override;

private:
	TWeakObjectPtr<ANWSStoryPlayerController> Controller;
};
