#include "SNWSGameHud.h"

#include "NWSCharacterCatalog.h"
#include "NWSSlateStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

void SNWSGameHud::Construct(const FArguments& InArgs)
{
	SetVisibility(EVisibility::HitTestInvisible);

	const FString RoleLabel = NWSCharacters::GetRoleDisplayName(InArgs._RoleId);
	const bool bKiller = NWSCharacters::IsKillerRole(InArgs._RoleId);
	const FLinearColor RoleColor = bKiller
		? FLinearColor(1.0f, 0.12f, 0.08f, 1.0f)
		: FLinearColor(0.93f, 0.10f, 0.07f, 1.0f);

	FString ControlsHint = TEXT(
		"WASD \u2014 \u0414\u0412\u0418\u0416\u0415\u041D\u0418\u0415   \u00B7   "
		"SHIFT \u2014 \u0411\u0415\u0413   \u00B7   "
		"\u041C\u042B\u0428\u042C \u2014 \u041E\u0411\u0417\u041E\u0420   \u00B7   "
		"\u041A\u041E\u041B\u0415\u0421\u041E \u041C\u042B\u0428\u0418 \u2014 \u041A\u0410\u041C\u0415\u0420\u0410");
	if (bKiller)
	{
		ControlsHint += TEXT("   \u00B7   B \u2014 \u042D\u041C\u041E\u0426\u0418\u0418");
	}

	ChildSlot
	[
		SNew(SOverlay)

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

		// Pause hint, upper-right.
		+ SOverlay::Slot()
		.HAlign(HAlign_Right)
		.VAlign(VAlign_Top)
		.Padding(FMargin(0.f, 38.f, 48.f, 0.f))
		[
			SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(FLinearColor(0.005f, 0.004f, 0.005f, 0.55f))
			.Visibility(InArgs._ShowPauseHint ? EVisibility::HitTestInvisible : EVisibility::Collapsed)
			.Padding(FMargin(14.f, 9.f))
			[
				SNew(STextBlock)
				.Text(FText::FromString(TEXT("ESC \u2014 \u041F\u0410\u0423\u0417\u0410")))
				.Font(NWSStyle::Font("Bold", 10.5f, 160))
				.ColorAndOpacity(FSlateColor(NWSStyle::TextLight()))
			]
		]

		// Control hints, lower-left.
		+ SOverlay::Slot()
		.HAlign(HAlign_Left)
		.VAlign(VAlign_Bottom)
		.Padding(FMargin(48.f, 0.f, 0.f, 30.f))
		[
			SNew(STextBlock)
			.Text(FText::FromString(ControlsHint))
			.Font(NWSStyle::Font("Regular", 9.5f, 80))
			.ColorAndOpacity(FSlateColor(FLinearColor(0.47f, 0.06f, 0.05f, 1.0f)))
		]
	];
}
