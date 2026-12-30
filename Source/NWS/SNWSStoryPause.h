#pragma once

#include "CoreMinimal.h"
#include "Input/Reply.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"

class STextBlock;

DECLARE_DELEGATE_OneParam(FNWSStoryPauseFloat, float);

/** In-story pause overlay with live, persistent mouse / audio / FOV settings. */
class SNWSStoryPause : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SNWSStoryPause)
		: _Sensitivity(1.f), _MasterVolume(0.9f), _FieldOfView(86.f)
	{}
		SLATE_ARGUMENT(float, Sensitivity)
		SLATE_ARGUMENT(float, MasterVolume)
		SLATE_ARGUMENT(float, FieldOfView)
		SLATE_ARGUMENT(FString, ChapterLabel)
		SLATE_EVENT(FSimpleDelegate, OnResume)
		SLATE_EVENT(FSimpleDelegate, OnExit)
		SLATE_EVENT(FNWSStoryPauseFloat, OnSensitivityChanged)
		SLATE_EVENT(FNWSStoryPauseFloat, OnVolumeChanged)
		SLATE_EVENT(FNWSStoryPauseFloat, OnFovChanged)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override;

private:
	void HandleSensitivity(float Value);
	void HandleVolume(float Value);
	void HandleFov(float Value);

	float Sensitivity = 1.f;
	float MasterVolume = 0.9f;
	float FieldOfView = 86.f;
	TSharedPtr<STextBlock> SensitivityValue;
	TSharedPtr<STextBlock> VolumeValue;
	TSharedPtr<STextBlock> FovValue;
	FSimpleDelegate OnResume;
	FSimpleDelegate OnExit;
	FNWSStoryPauseFloat OnSensitivityChanged;
	FNWSStoryPauseFloat OnVolumeChanged;
	FNWSStoryPauseFloat OnFovChanged;
};
