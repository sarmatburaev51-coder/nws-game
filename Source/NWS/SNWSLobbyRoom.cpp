#include "SNWSLobbyRoom.h"

#include "NWSSlateStyle.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/SOverlay.h"

TSharedRef<SWidget> SNWSLobbyRoom::MakeRoomButton(const FText& Label, FOnClicked OnClicked, float Width, float Height, float FontSize)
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
		.OnClicked(FOnClicked::CreateLambda([this, OnClicked]()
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

void SNWSLobbyRoom::Construct(const FArguments& InArgs)
{
	BackdropBrush = InArgs._BackdropBrush;
	OnStart = InArgs._OnStart;
	OnLeave = InArgs._OnLeave;
	OnCopyInvite = InArgs._OnCopyInvite;
	OnUiClick = InArgs._OnUiClick;
	OnUiHover = InArgs._OnUiHover;

	TSharedPtr<bool> bStartHovered = MakeShared<bool>(false);

	StartButton = SNew(SButton)
		.ButtonStyle(&NWSStyle::ButtonStyle())
		.ContentPadding(FMargin(0.f))
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		.IsEnabled_Lambda([this]()
		{
			return bCanStart;
		})
		.OnHovered(FSimpleDelegate::CreateLambda([this, bStartHovered]()
		{
			*bStartHovered = true;
			OnUiHover.ExecuteIfBound();
		}))
		.OnUnhovered(FSimpleDelegate::CreateLambda([bStartHovered]()
		{
			*bStartHovered = false;
		}))
		.OnClicked(FOnClicked::CreateLambda([this]()
		{
			if (bCanStart)
			{
				OnUiClick.ExecuteIfBound();
				OnStart.ExecuteIfBound();
			}
			return FReply::Handled();
		}))
		[
			SNew(STextBlock)
			.Text(FText::FromString(TEXT("\u0418\u0413\u0420\u0410\u0422\u042C")))
			.Font(NWSStyle::Font("Bold", 19.f, 160))
			.ColorAndOpacity_Lambda([this, bStartHovered]()
			{
				if (!bCanStart)
				{
					return FSlateColor(NWSStyle::TextDim());
				}
				return FSlateColor(*bStartHovered ? NWSStyle::PanelBlack() : NWSStyle::AccentBright());
			})
		];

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
			.ColorAndOpacity(FSlateColor(FLinearColor(0.f, 0.f, 0.f, 0.66f)))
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
			.WidthOverride(1040.f)
			[
				SNew(SVerticalBox)

				+ SVerticalBox::Slot()
				.AutoHeight()
				[
					SNew(STextBlock)
					.Text(FText::FromString(TEXT("\u041C\u0423\u041B\u042C\u0422\u0418\u041F\u041B\u0415\u0415\u0420  /  \u041B\u041E\u0411\u0411\u0418")))
					.Font(NWSStyle::Font("Bold", 11.f, 180))
					.ColorAndOpacity(FSlateColor(NWSStyle::TextDim()))
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(0.f, 5.f, 0.f, 0.f)
				[
					SAssignNew(LobbyTitleText, STextBlock)
					.Text(FText::FromString(TEXT("\u041B\u041E\u0411\u0411\u0418")))
					.Font(NWSStyle::Font("Bold", 28.f, 180))
					.ColorAndOpacity(FSlateColor(NWSStyle::AccentBright()))
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(0.f, 2.f, 0.f, 0.f)
				[
					SAssignNew(PlayerCountText, STextBlock)
					.Text(FText::FromString(TEXT("\u0418\u0413\u0420\u041E\u041A\u0418: 1 / 2")))
					.Font(NWSStyle::Font("Regular", 11.f, 100))
					.ColorAndOpacity(FSlateColor(NWSStyle::TextLight()))
				]

				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(0.f, 18.f, 0.f, 0.f)
				[
					SNew(SHorizontalBox)

					// Player list.
					+ SHorizontalBox::Slot()
					.AutoWidth()
					[
						SNew(SBox)
						.WidthOverride(600.f)
						[
							SNew(SVerticalBox)
							+ SVerticalBox::Slot()
							.AutoHeight()
							[
								SNew(STextBlock)
								.Text(FText::FromString(TEXT("\u0423\u0427\u0410\u0421\u0422\u041D\u0418\u041A\u0418 \u041B\u041E\u0411\u0411\u0418")))
								.Font(NWSStyle::Font("Bold", 13.f, 150))
								.ColorAndOpacity(FSlateColor(NWSStyle::TextLight()))
							]
							+ SVerticalBox::Slot()
							.AutoHeight()
							.Padding(0.f, 8.f, 0.f, 0.f)
							[
								SNew(SBorder)
								.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
								.BorderBackgroundColor(NWSStyle::AccentDim())
								.Padding(FMargin(1.f))
								[
									SNew(SBorder)
									.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
									.BorderBackgroundColor(NWSStyle::PanelFill(0.9f))
									.Padding(FMargin(14.f, 12.f))
									[
										SNew(SBox)
										.HeightOverride(330.f)
										[
											SNew(SScrollBox)
											+ SScrollBox::Slot()
											[
												SAssignNew(PlayerListBox, SVerticalBox)
											]
										]
									]
								]
							]
						]
					]

					// Start / countdown panel.
					+ SHorizontalBox::Slot()
					.FillWidth(1.f)
					.Padding(24.f, 0.f, 0.f, 0.f)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot()
						.AutoHeight()
						[
							SNew(STextBlock)
							.Text(FText::FromString(TEXT("\u0417\u0410\u041F\u0423\u0421\u041A \u041C\u0410\u0422\u0427\u0410")))
							.Font(NWSStyle::Font("Bold", 13.f, 150))
							.ColorAndOpacity(FSlateColor(NWSStyle::TextLight()))
						]
						+ SVerticalBox::Slot()
						.AutoHeight()
						.Padding(0.f, 2.f, 0.f, 8.f)
						[
							SNew(SBorder)
							.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
							.BorderBackgroundColor(NWSStyle::AccentDim())
							.Padding(FMargin(1.f))
							[
								SNew(SBorder)
								.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
								.BorderBackgroundColor(NWSStyle::PanelFill(0.9f))
								.Padding(FMargin(20.f, 18.f))
								[
									SNew(SVerticalBox)
									+ SVerticalBox::Slot()
									.AutoHeight()
									[
										SAssignNew(CountdownText, STextBlock)
										.Font(NWSStyle::Font("Bold", 28.f, 130))
										.ColorAndOpacity(FSlateColor(NWSStyle::AccentBright()))
									]
									+ SVerticalBox::Slot()
									.AutoHeight()
									.Padding(0.f, 8.f, 0.f, 0.f)
									[
										SAssignNew(StartHintText, STextBlock)
										.Text(FText::FromString(TEXT("\u041E\u0416\u0418\u0414\u0410\u041D\u0418\u0415 \u0414\u0410\u041D\u041D\u042B\u0425 \u041B\u041E\u0411\u0411\u0418...")))
										.Font(NWSStyle::Font("Regular", 11.f, 70))
										.ColorAndOpacity(FSlateColor(NWSStyle::TextLight()))
										.AutoWrapText(true)
									]
									+ SVerticalBox::Slot()
									.AutoHeight()
									.Padding(0.f, 20.f, 0.f, 0.f)
									[
										SNew(SBox)
										.WidthOverride(320.f)
										.HeightOverride(58.f)
										[
											StartButton.ToSharedRef()
										]
									]
									+ SVerticalBox::Slot()
									.AutoHeight()
									.Padding(0.f, 14.f, 0.f, 0.f)
									[
										SNew(SHorizontalBox)
										+ SHorizontalBox::Slot()
										.AutoWidth()
										[
											MakeRoomButton(
												FText::FromString(TEXT("\u041F\u041E\u041A\u0418\u041D\u0423\u0422\u042C \u041B\u041E\u0411\u0411\u0418")),
												FOnClicked::CreateLambda([this]()
												{
													OnLeave.ExecuteIfBound();
													return FReply::Handled();
												}),
												210.f, 40.f, 10.f)
										]
									]
								]
							]
						]
						+ SVerticalBox::Slot()
						.AutoHeight()
						.Padding(0.f, 12.f, 0.f, 0.f)
						[
							SAssignNew(InviteSectionBox, SBox)
							.Visibility(EVisibility::Collapsed)
							[
								SNew(SBorder)
								.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
								.BorderBackgroundColor(NWSStyle::AccentDim())
								.Padding(FMargin(1.f))
								[
									SNew(SBorder)
									.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
									.BorderBackgroundColor(NWSStyle::PanelFill(0.9f))
									.Padding(FMargin(14.f, 10.f))
									[
										SNew(SVerticalBox)
										+ SVerticalBox::Slot()
										.AutoHeight()
										[
											SNew(STextBlock)
											.Text(FText::FromString(TEXT("ОНЛАЙН-ПРИГЛАШЕНИЕ")))
											.Font(NWSStyle::Font("Bold", 10.f, 150))
											.ColorAndOpacity(FSlateColor(NWSStyle::TextLight()))
										]
										+ SVerticalBox::Slot()
										.AutoHeight()
										.Padding(0.f, 4.f, 0.f, 0.f)
										[
											SAssignNew(OnlineStatusText, STextBlock)
											.Text(FText::GetEmpty())
											.Font(NWSStyle::Font("Regular", 9.f, 70))
											.ColorAndOpacity(FSlateColor(NWSStyle::TextDim()))
											.AutoWrapText(true)
										]
										+ SVerticalBox::Slot()
										.AutoHeight()
										.Padding(0.f, 6.f, 0.f, 0.f)
										[
											SAssignNew(InternetInviteText, STextBlock)
											.Text(FText::GetEmpty())
											.Font(NWSStyle::Font("Bold", 16.f, 130))
											.ColorAndOpacity(FSlateColor(NWSStyle::AccentBright()))
										]
										+ SVerticalBox::Slot()
										.AutoHeight()
										.Padding(0.f, 8.f, 0.f, 0.f)
										[
											SAssignNew(InviteCopyBox, SBox)
											.Visibility(EVisibility::Collapsed)
											[
												MakeRoomButton(
													FText::FromString(TEXT("СКОПИРОВАТЬ КОД")),
													FOnClicked::CreateLambda([this]()
													{
														OnCopyInvite.ExecuteIfBound();
														return FReply::Handled();
													}),
													230.f, 36.f, 10.f)
											]
										]
									]
								]
							]
						]
						+ SVerticalBox::Slot()
						.AutoHeight()
						.Padding(0.f, 12.f, 0.f, 0.f)
						[
							SNew(STextBlock)
							.Text(FText::FromString(TEXT("\u041B\u041E\u0411\u0411\u0418 \u0412\u0418\u0414\u041D\u041E \u0412 \u041B\u041E\u041A\u0410\u041B\u042C\u041D\u041E\u0419 \u0421\u0415\u0422\u0418.  \u041F\u041E\u0420\u0422 7777.")))
							.Font(NWSStyle::Font("Regular", 9.f, 80))
							.ColorAndOpacity(FSlateColor(NWSStyle::TextDim()))
						]
					]
				]
			]
		]
	];
}

void SNWSLobbyRoom::UpdateRoom(
	const FString& InLobbyName,
	int32 InMaxPlayers,
	const TArray<FString>& InPlayers,
	bool bInLocalIsHost,
	bool bInCountdownActive,
	int32 InCountdownSeconds,
	const FString& InInternetInvite,
	const FString& InInternetStatus)
{
	LobbyName = InLobbyName;
	MaxPlayers = FMath::Max(InMaxPlayers, 2);
	Players = InPlayers;
	bLocalIsHost = bInLocalIsHost;
	bCountdownActive = bInCountdownActive;
	CountdownSeconds = FMath::Max(InCountdownSeconds, 0);
	bCanStart = bLocalIsHost && !bCountdownActive && Players.Num() >= 2 && Players.Num() <= MaxPlayers;

	if (LobbyTitleText.IsValid())
	{
		LobbyTitleText->SetText(FText::FromString(LobbyName.IsEmpty() ? FString(TEXT("\u041B\u041E\u0411\u0411\u0418")) : LobbyName));
	}
	if (PlayerCountText.IsValid())
	{
		PlayerCountText->SetText(FText::FromString(FString::Printf(
			TEXT("\u0418\u0413\u0420\u041E\u041A\u0418: %d / %d"), Players.Num(), MaxPlayers)));
	}
	if (CountdownText.IsValid())
	{
		CountdownText->SetText(bCountdownActive
			? FText::FromString(FString::Printf(TEXT("\u041C\u0410\u0422\u0427 \u041D\u0410\u0427\u041D\u0401\u0422\u0421\u042F \u0427\u0415\u0420\u0415\u0417 %d..."), CountdownSeconds))
			: FText::GetEmpty());
	}
	if (StartHintText.IsValid())
	{
		FString Hint;
		if (bCountdownActive)
		{
			Hint = TEXT("\u041F\u041E\u0414\u0413\u041E\u0422\u041E\u0412\u041A\u0410 \u041A \u0417\u0410\u0413\u0420\u0423\u0417\u041A\u0415 \u041C\u0410\u0422\u0427\u0410...");
		}
		else if (!bLocalIsHost)
		{
			Hint = TEXT("\u0412\u042B \u2014 \u0413\u041E\u0421\u0422\u042C. \u041E\u0416\u0418\u0414\u0410\u041D\u0418\u0415 \u0425\u041E\u0421\u0422\u0410...");
		}
		else if (Players.Num() < 2)
		{
			Hint = TEXT("\u0412\u042B \u2014 \u0425\u041E\u0421\u0422. \u041D\u0423\u0416\u0415\u041D \u0412\u0422\u041E\u0420\u041E\u0419 \u0418\u0413\u0420\u041E\u041A. \u041E\u0416\u0418\u0414\u0410\u041D\u0418\u0415 \u041F\u041E\u0414\u041A\u041B\u042E\u0427\u0415\u041D\u0418\u042F...");
		}
		else if (Players.Num() > MaxPlayers)
		{
			Hint = TEXT("\u041B\u041E\u0411\u0411\u0418 \u041F\u0415\u0420\u0415\u041F\u041E\u041B\u041D\u0415\u041D\u041E: \u0418\u0413\u0420\u041E\u041A\u041E\u0412 \u0411\u041E\u041B\u042C\u0428\u0415, \u0427\u0415\u041C \u0420\u0410\u0417\u0420\u0415\u0428\u0415\u041D\u041E.");
		}
		else
		{
			Hint = TEXT("\u0412\u042B \u2014 \u0425\u041E\u0421\u0422. \u0412\u0421\u0401 \u0413\u041E\u0422\u041E\u0412\u041E \u2014 \u041D\u0410\u0416\u041C\u0418\u0422\u0415 \u00AB\u0418\u0413\u0420\u0410\u0422\u042C\u00BB.");
		}
		StartHintText->SetText(FText::FromString(Hint));
	}

	if (PlayerListBox.IsValid())
	{
		PlayerListBox->ClearChildren();
		for (const FString& PlayerLine : Players)
		{
			const bool bHostLine = PlayerLine.Contains(TEXT("\u0425\u041E\u0421\u0422"));
			const FLinearColor LineColor = bHostLine ? NWSStyle::AccentBright() : NWSStyle::TextLight();

			PlayerListBox->AddSlot()
				.AutoHeight()
				.Padding(0.f, 0.f, 0.f, 7.f)
				[
					SNew(SBorder)
					.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
					.BorderBackgroundColor(FLinearColor(0.055f, 0.010f, 0.010f, 0.95f))
					.Padding(FMargin(12.f, 8.f))
					[
						SNew(STextBlock)
						.Text(FText::FromString(PlayerLine))
						.Font(NWSStyle::Font("Regular", 13.f, 60))
						.ColorAndOpacity(FSlateColor(LineColor))
					]
			];
		}
	}

	if (InviteSectionBox.IsValid())
	{
		InviteSectionBox->SetVisibility(bLocalIsHost ? EVisibility::Visible : EVisibility::Collapsed);
	}
	if (OnlineStatusText.IsValid())
	{
		OnlineStatusText->SetText(FText::FromString(InInternetStatus));
	}
	if (InternetInviteText.IsValid())
	{
		InternetInviteText->SetText(FText::FromString(InInternetInvite));
	}
	if (InviteCopyBox.IsValid())
	{
		InviteCopyBox->SetVisibility(bLocalIsHost && !InInternetInvite.IsEmpty() ? EVisibility::Visible : EVisibility::Collapsed);
	}
}
