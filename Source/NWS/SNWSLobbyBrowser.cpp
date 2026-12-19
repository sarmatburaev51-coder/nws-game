#include "SNWSLobbyBrowser.h"

#include "NWSNetworkSubsystem.h"
#include "NWSSlateStyle.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateTypes.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/SOverlay.h"

namespace
{
	const FLinearColor BrowserPanelFill = NWSStyle::PanelFill(0.88f);
	const FLinearColor BrowserBorder = NWSStyle::AccentDim();

	const FEditableTextBoxStyle& GetLobbyEditStyle()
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
}

TSharedRef<SWidget> SNWSLobbyBrowser::MakeActionButton(const FText& Label, FOnClicked OnClicked, float Width, float Height, float FontSize)
{
	TSharedPtr<bool> bHovered = MakeShared<bool>(false);

	TSharedRef<SButton> Button =
		SNew(SButton)
		.ButtonStyle(&NWSStyle::ButtonStyle())
		.ContentPadding(FMargin(0.f))
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		.OnHovered(FSimpleDelegate::CreateLambda([this, bHovered]()
		{
			*bHovered = true;
			OnUiHover.ExecuteIfBound();
		}))
		.OnUnhovered(FSimpleDelegate::CreateLambda([bHovered]()
		{
			*bHovered = false;
		}))
		.OnClicked(FOnClicked::CreateLambda([this, OnClicked, bHovered]()
		{
			OnUiClick.ExecuteIfBound();
			return OnClicked.IsBound() ? OnClicked.Execute() : FReply::Handled();
		}))
		[
			SNew(STextBlock)
			.Text(Label)
			.Font(NWSStyle::Font("Bold", FontSize, 100))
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
			.WidthOverride(Width)
			.HeightOverride(Height)
			[
				Button
			]
		];
}

void SNWSLobbyBrowser::AdjustMaxPlayers(int32 Delta)
{
	SelectedMaxPlayers = FMath::Clamp(SelectedMaxPlayers + Delta, 2, 8);
	RefreshPlayerCountText();
}

void SNWSLobbyBrowser::RefreshPlayerCountText()
{
	if (PlayerCountText.IsValid())
	{
		PlayerCountText->SetText(FText::AsNumber(SelectedMaxPlayers));
	}
}

TSharedRef<SWidget> SNWSLobbyBrowser::MakeLobbyRow(int32 Index, const FNWSLobbyListEntry& Entry)
{
	return SNew(SBorder)
		.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
		.BorderBackgroundColor(FLinearColor(0.075f, 0.012f, 0.012f, 0.94f))
		.Padding(FMargin(14.f, 10.f))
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
					.Text(FText::FromString(Entry.LobbyName))
					.Font(NWSStyle::Font("Bold", 16.f, 70))
					.ColorAndOpacity(FSlateColor(NWSStyle::AccentBright()))
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(0.f, 4.f, 0.f, 0.f)
				[
					SNew(STextBlock)
					.Text(FText::FromString(FString::Printf(
						TEXT("\u0425\u041E\u0421\u0422: %s   \u2022   \u0414\u041E %d \u0418\u0413\u0420\u041E\u041A\u041E\u0412"), *Entry.HostName, Entry.MaxPlayers)))
					.Font(NWSStyle::Font("Regular", 10.f, 60))
					.ColorAndOpacity(FSlateColor(NWSStyle::TextLight()))
				]
			]
			+ SHorizontalBox::Slot()
			.AutoWidth()
			.VAlign(VAlign_Center)
			.Padding(14.f, 0.f, 0.f, 0.f)
			[
				MakeActionButton(
					FText::FromString(TEXT("\u0412\u041E\u0419\u0422\u0418")),
					FOnClicked::CreateLambda([this, Index]()
					{
						OnJoinLobby.ExecuteIfBound(Index);
						return FReply::Handled();
					}),
					122.f, 38.f, 11.f)
			]
		];
}

void SNWSLobbyBrowser::SetLobbyList(const TArray<FNWSLobbyListEntry>& InEntries, bool bInSearching, const FString& InError)
{
	if (!LobbyListBox.IsValid())
	{
		return;
	}

	LobbyListBox->ClearChildren();

	if (ListStatusText.IsValid())
	{
		FString Status;
		if (bInSearching)
		{
			Status = TEXT("\u0418\u0414\u0401\u0422 \u041F\u041E\u0418\u0421\u041A \u0412 \u041B\u041E\u041A\u0410\u041B\u042C\u041D\u041E\u0419 \u0421\u0415\u0422\u0418...");
		}
		else if (!InError.IsEmpty())
		{
			Status = TEXT("\u041E\u0428\u0418\u0411\u041A\u0410. \u041F\u041E\u0414\u0420\u041E\u0411\u041D\u041E\u0421\u0422\u0418 \u2014 \u0412 \u0416\u0423\u0420\u041D\u0410\u041B\u0415.");
		}
		else if (InEntries.Num() == 0)
		{
			Status = TEXT("\u041B\u041E\u0411\u0411\u0418 \u041D\u0415 \u041D\u0410\u0419\u0414\u0415\u041D\u042B. \u0421\u041E\u0417\u0414\u0410\u0419\u0422\u0415 \u0421\u0412\u041E\u0401 \u0418\u041B\u0418 \u041E\u0411\u041D\u041E\u0412\u0418\u0422\u0415 \u0421\u041F\u0418\u0421\u041E\u041A.");
		}
		else
		{
			Status = FString::Printf(TEXT("\u041D\u0410\u0419\u0414\u0415\u041D\u041E \u041B\u041E\u0411\u0411\u0418: %d"), InEntries.Num());
		}
		ListStatusText->SetText(FText::FromString(Status));
	}

	for (int32 Index = 0; Index < InEntries.Num(); ++Index)
	{
		LobbyListBox->AddSlot()
			.AutoHeight()
			.Padding(0.f, 0.f, 0.f, 8.f)
			[
				MakeLobbyRow(Index, InEntries[Index])
			];
	}
}

void SNWSLobbyBrowser::Construct(const FArguments& InArgs)
{
	OnBack = InArgs._OnBack;
	OnRefresh = InArgs._OnRefresh;
	OnUiClick = InArgs._OnUiClick;
	OnUiHover = InArgs._OnUiHover;
	OnJoinLobby = InArgs._OnJoinLobby;
	OnCreateLobby = InArgs._OnCreateLobby;
	OnDirectConnect = InArgs._OnDirectConnect;
	BackdropBrush = InArgs._BackdropBrush;

	LobbyNameInput = InArgs._InitialLobbyName.TrimStartAndEnd().Left(32);
	DirectAddressInput = TEXT("127.0.0.1:7777");
	SelectedMaxPlayers = 2;

	ChildSlot
	[
		SNew(SOverlay)

		+ SOverlay::Slot()
		[
			SNew(SImage)
			.Image(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.ColorAndOpacity(FSlateColor(FLinearColor(0.f, 0.f, 0.f, 1.f)))
		]

		+ SOverlay::Slot()
		[
			SNew(SImage)
			.Image(&BackdropBrush)
		]

		+ SOverlay::Slot()
		[
			SNew(SImage)
			.Image(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.ColorAndOpacity(FSlateColor(FLinearColor(0.f, 0.f, 0.f, 0.62f)))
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
			SNew(SBox)
			.WidthOverride(1120.f)
			[
				SNew(SVerticalBox)

				+ SVerticalBox::Slot()
				.AutoHeight()
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot()
					.AutoWidth()
					.VAlign(VAlign_Center)
					[
						MakeActionButton(
							FText::FromString(TEXT("\u2190 \u041D\u0410\u0417\u0410\u0414")),
							FOnClicked::CreateLambda([this]()
							{
								OnBack.ExecuteIfBound();
								return FReply::Handled();
							}),
							136.f, 40.f, 11.f)
					]
					+ SHorizontalBox::Slot()
					.AutoWidth()
					.VAlign(VAlign_Center)
					.Padding(28.f, 0.f, 0.f, 0.f)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot()
						.AutoHeight()
						[
							SNew(STextBlock)
							.Text(FText::FromString(TEXT("\u041C\u0423\u041B\u042C\u0422\u0418\u041F\u041B\u0415\u0415\u0420")))
							.Font(NWSStyle::Font("Bold", 28.f, 200))
							.ColorAndOpacity(FSlateColor(NWSStyle::AccentBright()))
						]
						+ SVerticalBox::Slot()
						.AutoHeight()
						.Padding(0.f, 2.f, 0.f, 0.f)
						[
							SNew(STextBlock)
							.Text(FText::FromString(TEXT("\u041B\u041E\u041A\u0410\u041B\u042C\u041D\u0410\u042F \u0421\u0415\u0422\u042C  \u00B7  \u041D\u0410\u0419\u0414\u0418\u0422\u0415 \u041B\u041E\u0411\u0411\u0418 \u0418\u041B\u0418 \u0421\u041E\u0417\u0414\u0410\u0419\u0422\u0415 \u0421\u0412\u041E\u0401")))
							.Font(NWSStyle::Font("Regular", 10.f, 110))
							.ColorAndOpacity(FSlateColor(NWSStyle::TextDim()))
						]
					]
				]

				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(0.f, 16.f, 0.f, 0.f)
				[
					SNew(SHorizontalBox)

					// Available lobbies.
					+ SHorizontalBox::Slot()
					.AutoWidth()
					[
						SNew(SBox)
						.WidthOverride(650.f)
						[
							SNew(SVerticalBox)
							+ SVerticalBox::Slot()
							.AutoHeight()
							[
								SNew(SHorizontalBox)
								+ SHorizontalBox::Slot()
								.AutoWidth()
								.VAlign(VAlign_Center)
								[
									SNew(STextBlock)
									.Text(FText::FromString(TEXT("\u0414\u041E\u0421\u0422\u0423\u041F\u041D\u042B\u0415 \u041B\u041E\u0411\u0411\u0418")))
									.Font(NWSStyle::Font("Bold", 14.f, 150))
									.ColorAndOpacity(FSlateColor(NWSStyle::TextLight()))
								]
								+ SHorizontalBox::Slot()
								.FillWidth(1.f)
								[
									SNew(SSpacer)
								]
								+ SHorizontalBox::Slot()
								.AutoWidth()
								[
									MakeActionButton(
										FText::FromString(TEXT("\u041E\u0411\u041D\u041E\u0412\u0418\u0422\u042C")),
										FOnClicked::CreateLambda([this]()
										{
											OnRefresh.ExecuteIfBound();
											return FReply::Handled();
										}),
										150.f, 38.f, 10.f)
								]
							]
							+ SVerticalBox::Slot()
							.AutoHeight()
							.Padding(0.f, 8.f, 0.f, 10.f)
							[
								SAssignNew(ListStatusText, STextBlock)
								.Text(FText::FromString(TEXT("\u041F\u041E\u0418\u0421\u041A \u041B\u041E\u0411\u0411\u0418...")))
								.Font(NWSStyle::Font("Regular", 10.f, 80))
								.ColorAndOpacity(FSlateColor(NWSStyle::TextDim()))
							]
							+ SVerticalBox::Slot()
							.AutoHeight()
							[
								SNew(SBorder)
								.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
								.BorderBackgroundColor(BrowserBorder)
								.Padding(FMargin(1.f))
								[
									SNew(SBorder)
									.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
									.BorderBackgroundColor(BrowserPanelFill)
									.Padding(FMargin(12.f))
									[
										SNew(SBox)
										.HeightOverride(430.f)
										[
											SNew(SScrollBox)
											+ SScrollBox::Slot()
											[
												SAssignNew(LobbyListBox, SVerticalBox)
											]
										]
									]
								]
							]
						]
					]

					// Create lobby and direct-connect forms.
					+ SHorizontalBox::Slot()
					.FillWidth(1.f)
					.Padding(24.f, 0.f, 0.f, 0.f)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot()
						.AutoHeight()
						[
							SNew(SBorder)
							.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
							.BorderBackgroundColor(BrowserBorder)
							.Padding(FMargin(1.f))
							[
								SNew(SBorder)
								.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
								.BorderBackgroundColor(BrowserPanelFill)
								.Padding(FMargin(20.f, 16.f))
								[
									SNew(SVerticalBox)
									+ SVerticalBox::Slot()
									.AutoHeight()
									[
										SNew(STextBlock)
										.Text(FText::FromString(TEXT("\u0421\u041E\u0417\u0414\u0410\u0422\u042C \u041B\u041E\u0411\u0411\u0418")))
										.Font(NWSStyle::Font("Bold", 15.f, 150))
										.ColorAndOpacity(FSlateColor(NWSStyle::AccentBright()))
									]
									+ SVerticalBox::Slot()
									.AutoHeight()
									.Padding(0.f, 14.f, 0.f, 0.f)
									[
										SNew(STextBlock)
										.Text(FText::FromString(TEXT("\u041D\u0410\u0417\u0412\u0410\u041D\u0418\u0415")))
										.Font(NWSStyle::Font("Regular", 9.f, 150))
										.ColorAndOpacity(FSlateColor(NWSStyle::TextDim()))
									]
									+ SVerticalBox::Slot()
									.AutoHeight()
									.Padding(0.f, 5.f, 0.f, 0.f)
									[
										SAssignNew(CreateNameBox, SEditableTextBox)
										.Style(&GetLobbyEditStyle())
										.Font(NWSStyle::Font("Regular", 13.f, 50))
										.HintText(FText::FromString(TEXT("\u0412\u0412\u0415\u0414\u0418\u0422\u0415 \u041D\u0410\u0417\u0412\u0410\u041D\u0418\u0415 \u041B\u041E\u0411\u0411\u0418")))
										.Text(FText::FromString(LobbyNameInput))
										.OnTextChanged(FOnTextChanged::CreateLambda([this](const FText& NewText)
										{
											LobbyNameInput = NewText.ToString().Left(32);
										}))
									]
									+ SVerticalBox::Slot()
									.AutoHeight()
									.Padding(0.f, 12.f, 0.f, 0.f)
									[
										SNew(STextBlock)
										.Text(FText::FromString(TEXT("\u0418\u0413\u0420\u041E\u041A\u041E\u0412")))
										.Font(NWSStyle::Font("Regular", 9.f, 150))
										.ColorAndOpacity(FSlateColor(NWSStyle::TextDim()))
									]
									+ SVerticalBox::Slot()
									.AutoHeight()
									.Padding(0.f, 5.f, 0.f, 0.f)
									[
										SNew(SHorizontalBox)
										+ SHorizontalBox::Slot()
										.AutoWidth()
										.VAlign(VAlign_Center)
										[
											MakeActionButton(
												FText::FromString(TEXT("-")),
												FOnClicked::CreateLambda([this]()
												{
													AdjustMaxPlayers(-1);
													return FReply::Handled();
												}),
												40.f, 36.f, 18.f)
										]
										+ SHorizontalBox::Slot()
										.AutoWidth()
										.VAlign(VAlign_Center)
										.Padding(12.f, 0.f, 12.f, 0.f)
										[
											SAssignNew(PlayerCountText, STextBlock)
											.Text(FText::AsNumber(SelectedMaxPlayers))
											.Font(NWSStyle::Font("Bold", 22.f, 60))
											.ColorAndOpacity(FSlateColor(NWSStyle::AccentBright()))
										]
										+ SHorizontalBox::Slot()
										.AutoWidth()
										.VAlign(VAlign_Center)
										[
											MakeActionButton(
												FText::FromString(TEXT("+")),
												FOnClicked::CreateLambda([this]()
												{
													AdjustMaxPlayers(1);
													return FReply::Handled();
												}),
												40.f, 36.f, 18.f)
										]
										+ SHorizontalBox::Slot()
										.AutoWidth()
										.VAlign(VAlign_Center)
										.Padding(14.f, 0.f, 0.f, 0.f)
										[
											SNew(STextBlock)
											.Text(FText::FromString(TEXT("\u043E\u0442 2 \u0434\u043E 8 \u0438\u0433\u0440\u043E\u043A\u043E\u0432")))
											.Font(NWSStyle::Font("Regular", 9.f, 50))
											.ColorAndOpacity(FSlateColor(NWSStyle::TextDim()))
										]
									]
									+ SVerticalBox::Slot()
									.AutoHeight()
									.HAlign(HAlign_Right)
									.Padding(0.f, 16.f, 0.f, 0.f)
									[
										MakeActionButton(
											FText::FromString(TEXT("\u0421\u041E\u0417\u0414\u0410\u0422\u042C \u041B\u041E\u0411\u0411\u0418")),
											FOnClicked::CreateLambda([this]()
											{
												OnCreateLobby.ExecuteIfBound(LobbyNameInput.TrimStartAndEnd(), SelectedMaxPlayers);
												return FReply::Handled();
											}),
											220.f, 46.f, 12.f)
									]
								]
							]
						]
						+ SVerticalBox::Slot()
						.AutoHeight()
						.Padding(0.f, 14.f, 0.f, 0.f)
						[
							SNew(SBorder)
							.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
							.BorderBackgroundColor(BrowserBorder)
							.Padding(FMargin(1.f))
							[
								SNew(SBorder)
								.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
								.BorderBackgroundColor(BrowserPanelFill)
								.Padding(FMargin(16.f, 12.f))
								[
									SNew(SVerticalBox)
									+ SVerticalBox::Slot()
									.AutoHeight()
									[
										SNew(STextBlock)
										.Text(FText::FromString(TEXT("\u041F\u041E\u0414\u041A\u041B\u042E\u0427\u0418\u0422\u042C\u0421\u042F \u041F\u041E IP")))
										.Font(NWSStyle::Font("Bold", 12.f, 120))
										.ColorAndOpacity(FSlateColor(NWSStyle::TextLight()))
									]
									+ SVerticalBox::Slot()
									.AutoHeight()
									.Padding(0.f, 3.f, 0.f, 7.f)
									[
										SNew(STextBlock)
										.Text(FText::FromString(TEXT("\u041F\u0420\u042F\u041C\u041E\u0415 \u041F\u041E\u0414\u041A\u041B\u042E\u0427\u0415\u041D\u0418\u0415  \u00B7  \u041F\u041E\u0420\u0422 7777")))
										.Font(NWSStyle::Font("Regular", 8.5f, 80))
										.ColorAndOpacity(FSlateColor(NWSStyle::TextDim()))
									]
									+ SVerticalBox::Slot()
									.AutoHeight()
									[
										SNew(SHorizontalBox)
										+ SHorizontalBox::Slot()
										.FillWidth(1.f)
										[
											SAssignNew(DirectAddressBox, SEditableTextBox)
											.Style(&GetLobbyEditStyle())
											.Font(NWSStyle::Font("Regular", 11.f, 30))
											.HintText(FText::FromString(TEXT("IP:\u041F\u041E\u0420\u0422")))
											.Text(FText::FromString(DirectAddressInput))
											.OnTextChanged(FOnTextChanged::CreateLambda([this](const FText& NewText)
											{
												DirectAddressInput = NewText.ToString().TrimStartAndEnd();
											}))
										]
										+ SHorizontalBox::Slot()
										.AutoWidth()
										.Padding(10.f, 0.f, 0.f, 0.f)
										[
											MakeActionButton(
												FText::FromString(TEXT("\u0412\u041E\u0419\u0422\u0418")),
												FOnClicked::CreateLambda([this]()
												{
													OnDirectConnect.ExecuteIfBound(DirectAddressInput.TrimStartAndEnd());
													return FReply::Handled();
												}),
												110.f, 40.f, 10.f)
										]
									]
								]
							]
						]
					]
				]
			]
		]
	];
}
