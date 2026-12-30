#include "SNWSStoryChapters.h"

#include "Brushes/SlateColorBrush.h"
#include "Input/Reply.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateTypes.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SUniformGridPanel.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	const FLinearColor StoryRed(0.86f, 0.028f, 0.024f, 1.0f);
	const FLinearColor StoryRedDim(0.38f, 0.04f, 0.035f, 1.0f);
	const FLinearColor StoryPaper(0.94f, 0.92f, 0.90f, 1.0f);

	FSlateFontInfo StoryFont(const FName& Typeface, float Size, int32 LetterSpacing = 0)
	{
		FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle(Typeface, Size);
		Font.LetterSpacing = LetterSpacing;
		return Font;
	}

	const FButtonStyle& GetStoryChapterButtonStyle()
	{
		static const FButtonStyle Style = []()
		{
			FButtonStyle Result;
			Result.SetNormal(FSlateColorBrush(FLinearColor(0.035f, 0.010f, 0.010f, 1.0f)));
			Result.SetHovered(FSlateColorBrush(FLinearColor(0.70f, 0.022f, 0.018f, 1.0f)));
			Result.SetPressed(FSlateColorBrush(FLinearColor(0.86f, 0.028f, 0.024f, 1.0f)));
			Result.SetDisabled(FSlateColorBrush(FLinearColor(0.015f, 0.015f, 0.015f, 1.0f)));
			Result.SetNormalPadding(FMargin(0.f));
			Result.SetPressedPadding(FMargin(0.f));
			return Result;
		}();
		return Style;
	}

	const FButtonStyle& GetStoryBackButtonStyle()
	{
		static const FButtonStyle Style = []()
		{
			FButtonStyle Result;
			Result.SetNormal(FSlateColorBrush(FLinearColor(0.018f, 0.018f, 0.018f, 1.0f)));
			Result.SetHovered(FSlateColorBrush(FLinearColor(0.70f, 0.022f, 0.018f, 1.0f)));
			Result.SetPressed(FSlateColorBrush(FLinearColor(0.86f, 0.028f, 0.024f, 1.0f)));
			Result.SetDisabled(FSlateColorBrush(FLinearColor(0.02f, 0.02f, 0.02f, 1.0f)));
			Result.SetNormalPadding(FMargin(0.f));
			Result.SetPressedPadding(FMargin(0.f));
			return Result;
		}();
		return Style;
	}

	TSharedRef<SWidget> MakeLockedTile(int32 ChapterNumber)
	{
		return SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(FLinearColor(0.17f, 0.028f, 0.025f, 1.0f))
			.Padding(FMargin(1.f))
			[
				SNew(SBox)
				.WidthOverride(216.f)
				.HeightOverride(112.f)
				[
					SNew(SBorder)
					.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
					.BorderBackgroundColor(FLinearColor(0.016f, 0.014f, 0.014f, 1.0f))
					.Padding(FMargin(16.f, 11.f))
					[
						SNew(SOverlay)
						+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top)
						[
							SNew(STextBlock)
							.Text(FText::FromString(FString::Printf(TEXT("ГЛАВА %02d"), ChapterNumber)))
							.Font(StoryFont("Bold", 11.f, 140))
							.ColorAndOpacity(FSlateColor(FLinearColor(0.30f, 0.035f, 0.03f, 1.0f)))
						]
						+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Center)
						[
							SNew(STextBlock)
							.Text(FText::FromString(TEXT("—")))
							.Font(StoryFont("Bold", 24.f, 0))
							.ColorAndOpacity(FSlateColor(FLinearColor(0.19f, 0.035f, 0.03f, 1.0f)))
						]
						+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom)
						[
							SNew(STextBlock)
							.Text(FText::FromString(TEXT("ЗАКРЫТО")))
							.Font(StoryFont("Bold", 9.5f, 180))
							.ColorAndOpacity(FSlateColor(FLinearColor(0.27f, 0.035f, 0.03f, 1.0f)))
						]
					]
				]
			];
	}
}

void SNWSStoryChapters::Construct(const FArguments& InArgs)
{
	OnChapterSelected = InArgs._OnChapterSelected;
	OnBack = InArgs._OnBack;
	OnUiHover = InArgs._OnUiHover;
	OnUiClick = InArgs._OnUiClick;

	TSharedPtr<bool> Hovered = MakeShared<bool>(false);
	TSharedRef<SWidget> FirstChapter =
		SNew(SBorder)
		.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
		.BorderBackgroundColor(StoryRed)
		.Padding(FMargin(2.f))
		[
			SNew(SBox)
			.WidthOverride(216.f)
			.HeightOverride(112.f)
			[
				SNew(SButton)
				.ButtonStyle(&GetStoryChapterButtonStyle())
				.ContentPadding(FMargin(0.f))
				.OnHovered(FSimpleDelegate::CreateLambda([Hovered, HoverSound = OnUiHover]()
				{
					*Hovered = true;
					HoverSound.ExecuteIfBound();
				}))
				.OnUnhovered(FSimpleDelegate::CreateLambda([Hovered]()
				{
					*Hovered = false;
				}))
				.OnClicked(FOnClicked::CreateLambda([Selected = OnChapterSelected, ClickSound = OnUiClick]()
				{
					ClickSound.ExecuteIfBound();
					Selected.ExecuteIfBound(0);
					return FReply::Handled();
				}))
				[
					SNew(SBorder)
					.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
					.BorderBackgroundColor_Lambda([Hovered]()
					{
						return *Hovered
							? FLinearColor(0.70f, 0.022f, 0.018f, 1.0f)
							: FLinearColor(0.035f, 0.010f, 0.010f, 1.0f);
					})
					.Padding(FMargin(16.f, 11.f))
					[
						SNew(SOverlay)
						+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top)
						[
							SNew(STextBlock)
							.Text(FText::FromString(TEXT("ГЛАВА 01")))
							.Font(StoryFont("Bold", 11.f, 140))
							.ColorAndOpacity_Lambda([Hovered]()
							{
								return FSlateColor(*Hovered ? FLinearColor(1.f, 0.89f, 0.85f, 1.f) : FLinearColor(0.72f, 0.08f, 0.065f, 1.0f));
							})
						]
						+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Center)
						[
							SNew(STextBlock)
							.Text(FText::FromString(TEXT("ЭТИ СНЫ")))
							.Font(StoryFont("Bold", 21.f, 35))
							.ColorAndOpacity(FSlateColor(StoryPaper))
						]
						+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom)
						[
							SNew(STextBlock)
							.Text(FText::FromString(TEXT("ЗАВЕРШЕНО НА 100%")))
							.Font(StoryFont("Bold", 9.5f, 180))
							.ColorAndOpacity_Lambda([Hovered]()
							{
								return FSlateColor(*Hovered ? FLinearColor(1.f, 0.92f, 0.88f, 0.9f) : FLinearColor(0.63f, 0.52f, 0.5f, 1.0f));
							})
						]
					]
				]
			]
	];

	TSharedPtr<bool> Hovered2 = MakeShared<bool>(false);
	TSharedRef<SWidget> SecondChapter =
		SNew(SBorder)
		.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
		.BorderBackgroundColor(StoryRed)
		.Padding(FMargin(2.f))
		[
			SNew(SBox)
			.WidthOverride(216.f)
			.HeightOverride(112.f)
			[
				SNew(SButton)
				.ButtonStyle(&GetStoryChapterButtonStyle())
				.ContentPadding(FMargin(0.f))
				.OnHovered(FSimpleDelegate::CreateLambda([Hovered2, HoverSound = OnUiHover]()
				{
					*Hovered2 = true;
					HoverSound.ExecuteIfBound();
				}))
				.OnUnhovered(FSimpleDelegate::CreateLambda([Hovered2]()
				{
					*Hovered2 = false;
				}))
				.OnClicked(FOnClicked::CreateLambda([Selected = OnChapterSelected, ClickSound = OnUiClick]()
				{
					ClickSound.ExecuteIfBound();
					Selected.ExecuteIfBound(1);
					return FReply::Handled();
				}))
				[
					SNew(SBorder)
					.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
					.BorderBackgroundColor_Lambda([Hovered2]()
					{
						return *Hovered2
							? FLinearColor(0.70f, 0.022f, 0.018f, 1.0f)
							: FLinearColor(0.035f, 0.010f, 0.010f, 1.0f);
					})
					.Padding(FMargin(16.f, 11.f))
					[
						SNew(SOverlay)
						+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top)
						[
							SNew(STextBlock)
							.Text(FText::FromString(TEXT("ГЛАВА 02")))
							.Font(StoryFont("Bold", 11.f, 140))
							.ColorAndOpacity_Lambda([Hovered2]()
							{
								return FSlateColor(*Hovered2 ? FLinearColor(1.f, 0.89f, 0.85f, 1.f) : FLinearColor(0.72f, 0.08f, 0.065f, 1.0f));
							})
						]
						+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Center)
						[
							SNew(STextBlock)
							.Text(FText::FromString(TEXT("никого нет.")))
							.Font(StoryFont("Italic", 20.f, 10))
							.ColorAndOpacity(FSlateColor(StoryPaper))
						]
						+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom)
						[
							SNew(STextBlock)
							.Text(FText::FromString(TEXT("ДОСТУПНО")))
							.Font(StoryFont("Bold", 9.5f, 180))
							.ColorAndOpacity_Lambda([Hovered2]()
							{
								return FSlateColor(*Hovered2 ? FLinearColor(1.f, 0.92f, 0.88f, 0.9f) : FLinearColor(0.63f, 0.52f, 0.5f, 1.0f));
							})
						]
					]
				]
			]
		];

	TSharedRef<SUniformGridPanel> Grid = SNew(SUniformGridPanel).SlotPadding(FMargin(8.f));
	Grid->AddSlot(0, 0)[FirstChapter];
	Grid->AddSlot(1, 0)[SecondChapter];
	for (int32 Index = 2; Index < 10; ++Index)
	{
		Grid->AddSlot(Index % 5, Index / 5)[MakeLockedTile(Index + 1)];
	}

	ChildSlot
	[
		SNew(SOverlay)
		+ SOverlay::Slot()
		[
			SNew(SImage)
			.Image(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.ColorAndOpacity(FLinearColor(0.003f, 0.003f, 0.004f, 0.995f))
		]
		+ SOverlay::Slot()
		[
			SNew(SImage)
			.Image(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.ColorAndOpacity(FLinearColor(0.055f, 0.004f, 0.004f, 0.7f))
		]
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Fill)
		[
			SNew(SBox).WidthOverride(8.f)
			[
				SNew(SImage)
				.Image(FCoreStyle::Get().GetBrush("WhiteBrush"))
				.ColorAndOpacity(StoryRed)
			]
		]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
			[
				SNew(SBox).WidthOverride(88.f).HeightOverride(4.f)
				[
					SNew(SImage).Image(FCoreStyle::Get().GetBrush("WhiteBrush")).ColorAndOpacity(StoryRed)
				]
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 12.f, 0.f, 0.f)
			[
				SNew(STextBlock)
				.Text(FText::FromString(TEXT("СЮЖЕТНЫЙ РЕЖИМ  /  СНЫ")))
				.Font(StoryFont("Bold", 12.f, 190))
				.ColorAndOpacity(FSlateColor(FLinearColor(0.78f, 0.08f, 0.065f, 1.0f)))
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 7.f, 0.f, 0.f)
			[
				SNew(STextBlock)
				.Text(FText::FromString(TEXT("ВЫБЕРИТЕ ГЛАВУ")))
				.Font(StoryFont("Black", 46.f, 25))
				.ColorAndOpacity(FSlateColor(FLinearColor(0.88f, 0.035f, 0.028f, 1.0f)))
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 7.f, 0.f, 0.f)
			[
				SNew(STextBlock)
				.Text(FText::FromString(TEXT("10 ГЛАВ  •  ДОСТУПНЫ ГЛАВЫ 01–02")))
				.Font(StoryFont("Regular", 11.5f, 140))
				.ColorAndOpacity(FSlateColor(FLinearColor(0.48f, 0.10f, 0.09f, 1.0f)))
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 26.f, 0.f, 0.f)
			[
				Grid
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 15.f, 0.f, 0.f)
			[
				SNew(SBorder)
				.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
				.BorderBackgroundColor(FLinearColor(0.34f, 0.035f, 0.03f, 1.0f))
				.Padding(FMargin(1.f))
				[
					SNew(SBox).WidthOverride(190.f).HeightOverride(40.f)
					[
						SNew(SButton)
						.ButtonStyle(&GetStoryBackButtonStyle())
						.ContentPadding(FMargin(0.f))
						.HAlign(HAlign_Center)
						.VAlign(VAlign_Center)
						.OnHovered(FSimpleDelegate::CreateLambda([HoverSound = OnUiHover]()
						{
							HoverSound.ExecuteIfBound();
						}))
						.OnClicked(FOnClicked::CreateLambda([Back = OnBack, ClickSound = OnUiClick]()
						{
							ClickSound.ExecuteIfBound();
							Back.ExecuteIfBound();
							return FReply::Handled();
						}))
						[
							SNew(STextBlock)
							.Text(FText::FromString(TEXT("НАЗАД")))
							.Font(StoryFont("Bold", 14.f, 170))
							.ColorAndOpacity(FSlateColor(FLinearColor(0.86f, 0.09f, 0.07f, 1.0f)))
						]
					]
				]
			]
		]
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(54.f, 34.f, 0.f, 0.f)
		[
			SNew(STextBlock)
			.Text(FText::FromString(TEXT("NWS  /  ИСТОРИЯ")))
			.Font(StoryFont("Bold", 12.f, 180))
			.ColorAndOpacity(FSlateColor(FLinearColor(0.52f, 0.06f, 0.05f, 1.0f)))
		]
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(0.f, 34.f, 54.f, 0.f)
		[
			SNew(STextBlock)
			.Text(FText::FromString(TEXT("ГЛАВЫ 01–02 ИЗ 10")))
			.Font(StoryFont("Bold", 12.f, 180))
			.ColorAndOpacity(FSlateColor(FLinearColor(0.52f, 0.06f, 0.05f, 1.0f)))
		]
		+ SOverlay::Slot().HAlign(HAlign_Fill).VAlign(VAlign_Fill)
		[
			SAssignNew(FadeOverlay, SImage)
			.Image(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.ColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.f))
			.Visibility(EVisibility::Collapsed)
		]
	];
}

void SNWSStoryChapters::SetTransitionAlpha(float Alpha)
{
	if (FadeOverlay.IsValid())
	{
		const float Clamped = FMath::Clamp(Alpha, 0.f, 1.f);
		FadeOverlay->SetColorAndOpacity(FSlateColor(FLinearColor(0.f, 0.f, 0.f, Clamped)));
		FadeOverlay->SetVisibility(Clamped > 0.001f ? EVisibility::HitTestInvisible : EVisibility::Collapsed);
	}
}
