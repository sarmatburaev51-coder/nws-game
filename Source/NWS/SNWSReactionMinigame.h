#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

class SBox;
class SProgressBar;
class STextBlock;

/**
 * Prototype "reaction" panel repair minigame. Wait for the signal, then press
 * SPACE before the short window expires. Three hits repair the switchboard.
 */
class SNWSReactionMinigame : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SNWSReactionMinigame) {}
		SLATE_EVENT(FSimpleDelegate, OnSuccess)
		SLATE_EVENT(FSimpleDelegate, OnFail)
		SLATE_EVENT(FSimpleDelegate, OnCancel)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;
	virtual FReply OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override;

private:
	enum class ERoundState : uint8
	{
		Delay,
		Signal,
		Success,
		Failure
	};

	void BeginDelay(double Now);
	void RegisterHit(double Now);
	void Fail(const FString& Reason, double Now);

	FSimpleDelegate OnSuccess;
	FSimpleDelegate OnFail;
	FSimpleDelegate OnCancel;

	TSharedPtr<STextBlock> FeedbackText;
	TSharedPtr<STextBlock> ProgressText;
	TSharedPtr<SProgressBar> SignalBar;
	TSharedPtr<SBox> SignalBarBox;

	ERoundState State = ERoundState::Delay;
	double DelayEndsAt = 0.0;
	double SignalEndsAt = 0.0;
	double FinishAt = 0.0;
	int32 Hits = 0;
	bool bCallbackFired = false;
};
