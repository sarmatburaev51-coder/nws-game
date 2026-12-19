#include "SNWSRoleReveal.h"

#include "Framework/Application/SlateApplication.h"
#include "NWSSlateStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	constexpr double RoleBlackSeconds = 4.0;
	constexpr double RoleFadeStartSeconds = 6.3;
	constexpr double RoleFadeDuration = 0.8;
	constexpr double RoleCompleteSeconds = RoleFadeStartSeconds + RoleFadeDuration;
}

void SNWSRoleReveal::Construct(const FArguments& InArgs)
{
	RoleId = InArgs._RoleId;
	OnComplete = InArgs._OnComplete;
	StartTime = FSlateApplication::Get().GetCurrentTime();

	const bool bKiller = RoleId.Equals(TEXT("Killer"), ESearchCase::IgnoreCase);
	const FText RoleText = bKiller
		? FText::FromString(TEXT("\u0422\u042B \u2014 \u0423\u0411\u0418\u0419\u0426\u0410!"))
		: FText::FromString(TEXT("\u0422\u042B \u2014 \u0412\u042B\u0416\u0418\u0412\u0428\u0418\u0419!"));
	const FLinearColor RoleColor = bKiller
		? NWSStyle::AccentBright()
		: NWSStyle::TextLight();

	ChildSlot
	[
		SNew(SOverlay)
		+ SOverlay::Slot()
		[
			SAssignNew(BlackoutImage, SImage)
			.Image(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.ColorAndOpacity(FSlateColor(FLinearColor(0.f, 0.f, 0.f, 1.f)))
		]
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			SAssignNew(RoleContentBox, SBox)
			.WidthOverride(1040.f)
			.Visibility(EVisibility::Hidden)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot()
				.AutoHeight()
				.HAlign(HAlign_Center)
				[
					SNew(STextBlock)
					.Text(FText::FromString(TEXT("NWS / \u041C\u0423\u041B\u042C\u0422\u0418\u041F\u041B\u0415\u0415\u0420")))
					.Font(NWSStyle::Font("Bold", 11.f, 200))
					.ColorAndOpacity(FSlateColor(NWSStyle::TextDim()))
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				.HAlign(HAlign_Center)
				.Padding(0.f, 18.f, 0.f, 0.f)
				[
					SAssignNew(RoleTextBlock, STextBlock)
					.Text(RoleText)
					.Font(NWSStyle::Font("Bold", 44.f, 150))
					.ColorAndOpacity(FSlateColor(RoleColor))
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				.HAlign(HAlign_Center)
				.Padding(0.f, 18.f, 0.f, 0.f)
				[
					SNew(SBox)
					.WidthOverride(72.f)
					.HeightOverride(2.f)
					[
						SNew(SImage)
						.Image(FCoreStyle::Get().GetBrush("WhiteBrush"))
						.ColorAndOpacity(FSlateColor(NWSStyle::Accent()))
					]
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				.HAlign(HAlign_Center)
				.Padding(0.f, 14.f, 0.f, 0.f)
				[
					SAssignNew(SmallCaptionText, STextBlock)
					.Text(FText::FromString(TEXT("\u041C\u0410\u0422\u0427 \u041D\u0410\u0427\u0418\u041D\u0410\u0415\u0422\u0421\u042F")))
					.Font(NWSStyle::Font("Regular", 10.f, 180))
					.ColorAndOpacity(FSlateColor(NWSStyle::TextDim()))
				]
			]
		]
	];
}

void SNWSRoleReveal::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);

	if (bCompleted)
	{
		return;
	}

	const double Elapsed = InCurrentTime - StartTime;
	if (Elapsed < RoleBlackSeconds)
	{
		return;
	}

	if (!bRoleShown)
	{
		bRoleShown = true;
		if (RoleContentBox.IsValid())
		{
			RoleContentBox->SetVisibility(EVisibility::Visible);
		}
	}

	const float FadeAlpha = 1.0f - FMath::Clamp(
		static_cast<float>((Elapsed - RoleFadeStartSeconds) / RoleFadeDuration), 0.0f, 1.0f);

	if (BlackoutImage.IsValid())
	{
		BlackoutImage->SetColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, FadeAlpha));
	}
	if (RoleContentBox.IsValid())
	{
		RoleContentBox->SetRenderOpacity(FadeAlpha);
	}

	if (Elapsed >= RoleCompleteSeconds)
	{
		bCompleted = true;
		OnComplete.ExecuteIfBound();
	}
}
