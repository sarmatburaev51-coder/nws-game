#include "SNWSMainMenu.h"

#include "Brushes/SlateColorBrush.h"
#include "Framework/Application/SlateApplication.h"
#include "Input/Reply.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateTypes.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	const FLinearColor MenuAccent(0.80f, 0.012f, 0.012f, 1.0f);
	const FLinearColor MenuAccentBright(0.95f, 0.04f, 0.03f, 1.0f);
	const FLinearColor MenuRedDim(0.42f, 0.025f, 0.025f, 1.0f);
	const FLinearColor MenuBlack(0.0f, 0.0f, 0.0f, 1.0f);

	FSlateFontInfo MenuFont(const FName& Typeface, float Size, int32 LetterSpacing = 0)
	{
		FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle(Typeface, Size);
		Font.LetterSpacing = LetterSpacing;
		return Font;
	}

	const FButtonStyle& GetMenuButtonStyle()
	{
		static const FButtonStyle Style = []()
		{
			FButtonStyle Result;
			Result.SetNormal(FSlateColorBrush(FLinearColor(0.012f, 0.012f, 0.012f, 1.0f)));
			Result.SetHovered(FSlateColorBrush(MenuAccent));
			Result.SetPressed(FSlateColorBrush(FLinearColor(0.62f, 0.02f, 0.02f, 1.0f)));
			Result.SetDisabled(FSlateColorBrush(FLinearColor(0.025f, 0.025f, 0.025f, 1.0f)));
			Result.SetNormalPadding(FMargin(0.f));
			Result.SetPressedPadding(FMargin(0.f));
			return Result;
		}();
		return Style;
	}

	struct FMenuButtonParts
	{
		TSharedRef<SWidget> Root;
		TSharedPtr<SButton> Button;
	};

	FMenuButtonParts MakeMenuButton(
		const FText& Label, FSimpleDelegate OnClicked, FSimpleDelegate OnHoverSound,
		float Width = 404.f, float Height = 56.f, float FontSize = 20.f)
	{
		TSharedPtr<bool> bHovered = MakeShared<bool>(false);

		TSharedRef<SButton> ButtonWidget =
			SNew(SButton)
			.ButtonStyle(&GetMenuButtonStyle())
			.ContentPadding(FMargin(0.f))
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			.OnHovered(FSimpleDelegate::CreateLambda([bHovered, OnHoverSound]()
			{
				*bHovered = true;
				OnHoverSound.ExecuteIfBound();
			}))
			.OnUnhovered(FSimpleDelegate::CreateLambda([bHovered]()
			{
				*bHovered = false;
			}))
			.OnClicked(FOnClicked::CreateLambda([OnClicked]()
			{
				OnClicked.ExecuteIfBound();
				return FReply::Handled();
			}))
			[
				SNew(STextBlock)
				.Text(Label)
				.Font(MenuFont("Bold", FontSize, 140))
				.ColorAndOpacity_Lambda([bHovered]()
				{
					return FSlateColor(*bHovered
						? FLinearColor(0.012f, 0.012f, 0.012f, 1.0f)
						: MenuAccentBright);
				})
			];

		TSharedRef<SWidget> Root =
			SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(MenuAccent)
			.Padding(FMargin(2.f))
			[
				SNew(SBox)
				.WidthOverride(Width)
				.HeightOverride(Height)
				[
					ButtonWidget
				]
			];

		return FMenuButtonParts{ Root, ButtonWidget };
	}

	const FButtonStyle& GetDisabledMenuButtonStyle()
	{
		static const FButtonStyle Style = []()
		{
			FButtonStyle Result;
			Result.SetNormal(FSlateColorBrush(FLinearColor(0.01f, 0.01f, 0.01f, 1.0f)));
			Result.SetHovered(FSlateColorBrush(FLinearColor(0.01f, 0.01f, 0.01f, 1.0f)));
			Result.SetPressed(FSlateColorBrush(FLinearColor(0.01f, 0.01f, 0.01f, 1.0f)));
			Result.SetDisabled(FSlateColorBrush(FLinearColor(0.01f, 0.01f, 0.01f, 1.0f)));
			Result.SetNormalPadding(FMargin(0.f));
			Result.SetPressedPadding(FMargin(0.f));
			return Result;
		}();
		return Style;
	}

	TSharedRef<SWidget> MakeDisabledMenuButton(
		const FText& Label, const FText& SubLabel, float Width, float Height)
	{
		return SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(FLinearColor(0.22f, 0.02f, 0.02f, 1.0f))
			.Padding(FMargin(1.f))
			[
				SNew(SBox)
				.WidthOverride(Width)
				.HeightOverride(Height)
				[
					SNew(SButton)
					.ButtonStyle(&GetDisabledMenuButtonStyle())
					.ContentPadding(FMargin(0.f))
					.HAlign(HAlign_Center)
					.VAlign(VAlign_Center)
					.IsEnabled(false)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot()
						.AutoHeight()
						.HAlign(HAlign_Center)
						[
							SNew(STextBlock)
							.Text(Label)
							.Font(MenuFont("Bold", 11.5f, 50))
							.ColorAndOpacity(FSlateColor(FLinearColor(0.40f, 0.035f, 0.035f, 1.0f)))
						]
						+ SVerticalBox::Slot()
						.AutoHeight()
						.HAlign(HAlign_Center)
						.Padding(0.f, 1.f, 0.f, 0.f)
						[
							SNew(STextBlock)
							.Text(SubLabel)
							.Font(MenuFont("Bold", 8.f, 160))
							.ColorAndOpacity(FSlateColor(FLinearColor(0.30f, 0.025f, 0.025f, 1.0f)))
						]
					]
				]
			];
	}
}

void SNWSMainMenu::Construct(const FArguments& InArgs)
{
	OnPlay = InArgs._OnPlay;
	OnMultiplayer = InArgs._OnMultiplayer;
	OnStory = InArgs._OnStory;
	OnProfile = InArgs._OnProfile;
	OnExit = InArgs._OnExit;
	OnHoverSound = InArgs._OnHoverSound;
	BackdropBrush = InArgs._BackdropBrush;

	const FMenuButtonParts ProfileParts = MakeMenuButton(
		FText::FromString(TEXT("\u041F\u0420\u041E\u0424\u0418\u041B\u042C")), OnProfile, OnHoverSound);
	const FMenuButtonParts ExitParts = MakeMenuButton(
		FText::FromString(TEXT("\u0412\u042B\u0425\u041E\u0414")), OnExit, OnHoverSound);
	const FMenuButtonParts MultiplayerParts = MakeMenuButton(
		FText::FromString(TEXT("\u041C\u0423\u041B\u042C\u0422\u0418\u041F\u041B\u0415\u0415\u0420")),
		OnMultiplayer, OnHoverSound, 196.f, 42.f, 13.f);
	const TSharedRef<SWidget> MultiplayerButton = MultiplayerParts.Root;
	const FMenuButtonParts StoryParts = MakeMenuButton(
		FText::FromString(TEXT("\u0421\u042E\u0416\u0415\u0422\u041D\u042B\u0419 \u0420\u0415\u0416\u0418\u041C")),
		OnStory, OnHoverSound, 196.f, 42.f, 11.5f);
	const TSharedRef<SWidget> StoryButton = StoryParts.Root;

	// Single-player role selection was removed; keyboard focus now lands on story mode.
	PlayButton = StoryParts.Button;
	const TSharedRef<SWidget> ProfileButtonRoot = ProfileParts.Root;
	const TSharedRef<SWidget> ExitButtonRoot = ExitParts.Root;

	ChildSlot
	[
		SNew(SOverlay)

		// Solid black backdrop.
		+ SOverlay::Slot()
		[
			SNew(SImage)
			.Image(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.ColorAndOpacity(FSlateColor(MenuBlack))
		]

		// Atmospheric backdrop with Sarmat, generated from Tools/SourceUI.
		+ SOverlay::Slot()
		[
			SNew(SImage)
			.Image(&BackdropBrush)
		]

		// Red slab accent along the left edge.
		+ SOverlay::Slot()
		.HAlign(HAlign_Left)
		.VAlign(VAlign_Fill)
		[
			SNew(SBox)
			.WidthOverride(8.f)
			[
				SNew(SImage)
				.Image(FCoreStyle::Get().GetBrush("WhiteBrush"))
				.ColorAndOpacity(FSlateColor(MenuAccent))
			]
		]

		// Main block: title, tagline, profile strip and buttons.
		+ SOverlay::Slot()
		.HAlign(HAlign_Left)
		.VAlign(VAlign_Center)
		.Padding(FMargin(112.f, 0.f, 0.f, 0.f))
		[
			SNew(SVerticalBox)

			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(3.f, 0.f, 0.f, 12.f)
			[
				SNew(SBox)
				.WidthOverride(96.f)
				.HeightOverride(5.f)
				.HAlign(HAlign_Left)
				[
					SNew(SImage)
					.Image(FCoreStyle::Get().GetBrush("WhiteBrush"))
					.ColorAndOpacity(FSlateColor(MenuAccent))
				]
			]

			+ SVerticalBox::Slot()
			.AutoHeight()
			[
				SNew(STextBlock)
				.Text(FText::FromString(TEXT("NWS")))
				.Font(MenuFont("Black", 154.f, 30))
				.ColorAndOpacity(FSlateColor(MenuAccent))
				.ShadowOffset(FVector2D(5.f, 5.f))
				.ShadowColorAndOpacity(FLinearColor(0.13f, 0.f, 0.f, 1.0f))
			]

			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(7.f, 0.f, 0.f, 0.f)
			[
				SNew(STextBlock)
				.Text(FText::FromString(TEXT("NIGHT WITH SARMAT")))
				.Font(MenuFont("Bold", 23.f, 430))
				.ColorAndOpacity(FSlateColor(FLinearColor(0.70f, 0.045f, 0.04f, 1.0f)))
			]

			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(7.f, 30.f, 0.f, 0.f)
			[
				SNew(STextBlock)
				.Text(FText::FromString(
					TEXT("\u0410\u0421\u0418\u041C\u041C\u0415\u0422\u0420\u0418\u0427\u041D\u042B\u0419 \u0425\u041E\u0420\u0420\u041E\u0420  /  \u0412\u042B\u0416\u0418\u0412\u0428\u0418\u0419 \u041F\u0420\u041E\u0422\u0418\u0412 \u0423\u0411\u0418\u0419\u0426\u042B")))
				.Font(MenuFont("Regular", 14.f, 130))
				.ColorAndOpacity(FSlateColor(FLinearColor(0.48f, 0.055f, 0.05f, 1.0f)))
			]

			// Current local profile and GameJolt link state.
			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(2.f, 20.f, 0.f, 0.f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot()
				.AutoWidth()
				.VAlign(VAlign_Center)
				[
					SNew(SBox)
					.WidthOverride(9.f)
					.HeightOverride(9.f)
					[
						SAssignNew(NicknameSwatch, SImage)
						.Image(FCoreStyle::Get().GetBrush("WhiteBrush"))
						.ColorAndOpacity(FSlateColor(FLinearColor(0.95f, 0.04f, 0.03f, 1.0f)))
					]
				]
				+ SHorizontalBox::Slot()
				.AutoWidth()
				.VAlign(VAlign_Center)
				.Padding(11.f, 0.f, 0.f, 0.f)
				[
					SAssignNew(NicknameLineText, STextBlock)
					.Text(FText::FromString(
						FString(TEXT("\u041F\u0420\u041E\u0424\u0418\u041B\u042C: \u0412\u042B\u0416\u0418\u0412\u0428\u0418\u0419"))))
					.Font(MenuFont("Bold", 12.f, 100))
					.ColorAndOpacity(FSlateColor(FLinearColor(0.95f, 0.04f, 0.03f, 1.0f)))
				]
				+ SHorizontalBox::Slot()
				.AutoWidth()
				.VAlign(VAlign_Center)
				.Padding(24.f, 0.f, 0.f, 0.f)
				[
					SAssignNew(GameJoltLineText, STextBlock)
					.Text(FText::FromString(TEXT("GAMEJOLT: \u0413\u041E\u0421\u0422\u042C")))
					.Font(MenuFont("Regular", 11.f, 100))
					.ColorAndOpacity(FSlateColor(MenuRedDim))
				]
			]

			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(0.f, 24.f, 0.f, 0.f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot()
				.AutoWidth()
				[
					MultiplayerButton
				]
				+ SHorizontalBox::Slot()
				.AutoWidth()
				.Padding(12.f, 0.f, 0.f, 0.f)
				[
					StoryButton
				]
			]

			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(0.f, 10.f, 0.f, 0.f)
			[
				ProfileButtonRoot
			]

			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(0.f, 10.f, 0.f, 0.f)
			[
				ExitButtonRoot
			]

			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(2.f, 14.f, 0.f, 0.f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot()
				.AutoWidth()
				.VAlign(VAlign_Center)
				[
					SNew(SBox)
					.WidthOverride(9.f)
					.HeightOverride(9.f)
					[
						SNew(SImage)
						.Image(FCoreStyle::Get().GetBrush("WhiteBrush"))
						.ColorAndOpacity(FSlateColor(MenuAccent))
					]
				]
				+ SHorizontalBox::Slot()
				.AutoWidth()
				.VAlign(VAlign_Center)
				.Padding(11.f, 0.f, 0.f, 0.f)
				[
					SNew(STextBlock)
					.Text(FText::FromString(
						TEXT("\u0421\u042E\u0416\u0415\u0422   \u2022   \u041C\u0423\u041B\u042C\u0422\u0418\u041F\u041B\u0415\u0415\u0420   \u2022   \u0418\u041D\u0422\u0415\u0420\u041D\u0415\u0422-\u041A\u041E\u0414")))
					.Font(MenuFont("Regular", 12.f, 120))
					.ColorAndOpacity(FSlateColor(MenuRedDim))
				]
			]
		]

		// Upper-left version mark, clear of the Sarmat artwork.
		+ SOverlay::Slot()
		.HAlign(HAlign_Left)
		.VAlign(VAlign_Top)
		.Padding(FMargin(64.f, 44.f, 0.f, 0.f))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot()
			.AutoHeight()
			.HAlign(HAlign_Left)
			[
				SNew(STextBlock)
				.Text(FText::FromString(
			TEXT("\u0412\u0415\u0420\u0421\u0418\u042F 5.19 ALPHA")))
				.Font(MenuFont("Bold", 15.f, 180))
				.ColorAndOpacity(FSlateColor(MenuAccentBright))
			]
			+ SVerticalBox::Slot()
			.AutoHeight()
			.HAlign(HAlign_Left)
			.Padding(0.f, 7.f, 0.f, 0.f)
			[
				SNew(STextBlock)
				.Text(FText::FromString(TEXT("ASYMMETRIC HORROR  /  UNREAL ENGINE 5.9")))
				.Font(MenuFont("Regular", 10.f, 140))
				.ColorAndOpacity(FSlateColor(MenuRedDim))
			]
		]

		// Lower-left control hint, clear of the artwork on the right.
		+ SOverlay::Slot()
		.HAlign(HAlign_Left)
		.VAlign(VAlign_Bottom)
		.Padding(FMargin(112.f, 0.f, 0.f, 34.f))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot()
			.AutoHeight()
			.HAlign(HAlign_Left)
			[
				SNew(STextBlock)
				.Text(FText::FromString(
					TEXT("WASD \u2014 \u0414\u0412\u0418\u0416\u0415\u041D\u0418\u0415   \u2022   SHIFT \u2014 \u0411\u0415\u0413   \u2022   \u041C\u042B\u0428\u042C \u2014 \u041E\u0411\u0417\u041E\u0420")))
				.Font(MenuFont("Regular", 11.f, 90))
				.ColorAndOpacity(FSlateColor(MenuRedDim))
			]
			+ SVerticalBox::Slot()
			.AutoHeight()
			.HAlign(HAlign_Left)
			.Padding(0.f, 7.f, 0.f, 0.f)
			[
				SNew(STextBlock)
				.Text(FText::FromString(
					TEXT("\u041A\u041E\u041B\u0415\u0421\u041E \u041C\u042B\u0428\u0418 \u2014 \u041F\u0420\u0418\u0411\u041B\u0418\u0417\u0418\u0422\u042C / \u041E\u0422\u0414\u0410\u041B\u0418\u0422\u042C \u041A\u0410\u041C\u0415\u0420\u0423")))
				.Font(MenuFont("Regular", 10.f, 90))
				.ColorAndOpacity(FSlateColor(FLinearColor(0.30f, 0.025f, 0.025f, 1.0f)))
			]
		]
	];
}

void SNWSMainMenu::FocusPlayButton() const
{
	if (PlayButton.IsValid())
	{
		FSlateApplication::Get().SetKeyboardFocus(PlayButton, EFocusCause::SetDirectly);
	}
}

void SNWSMainMenu::SetProfileDisplay(
	const FString& InNickname, const FLinearColor& InColor, const FString& InGameJoltLabel)
{
	const FString CleanNickname = InNickname.IsEmpty()
		? FString(TEXT("\u0412\u042B\u0416\u0418\u0412\u0428\u0418\u0419"))
		: InNickname;

	if (NicknameSwatch.IsValid())
	{
		NicknameSwatch->SetColorAndOpacity(FSlateColor(InColor));
	}
	if (NicknameLineText.IsValid())
	{
		NicknameLineText->SetText(FText::FromString(
			FString(TEXT("\u041F\u0420\u041E\u0424\u0418\u041B\u042C: ")) + CleanNickname));
		NicknameLineText->SetColorAndOpacity(FSlateColor(InColor));
	}
	if (GameJoltLineText.IsValid())
	{
		GameJoltLineText->SetText(FText::FromString(InGameJoltLabel));
	}
}
