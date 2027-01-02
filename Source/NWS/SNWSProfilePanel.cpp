#include "SNWSProfilePanel.h"

#include "Brushes/SlateColorBrush.h"
#include "Framework/Application/SlateApplication.h"
#include "Input/Reply.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateTypes.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"

namespace
{
	const FLinearColor PanelAccent(0.80f, 0.012f, 0.012f, 1.0f);
	const FLinearColor PanelAccentBright(0.95f, 0.04f, 0.03f, 1.0f);
	const FLinearColor PanelDim(0.44f, 0.035f, 0.035f, 1.0f);
	const FLinearColor PanelBlack(0.0f, 0.0f, 0.0f, 1.0f);
	const FLinearColor PanelText(0.86f, 0.72f, 0.68f, 1.0f);
	const FLinearColor PanelSuccess(0.82f, 0.76f, 0.72f, 1.0f);
	const int32 MaxNicknameLength = 24;

	FSlateFontInfo PanelFont(const FName& Typeface, float Size, int32 LetterSpacing = 0)
	{
		FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle(Typeface, Size);
		Font.LetterSpacing = LetterSpacing;
		return Font;
	}

	const TArray<FLinearColor>& GetPalette()
	{
		static const TArray<FLinearColor> Palette = {
			FLinearColor(0.95f, 0.04f, 0.03f, 1.0f), // red
			FLinearColor(0.70f, 0.02f, 0.06f, 1.0f), // crimson
			FLinearColor(1.00f, 0.28f, 0.04f, 1.0f), // orange
			FLinearColor(1.00f, 0.80f, 0.10f, 1.0f), // yellow
			FLinearColor(0.12f, 0.85f, 0.25f, 1.0f), // green
			FLinearColor(0.05f, 0.85f, 0.80f, 1.0f), // cyan
			FLinearColor(0.10f, 0.55f, 1.00f, 1.0f), // blue
			FLinearColor(0.55f, 0.20f, 1.00f, 1.0f), // violet
			FLinearColor(1.00f, 0.25f, 0.70f, 1.0f), // pink
			FLinearColor(0.95f, 0.95f, 0.95f, 1.0f), // white
		};
		return Palette;
	}

	const FButtonStyle& GetPanelButtonStyle()
	{
		static const FButtonStyle Style = []()
		{
			FButtonStyle Result;
			Result.SetNormal(FSlateColorBrush(FLinearColor(0.012f, 0.012f, 0.012f, 1.0f)));
			Result.SetHovered(FSlateColorBrush(PanelAccent));
			Result.SetPressed(FSlateColorBrush(FLinearColor(0.62f, 0.02f, 0.02f, 1.0f)));
			Result.SetDisabled(FSlateColorBrush(FLinearColor(0.025f, 0.025f, 0.025f, 1.0f)));
			Result.SetNormalPadding(FMargin(0.f));
			Result.SetPressedPadding(FMargin(0.f));
			return Result;
		}();
		return Style;
	}

	const TArray<FButtonStyle>& GetSwatchStyles()
	{
		static const TArray<FButtonStyle> Styles = []()
		{
			TArray<FButtonStyle> Result;
			for (const FLinearColor& Color : GetPalette())
			{
				FButtonStyle Style;
				Style.SetNormal(FSlateColorBrush(Color));
				Style.SetHovered(FSlateColorBrush(FLinearColor::LerpUsingHSV(Color, FLinearColor::White, 0.25f)));
				Style.SetPressed(FSlateColorBrush(FLinearColor::LerpUsingHSV(Color, FLinearColor::White, 0.45f)));
				Style.SetDisabled(FSlateColorBrush(Color * 0.4f));
				Style.SetNormalPadding(FMargin(0.f));
				Style.SetPressedPadding(FMargin(0.f));
				Result.Add(Style);
			}
			return Result;
		}();
		return Styles;
	}

	const FEditableTextBoxStyle& GetPanelEditStyle()
	{
		static const FEditableTextBoxStyle Style = []()
		{
			FEditableTextBoxStyle Result = FCoreStyle::Get().GetWidgetStyle<FEditableTextBoxStyle>("NormalEditableTextBox");
			Result.SetBackgroundImageNormal(FSlateColorBrush(FLinearColor(0.015f, 0.015f, 0.015f, 1.0f)));
			Result.SetBackgroundImageHovered(FSlateColorBrush(FLinearColor(0.035f, 0.012f, 0.012f, 1.0f)));
			Result.SetBackgroundImageFocused(FSlateColorBrush(FLinearColor(0.050f, 0.012f, 0.012f, 1.0f)));
			Result.SetBackgroundImageReadOnly(FSlateColorBrush(FLinearColor(0.01f, 0.01f, 0.01f, 1.0f)));
			Result.SetForegroundColor(FSlateColor(FLinearColor(0.92f, 0.72f, 0.68f, 1.0f)));
			Result.SetFocusedForegroundColor(FSlateColor(FLinearColor(1.0f, 0.88f, 0.84f, 1.0f)));
			Result.SetReadOnlyForegroundColor(FSlateColor(FLinearColor(0.45f, 0.25f, 0.22f, 1.0f)));
			Result.SetPadding(FMargin(10.f, 8.f));
			return Result;
		}();
		return Style;
	}

	TSharedRef<SWidget> MakePanelButton(const FText& Label, FOnClicked OnClicked, float Width, float Height = 40.f)
	{
		TSharedPtr<bool> bHovered = MakeShared<bool>(false);

		TSharedRef<SButton> Button =
			SNew(SButton)
			.ButtonStyle(&GetPanelButtonStyle())
			.ContentPadding(FMargin(16.f, 8.f))
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			.OnHovered(FSimpleDelegate::CreateLambda([bHovered]()
			{
				*bHovered = true;
			}))
			.OnUnhovered(FSimpleDelegate::CreateLambda([bHovered]()
			{
				*bHovered = false;
			}))
			.OnClicked(OnClicked)
			[
				SNew(STextBlock)
				.Text(Label)
				.Font(PanelFont("Bold", 13.f, 80))
				.ColorAndOpacity_Lambda([bHovered]()
				{
					return FSlateColor(*bHovered
						? FLinearColor(0.012f, 0.012f, 0.012f, 1.0f)
						: PanelAccentBright);
				})
			];

		return SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(PanelAccent)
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
}

void SNWSProfilePanel::Construct(const FArguments& InArgs)
{
	OnClose = InArgs._OnClose;
	OnSaveProfile = InArgs._OnSaveProfile;
	OnGameJoltLogin = InArgs._OnGameJoltLogin;
	OnRedeemPromo = InArgs._OnRedeemPromo;
	OnGameJoltLogout = InArgs._OnGameJoltLogout;
	OnOpenGameJoltRegistration = InArgs._OnOpenGameJoltRegistration;
	OnOpenGameJoltSite = InArgs._OnOpenGameJoltSite;
	BackdropBrush = InArgs._BackdropBrush;

	NicknameInput = FString(TEXT("\u0412\u042B\u0416\u0418\u0412\u0428\u0418\u0419"));
	SelectedColor = GetPalette()[0];
	SelectedColorIndex = 0;

	TSharedRef<SHorizontalBox> SwatchRow = SNew(SHorizontalBox);
	for (int32 Index = 0; Index < GetPalette().Num(); ++Index)
	{
		SwatchRow->AddSlot()
		.AutoWidth()
		.Padding(Index == GetPalette().Num() - 1 ? FMargin(0.f) : FMargin(0.f, 0.f, 8.f, 0.f))
		[
			SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor_Lambda([this, Index]()
			{
				return FSlateColor(SelectedColorIndex == Index
					? FLinearColor(1.0f, 1.0f, 1.0f, 1.0f)
					: FLinearColor(0.22f, 0.02f, 0.02f, 1.0f));
			})
			.Padding(FMargin(2.f))
			[
				SNew(SBox)
				.WidthOverride(30.f)
				.HeightOverride(30.f)
				[
					SNew(SButton)
					.ButtonStyle(&GetSwatchStyles()[Index])
					.ContentPadding(FMargin(0.f))
					.OnClicked(FOnClicked::CreateLambda([this, Index]()
					{
						SelectedColor = GetPalette()[Index];
						SelectedColorIndex = Index;
						RefreshNicknamePreview();
						Invalidate(EInvalidateWidgetReason::Paint);
						return FReply::Handled();
					}))
				]
			]
		];
	}

	ChildSlot
	[
		SNew(SOverlay)

		+ SOverlay::Slot()
		[
			SNew(SImage)
			.Image(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.ColorAndOpacity(FSlateColor(PanelBlack))
		]

		+ SOverlay::Slot()
		[
			SNew(SImage)
			.Image(&BackdropBrush)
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
				.ColorAndOpacity(FSlateColor(PanelAccent))
			]
		]

		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			SNew(SBox)
			.WidthOverride(1028.f)
			[
				SNew(SBorder)
				.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
				.BorderBackgroundColor(PanelAccent)
				.Padding(FMargin(2.f))
				[
					SNew(SBorder)
					.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
					.BorderBackgroundColor(PanelBlack)
					.Padding(FMargin(26.f))
					[
						SNew(SVerticalBox)

						// Header.
						+ SVerticalBox::Slot()
						.AutoHeight()
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot()
							.FillWidth(1.f)
							.VAlign(VAlign_Center)
							[
								SNew(SVerticalBox)
								+ SVerticalBox::Slot()
								.AutoHeight()
								[
									SNew(STextBlock)
									.Text(FText::FromString(
										TEXT("\u041F\u0420\u041E\u0424\u0418\u041B\u042C \u0418\u0413\u0420\u041E\u041A\u0410")))
									.Font(PanelFont("Black", 34.f, 20))
									.ColorAndOpacity(FSlateColor(PanelAccent))
								]
								+ SVerticalBox::Slot()
								.AutoHeight()
								.Padding(2.f, 4.f, 0.f, 0.f)
								[
									SNew(STextBlock)
									.Text(FText::FromString(
										TEXT("\u041D\u0418\u041A\u041D\u0415\u0419\u041C, \u0426\u0412\u0415\u0422 \u0418 \u0410\u041A\u041A\u0410\u0423\u041D\u0422 GAMEJOLT")))
									.Font(PanelFont("Regular", 11.f, 130))
									.ColorAndOpacity(FSlateColor(PanelDim))
								]
							]
							+ SHorizontalBox::Slot()
							.AutoWidth()
							.VAlign(VAlign_Center)
							[
								SNew(STextBlock)
							.Text(FText::FromString(TEXT("\u0412\u0415\u0420\u0421\u0418\u042F 5.19 ALPHA")))
								.Font(PanelFont("Bold", 12.f, 150))
								.ColorAndOpacity(FSlateColor(PanelAccentBright))
							]
						]

						+ SVerticalBox::Slot()
						.AutoHeight()
						.Padding(0.f, 16.f, 0.f, 16.f)
						[
							SNew(SBox)
							.HeightOverride(1.f)
							[
								SNew(SImage)
								.Image(FCoreStyle::Get().GetBrush("WhiteBrush"))
								.ColorAndOpacity(FSlateColor(FLinearColor(0.38f, 0.025f, 0.025f, 1.0f)))
							]
						]

						// Two columns: local profile (left) and GameJolt (right).
						+ SVerticalBox::Slot()
						.AutoHeight()
						[
							SNew(SHorizontalBox)

							+ SHorizontalBox::Slot()
							.AutoWidth()
							[
								SNew(SBox)
								.WidthOverride(420.f)
								[
									SNew(SVerticalBox)

									+ SVerticalBox::Slot()
									.AutoHeight()
									[
										SNew(STextBlock)
										.Text(FText::FromString(
											TEXT("\u0412\u042B\u0416\u0418\u0412\u0428\u0418\u0419")))
										.Font(PanelFont("Bold", 15.f, 180))
										.ColorAndOpacity(FSlateColor(PanelAccentBright))
									]

									+ SVerticalBox::Slot()
									.AutoHeight()
									.Padding(0.f, 14.f, 0.f, 0.f)
									[
										SNew(STextBlock)
										.Text(FText::FromString(TEXT("\u041D\u0418\u041A\u041D\u0415\u0419\u041C")))
										.Font(PanelFont("Regular", 10.f, 150))
										.ColorAndOpacity(FSlateColor(PanelDim))
									]

									+ SVerticalBox::Slot()
									.AutoHeight()
									.Padding(0.f, 6.f, 0.f, 0.f)
									[
										SAssignNew(NicknameBox, SEditableTextBox)
										.Style(&GetPanelEditStyle())
										.Font(PanelFont("Regular", 14.f))
										.HintText(FText::FromString(
											TEXT("\u0412\u0430\u0448 \u043D\u0438\u043A\u043D\u0435\u0439\u043C")))
										.Text(FText::FromString(NicknameInput))
										.OnTextChanged(FOnTextChanged::CreateLambda([this](const FText& NewText)
										{
											NicknameInput = NewText.ToString();
											RefreshNicknamePreview();
										}))
									]

									+ SVerticalBox::Slot()
									.AutoHeight()
									.Padding(0.f, 14.f, 0.f, 0.f)
									[
										SNew(STextBlock)
										.Text(FText::FromString(
											TEXT("\u0426\u0412\u0415\u0422 \u041D\u0418\u041A\u041D\u0415\u0419\u041C\u0410")))
										.Font(PanelFont("Regular", 10.f, 150))
										.ColorAndOpacity(FSlateColor(PanelDim))
									]

									+ SVerticalBox::Slot()
									.AutoHeight()
									.Padding(0.f, 8.f, 0.f, 0.f)
									[
										SwatchRow
									]

									+ SVerticalBox::Slot()
									.AutoHeight()
									.Padding(0.f, 16.f, 0.f, 0.f)
									[
										SNew(STextBlock)
										.Text(FText::FromString(
											TEXT("\u041F\u0420\u0415\u0414\u041F\u0420\u041E\u0421\u041C\u041E\u0422\u0420")))
										.Font(PanelFont("Regular", 10.f, 150))
										.ColorAndOpacity(FSlateColor(PanelDim))
									]

									+ SVerticalBox::Slot()
									.AutoHeight()
									.Padding(0.f, 2.f, 0.f, 0.f)
									[
										SAssignNew(NicknamePreviewText, STextBlock)
										.Text(FText::FromString(NicknameInput))
										.Font(PanelFont("Bold", 26.f, 20))
										.ColorAndOpacity(FSlateColor(SelectedColor))
									]

									+ SVerticalBox::Slot()
									.AutoHeight()
									.Padding(0.f, 14.f, 0.f, 0.f)
									[
										MakePanelButton(
											FText::FromString(TEXT("\u0421\u041E\u0425\u0420\u0410\u041D\u0418\u0422\u042C")),
											FOnClicked::CreateLambda([this]()
											{
												FString Trimmed = NicknameInput.TrimStartAndEnd();
												if (Trimmed.IsEmpty())
												{
													SetProfileStatus(FString(TEXT("\u041D\u0438\u043A\u043D\u0435\u0439\u043C \u043D\u0435 \u043C\u043E\u0436\u0435\u0442 \u0431\u044B\u0442\u044C \u043F\u0443\u0441\u0442\u044B\u043C.")), true);
													return FReply::Handled();
												}
												if (Trimmed.Len() > MaxNicknameLength)
												{
													Trimmed = Trimmed.Left(MaxNicknameLength);
													NicknameInput = Trimmed;
													if (NicknameBox.IsValid())
													{
														NicknameBox->SetText(FText::FromString(Trimmed));
													}
												}
												OnSaveProfile.ExecuteIfBound(Trimmed, SelectedColor);
												return FReply::Handled();
											}),
											220.f)
									]

									+ SVerticalBox::Slot()
									.AutoHeight()
									.Padding(0.f, 12.f, 0.f, 0.f)
									[
										SAssignNew(ProfileStatusText, STextBlock)
										.Font(PanelFont("Regular", 11.f))
										.ColorAndOpacity(FSlateColor(PanelDim))
										.AutoWrapText(true)
										.WrapTextAt(410.f)
									]
								]
							]

							+ SHorizontalBox::Slot()
							.AutoWidth()
							.Padding(28.f, 0.f, 28.f, 0.f)
							[
								SNew(SBox)
								.WidthOverride(1.f)
								[
									SNew(SImage)
									.Image(FCoreStyle::Get().GetBrush("WhiteBrush"))
									.ColorAndOpacity(FSlateColor(FLinearColor(0.32f, 0.025f, 0.025f, 1.0f)))
								]
							]

							+ SHorizontalBox::Slot()
							.AutoWidth()
							[
								SNew(SBox)
								.WidthOverride(490.f)
								[
									SNew(SVerticalBox)

									+ SVerticalBox::Slot()
									.AutoHeight()
									[
										SNew(STextBlock)
										.Text(FText::FromString(TEXT("GAMEJOLT")))
										.Font(PanelFont("Bold", 15.f, 180))
										.ColorAndOpacity(FSlateColor(PanelAccentBright))
									]

									+ SVerticalBox::Slot()
									.AutoHeight()
									.Padding(0.f, 8.f, 0.f, 0.f)
									[
										SNew(STextBlock)
										.Text(FText::FromString(
											TEXT("\u0410\u043A\u043A\u0430\u0443\u043D\u0442 \u0441\u043E\u0437\u0434\u0430\u0451\u0442\u0441\u044F \u043D\u0430 \u0441\u0430\u0439\u0442\u0435 GameJolt. \u0412\u043E\u0439\u0434\u0438\u0442\u0435 \u043F\u043E \u043B\u043E\u0433\u0438\u043D\u0443 \u0438 \u0438\u0433\u0440\u043E\u0432\u043E\u043C\u0443 \u0442\u043E\u043A\u0435\u043D\u0443 \u0438\u0437 \u043F\u0440\u043E\u0444\u0438\u043B\u044F GameJolt \u2014 \u044D\u0442\u043E \u043D\u0435 \u043F\u0430\u0440\u043E\u043B\u044C.")))
										.Font(PanelFont("Regular", 11.f))
										.ColorAndOpacity(FSlateColor(PanelText))
										.AutoWrapText(true)
										.WrapTextAt(480.f)
									]

									+ SVerticalBox::Slot()
									.AutoHeight()
									.Padding(0.f, 12.f, 0.f, 0.f)
									[
										SNew(SHorizontalBox)
										+ SHorizontalBox::Slot()
										.AutoWidth()
										[
											MakePanelButton(
												FText::FromString(TEXT("\u0421\u041E\u0417\u0414\u0410\u0422\u042C \u0410\u041A\u041A\u0410\u0423\u041D\u0422")),
												FOnClicked::CreateLambda([this]()
												{
													OnOpenGameJoltRegistration.ExecuteIfBound();
													return FReply::Handled();
												}),
												224.f, 36.f)
										]
										+ SHorizontalBox::Slot()
										.AutoWidth()
										.Padding(12.f, 0.f, 0.f, 0.f)
										[
											MakePanelButton(
												FText::FromString(TEXT("\u041E\u0422\u041A\u0420\u042B\u0422\u042C GAMEJOLT")),
												FOnClicked::CreateLambda([this]()
												{
													OnOpenGameJoltSite.ExecuteIfBound();
													return FReply::Handled();
												}),
												224.f, 36.f)
										]
									]

									+ SVerticalBox::Slot()
									.AutoHeight()
									.Padding(0.f, 14.f, 0.f, 0.f)
									[
										SNew(STextBlock)
										.Text(FText::FromString(TEXT("\u041B\u041E\u0413\u0418\u041D GAMEJOLT")))
										.Font(PanelFont("Regular", 10.f, 150))
										.ColorAndOpacity(FSlateColor(PanelDim))
									]

									+ SVerticalBox::Slot()
									.AutoHeight()
									.Padding(0.f, 6.f, 0.f, 0.f)
									[
										SAssignNew(GameJoltUsernameBox, SEditableTextBox)
										.Style(&GetPanelEditStyle())
										.Font(PanelFont("Regular", 14.f))
										.HintText(FText::FromString(TEXT("\u041B\u043E\u0433\u0438\u043D GameJolt")))
										.OnTextChanged(FOnTextChanged::CreateLambda([this](const FText& NewText)
										{
											GameJoltUsernameInput = NewText.ToString();
										}))
									]

									+ SVerticalBox::Slot()
									.AutoHeight()
									.Padding(0.f, 10.f, 0.f, 0.f)
									[
										SNew(STextBlock)
										.Text(FText::FromString(
											TEXT("\u0418\u0413\u0420\u041E\u0412\u041E\u0419 \u0422\u041E\u041A\u0415\u041D")))
										.Font(PanelFont("Regular", 10.f, 150))
										.ColorAndOpacity(FSlateColor(PanelDim))
									]

									+ SVerticalBox::Slot()
									.AutoHeight()
									.Padding(0.f, 6.f, 0.f, 0.f)
									[
										SAssignNew(GameJoltTokenBox, SEditableTextBox)
										.Style(&GetPanelEditStyle())
										.Font(PanelFont("Regular", 14.f))
										.HintText(FText::FromString(TEXT("Game Token")))
										.IsPassword(true)
										.OnTextChanged(FOnTextChanged::CreateLambda([this](const FText& NewText)
										{
											GameJoltTokenInput = NewText.ToString();
										}))
									]

									+ SVerticalBox::Slot()
									.AutoHeight()
									.Padding(0.f, 6.f, 0.f, 0.f)
									[
										SNew(STextBlock)
										.Text(FText::FromString(
											TEXT("\u0418\u0433\u0440\u043E\u0432\u043E\u0439 \u0442\u043E\u043A\u0435\u043D \u2014 \u043D\u0435 \u043F\u0430\u0440\u043E\u043B\u044C. \u0415\u0433\u043E \u043C\u043E\u0436\u043D\u043E \u043D\u0430\u0439\u0442\u0438 \u0432 \u043F\u0440\u043E\u0444\u0438\u043B\u0435 GameJolt.")))
										.Font(PanelFont("Regular", 10.f))
										.ColorAndOpacity(FSlateColor(PanelDim))
									]

									+ SVerticalBox::Slot()
									.AutoHeight()
									.Padding(0.f, 12.f, 0.f, 0.f)
									[
										SNew(SHorizontalBox)
										+ SHorizontalBox::Slot()
										.AutoWidth()
										[
											MakePanelButton(
												FText::FromString(TEXT("\u0412\u041E\u0419\u0422\u0418")),
												FOnClicked::CreateLambda([this]()
												{
													const FString User = GameJoltUsernameInput.TrimStartAndEnd();
													const FString Token = GameJoltTokenInput.TrimStartAndEnd();
													if (User.IsEmpty() || Token.IsEmpty())
													{
														SetGameJoltStatus(FString(TEXT("\u0412\u0432\u0435\u0434\u0438\u0442\u0435 \u043B\u043E\u0433\u0438\u043D \u0438 \u0438\u0433\u0440\u043E\u0432\u043E\u0439 \u0442\u043E\u043A\u0435\u043D GameJolt.")), true);
														return FReply::Handled();
													}
													OnGameJoltLogin.ExecuteIfBound(User, Token);
													return FReply::Handled();
												}),
												220.f, 38.f)
										]
										+ SHorizontalBox::Slot()
										.AutoWidth()
										.Padding(12.f, 0.f, 0.f, 0.f)
										[
											MakePanelButton(
												FText::FromString(TEXT("\u0412\u042B\u0419\u0422\u0418")),
												FOnClicked::CreateLambda([this]()
												{
													OnGameJoltLogout.ExecuteIfBound();
													return FReply::Handled();
												}),
												220.f, 38.f)
										]
									]

									+ SVerticalBox::Slot()
									.AutoHeight()
									.Padding(0.f, 12.f, 0.f, 0.f)
									[
										SAssignNew(GameJoltAccountText, STextBlock)
										.Font(PanelFont("Bold", 12.f, 80))
										.ColorAndOpacity(FSlateColor(PanelDim))
									]

									+ SVerticalBox::Slot()
									.AutoHeight()
									.Padding(0.f, 5.f, 0.f, 0.f)
									[
										SAssignNew(GameJoltStatusText, STextBlock)
										.Font(PanelFont("Regular", 11.f))
										.ColorAndOpacity(FSlateColor(PanelDim))
										.AutoWrapText(true)
										.WrapTextAt(480.f)
									]
								]
							]
						]

						// Promo code section (shared wallet with NWS Launcher).
						+ SVerticalBox::Slot()
						.AutoHeight()
						.Padding(0.f, 16.f, 0.f, 0.f)
						[
							SNew(SBorder)
							.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
							.BorderBackgroundColor(FLinearColor(0.23f, 0.035f, 0.028f, 1.0f))
							.Padding(FMargin(14.f, 12.f))
							[
								SNew(SVerticalBox)
								+ SVerticalBox::Slot()
								.AutoHeight()
								[
									SNew(SHorizontalBox)
									+ SHorizontalBox::Slot()
									.FillWidth(1.f)
									.VAlign(VAlign_Center)
									[
										SNew(STextBlock)
										.Text(FText::FromString(TEXT("ПРОМОКОД")))
										.Font(PanelFont("Bold", 12.f, 170))
										.ColorAndOpacity(FSlateColor(PanelAccentBright))
									]
									+ SHorizontalBox::Slot()
									.AutoWidth()
									.VAlign(VAlign_Center)
									[
										SAssignNew(PromoSummaryText, STextBlock)
										.Text(FText::FromString(TEXT("АКТИВИРОВАНО: 0  ·  БАЛЛОВ: 0")))
										.Font(PanelFont("Bold", 10.f, 100))
										.ColorAndOpacity(FSlateColor(PanelAccentBright))
									]
								]
								+ SVerticalBox::Slot()
								.AutoHeight()
								.Padding(0.f, 8.f, 0.f, 0.f)
								[
									SNew(SHorizontalBox)
									+ SHorizontalBox::Slot()
									.FillWidth(1.f)
									[
										SAssignNew(PromoCodeBox, SEditableTextBox)
										.Style(&GetPanelEditStyle())
										.Font(PanelFont("Regular", 12.f))
										.HintText(FText::FromString(TEXT("Введите промокод, например NWS2026")))
										.OnTextChanged(FOnTextChanged::CreateLambda([this](const FText& NewText)
										{
											PromoCodeInput = NewText.ToString();
										}))
									]
									+ SHorizontalBox::Slot()
									.AutoWidth()
									.Padding(10.f, 0.f, 0.f, 0.f)
									[
										MakePanelButton(
											FText::FromString(TEXT("АКТИВИРОВАТЬ")),
											FOnClicked::CreateLambda([this]()
											{
												OnRedeemPromo.ExecuteIfBound(PromoCodeInput.TrimStartAndEnd());
												return FReply::Handled();
											}),
											220.f, 38.f)
									]
								]
								+ SVerticalBox::Slot()
								.AutoHeight()
								.Padding(0.f, 7.f, 0.f, 0.f)
								[
									SAssignNew(PromoStatusText, STextBlock)
									.Font(PanelFont("Regular", 10.5f))
									.ColorAndOpacity(FSlateColor(PanelDim))
									.AutoWrapText(true)
									.WrapTextAt(930.f)
								]
							]
						]

						// Footer.
						+ SVerticalBox::Slot()
						.AutoHeight()
						.Padding(0.f, 20.f, 0.f, 0.f)
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot()
							.FillWidth(1.f)
							.VAlign(VAlign_Center)
							[
								SNew(STextBlock)
								.Text(FText::FromString(
									TEXT("\u041F\u0440\u043E\u0444\u0438\u043B\u044C \u0441\u043E\u0445\u0440\u0430\u043D\u044F\u0435\u0442\u0441\u044F \u043B\u043E\u043A\u0430\u043B\u044C\u043D\u043E \u043D\u0430 \u044D\u0442\u043E\u043C \u043A\u043E\u043C\u043F\u044C\u044E\u0442\u0435\u0440\u0435.")))
								.Font(PanelFont("Regular", 10.f))
								.ColorAndOpacity(FSlateColor(PanelDim))
							]
							+ SHorizontalBox::Slot()
							.AutoWidth()
							[
								MakePanelButton(
									FText::FromString(TEXT("\u041D\u0410\u0417\u0410\u0414")),
									FOnClicked::CreateLambda([this]()
									{
										OnClose.ExecuteIfBound();
										return FReply::Handled();
									}),
									150.f, 38.f)
							]
						]
					]
				]
			]
		]
	];

	SetProfileStatus(FString(), false);
	SetGameJoltStatus(FString(TEXT("\u0412\u043E\u0439\u0434\u0438\u0442\u0435, \u0447\u0442\u043E\u0431\u044B \u043F\u0440\u0438\u0432\u044F\u0437\u0430\u0442\u044C \u0430\u043A\u043A\u0430\u0443\u043D\u0442 GameJolt.")), false);
	SetGameJoltAccountState(FString(TEXT("GAMEJOLT: \u0413\u041E\u0421\u0422\u042C")), false);
}

void SNWSProfilePanel::FocusNicknameBox() const
{
	if (NicknameBox.IsValid())
	{
		FSlateApplication::Get().SetKeyboardFocus(NicknameBox, EFocusCause::SetDirectly);
	}
}

void SNWSProfilePanel::SetCurrentProfile(const FString& InNickname, const FLinearColor& InColor)
{
	NicknameInput = InNickname.TrimStartAndEnd().IsEmpty() ? FString(TEXT("\u0412\u042B\u0416\u0418\u0412\u0428\u0418\u0419")) : InNickname;
	SelectedColor = InColor;
	SelectedColorIndex = INDEX_NONE;
	for (int32 Index = 0; Index < GetPalette().Num(); ++Index)
	{
		if (GetPalette()[Index].Equals(InColor, 0.001f))
		{
			SelectedColorIndex = Index;
			break;
		}
	}

	if (NicknameBox.IsValid())
	{
		NicknameBox->SetText(FText::FromString(NicknameInput));
	}
	RefreshNicknamePreview();
}

void SNWSProfilePanel::RefreshNicknamePreview()
{
	if (NicknamePreviewText.IsValid())
	{
		NicknamePreviewText->SetText(FText::FromString(NicknameInput));
		NicknamePreviewText->SetColorAndOpacity(FSlateColor(SelectedColor));
	}
}

void SNWSProfilePanel::SetStoredGameJoltCredentials(const FString& Username, const FString& Token)
{
	GameJoltUsernameInput = Username;
	GameJoltTokenInput = Token;
	if (GameJoltUsernameBox.IsValid())
	{
		GameJoltUsernameBox->SetText(FText::FromString(Username));
	}
	if (GameJoltTokenBox.IsValid())
	{
		GameJoltTokenBox->SetText(FText::FromString(Token));
	}
}

void SNWSProfilePanel::SetProfileStatus(const FString& Message, bool bError)
{
	if (ProfileStatusText.IsValid())
	{
		ProfileStatusText->SetText(FText::FromString(Message));
		ProfileStatusText->SetColorAndOpacity(FSlateColor(bError ? PanelAccentBright : PanelDim));
	}
}

void SNWSProfilePanel::SetGameJoltStatus(const FString& Message, bool bError)
{
	if (GameJoltStatusText.IsValid())
	{
		GameJoltStatusText->SetText(FText::FromString(Message));
		GameJoltStatusText->SetColorAndOpacity(FSlateColor(bError ? PanelAccentBright : PanelSuccess));
	}
}

void SNWSProfilePanel::SetGameJoltAccountState(const FString& Message, bool bSignedIn)
{
	if (GameJoltAccountText.IsValid())
	{
		GameJoltAccountText->SetText(FText::FromString(Message));
		GameJoltAccountText->SetColorAndOpacity(FSlateColor(bSignedIn ? PanelAccentBright : PanelDim));
	}
}

void SNWSProfilePanel::SetPromoState(int32 InRedeemedCount, int32 InPoints)
{
	if (PromoSummaryText.IsValid())
	{
		PromoSummaryText->SetText(FText::FromString(FString::Printf(
			TEXT("АКТИВИРОВАНО: %d  ·  БАЛЛОВ: %d"), InRedeemedCount, InPoints)));
	}
}

void SNWSProfilePanel::SetPromoStatus(const FString& Message, bool bError)
{
	if (PromoStatusText.IsValid())
	{
		PromoStatusText->SetText(FText::FromString(Message));
		PromoStatusText->SetColorAndOpacity(FSlateColor(Message.IsEmpty() ? PanelDim : (bError ? PanelAccentBright : PanelSuccess)));
	}
}

void SNWSProfilePanel::ClearPromoInput()
{
	PromoCodeInput.Reset();
	if (PromoCodeBox.IsValid())
	{
		PromoCodeBox->SetText(FText::GetEmpty());
	}
}
