#include "SNWSMatchResult.h"

#include "NWSSlateStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	TSharedRef<SWidget> MakeResultButton(
		const FText& Label,
		FOnClicked OnClicked,
		FSimpleDelegate OnUiClick,
		FSimpleDelegate OnUiHover)
	{
		TSharedPtr<bool> bHovered = MakeShared<bool>(false);
		TSharedRef<SButton> Button = SNew(SButton)
			.ButtonStyle(&NWSStyle::ButtonStyle())
			.ContentPadding(FMargin(0.f))
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			.OnHovered(FSimpleDelegate::CreateLambda([bHovered, OnUiHover]()
			{
				*bHovered = true;
				OnUiHover.ExecuteIfBound();
			}))
			.OnUnhovered(FSimpleDelegate::CreateLambda([bHovered]()
			{
				*bHovered = false;
			}))
			.OnClicked(FOnClicked::CreateLambda([OnClicked, OnUiClick]()
			{
				OnUiClick.ExecuteIfBound();
				return OnClicked.IsBound() ? OnClicked.Execute() : FReply::Handled();
			}))
			[
				SNew(STextBlock)
				.Text(Label)
				.Font(NWSStyle::Font("Bold", 15.f, 140))
				.ColorAndOpacity_Lambda([bHovered]()
				{
					return FSlateColor(*bHovered ? NWSStyle::PanelBlack() : NWSStyle::AccentBright());
				})
			];

		return SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor_Lambda([bHovered]()
			{
				return FSlateColor(*bHovered ? NWSStyle::AccentBright() : NWSStyle::AccentDim());
			})
			.Padding(FMargin(1.f))
			[
				SNew(SBox)
				.WidthOverride(330.f)
				.HeightOverride(54.f)
				[
					Button
				]
			];
	}
}

void SNWSMatchResult::Construct(const FArguments& InArgs)
{
	SetVisibility(EVisibility::Visible);
	OnLeaveToMenu = InArgs._OnLeaveToMenu;
	OnUiClick = InArgs._OnUiClick;
	OnUiHover = InArgs._OnUiHover;

	const bool bWinnerSurvivor = InArgs._WinnerTeam.Equals(TEXT("Survivor"), ESearchCase::IgnoreCase);
	const bool bLocalKiller = InArgs._LocalRoleId.Equals(TEXT("Killer"), ESearchCase::IgnoreCase);
	const bool bLocalWon = bLocalKiller ? !bWinnerSurvivor : (bWinnerSurvivor && !InArgs._LocalIsDead);

	FString LocalOutcome;
	if (bLocalKiller)
	{
		LocalOutcome = bWinnerSurvivor ? TEXT("\u0422\u042B \u041F\u0420\u041E\u0418\u0413\u0420\u0410\u041B") : TEXT("\u0422\u042B \u041F\u041E\u0411\u0415\u0414\u0418\u041B");
	}
	else if (bWinnerSurvivor)
	{
		LocalOutcome = InArgs._LocalIsDead ? TEXT("\u0422\u042B \u041F\u041E\u0413\u0418\u0411") : TEXT("\u0422\u042B \u0421\u041F\u0410\u0421\u0401\u041D");
	}
	else
	{
		LocalOutcome = TEXT("\u0422\u042B \u041F\u0420\u041E\u0418\u0413\u0420\u0410\u041B");
	}

	const FString WinnerTitle = bWinnerSurvivor
		? FString(TEXT("\u0412\u042B\u0416\u0418\u0412\u0428\u0418\u0415 \u041F\u041E\u0411\u0415\u0414\u0418\u041B\u0418"))
		: FString(TEXT("\u0423\u0411\u0418\u0419\u0426\u0410 \u041F\u041E\u0411\u0415\u0414\u0418\u041B"));

	FString ReasonLine;
	if (InArgs._EndReason.Equals(TEXT("police"), ESearchCase::IgnoreCase))
	{
		ReasonLine = TEXT("\u041F\u041E\u041B\u0418\u0426\u0418\u042F \u041F\u0420\u0418\u0411\u042B\u041B\u0410. \u0416\u0418\u0412\u042B\u0415 \u0412\u042B\u0416\u0418\u0412\u0428\u0418\u0415 \u0421\u041F\u0410\u0421\u0415\u041D\u042B.");
	}
	else if (InArgs._EndReason.Equals(TEXT("eliminated"), ESearchCase::IgnoreCase))
	{
		ReasonLine = TEXT("\u0412\u0421\u0415 \u0412\u042B\u0416\u0418\u0412\u0428\u0418\u0415 \u041F\u041E\u0413\u0418\u0411\u041B\u0418.");
	}

	ChildSlot
	[
		SNew(SOverlay)
		+ SOverlay::Slot()
		[
			SNew(SImage)
			.Image(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.ColorAndOpacity(FSlateColor(FLinearColor(0.f, 0.f, 0.f, 0.88f)))
		]
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			SNew(SBox)
			.WidthOverride(1080.f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot()
				.AutoHeight()
				.HAlign(HAlign_Center)
				[
					SNew(STextBlock)
					.Text(FText::FromString(TEXT("NWS / \u041C\u0423\u041B\u042C\u0422\u0418\u041F\u041B\u0415\u0415\u0420 / \u041C\u0410\u0422\u0427 \u041E\u041A\u041E\u041D\u0427\u0415\u041D")))
					.Font(NWSStyle::Font("Bold", 11.f, 180))
					.ColorAndOpacity(FSlateColor(NWSStyle::TextDim()))
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				.HAlign(HAlign_Center)
				.Padding(0.f, 18.f, 0.f, 0.f)
				[
					SNew(STextBlock)
					.Text(FText::FromString(WinnerTitle))
					.Font(NWSStyle::Font("Bold", 42.f, 130))
					.ColorAndOpacity(FSlateColor(NWSStyle::AccentBright()))
					.Justification(ETextJustify::Center)
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				.HAlign(HAlign_Center)
				.Padding(0.f, 14.f, 0.f, 0.f)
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
				.Padding(0.f, 20.f, 0.f, 0.f)
				[
					SNew(STextBlock)
					.Text(FText::FromString(LocalOutcome))
					.Font(NWSStyle::Font("Bold", 26.f, 120))
					.ColorAndOpacity(FSlateColor(bLocalWon ? NWSStyle::Success() : NWSStyle::TextLight()))
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				.HAlign(HAlign_Center)
				.Padding(0.f, 10.f, 0.f, 0.f)
				[
					SNew(STextBlock)
					.Text(FText::FromString(ReasonLine))
					.Font(NWSStyle::Font("Regular", 12.f, 100))
					.ColorAndOpacity(FSlateColor(NWSStyle::TextLight()))
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				.HAlign(HAlign_Center)
				.Padding(0.f, 32.f, 0.f, 0.f)
				[
					MakeResultButton(
						FText::FromString(TEXT("\u0412 \u0413\u041B\u0410\u0412\u041D\u041E\u0415 \u041C\u0415\u041D\u042E")),
						FOnClicked::CreateLambda([this]()
						{
							OnLeaveToMenu.ExecuteIfBound();
							return FReply::Handled();
						}),
						OnUiClick,
						OnUiHover)
				]
			]
		]
	];
}
