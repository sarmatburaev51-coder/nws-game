#include "SNWSPlaySetupPanel.h"

#include "Input/Reply.h"
#include "NWSCharacterCatalog.h"
#include "NWSSlateStyle.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"

namespace
{
	FText Txt(const TCHAR* Literal)
	{
		return FText::FromString(Literal);
	}

	TSharedRef<SWidget> MakeAccentLine(float Width, float Height, const FLinearColor& Color)
	{
		return SNew(SBox)
			.WidthOverride(Width)
			.HeightOverride(Height)
			[
				SNew(SImage)
				.Image(FCoreStyle::Get().GetBrush("WhiteBrush"))
				.ColorAndOpacity(FSlateColor(Color))
			];
	}

	TSharedRef<SWidget> MakeSetupButton(
		const FText& Label,
		FOnClicked OnClicked,
		FSimpleDelegate OnUiHover,
		float Width,
		float Height,
		bool bPrimary = false)
	{
		TSharedPtr<bool> bHovered = MakeShared<bool>(false);

		TSharedRef<SButton> Button =
			SNew(SButton)
			.ButtonStyle(&NWSStyle::ButtonStyle())
			.ContentPadding(FMargin(16.f, 8.f))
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
			.OnClicked(OnClicked)
			[
				SNew(STextBlock)
				.Text(Label)
				.Font(NWSStyle::Font("Bold", 13.f, 90))
				.ColorAndOpacity_Lambda([bHovered]()
				{
					return FSlateColor(*bHovered ? NWSStyle::PanelBlack() : NWSStyle::AccentBright());
				})
			];

		return SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(bPrimary ? NWSStyle::AccentBright() : NWSStyle::Accent())
			.Padding(FMargin(1.f))
			[
				SNew(SBox)
				.WidthOverride(Width)
				.HeightOverride(Height)
				[
					Button
				]
			];
	}

	TSharedRef<SWidget> MakeRoleCard(
		const FText& Tag,
		const FText& Title,
		const FText& Description,
		FOnClicked OnClicked,
		FSimpleDelegate OnUiHover)
	{
		TSharedPtr<bool> bHovered = MakeShared<bool>(false);

		return SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor_Lambda([bHovered]()
			{
				return FSlateColor(*bHovered ? NWSStyle::AccentBright() : NWSStyle::Accent());
			})
			.Padding(FMargin(2.f))
			[
				SNew(SButton)
				.ButtonStyle(&NWSStyle::ButtonStyle())
				.ContentPadding(FMargin(0.f))
				.OnHovered(FSimpleDelegate::CreateLambda([bHovered, OnUiHover]()
				{
					*bHovered = true;
					OnUiHover.ExecuteIfBound();
				}))
				.OnUnhovered(FSimpleDelegate::CreateLambda([bHovered]()
				{
					*bHovered = false;
				}))
				.OnClicked(OnClicked)
				[
					SNew(SBox)
					.WidthOverride(370.f)
					.HeightOverride(236.f)
					.HAlign(HAlign_Center)
					.VAlign(VAlign_Center)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot()
						.AutoHeight()
						.HAlign(HAlign_Center)
						[
							SNew(STextBlock)
							.Text(Tag)
							.Font(NWSStyle::Font("Bold", 10.f, 160))
							.ColorAndOpacity_Lambda([bHovered]()
							{
								return FSlateColor(*bHovered ? NWSStyle::PanelBlack() : NWSStyle::AccentBright());
							})
						]
						+ SVerticalBox::Slot()
						.AutoHeight()
						.HAlign(HAlign_Center)
						.Padding(0.f, 11.f, 0.f, 0.f)
						[
							SNew(STextBlock)
							.Text(Title)
							.Font(NWSStyle::Font("Black", 30.f, 20))
							.ColorAndOpacity_Lambda([bHovered]()
							{
								return FSlateColor(*bHovered ? NWSStyle::PanelBlack() : NWSStyle::AccentBright());
							})
						]
						+ SVerticalBox::Slot()
						.AutoHeight()
						.HAlign(HAlign_Center)
						.Padding(0.f, 13.f, 0.f, 0.f)
						[
							MakeAccentLine(44.f, 2.f, FLinearColor(0.30f, 0.02f, 0.02f, 1.0f))
						]
						+ SVerticalBox::Slot()
						.AutoHeight()
						.HAlign(HAlign_Center)
						.Padding(0.f, 13.f, 0.f, 0.f)
						[
							SNew(SBox)
							.WidthOverride(310.f)
							[
								SNew(STextBlock)
								.Text(Description)
								.Font(NWSStyle::Font("Regular", 12.f))
								.AutoWrapText(true)
								.ColorAndOpacity_Lambda([bHovered]()
								{
									return FSlateColor(*bHovered
										? FLinearColor(0.02f, 0.02f, 0.02f, 1.0f)
										: FLinearColor(0.60f, 0.08f, 0.07f, 1.0f));
								})
							]
						]
						+ SVerticalBox::Slot()
						.AutoHeight()
						.HAlign(HAlign_Center)
						.Padding(0.f, 19.f, 0.f, 0.f)
						[
							SNew(STextBlock)
							.Text(Txt(TEXT("\u041D\u0410\u0416\u041C\u0418\u0422\u0415, \u0427\u0422\u041E\u0411\u042B \u0412\u042B\u0411\u0420\u0410\u0422\u042C")))
							.Font(NWSStyle::Font("Bold", 9.f, 130))
							.ColorAndOpacity_Lambda([bHovered]()
							{
								return FSlateColor(*bHovered ? NWSStyle::PanelBlack() : NWSStyle::AccentDim());
							})
						]
					]
				]
			];
	}

	TSharedRef<SWidget> MakeStepIndicator(bool bCharacterStep)
	{
		const FLinearColor ActiveColor = NWSStyle::AccentBright();
		const FLinearColor InactiveColor = NWSStyle::AccentDim();
		const FLinearColor SeparatorColor = FLinearColor(0.30f, 0.025f, 0.025f, 1.0f);

		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot()
			.AutoWidth()
			[
				SNew(STextBlock)
				.Text(Txt(TEXT("01")))
				.Font(NWSStyle::Font("Bold", 10.f, 120))
				.ColorAndOpacity(FSlateColor(bCharacterStep ? InactiveColor : ActiveColor))
			]
			+ SHorizontalBox::Slot()
			.AutoWidth()
			.Padding(8.f, 0.f, 0.f, 0.f)
			[
				SNew(STextBlock)
				.Text(Txt(TEXT("\u0420\u041E\u041B\u042C")))
				.Font(NWSStyle::Font("Bold", 10.f, 160))
				.ColorAndOpacity(FSlateColor(bCharacterStep ? InactiveColor : ActiveColor))
			]
			+ SHorizontalBox::Slot()
			.AutoWidth()
			.Padding(18.f, 0.f, 18.f, 0.f)
			[
				SNew(STextBlock)
				.Text(Txt(TEXT("/")))
				.Font(NWSStyle::Font("Regular", 10.f, 120))
				.ColorAndOpacity(FSlateColor(SeparatorColor))
			]
			+ SHorizontalBox::Slot()
			.AutoWidth()
			[
				SNew(STextBlock)
				.Text(Txt(TEXT("02")))
				.Font(NWSStyle::Font("Bold", 10.f, 120))
				.ColorAndOpacity(FSlateColor(bCharacterStep ? ActiveColor : InactiveColor))
			]
			+ SHorizontalBox::Slot()
			.AutoWidth()
			.Padding(8.f, 0.f, 0.f, 0.f)
			[
				SNew(STextBlock)
				.Text(Txt(TEXT("\u041F\u0415\u0420\u0421\u041E\u041D\u0410\u0416")))
				.Font(NWSStyle::Font("Bold", 10.f, 160))
				.ColorAndOpacity(FSlateColor(bCharacterStep ? ActiveColor : InactiveColor))
			];
	}

	TSharedRef<SWidget> MakeStageShell(const FSlateBrush* Backdrop, TSharedRef<SWidget> CenterContent)
	{
		return SNew(SOverlay)
			+ SOverlay::Slot()
			[
				SNew(SImage)
				.Image(FCoreStyle::Get().GetBrush("WhiteBrush"))
				.ColorAndOpacity(FSlateColor(NWSStyle::PanelBlack()))
			]
			+ SOverlay::Slot()
			[
				SNew(SImage)
				.Image(Backdrop)
				.ColorAndOpacity(FSlateColor(FLinearColor(1.f, 1.f, 1.f, 1.f)))
			]
			+ SOverlay::Slot()
			.HAlign(HAlign_Left)
			.VAlign(VAlign_Fill)
			[
				SNew(SBox)
				.WidthOverride(8.f)
				[
					SNew(SImage)
					.Image(FCoreStyle::Get().GetBrush("WhiteBrush"))
					.ColorAndOpacity(FSlateColor(NWSStyle::Accent()))
				]
			]
			+ SOverlay::Slot()
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			[
				CenterContent
			]
			+ SOverlay::Slot()
			.HAlign(HAlign_Right)
			.VAlign(VAlign_Top)
			.Padding(FMargin(0.f, 42.f, 60.f, 0.f))
			[
				SNew(STextBlock)
				.Text(Txt(TEXT("\u0412\u0415\u0420\u0421\u0418\u042F 5.5 ALPHA")))
				.Font(NWSStyle::Font("Bold", 15.f, 180))
				.ColorAndOpacity(FSlateColor(NWSStyle::AccentBright()))
			];
	}
}

void SNWSPlaySetupPanel::Construct(const FArguments& InArgs)
{
	OnBack = InArgs._OnBack;
	OnStartGame = InArgs._OnStartGame;
	OnUiClick = InArgs._OnUiClick;
	OnUiHover = InArgs._OnUiHover;
	BackdropBrush = InArgs._BackdropBrush;
	KillerCardBrush = InArgs._KillerCardBrush;

	const TArray<NWSCharacters::FCharacterEntry>& Survivors = NWSCharacters::GetSurvivors();
	SelectedSurvivorIndex = 0;
	for (int32 Index = 0; Index < Survivors.Num(); ++Index)
	{
		if (InArgs._SelectedSurvivor.Equals(Survivors[Index].Id, ESearchCase::IgnoreCase))
		{
			SelectedSurvivorIndex = Index;
			break;
		}
	}
	SelectedSurvivorId = Survivors.IsValidIndex(SelectedSurvivorIndex)
		? Survivors[SelectedSurvivorIndex].Id
		: FString();

	ChildSlot
	[
		SAssignNew(StageSwitcher, SWidgetSwitcher)
		+ SWidgetSwitcher::Slot()
		[
			BuildRoleStage()
		]
		+ SWidgetSwitcher::Slot()
		[
			BuildSurvivorStage()
		]
		+ SWidgetSwitcher::Slot()
		[
			BuildKillerStage()
		]
	];

	StageSwitcher->SetActiveWidgetIndex(0);
}

TSharedRef<SWidget> SNWSPlaySetupPanel::BuildRoleStage()
{
	const FText TagAvailable = Txt(TEXT("\u0414\u041E\u0421\u0422\u0423\u041F\u041D\u041E"));
	const FText TitleSurvivor = Txt(TEXT("\u0412\u042B\u0416\u0418\u0412\u0428\u0418\u0419"));
	const FText TitleKiller = Txt(TEXT("\u0423\u0411\u0418\u0419\u0426\u0410"));
	const FText DescSurvivor = Txt(
		TEXT("\u041F\u0435\u0440\u0435\u0436\u0438\u0442\u044C \u043D\u043E\u0447\u044C \u0438 \u043D\u0435 \u043F\u043E\u043F\u0430\u0441\u0442\u044C\u0441\u044F \u0443\u0431\u0438\u0439\u0446\u0435. \u0414\u043E\u0441\u0442\u0443\u043F\u043D\u043E 9 \u043F\u0435\u0440\u0441\u043E\u043D\u0430\u0436\u0435\u0439."));
	const FText DescKiller = Txt(
		TEXT("\u041E\u0445\u043E\u0442\u0430 \u043D\u0430 \u0432\u044B\u0436\u0438\u0432\u0448\u0438\u0445. \u0414\u043E\u0441\u0442\u0443\u043F\u0435\u043D: \u0421\u0430\u0440\u043C\u0430\u0442."));

	const TSharedRef<SWidget> SurvivorCard = MakeRoleCard(
		TagAvailable, TitleSurvivor, DescSurvivor,
		FOnClicked::CreateLambda([this]()
		{
			OnUiClick.ExecuteIfBound();
			if (StageSwitcher.IsValid())
			{
				StageSwitcher->SetActiveWidgetIndex(1);
			}
			return FReply::Handled();
		}),
		OnUiHover);

	const TSharedRef<SWidget> KillerCard = MakeRoleCard(
		TagAvailable, TitleKiller, DescKiller,
		FOnClicked::CreateLambda([this]()
		{
			OnUiClick.ExecuteIfBound();
			if (StageSwitcher.IsValid())
			{
				StageSwitcher->SetActiveWidgetIndex(2);
			}
			return FReply::Handled();
		}),
		OnUiHover);

	const TSharedRef<SWidget> BackButton = MakeSetupButton(
		Txt(TEXT("\u041D\u0410\u0417\u0410\u0414")),
		FOnClicked::CreateLambda([this]()
		{
			OnUiClick.ExecuteIfBound();
			OnBack.ExecuteIfBound();
			return FReply::Handled();
		}),
		OnUiHover, 180.f, 42.f);

	const TSharedRef<SWidget> Content =
		SNew(SBox)
		.WidthOverride(772.f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot()
			.AutoHeight()
			.HAlign(HAlign_Center)
			[
				MakeStepIndicator(false)
			]
			+ SVerticalBox::Slot()
			.AutoHeight()
			.HAlign(HAlign_Center)
			.Padding(0.f, 12.f, 0.f, 0.f)
			[
				MakeAccentLine(96.f, 5.f, NWSStyle::Accent())
			]
			+ SVerticalBox::Slot()
			.AutoHeight()
			.HAlign(HAlign_Center)
			.Padding(0.f, 14.f, 0.f, 0.f)
			[
				SNew(STextBlock)
				.Text(Txt(TEXT("\u0412\u042B\u0411\u0415\u0420\u0418\u0422\u0415 \u0420\u041E\u041B\u042C")))
				.Font(NWSStyle::Font("Black", 42.f, 20))
				.ColorAndOpacity(FSlateColor(NWSStyle::Accent()))
				.ShadowOffset(FVector2D(3.f, 3.f))
				.ShadowColorAndOpacity(FLinearColor(0.13f, 0.f, 0.f, 1.f))
			]
			+ SVerticalBox::Slot()
			.AutoHeight()
			.HAlign(HAlign_Center)
			.Padding(0.f, 8.f, 0.f, 0.f)
			[
				SNew(STextBlock)
				.Text(FText::FromString(FString::Printf(
					TEXT("%s  /  %s"), *TitleSurvivor.ToString(), *TitleKiller.ToString())))
				.Font(NWSStyle::Font("Regular", 11.5f, 180))
				.ColorAndOpacity(FSlateColor(NWSStyle::TextDim()))
			]
			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(0.f, 26.f, 0.f, 0.f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot()
				.AutoWidth()
				[
					SurvivorCard
				]
				+ SHorizontalBox::Slot()
				.AutoWidth()
				.Padding(24.f, 0.f, 0.f, 0.f)
				[
					KillerCard
				]
			]
			+ SVerticalBox::Slot()
			.AutoHeight()
			.HAlign(HAlign_Center)
			.Padding(0.f, 22.f, 0.f, 0.f)
			[
				BackButton
			]
		];

	return MakeStageShell(&BackdropBrush, Content);
}

TSharedRef<SWidget> SNWSPlaySetupPanel::BuildSurvivorStage()
{
	const TArray<NWSCharacters::FCharacterEntry>& Survivors = NWSCharacters::GetSurvivors();
	const int32 RowCount = (Survivors.Num() + 2) / 3;

	TSharedRef<SVerticalBox> Grid = SNew(SVerticalBox);
	for (int32 Row = 0; Row < RowCount; ++Row)
	{
		TSharedRef<SHorizontalBox> RowBox = SNew(SHorizontalBox);
		for (int32 Column = 0; Column < 3; ++Column)
		{
			const int32 Index = Row * 3 + Column;
			if (!Survivors.IsValidIndex(Index))
			{
				continue;
			}

			TSharedPtr<bool> bHovered = MakeShared<bool>(false);
			const FString NumberLabel = FString::Printf(TEXT("%02d"), Index + 1);

			RowBox->AddSlot()
			.AutoWidth()
			.Padding(Column == 2 ? FMargin(0.f) : FMargin(0.f, 0.f, 14.f, 0.f))
			[
				SNew(SBorder)
				.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
				.BorderBackgroundColor_Lambda([this, Index]()
				{
					return FSlateColor(SelectedSurvivorIndex == Index
						? FLinearColor(1.0f, 0.86f, 0.80f, 1.0f)
						: NWSStyle::Accent());
				})
				.Padding(FMargin(2.f))
				[
					SNew(SButton)
					.ButtonStyle(&NWSStyle::ButtonStyle())
					.ContentPadding(FMargin(0.f))
					.OnHovered(FSimpleDelegate::CreateLambda([this, bHovered]()
					{
						*bHovered = true;
						OnUiHover.ExecuteIfBound();
					}))
					.OnUnhovered(FSimpleDelegate::CreateLambda([bHovered]()
					{
						*bHovered = false;
					}))
					.OnClicked(FOnClicked::CreateLambda([this, Index]()
					{
						OnUiClick.ExecuteIfBound();
						SelectSurvivor(Index);
						return FReply::Handled();
					}))
					[
						SNew(SBox)
						.WidthOverride(244.f)
						.HeightOverride(48.f)
						[
							SNew(SOverlay)
							+ SOverlay::Slot()
							.HAlign(HAlign_Left)
							.VAlign(VAlign_Center)
							.Padding(14.f, 0.f, 0.f, 0.f)
							[
								SNew(STextBlock)
								.Text(FText::FromString(NumberLabel))
								.Font(NWSStyle::Font("Bold", 9.f, 110))
								.ColorAndOpacity_Lambda([this, Index, bHovered]()
								{
									if (*bHovered)
									{
										return FSlateColor(NWSStyle::PanelBlack());
									}
									return FSlateColor(SelectedSurvivorIndex == Index
										? NWSStyle::TextLight()
										: NWSStyle::AccentDim());
								})
							]
							+ SOverlay::Slot()
							.HAlign(HAlign_Center)
							.VAlign(VAlign_Center)
							[
								SNew(STextBlock)
								.Text(FText::FromString(Survivors[Index].Name))
								.Font(NWSStyle::Font("Bold", 16.f, 60))
								.ColorAndOpacity_Lambda([this, Index, bHovered]()
								{
									if (*bHovered)
									{
										return FSlateColor(NWSStyle::PanelBlack());
									}
									return FSlateColor(SelectedSurvivorIndex == Index
										? FLinearColor(1.0f, 0.86f, 0.80f, 1.0f)
										: NWSStyle::AccentBright());
								})
							]
						]
					]
				]
			];
		}

		Grid->AddSlot()
		.AutoHeight()
		.Padding(Row == RowCount - 1 ? FMargin(0.f) : FMargin(0.f, 0.f, 0.f, 10.f))
		[
			RowBox
		];
	}

	const TSharedRef<SWidget> BackButton = MakeSetupButton(
		Txt(TEXT("\u041D\u0410\u0417\u0410\u0414")),
		FOnClicked::CreateLambda([this]()
		{
			OnUiClick.ExecuteIfBound();
			if (StageSwitcher.IsValid())
			{
				StageSwitcher->SetActiveWidgetIndex(0);
			}
			return FReply::Handled();
		}),
		OnUiHover, 180.f, 42.f);

	const TSharedRef<SWidget> StartButton = MakeSetupButton(
		Txt(TEXT("\u041D\u0410\u0427\u0410\u0422\u042C \u0418\u0413\u0420\u0423")),
		FOnClicked::CreateLambda([this]()
		{
			OnUiClick.ExecuteIfBound();
			if (!SelectedSurvivorId.IsEmpty())
			{
				OnStartGame.ExecuteIfBound(TEXT("Survivor"), SelectedSurvivorId);
			}
			return FReply::Handled();
		}),
		OnUiHover, 220.f, 42.f, true);

	const FString InitialName = Survivors.IsValidIndex(SelectedSurvivorIndex)
		? Survivors[SelectedSurvivorIndex].Name
		: FString();

	const TSharedRef<SWidget> Content =
		SNew(SBox)
		.WidthOverride(772.f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot()
			.AutoHeight()
			.HAlign(HAlign_Center)
			[
				MakeStepIndicator(true)
			]
			+ SVerticalBox::Slot()
			.AutoHeight()
			.HAlign(HAlign_Center)
			.Padding(0.f, 12.f, 0.f, 0.f)
			[
				MakeAccentLine(96.f, 5.f, NWSStyle::Accent())
			]
			+ SVerticalBox::Slot()
			.AutoHeight()
			.HAlign(HAlign_Center)
			.Padding(0.f, 12.f, 0.f, 0.f)
			[
				SNew(STextBlock)
				.Text(Txt(TEXT("\u0412\u042B\u0411\u0415\u0420\u0418\u0422\u0415 \u0412\u042B\u0416\u0418\u0412\u0428\u0415\u0413\u041E")))
				.Font(NWSStyle::Font("Black", 38.f, 12))
				.ColorAndOpacity(FSlateColor(NWSStyle::Accent()))
				.ShadowOffset(FVector2D(3.f, 3.f))
				.ShadowColorAndOpacity(FLinearColor(0.13f, 0.f, 0.f, 1.f))
			]
			+ SVerticalBox::Slot()
			.AutoHeight()
			.HAlign(HAlign_Center)
			.Padding(0.f, 6.f, 0.f, 0.f)
			[
				SNew(STextBlock)
				.Text(Txt(TEXT("\u0420\u0415\u0416\u0418\u041C \u0412\u042B\u0416\u0418\u0412\u0428\u0415\u0413\u041E  /  9 \u041F\u0415\u0420\u0421\u041E\u041D\u0410\u0416\u0415\u0419")))
				.Font(NWSStyle::Font("Regular", 11.f, 180))
				.ColorAndOpacity(FSlateColor(NWSStyle::TextDim()))
			]
			+ SVerticalBox::Slot()
			.AutoHeight()
			.HAlign(HAlign_Center)
			.Padding(0.f, 10.f, 0.f, 0.f)
			[
				SNew(SBox)
				.WidthOverride(740.f)
				[
					SNew(STextBlock)
					.Text(Txt(TEXT("\u041C\u043E\u0434\u0435\u043B\u044C \u043F\u0435\u0440\u0441\u043E\u043D\u0430\u0436\u0430 \u043F\u043E\u043A\u0430 \u043E\u0434\u043D\u0430 \u0434\u043B\u044F \u0432\u0441\u0435\u0445 \u2014 \u0432\u043D\u0435\u0448\u043D\u043E\u0441\u0442\u044C \u043F\u043E\u044F\u0432\u0438\u0442\u0441\u044F \u043F\u043E\u0437\u0436\u0435.")))
					.Font(NWSStyle::Font("Regular", 11.f))
					.AutoWrapText(true)
					.ColorAndOpacity(FSlateColor(NWSStyle::AccentDim()))
				]
			]
			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(0.f, 18.f, 0.f, 0.f)
			[
				Grid
			]
			+ SVerticalBox::Slot()
			.AutoHeight()
			.HAlign(HAlign_Center)
			.Padding(0.f, 14.f, 0.f, 0.f)
			[
				SAssignNew(SelectionText, STextBlock)
				.Text(FText::FromString(FString::Printf(
					TEXT("\u0412\u042B\u0411\u0420\u0410\u041D\u041E: %s"), *InitialName)))
				.Font(NWSStyle::Font("Bold", 13.f, 80))
				.ColorAndOpacity(FSlateColor(NWSStyle::AccentBright()))
			]
			+ SVerticalBox::Slot()
			.AutoHeight()
			.HAlign(HAlign_Center)
			.Padding(0.f, 18.f, 0.f, 0.f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot()
				.AutoWidth()
				[
					BackButton
				]
				+ SHorizontalBox::Slot()
				.AutoWidth()
				.Padding(14.f, 0.f, 0.f, 0.f)
				[
					StartButton
				]
			]
		];

	return MakeStageShell(&BackdropBrush, Content);
}

TSharedRef<SWidget> SNWSPlaySetupPanel::BuildKillerStage()
{
	const FString SarmatName = NWSCharacters::GetKillers().IsValidIndex(0)
		? NWSCharacters::GetKillers()[0].Name
		: FString(TEXT("\u0421\u0410\u0420\u041C\u0410\u0422"));

	const TSharedRef<SWidget> KillerCard =
		SNew(SBorder)
		.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
		.BorderBackgroundColor(NWSStyle::AccentBright())
		.Padding(FMargin(2.f))
		[
			SNew(SBox)
			.WidthOverride(704.f)
			.HeightOverride(440.f)
			[
				SNew(SOverlay)

				// Fallback fill, then the imported portrait artwork.
				+ SOverlay::Slot()
				[
					SNew(SImage)
					.Image(FCoreStyle::Get().GetBrush("WhiteBrush"))
					.ColorAndOpacity(FSlateColor(NWSStyle::PanelFill(1.0f)))
				]
				+ SOverlay::Slot()
				[
					SNew(SImage)
					.Image(&KillerCardBrush)
				]

				// Text block on the dark left side of the artwork.
				+ SOverlay::Slot()
				.HAlign(HAlign_Left)
				.VAlign(VAlign_Center)
				.Padding(32.f, 0.f, 0.f, 0.f)
				[
					SNew(SBox)
					.WidthOverride(370.f)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot()
						.AutoHeight()
						[
							SNew(STextBlock)
							.Text(Txt(TEXT("\u0423\u0411\u0418\u0419\u0426\u0410 / 01")))
							.Font(NWSStyle::Font("Bold", 10.f, 170))
							.ColorAndOpacity(FSlateColor(NWSStyle::AccentBright()))
						]
						+ SVerticalBox::Slot()
						.AutoHeight()
						.Padding(0.f, 8.f, 0.f, 0.f)
						[
							SNew(STextBlock)
							.Text(FText::FromString(SarmatName))
							.Font(NWSStyle::Font("Black", 38.f, 20))
							.ColorAndOpacity(FSlateColor(NWSStyle::AccentBright()))
							.ShadowOffset(FVector2D(2.f, 2.f))
							.ShadowColorAndOpacity(FLinearColor(0.12f, 0.f, 0.f, 1.f))
						]
						+ SVerticalBox::Slot()
						.AutoHeight()
						.Padding(0.f, 14.f, 0.f, 0.f)
						[
							MakeAccentLine(54.f, 3.f, NWSStyle::AccentBright())
						]
						+ SVerticalBox::Slot()
						.AutoHeight()
						.Padding(0.f, 16.f, 0.f, 0.f)
						[
							SNew(STextBlock)
							.Text(Txt(TEXT("\u041E\u041D \u041D\u0415 \u0422\u041E\u0420\u041E\u041F\u0418\u0422\u0421\u042F")))
							.Font(NWSStyle::Font("Bold", 12.f, 180))
							.ColorAndOpacity(FSlateColor(NWSStyle::TextLight()))
						]
						+ SVerticalBox::Slot()
						.AutoHeight()
						.Padding(0.f, 12.f, 0.f, 0.f)
						[
							SNew(STextBlock)
							.Text(Txt(TEXT("\u0426\u0415\u041B\u042C: \u041D\u0410\u0419\u0422\u0418 \u0412\u042B\u0416\u0418\u0412\u0428\u0418\u0425")))
							.Font(NWSStyle::Font("Bold", 10.5f, 130))
							.ColorAndOpacity(FSlateColor(NWSStyle::AccentBright()))
						]
						+ SVerticalBox::Slot()
						.AutoHeight()
						.Padding(0.f, 8.f, 0.f, 0.f)
						[
							SNew(STextBlock)
							.Text(Txt(TEXT("\u0412\u0418\u0414 \u041E\u0422 \u0422\u0420\u0415\u0422\u042C\u0415\u0413\u041E \u041B\u0418\u0426\u0410")))
							.Font(NWSStyle::Font("Regular", 10.f, 120))
							.ColorAndOpacity(FSlateColor(NWSStyle::AccentDim()))
						]
					]
				]
			]
		];

	const TSharedRef<SWidget> BackButton = MakeSetupButton(
		Txt(TEXT("\u041D\u0410\u0417\u0410\u0414")),
		FOnClicked::CreateLambda([this]()
		{
			OnUiClick.ExecuteIfBound();
			if (StageSwitcher.IsValid())
			{
				StageSwitcher->SetActiveWidgetIndex(0);
			}
			return FReply::Handled();
		}),
		OnUiHover, 180.f, 42.f);

	const TSharedRef<SWidget> StartButton = MakeSetupButton(
		Txt(TEXT("\u041D\u0410\u0427\u0410\u0422\u042C \u0418\u0413\u0420\u0423")),
		FOnClicked::CreateLambda([this]()
		{
			OnUiClick.ExecuteIfBound();
			OnStartGame.ExecuteIfBound(TEXT("Killer"), TEXT("Sarmat"));
			return FReply::Handled();
		}),
		OnUiHover, 220.f, 42.f, true);

	const TSharedRef<SWidget> Content =
		SNew(SBox)
		.WidthOverride(704.f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot()
			.AutoHeight()
			.HAlign(HAlign_Center)
			[
				MakeStepIndicator(true)
			]
			+ SVerticalBox::Slot()
			.AutoHeight()
			.HAlign(HAlign_Center)
			.Padding(0.f, 12.f, 0.f, 0.f)
			[
				MakeAccentLine(96.f, 5.f, NWSStyle::Accent())
			]
			+ SVerticalBox::Slot()
			.AutoHeight()
			.HAlign(HAlign_Center)
			.Padding(0.f, 12.f, 0.f, 0.f)
			[
				SNew(STextBlock)
				.Text(Txt(TEXT("\u0412\u042B\u0411\u0415\u0420\u0418\u0422\u0415 \u0423\u0411\u0418\u0419\u0426\u0423")))
				.Font(NWSStyle::Font("Black", 38.f, 12))
				.ColorAndOpacity(FSlateColor(NWSStyle::Accent()))
				.ShadowOffset(FVector2D(3.f, 3.f))
				.ShadowColorAndOpacity(FLinearColor(0.13f, 0.f, 0.f, 1.f))
			]
			+ SVerticalBox::Slot()
			.AutoHeight()
			.HAlign(HAlign_Center)
			.Padding(0.f, 6.f, 0.f, 0.f)
			[
				SNew(STextBlock)
				.Text(Txt(TEXT("\u0420\u0415\u0416\u0418\u041C \u0423\u0411\u0418\u0419\u0426\u042B  /  1 \u041F\u0415\u0420\u0421\u041E\u041D\u0410\u0416")))
				.Font(NWSStyle::Font("Regular", 11.f, 180))
				.ColorAndOpacity(FSlateColor(NWSStyle::TextDim()))
			]
			+ SVerticalBox::Slot()
			.AutoHeight()
			.HAlign(HAlign_Center)
			.Padding(0.f, 18.f, 0.f, 0.f)
			[
				KillerCard
			]
			+ SVerticalBox::Slot()
			.AutoHeight()
			.HAlign(HAlign_Center)
			.Padding(0.f, 18.f, 0.f, 0.f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot()
				.AutoWidth()
				[
					BackButton
				]
				+ SHorizontalBox::Slot()
				.AutoWidth()
				.Padding(14.f, 0.f, 0.f, 0.f)
				[
					StartButton
				]
			]
		];

	return MakeStageShell(&BackdropBrush, Content);
}

void SNWSPlaySetupPanel::SelectSurvivor(int32 Index)
{
	const TArray<NWSCharacters::FCharacterEntry>& Survivors = NWSCharacters::GetSurvivors();
	if (!Survivors.IsValidIndex(Index))
	{
		return;
	}

	SelectedSurvivorIndex = Index;
	SelectedSurvivorId = Survivors[Index].Id;

	if (SelectionText.IsValid())
	{
		SelectionText->SetText(FText::FromString(FString::Printf(
			TEXT("\u0412\u042B\u0411\u0420\u0410\u041D\u041E: %s"), *Survivors[Index].Name)));
	}

	Invalidate(EInvalidateWidgetReason::Paint);
}
