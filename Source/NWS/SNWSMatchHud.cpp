#include "SNWSMatchHud.h"

#include "NWSCharacterCatalog.h"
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
	const FSlateColorBrush MatchBarBackground(FLinearColor(0.09f, 0.02f, 0.02f, 0.95f));
	const FSlateColorBrush MatchBarFill(FLinearColor::White);
}

void SNWSMatchHud::Construct(const FArguments& InArgs)
{
	SetVisibility(EVisibility::HitTestInvisible);

	const FString RoleLabel = NWSCharacters::GetRoleDisplayName(InArgs._RoleId);
	const bool bKiller = NWSCharacters::IsKillerRole(InArgs._RoleId);
	const FLinearColor RoleColor = bKiller
		? FLinearColor(1.0f, 0.12f, 0.08f, 1.0f)
		: FLinearColor(0.93f, 0.10f, 0.07f, 1.0f);

	FString ControlsHint = TEXT(
		"WASD \u2014 \u0414\u0412\u0418\u0416\u0415\u041D\u0418\u0415   \u00B7   SHIFT \u2014 \u0411\u0415\u0413   \u00B7   \u041C\u042B\u0428\u042C \u2014 \u041E\u0411\u0417\u041E\u0420");
	if (bKiller)
	{
		ControlsHint += TEXT("   \u00B7   \u041B\u041A\u041C \u2014 \u0423\u0414\u0410\u0420 \u041D\u041E\u0416\u041E\u041C   \u00B7   Q \u2014 \u0420\u0415\u0416\u0418\u041C \u0422\u0415\u041D\u0418   \u00B7   B \u2014 \u042D\u041C\u041E\u0426\u0418\u0418");
	}
	else
	{
		ControlsHint += TEXT("   \u00B7   E \u2014 \u0412\u0417\u0410\u0418\u041C\u041E\u0414\u0415\u0419\u0421\u0422\u0412\u0418\u0415");
	}

	ChildSlot
	[
		SNew(SOverlay)

		// Full-screen darkening used only by Sarmat in shadow mode.
		+ SOverlay::Slot()
		[
			SAssignNew(ShadowTint, SImage)
			.Image(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.ColorAndOpacity(FSlateColor(FLinearColor(0.f, 0.f, 0.f, 0.f)))
			.Visibility(EVisibility::HitTestInvisible)
		]

		// Role and character badge, upper-left.
		+ SOverlay::Slot()
		.HAlign(HAlign_Left)
		.VAlign(VAlign_Top)
		.Padding(FMargin(46.f, 36.f, 0.f, 0.f))
		[
			SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(FLinearColor(0.005f, 0.004f, 0.005f, 0.72f))
			.Padding(FMargin(17.f, 12.f))
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot()
				.AutoWidth()
				.VAlign(VAlign_Fill)
				[
					SNew(SBox)
					.WidthOverride(4.f)
					[
						SNew(SImage)
						.Image(FCoreStyle::Get().GetBrush("WhiteBrush"))
						.ColorAndOpacity(FSlateColor(RoleColor))
					]
				]
				+ SHorizontalBox::Slot()
				.AutoWidth()
				.Padding(15.f, 0.f, 0.f, 0.f)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot()
					.AutoHeight()
					[
						SNew(STextBlock)
						.Text(FText::FromString(RoleLabel))
						.Font(NWSStyle::Font("Bold", 17.f, 120))
						.ColorAndOpacity(FSlateColor(RoleColor))
					]
					+ SVerticalBox::Slot()
					.AutoHeight()
					.Padding(0.f, 4.f, 0.f, 0.f)
					[
						SNew(STextBlock)
						.Text(FText::FromString(InArgs._CharacterName))
						.Font(NWSStyle::Font("Regular", 11.f, 150))
						.ColorAndOpacity(FSlateColor(NWSStyle::TextLight()))
					]
				]
			]
		]

		// Objective / match status, top-centre.
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Top)
		.Padding(FMargin(0.f, 36.f, 0.f, 0.f))
		[
			SNew(SBox)
			.WidthOverride(940.f)
			[
				SNew(SBorder)
				.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
				.BorderBackgroundColor(FLinearColor(0.005f, 0.004f, 0.005f, 0.74f))
				.Padding(FMargin(22.f, 12.f))
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot()
					.AutoHeight()
					.HAlign(HAlign_Center)
					[
						SAssignNew(ObjectiveTextBlock, STextBlock)
						.Font(NWSStyle::Font("Bold", 16.f, 80))
						.ColorAndOpacity(FSlateColor(NWSStyle::AccentBright()))
						.Justification(ETextJustify::Center)
					]
					+ SVerticalBox::Slot()
					.AutoHeight()
					.HAlign(HAlign_Center)
					.Padding(0.f, 5.f, 0.f, 0.f)
					[
						SAssignNew(StatsTextBlock, STextBlock)
						.Font(NWSStyle::Font("Regular", 11.f, 80))
						.ColorAndOpacity(FSlateColor(NWSStyle::TextLight()))
						.Justification(ETextJustify::Center)
					]
				]
			]
		]

		// Interaction prompt, lower-centre.
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Bottom)
		.Padding(FMargin(0.f, 0.f, 0.f, 64.f))
		[
			SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(FLinearColor(0.005f, 0.004f, 0.005f, 0.78f))
			.Padding(FMargin(24.f, 12.f))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot()
				.AutoHeight()
				.HAlign(HAlign_Center)
				[
					SAssignNew(PromptTextBlock, STextBlock)
					.Font(NWSStyle::Font("Bold", 14.f, 100))
					.ColorAndOpacity(FSlateColor(NWSStyle::TextLight()))
					.Justification(ETextJustify::Center)
					.AutoWrapText(true)
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				.HAlign(HAlign_Center)
				.Padding(0.f, 8.f, 0.f, 0.f)
				[
					SAssignNew(InteractionBarBox, SBox)
					.WidthOverride(540.f)
					.HeightOverride(10.f)
					.Visibility(EVisibility::Collapsed)
					[
						SAssignNew(InteractionBar, SProgressBar)
						.Percent(TOptional<float>(0.f))
						.BackgroundImage(&MatchBarBackground)
						.FillImage(&MatchBarFill)
						.FillColorAndOpacity(FLinearColor(0.95f, 0.18f, 0.10f, 1.f))
					]
				]
			]
		]

		// Small controls hint, lower-left.
		+ SOverlay::Slot()
		.HAlign(HAlign_Left)
		.VAlign(VAlign_Bottom)
		.Padding(FMargin(46.f, 0.f, 0.f, 26.f))
		[
			SNew(STextBlock)
			.Text(FText::FromString(ControlsHint))
			.Font(NWSStyle::Font("Regular", 9.f, 60))
			.ColorAndOpacity(FSlateColor(FLinearColor(0.47f, 0.06f, 0.05f, 1.0f)))
		]
	];
}

void SNWSMatchHud::UpdateMatchStatus(
	const FString& ObjectiveLine,
	const FString& StatsLine,
	const FString& PromptLine,
	float Progress,
	bool bShowProgress,
	bool bShadowActive)
{
	if (ObjectiveTextBlock.IsValid())
	{
		ObjectiveTextBlock->SetText(FText::FromString(ObjectiveLine));
	}
	if (StatsTextBlock.IsValid())
	{
		StatsTextBlock->SetText(FText::FromString(StatsLine));
	}
	if (PromptTextBlock.IsValid())
	{
		PromptTextBlock->SetText(FText::FromString(PromptLine));
	}
	if (InteractionBarBox.IsValid())
	{
		InteractionBarBox->SetVisibility(bShowProgress ? EVisibility::Visible : EVisibility::Collapsed);
	}
	if (InteractionBar.IsValid())
	{
		InteractionBar->SetPercent(TOptional<float>(FMath::Clamp(Progress, 0.f, 1.f)));
	}
	if (ShadowTint.IsValid())
	{
		ShadowTint->SetColorAndOpacity(FSlateColor(FLinearColor(0.f, 0.f, 0.f, bShadowActive ? 0.63f : 0.f)));
	}
}
