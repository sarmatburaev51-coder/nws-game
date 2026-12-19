#include "SNWSReactionMinigame.h"

#include "Framework/Application/SlateApplication.h"
#include "InputCoreTypes.h"
#include "NWSSlateStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Notifications/SProgressBar.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	constexpr int32 ReactionHitsNeeded = 3;
	constexpr double ReactionSignalSeconds = 0.9;
	const FSlateColorBrush ReactionBarBackground(FLinearColor(0.02f, 0.06f, 0.03f, 0.95f));
	const FSlateColorBrush ReactionBarFill(FLinearColor::White);
}

void SNWSReactionMinigame::Construct(const FArguments& InArgs)
{
	OnSuccess = InArgs._OnSuccess;
	OnFail = InArgs._OnFail;
	OnCancel = InArgs._OnCancel;
	Hits = 0;
	bCallbackFired = false;

	ChildSlot
	[
		SNew(SOverlay)
		+ SOverlay::Slot()
		[
			SNew(SImage)
			.Image(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.ColorAndOpacity(FSlateColor(FLinearColor(0.f, 0.f, 0.f, 0.62f)))
		]
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			SNew(SBox)
			.WidthOverride(720.f)
			[
				SNew(SBorder)
				.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
				.BorderBackgroundColor(FSlateColor(NWSStyle::Accent()))
				.Padding(FMargin(2.f))
				[
					SNew(SBorder)
					.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
					.BorderBackgroundColor(NWSStyle::PanelFill(0.97f))
					.Padding(FMargin(38.f, 30.f))
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot()
						.AutoHeight()
						.HAlign(HAlign_Center)
						[
							SNew(STextBlock)
							.Text(FText::FromString(TEXT("\u041F\u041E\u0427\u0418\u041D\u041A\u0410 \u0422\u0415\u041B\u0415\u0424\u041E\u041D\u041D\u041E\u0413\u041E \u0429\u0418\u0422\u041A\u0410")))
							.Font(NWSStyle::Font("Bold", 11.f, 180))
							.ColorAndOpacity(FSlateColor(NWSStyle::TextDim()))
						]
						+ SVerticalBox::Slot()
						.AutoHeight()
						.HAlign(HAlign_Center)
						.Padding(0.f, 18.f, 0.f, 0.f)
						[
							SAssignNew(FeedbackText, STextBlock)
							.Text(FText::FromString(TEXT("\u041F\u0420\u0418\u0413\u041E\u0422\u041E\u0412\u042C\u0422\u0415\u0421\u042C...")))
							.Font(NWSStyle::Font("Bold", 30.f, 120))
							.ColorAndOpacity(FSlateColor(NWSStyle::TextLight()))
							.Justification(ETextJustify::Center)
						]
						+ SVerticalBox::Slot()
						.AutoHeight()
						.HAlign(HAlign_Center)
						.Padding(0.f, 14.f, 0.f, 0.f)
						[
							SAssignNew(ProgressText, STextBlock)
							.Text(FText::FromString(TEXT("\u0421\u0418\u0413\u041D\u0410\u041B 0 / 3")))
							.Font(NWSStyle::Font("Regular", 12.f, 120))
							.ColorAndOpacity(FSlateColor(NWSStyle::TextLight()))
						]
						+ SVerticalBox::Slot()
						.AutoHeight()
						.HAlign(HAlign_Center)
						.Padding(0.f, 22.f, 0.f, 0.f)
						[
							SAssignNew(SignalBarBox, SBox)
							.WidthOverride(600.f)
							.HeightOverride(16.f)
							.Visibility(EVisibility::Collapsed)
							[
								SAssignNew(SignalBar, SProgressBar)
								.Percent(TOptional<float>(0.f))
								.BackgroundImage(&ReactionBarBackground)
								.FillImage(&ReactionBarFill)
								.FillColorAndOpacity(FLinearColor(0.25f, 0.92f, 0.35f, 1.f))
							]
						]
						+ SVerticalBox::Slot()
						.AutoHeight()
						.HAlign(HAlign_Center)
						.Padding(0.f, 26.f, 0.f, 0.f)
						[
							SNew(STextBlock)
							.Text(FText::FromString(TEXT("\u0416\u0414\u0418\u0422\u0415 \u0421\u0418\u0413\u041D\u0410\u041B \u0418 \u041D\u0410\u0416\u041C\u0418\u0422\u0415 \u041F\u0420\u041E\u0411\u0415\u041B \u0412\u041E\u0412\u0420\u0415\u041C\u042F")))
							.Font(NWSStyle::Font("Regular", 11.f, 80))
							.ColorAndOpacity(FSlateColor(NWSStyle::TextLight()))
						]
						+ SVerticalBox::Slot()
						.AutoHeight()
						.HAlign(HAlign_Center)
						.Padding(0.f, 10.f, 0.f, 0.f)
						[
							SNew(STextBlock)
							.Text(FText::FromString(TEXT("\u041F\u0420\u041E\u041C\u0410\u0425 \u0418\u041B\u0418 \u041E\u041F\u041E\u0417\u0414\u0410\u041D\u0418\u0415 \u2014 \u041F\u041E\u041F\u0420\u041E\u0411\u0423\u0419\u0422\u0415 \u0429\u0418\u0422\u041E\u041A \u0417\u0410\u041D\u041E\u0412\u041E   \u00B7   ESC \u2014 \u041E\u0422\u041C\u0415\u041D\u0410")))
							.Font(NWSStyle::Font("Regular", 9.f, 70))
							.ColorAndOpacity(FSlateColor(NWSStyle::TextDim()))
						]
					]
				]
			]
		]
	];

	BeginDelay(FSlateApplication::Get().GetCurrentTime());
}

void SNWSReactionMinigame::BeginDelay(double Now)
{
	State = ERoundState::Delay;
	DelayEndsAt = Now + FMath::FRandRange(0.65f, 1.35f);
	if (FeedbackText.IsValid())
	{
		FeedbackText->SetText(FText::FromString(TEXT("\u041F\u0420\u0418\u0413\u041E\u0422\u041E\u0412\u042C\u0422\u0415\u0421\u042C...")));
		FeedbackText->SetColorAndOpacity(FSlateColor(NWSStyle::TextLight()));
	}
	if (SignalBarBox.IsValid())
	{
		SignalBarBox->SetVisibility(EVisibility::Collapsed);
	}
}

void SNWSReactionMinigame::RegisterHit(double Now)
{
	++Hits;
	if (ProgressText.IsValid())
	{
		ProgressText->SetText(FText::FromString(FString::Printf(TEXT("\u0421\u0418\u0413\u041D\u0410\u041B %d / %d"), Hits, ReactionHitsNeeded)));
	}
	if (Hits >= ReactionHitsNeeded)
	{
		State = ERoundState::Success;
		FinishAt = Now + 0.45;
		if (FeedbackText.IsValid())
		{
			FeedbackText->SetText(FText::FromString(TEXT("\u0429\u0418\u0422\u041E\u041A \u041F\u041E\u0427\u0418\u041D\u0415\u041D!")));
			FeedbackText->SetColorAndOpacity(FSlateColor(FLinearColor(0.30f, 0.95f, 0.55f, 1.f)));
		}
		if (SignalBarBox.IsValid())
		{
			SignalBarBox->SetVisibility(EVisibility::Collapsed);
		}
	}
	else
	{
		BeginDelay(Now);
	}
}

void SNWSReactionMinigame::Fail(const FString& Reason, double Now)
{
	if (State == ERoundState::Success || State == ERoundState::Failure)
	{
		return;
	}
	State = ERoundState::Failure;
	FinishAt = Now + 0.70;
	if (FeedbackText.IsValid())
	{
		FeedbackText->SetText(FText::FromString(Reason));
		FeedbackText->SetColorAndOpacity(FSlateColor(FLinearColor(1.f, 0.16f, 0.10f, 1.f)));
	}
	if (SignalBarBox.IsValid())
	{
		SignalBarBox->SetVisibility(EVisibility::Collapsed);
	}
}

void SNWSReactionMinigame::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);

	if (bCallbackFired)
	{
		return;
	}

	if (State == ERoundState::Delay)
	{
		if (InCurrentTime >= DelayEndsAt)
		{
			State = ERoundState::Signal;
			SignalEndsAt = InCurrentTime + ReactionSignalSeconds;
			if (FeedbackText.IsValid())
			{
				FeedbackText->SetText(FText::FromString(TEXT("\u0416\u041C\u0418 \u041F\u0420\u041E\u0411\u0415\u041B!")));
				FeedbackText->SetColorAndOpacity(FSlateColor(FLinearColor(0.30f, 0.95f, 0.55f, 1.f)));
			}
			if (SignalBarBox.IsValid())
			{
				SignalBarBox->SetVisibility(EVisibility::Visible);
			}
			if (SignalBar.IsValid())
			{
				SignalBar->SetPercent(TOptional<float>(1.f));
			}
		}
	}
	else if (State == ERoundState::Signal)
	{
		const float Remaining = FMath::Clamp(
			static_cast<float>((SignalEndsAt - InCurrentTime) / ReactionSignalSeconds), 0.f, 1.f);
		if (SignalBar.IsValid())
		{
			SignalBar->SetPercent(TOptional<float>(Remaining));
		}
		if (InCurrentTime >= SignalEndsAt)
		{
			Fail(TEXT("\u041F\u041E\u0417\u0414\u041D\u041E!"), InCurrentTime);
		}
	}
	else if (State == ERoundState::Success)
	{
		if (InCurrentTime >= FinishAt)
		{
			bCallbackFired = true;
			OnSuccess.ExecuteIfBound();
		}
	}
	else if (State == ERoundState::Failure)
	{
		if (InCurrentTime >= FinishAt)
		{
			bCallbackFired = true;
			OnFail.ExecuteIfBound();
		}
	}
}

FReply SNWSReactionMinigame::OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (Key == EKeys::Escape)
	{
		if (State != ERoundState::Success && State != ERoundState::Failure)
		{
			State = ERoundState::Failure;
			bCallbackFired = true;
			OnCancel.ExecuteIfBound();
		}
		return FReply::Handled();
	}

	if (Key == EKeys::SpaceBar && !bCallbackFired)
	{
		const double Now = FSlateApplication::Get().GetCurrentTime();
		if (State == ERoundState::Delay)
		{
			Fail(TEXT("\u0421\u041B\u0418\u0428\u041A\u041E\u041C \u0420\u0410\u041D\u041E!"), Now);
		}
		else if (State == ERoundState::Signal)
		{
			RegisterHit(Now);
		}
		return FReply::Handled();
	}

	return SCompoundWidget::OnKeyDown(MyGeometry, InKeyEvent);
}
