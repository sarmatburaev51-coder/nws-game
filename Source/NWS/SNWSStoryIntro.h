#pragma once

#include "CoreMinimal.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SLeafWidget.h"

/**
 * Full-screen code-painted story intro: black fade, VHS chrome, typewriter
 * white text with fade/evaporation, all driven by elapsed time from the controller.
 */
class SNWSStoryIntro : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SNWSStoryIntro) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	void SetElapsed(float InElapsed);

	int32 GetTypedCharCount() const { return TypedCharCount; }
	static float GetVhsStartTime();
	static float GetTotalDuration();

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
	float Elapsed = 0.f;
	int32 TypedCharCount = 0;
};
