#include "SNWSEmoteWheel.h"

#include "InputCoreTypes.h"
#include "NWSSlateStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SCanvas.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"

namespace
{
	FText WheelText(const TCHAR* Literal)
	{
		return FText::FromString(Literal);
	}

	const FLinearColor WheelDimTileBorder(0.26f, 0.025f, 0.025f, 1.0f);
	const FLinearColor WheelDimTileText(0.38f, 0.035f, 0.035f, 1.0f);

	TSharedRef<SWidget> MakeWheelSlot(const TCHAR* Caption)
	{
		return SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(WheelDimTileBorder)
			.Padding(FMargin(1.f))
			[
				SNew(SBox)
				.WidthOverride(156.f)
				.HeightOverride(42.f)
				[
					SNew(SButton)
					.ButtonStyle(&NWSStyle::ButtonStyle())
					.ContentPadding(FMargin(0.f))
					.HAlign(HAlign_Center)
					.VAlign(VAlign_Center)
					.IsEnabled(false)
					[
						SNew(STextBlock)
						.Text(WheelText(Caption))
						.Font(NWSStyle::Font("Bold", 9.f, 160))
						.ColorAndOpacity(FSlateColor(WheelDimTileText))
					]
				]
			];
	}
}

TSharedRef<SWidget> SNWSEmoteWheel::MakeDanceTile()
{
	TSharedPtr<bool> bHovered = MakeShared<bool>(false);

	TSharedRef<SButton> Button =
		SNew(SButton)
		.ButtonStyle(&NWSStyle::ButtonStyle())
		.ContentPadding(FMargin(0.f))
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		.IsEnabled(bEmotesAvailable)
		.OnHovered(FSimpleDelegate::CreateLambda([this, bHovered]()
		{
			*bHovered = true;
			SetHoveredEmote(TEXT("Macarena"));
			OnUiHover.ExecuteIfBound();
		}))
		.OnUnhovered(FSimpleDelegate::CreateLambda([this, bHovered]()
		{
			*bHovered = false;
			SetHoveredEmote(FString());
		}))
		.OnClicked(FOnClicked::CreateLambda([this]()
		{
			if (bEmotesAvailable)
			{
				OnUiClick.ExecuteIfBound();
				OnSelect.ExecuteIfBound(TEXT("Macarena"));
			}
			return FReply::Handled();
		}))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot()
			.AutoHeight()
			.HAlign(HAlign_Center)
			[
				SNew(STextBlock)
				.Text(WheelText(TEXT("\u0422\u0410\u041D\u0415\u0426")))
				.Font(NWSStyle::Font("Bold", 8.f, 160))
				.ColorAndOpacity_Lambda([this, bHovered]()
				{
					if (!bEmotesAvailable)
					{
						return FSlateColor(WheelDimTileText);
					}
					return FSlateColor(*bHovered ? NWSStyle::PanelBlack() : NWSStyle::TextDim());
				})
			]
			+ SVerticalBox::Slot()
			.AutoHeight()
			.HAlign(HAlign_Center)
			.Padding(0.f, 2.f, 0.f, 0.f)
			[
				SNew(STextBlock)
				.Text(WheelText(TEXT("\u041C\u0410\u041A\u0410\u0420\u0415\u041D\u0410")))
				.Font(NWSStyle::Font("Bold", 14.f, 70))
				.ColorAndOpacity_Lambda([this, bHovered]()
				{
					if (!bEmotesAvailable)
					{
						return FSlateColor(FLinearColor(0.46f, 0.04f, 0.035f, 1.0f));
					}
					return FSlateColor(*bHovered ? NWSStyle::PanelBlack() : NWSStyle::AccentBright());
				})
			]
		];

	return SNew(SBorder)
		.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
		.BorderBackgroundColor_Lambda([this, bHovered]()
		{
			if (!bEmotesAvailable)
			{
				return FSlateColor(WheelDimTileBorder);
			}
			return FSlateColor(*bHovered ? NWSStyle::PanelBlack() : NWSStyle::AccentBright());
		})
		.Padding(FMargin(2.f))
		[
			SNew(SBox)
			.WidthOverride(186.f)
			.HeightOverride(54.f)
			[
				Button
			]
		];
}

TSharedRef<SWidget> SNWSEmoteWheel::MakeEmptyTile()
{
	return MakeWheelSlot(TEXT("\u0421\u041A\u041E\u0420\u041E"));
}

void SNWSEmoteWheel::SetHoveredEmote(const FString& EmoteId)
{
	if (HoveredEmoteId == EmoteId)
	{
		return;
	}

	HoveredEmoteId = EmoteId;
	UpdateHubText();
}

void SNWSEmoteWheel::UpdateHubText()
{
	if (!HubTitleText.IsValid() || !HubHintText.IsValid())
	{
		return;
	}

	FString Title = TEXT("\u042D\u041C\u041E\u0426\u0418\u0418");
	FString Hint = TEXT("\u041D\u0410\u0412\u0415\u0414\u0418 \u0418 \u041E\u0422\u041F\u0423\u0421\u0422\u0418 B");

	if (!bEmotesAvailable)
	{
		Hint = TEXT("\u041F\u041E\u041A\u0410 \u0422\u041E\u041B\u042C\u041A\u041E \u0417\u0410 \u0423\u0411\u0418\u0419\u0426\u0423");
	}
	else if (HoveredEmoteId.Equals(TEXT("Macarena"), ESearchCase::IgnoreCase))
	{
		Title = TEXT("\u041C\u0410\u041A\u0410\u0420\u0415\u041D\u0410");
		Hint = TEXT("\u041E\u0422\u041F\u0423\u0421\u0422\u0418 B");
	}

	HubTitleText->SetText(FText::FromString(Title));
	HubHintText->SetText(FText::FromString(Hint));
}

void SNWSEmoteWheel::Construct(const FArguments& InArgs)
{
	bEmotesAvailable = InArgs._EmotesAvailable;
	WheelBrush = InArgs._WheelBrush;
	OnSelect = InArgs._OnSelect;
	OnCancel = InArgs._OnCancel;
	OnUiClick = InArgs._OnUiClick;
	OnUiHover = InArgs._OnUiHover;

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
			.WidthOverride(680.f)
			.HeightOverride(680.f)
			[
				SNew(SOverlay)
				+ SOverlay::Slot()
				[
					SNew(SImage)
					.Image(&WheelBrush)
				]
				+ SOverlay::Slot()
				[
					SNew(SCanvas)
					+ SCanvas::Slot()
					.Position(FVector2D(245.f, 87.f))
					.Size(FVector2D(190.f, 58.f))
					[
						MakeDanceTile()
					]
					+ SCanvas::Slot()
					.Position(FVector2D(419.4f, 159.6f))
					.Size(FVector2D(158.f, 44.f))
					[
						MakeEmptyTile()
					]
					+ SCanvas::Slot()
					.Position(FVector2D(485.f, 318.f))
					.Size(FVector2D(158.f, 44.f))
					[
						MakeEmptyTile()
					]
					+ SCanvas::Slot()
					.Position(FVector2D(419.4f, 476.4f))
					.Size(FVector2D(158.f, 44.f))
					[
						MakeEmptyTile()
					]
					+ SCanvas::Slot()
					.Position(FVector2D(261.f, 542.f))
					.Size(FVector2D(158.f, 44.f))
					[
						MakeEmptyTile()
					]
					+ SCanvas::Slot()
					.Position(FVector2D(102.6f, 476.4f))
					.Size(FVector2D(158.f, 44.f))
					[
						MakeEmptyTile()
					]
					+ SCanvas::Slot()
					.Position(FVector2D(37.f, 318.f))
					.Size(FVector2D(158.f, 44.f))
					[
						MakeEmptyTile()
					]
					+ SCanvas::Slot()
					.Position(FVector2D(102.6f, 159.6f))
					.Size(FVector2D(158.f, 44.f))
					[
						MakeEmptyTile()
					]
				]
				+ SOverlay::Slot()
				.HAlign(HAlign_Center)
				.VAlign(VAlign_Center)
				[
					SNew(SBox)
					.WidthOverride(178.f)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot()
						.AutoHeight()
						.HAlign(HAlign_Center)
						[
							SAssignNew(HubTitleText, STextBlock)
							.Font(NWSStyle::Font("Bold", 13.f, 110))
							.ColorAndOpacity(FSlateColor(NWSStyle::AccentBright()))
						]
						+ SVerticalBox::Slot()
						.AutoHeight()
						.HAlign(HAlign_Center)
						.Padding(0.f, 6.f, 0.f, 0.f)
						[
							SAssignNew(HubHintText, STextBlock)
							.Font(NWSStyle::Font("Regular", 8.5f, 90))
							.ColorAndOpacity(FSlateColor(NWSStyle::TextLight()))
						]
					]
				]
			]
		]
	];

	UpdateHubText();
}

FReply SNWSEmoteWheel::OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
	if (InKeyEvent.GetKey() == EKeys::Escape)
	{
		OnCancel.ExecuteIfBound();
		return FReply::Handled();
	}
	return SCompoundWidget::OnKeyDown(MyGeometry, InKeyEvent);
}

FReply SNWSEmoteWheel::OnKeyUp(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
	if (InKeyEvent.GetKey() == EKeys::B)
	{
		if (bEmotesAvailable && !HoveredEmoteId.IsEmpty())
		{
			const FString SelectedEmote = HoveredEmoteId;
			OnUiClick.ExecuteIfBound();
			OnSelect.ExecuteIfBound(SelectedEmote);
		}
		else
		{
			OnCancel.ExecuteIfBound();
		}
		return FReply::Handled();
	}
	return SCompoundWidget::OnKeyUp(MyGeometry, InKeyEvent);
}
