#include "SNWSPauseMenu.h"

#include "InputCoreTypes.h"
#include "NWSCharacterCatalog.h"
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
	FText PauseText(const TCHAR* Literal)
	{
		return FText::FromString(Literal);
	}

	TSharedRef<SWidget> MakePauseButton(
		const FText& Label,
		FSimpleDelegate Action,
		FSimpleDelegate OnUiClick,
		FSimpleDelegate OnUiHover,
		bool bPrimary)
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
			.OnClicked(FOnClicked::CreateLambda([Action, OnUiClick]()
			{
				OnUiClick.ExecuteIfBound();
				Action.ExecuteIfBound();
				return FReply::Handled();
			}))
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
				.WidthOverride(330.f)
				.HeightOverride(44.f)
				[
					Button
				]
			];
	}

	TSharedRef<SWidget> MakeControlRow(const FText& Key, const FText& Action)
	{
		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot()
			.AutoWidth()
			[
				SNew(SBox)
				.WidthOverride(132.f)
				[
					SNew(STextBlock)
					.Text(Key)
					.Font(NWSStyle::Font("Bold", 11.5f, 80))
					.ColorAndOpacity(FSlateColor(NWSStyle::AccentBright()))
				]
			]
			+ SHorizontalBox::Slot()
			.AutoWidth()
			[
				SNew(STextBlock)
				.Text(Action)
				.Font(NWSStyle::Font("Regular", 11.5f))
				.ColorAndOpacity(FSlateColor(NWSStyle::TextLight()))
			];
	}
}

void SNWSPauseMenu::Construct(const FArguments& InArgs)
{
	BackdropBrush = InArgs._BackdropBrush;
	OnResume = InArgs._OnResume;
	OnRestart = InArgs._OnRestart;
	OnReturnToMenu = InArgs._OnReturnToMenu;
	OnExitGame = InArgs._OnExitGame;
	OnUiClick = InArgs._OnUiClick;
	OnUiHover = InArgs._OnUiHover;

	const FString RoleLabel = NWSCharacters::GetRoleDisplayName(InArgs._RoleId);
	const FLinearColor RoleColor = NWSCharacters::IsKillerRole(InArgs._RoleId)
		? FLinearColor(1.0f, 0.14f, 0.09f, 1.0f)
		: NWSStyle::AccentBright();

	const TSharedRef<SWidget> ResumeButton = MakePauseButton(
		PauseText(TEXT("\u041F\u0420\u041E\u0414\u041E\u041B\u0416\u0418\u0422\u042C")),
		OnResume, OnUiClick, OnUiHover, true);
	const TSharedRef<SWidget> RestartButton = MakePauseButton(
		PauseText(TEXT("\u041D\u0410\u0427\u0410\u0422\u042C \u0417\u0410\u041D\u041E\u0412\u041E")),
		OnRestart, OnUiClick, OnUiHover, false);
	const TSharedRef<SWidget> MenuButton = MakePauseButton(
		PauseText(TEXT("\u0412 \u0413\u041B\u0410\u0412\u041D\u041E\u0415 \u041C\u0415\u041D\u042E")),
		OnReturnToMenu, OnUiClick, OnUiHover, false);
	const TSharedRef<SWidget> ExitButton = MakePauseButton(
		PauseText(TEXT("\u0412\u042B\u0419\u0422\u0418 \u0418\u0417 \u0418\u0413\u0420\u042B")),
		OnExitGame, OnUiClick, OnUiHover, false);

	TSharedRef<SWidget> ControlsCard =
		SNew(SBorder)
		.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
		.BorderBackgroundColor(FLinearColor(0.006f, 0.004f, 0.005f, 0.64f))
		.Padding(FMargin(22.f, 18.f))
		[
			SNew(SBox)
			.WidthOverride(330.f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot()
				.AutoHeight()
				[
					SNew(STextBlock)
					.Text(PauseText(TEXT("\u0423\u041F\u0420\u0410\u0412\u041B\u0415\u041D\u0418\u0415")))
					.Font(NWSStyle::Font("Bold", 10.5f, 170))
					.ColorAndOpacity(FSlateColor(NWSStyle::AccentBright()))
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(0.f, 8.f, 0.f, 4.f)
				[
					SNew(SBox)
					.HeightOverride(1.f)
					[
						SNew(SImage)
						.Image(FCoreStyle::Get().GetBrush("WhiteBrush"))
						.ColorAndOpacity(FSlateColor(NWSStyle::AccentDim()))
					]
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(0.f, 8.f, 0.f, 0.f)
				[
					MakeControlRow(
						PauseText(TEXT("WASD")),
						PauseText(TEXT("\u0414\u0412\u0418\u0416\u0415\u041D\u0418\u0415")))
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(0.f, 8.f, 0.f, 0.f)
				[
					MakeControlRow(
						PauseText(TEXT("SHIFT")),
						PauseText(TEXT("\u0411\u0415\u0413")))
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(0.f, 8.f, 0.f, 0.f)
				[
					MakeControlRow(
						PauseText(TEXT("\u041C\u042B\u0428\u042C")),
						PauseText(TEXT("\u041E\u0411\u0417\u041E\u0420")))
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(0.f, 8.f, 0.f, 0.f)
				[
					MakeControlRow(
						PauseText(TEXT("\u041A\u041E\u041B\u0415\u0421\u041E \u041C\u042B\u0428\u0418")),
						PauseText(TEXT("\u041A\u0410\u041C\u0415\u0420\u0410")))
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(0.f, 8.f, 0.f, 0.f)
				[
					MakeControlRow(
						PauseText(TEXT("ESC")),
						PauseText(TEXT("\u041F\u0420\u041E\u0414\u041E\u041B\u0416\u0418\u0422\u042C")))
				]
			]
		];

	ChildSlot
	[
		SNew(SOverlay)
		+ SOverlay::Slot()
		[
			SNew(SImage)
			.Image(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.ColorAndOpacity(FSlateColor(FLinearColor(0.f, 0.f, 0.f, 0.70f)))
		]
		+ SOverlay::Slot()
		[
			SNew(SImage)
			.Image(&BackdropBrush)
			.ColorAndOpacity(FSlateColor(FLinearColor(1.f, 1.f, 1.f, 0.55f)))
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
			SNew(SVerticalBox)
			+ SVerticalBox::Slot()
			.AutoHeight()
			.HAlign(HAlign_Center)
			[
				SNew(SBox)
				.WidthOverride(96.f)
				.HeightOverride(5.f)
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
				SNew(STextBlock)
				.Text(PauseText(TEXT("\u041F\u0410\u0423\u0417\u0410")))
				.Font(NWSStyle::Font("Black", 58.f, 35))
				.ColorAndOpacity(FSlateColor(NWSStyle::AccentBright()))
				.ShadowOffset(FVector2D(3.f, 3.f))
				.ShadowColorAndOpacity(FLinearColor(0.13f, 0.f, 0.f, 1.f))
			]
			+ SVerticalBox::Slot()
			.AutoHeight()
			.HAlign(HAlign_Center)
			.Padding(0.f, 2.f, 0.f, 0.f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot()
				.AutoWidth()
				[
					SNew(STextBlock)
					.Text(FText::FromString(RoleLabel))
					.Font(NWSStyle::Font("Bold", 13.f, 130))
					.ColorAndOpacity(FSlateColor(RoleColor))
				]
				+ SHorizontalBox::Slot()
				.AutoWidth()
				.Padding(14.f, 0.f, 14.f, 0.f)
				[
					SNew(STextBlock)
					.Text(PauseText(TEXT("/")))
					.Font(NWSStyle::Font("Regular", 13.f, 130))
					.ColorAndOpacity(FSlateColor(NWSStyle::TextDim()))
				]
				+ SHorizontalBox::Slot()
				.AutoWidth()
				[
					SNew(STextBlock)
					.Text(FText::FromString(InArgs._CharacterName))
					.Font(NWSStyle::Font("Bold", 13.f, 130))
					.ColorAndOpacity(FSlateColor(NWSStyle::TextLight()))
				]
			]
			+ SVerticalBox::Slot()
			.AutoHeight()
			.HAlign(HAlign_Center)
			.Padding(0.f, 24.f, 0.f, 0.f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot()
				.AutoWidth()
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot()
					.AutoHeight()
					[
						ResumeButton
					]
					+ SVerticalBox::Slot()
					.AutoHeight()
					.Padding(0.f, 9.f, 0.f, 0.f)
					[
						RestartButton
					]
					+ SVerticalBox::Slot()
					.AutoHeight()
					.Padding(0.f, 9.f, 0.f, 0.f)
					[
						MenuButton
					]
					+ SVerticalBox::Slot()
					.AutoHeight()
					.Padding(0.f, 9.f, 0.f, 0.f)
					[
						ExitButton
					]
				]
				+ SHorizontalBox::Slot()
				.AutoWidth()
				.Padding(24.f, 0.f, 0.f, 0.f)
				[
					ControlsCard
				]
			]
			+ SVerticalBox::Slot()
			.AutoHeight()
			.HAlign(HAlign_Center)
			.Padding(0.f, 18.f, 0.f, 0.f)
			[
				SNew(STextBlock)
				.Text(PauseText(TEXT("ESC \u2014 \u041F\u0420\u041E\u0414\u041E\u041B\u0416\u0418\u0422\u042C")))
				.Font(NWSStyle::Font("Regular", 10.5f, 120))
				.ColorAndOpacity(FSlateColor(NWSStyle::TextDim()))
			]
		]
		+ SOverlay::Slot()
		.HAlign(HAlign_Right)
		.VAlign(VAlign_Top)
		.Padding(FMargin(0.f, 42.f, 60.f, 0.f))
		[
			SNew(STextBlock)
			.Text(PauseText(TEXT("\u0412\u0415\u0420\u0421\u0418\u042F 5.5 ALPHA")))
			.Font(NWSStyle::Font("Bold", 15.f, 180))
			.ColorAndOpacity(FSlateColor(NWSStyle::AccentBright()))
		]
	];
}

FReply SNWSPauseMenu::OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (Key == EKeys::Escape || Key == EKeys::P)
	{
		OnUiClick.ExecuteIfBound();
		OnResume.ExecuteIfBound();
		return FReply::Handled();
	}
	return SCompoundWidget::OnKeyDown(MyGeometry, InKeyEvent);
}
