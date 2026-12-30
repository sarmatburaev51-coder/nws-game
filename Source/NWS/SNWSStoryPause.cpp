#include "SNWSStoryPause.h"

#include "Brushes/SlateColorBrush.h"
#include "InputCoreTypes.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateTypes.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	const FLinearColor StoryPauseRed(0.86f, 0.028f, 0.024f, 1.f);
	const FLinearColor StoryPausePaper(0.94f, 0.92f, 0.90f, 1.f);
	const FLinearColor StoryPauseDim(0.56f, 0.50f, 0.48f, 1.f);

	FSlateFontInfo StoryPauseFont(const FName& Typeface, float Size, int32 Spacing = 0)
	{
		FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle(Typeface, Size);
		Font.LetterSpacing = Spacing;
		return Font;
	}

	const FButtonStyle& StoryPauseButtonStyle()
	{
		static const FButtonStyle Style = []()
		{
			FButtonStyle Result;
			Result.SetNormal(FSlateColorBrush(FLinearColor(0.030f, 0.022f, 0.022f, 1.f)));
			Result.SetHovered(FSlateColorBrush(FLinearColor(0.56f, 0.022f, 0.018f, 1.f)));
			Result.SetPressed(FSlateColorBrush(FLinearColor(0.86f, 0.028f, 0.024f, 1.f)));
			Result.SetNormalPadding(FMargin(0.f));
			Result.SetPressedPadding(FMargin(0.f));
			return Result;
		}();
		return Style;
	}

	TSharedRef<SWidget> MakeActionButton(const FString& Label, const FSimpleDelegate& Action, bool bPrimary)
	{
		return SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(bPrimary ? StoryPauseRed : FLinearColor(0.30f, 0.04f, 0.035f, 1.f))
			.Padding(FMargin(1.f))
			[
				SNew(SBox)
				.WidthOverride(330.f)
				.HeightOverride(46.f)
				[
					SNew(SButton)
					.ButtonStyle(&StoryPauseButtonStyle())
					.ContentPadding(FMargin(0.f))
					.HAlign(HAlign_Center)
					.VAlign(VAlign_Center)
					.OnClicked(FOnClicked::CreateLambda([Action]()
					{
						Action.ExecuteIfBound();
						return FReply::Handled();
					}))
					[
						SNew(STextBlock)
						.Text(FText::FromString(Label))
						.Font(StoryPauseFont("Bold", 13.f, 120))
						.ColorAndOpacity(FSlateColor(StoryPausePaper))
					]
				]
			];
	}

	TSharedRef<SWidget> MakeSettingRow(
		const FString& Label,
		TSharedPtr<STextBlock>& ValueBlock,
		TSharedRef<SWidget> Slider)
	{
		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).WidthOverride(295.f)
				[
					SNew(STextBlock)
					.Text(FText::FromString(Label))
					.Font(StoryPauseFont("Bold", 11.5f, 90))
					.ColorAndOpacity(FSlateColor(StoryPausePaper))
				]
			]
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).Padding(12.f, 0.f)
			[
				Slider
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).HAlign(HAlign_Right)
			[
				SNew(SBox).WidthOverride(92.f)
				[
					ValueBlock.ToSharedRef()
				]
			];
	}
}

void SNWSStoryPause::Construct(const FArguments& InArgs)
{
	Sensitivity = InArgs._Sensitivity;
	MasterVolume = InArgs._MasterVolume;
	FieldOfView = InArgs._FieldOfView;
	OnResume = InArgs._OnResume;
	OnExit = InArgs._OnExit;
	OnSensitivityChanged = InArgs._OnSensitivityChanged;
	OnVolumeChanged = InArgs._OnVolumeChanged;
	OnFovChanged = InArgs._OnFovChanged;

	const TSharedRef<SWidget> SensitivitySlider = SNew(SSlider)
		.MinValue(0.3f)
		.MaxValue(2.5f)
		.StepSize(0.05f)
		.Value(TAttribute<float>::CreateLambda([this]() { return Sensitivity; }))
		.OnValueChanged(FOnFloatValueChanged::CreateSP(this, &SNWSStoryPause::HandleSensitivity));
	const TSharedRef<SWidget> VolumeSlider = SNew(SSlider)
		.MinValue(0.f)
		.MaxValue(1.f)
		.StepSize(0.02f)
		.Value(TAttribute<float>::CreateLambda([this]() { return MasterVolume; }))
		.OnValueChanged(FOnFloatValueChanged::CreateSP(this, &SNWSStoryPause::HandleVolume));
	const TSharedRef<SWidget> FovSlider = SNew(SSlider)
		.MinValue(75.f)
		.MaxValue(105.f)
		.StepSize(0.5f)
		.Value(TAttribute<float>::CreateLambda([this]() { return FieldOfView; }))
		.OnValueChanged(FOnFloatValueChanged::CreateSP(this, &SNWSStoryPause::HandleFov));

	SAssignNew(SensitivityValue, STextBlock)
		.Font(StoryPauseFont("Bold", 12.f, 30))
		.ColorAndOpacity(FSlateColor(StoryPauseRed))
		.Text(FText::FromString(FString::Printf(TEXT("× %.2f"), Sensitivity)));
	SAssignNew(VolumeValue, STextBlock)
		.Font(StoryPauseFont("Bold", 12.f, 30))
		.ColorAndOpacity(FSlateColor(StoryPauseRed))
		.Text(FText::FromString(FString::Printf(TEXT("%d %%"), FMath::RoundToInt(MasterVolume * 100.f))));
	SAssignNew(FovValue, STextBlock)
		.Font(StoryPauseFont("Bold", 12.f, 30))
		.ColorAndOpacity(FSlateColor(StoryPauseRed))
		.Text(FText::FromString(FString::Printf(TEXT("%d°"), FMath::RoundToInt(FieldOfView))));

	ChildSlot
	[
		SNew(SOverlay)
		+ SOverlay::Slot()
		[
			SNew(SImage)
			.Image(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.ColorAndOpacity(FLinearColor(0.003f, 0.004f, 0.006f, 0.86f))
		]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
		[
			SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(FLinearColor(0.28f, 0.035f, 0.03f, 1.f))
			.Padding(FMargin(2.f))
			[
				SNew(SBorder)
				.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
				.BorderBackgroundColor(FLinearColor(0.020f, 0.016f, 0.017f, 0.985f))
				.Padding(FMargin(42.f, 30.f, 42.f, 28.f))
				[
					SNew(SBox).WidthOverride(740.f)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(STextBlock)
				.Text(FText::FromString(InArgs._ChapterLabel.IsEmpty()
					? FString(TEXT("СЮЖЕТНЫЙ РЕЖИМ  /  ГЛАВА I  /  ЭТИ СНЫ"))
					: InArgs._ChapterLabel))
							.Font(StoryPauseFont("Bold", 10.5f, 180))
							.ColorAndOpacity(FSlateColor(StoryPauseDim))
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 5.f, 0.f, 0.f)
						[
							SNew(STextBlock)
							.Text(FText::FromString(TEXT("ПАУЗА")))
							.Font(StoryPauseFont("Black", 42.f, 20))
							.ColorAndOpacity(FSlateColor(StoryPauseRed))
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 10.f, 0.f, 10.f)
						[
							SNew(SBox).HeightOverride(1.f)
							[
								SNew(SImage).Image(FCoreStyle::Get().GetBrush("WhiteBrush"))
								.ColorAndOpacity(FLinearColor(0.23f, 0.04f, 0.035f, 1.f))
							]
						]
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().AutoWidth()[MakeActionButton(TEXT("ПРОДОЛЖИТЬ  (Esc)"), OnResume, true)]
							+ SHorizontalBox::Slot().AutoWidth().Padding(16.f, 0.f, 0.f, 0.f)[MakeActionButton(TEXT("ВЫЙТИ В МЕНЮ"), OnExit, false)]
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 24.f, 0.f, 0.f)
						[
							SNew(STextBlock)
							.Text(FText::FromString(TEXT("НАСТРОЙКИ")))
							.Font(StoryPauseFont("Bold", 11.f, 190))
							.ColorAndOpacity(FSlateColor(StoryPauseRed))
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f, 0.f, 0.f)
						[
							SNew(SBox).HeightOverride(1.f)
							[
								SNew(SImage).Image(FCoreStyle::Get().GetBrush("WhiteBrush"))
								.ColorAndOpacity(FLinearColor(0.15f, 0.035f, 0.03f, 1.f))
							]
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 11.f, 0.f, 0.f)
						[
							MakeSettingRow(TEXT("ЧУВСТВИТЕЛЬНОСТЬ МЫШИ"), SensitivityValue, SensitivitySlider)
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 9.f, 0.f, 0.f)
						[
							MakeSettingRow(TEXT("ГРОМКОСТЬ"), VolumeValue, VolumeSlider)
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 9.f, 0.f, 0.f)
						[
							MakeSettingRow(TEXT("ПОЛЕ ЗРЕНИЯ"), FovValue, FovSlider)
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 17.f, 0.f, 0.f)
						[
							SNew(STextBlock)
							.Text(FText::FromString(TEXT("Изменения применяются сразу и сохраняются при закрытии паузы.")))
							.Font(StoryPauseFont("Regular", 10.f, 45))
							.ColorAndOpacity(FSlateColor(StoryPauseDim))
						]
					]
				]
			]
		]
	];
}

void SNWSStoryPause::HandleSensitivity(float Value)
{
	Sensitivity = FMath::Clamp(Value, 0.3f, 2.5f);
	if (SensitivityValue.IsValid())
	{
		SensitivityValue->SetText(FText::FromString(FString::Printf(TEXT("× %.2f"), Sensitivity)));
	}
	OnSensitivityChanged.ExecuteIfBound(Sensitivity);
}

void SNWSStoryPause::HandleVolume(float Value)
{
	MasterVolume = FMath::Clamp(Value, 0.f, 1.f);
	if (VolumeValue.IsValid())
	{
		VolumeValue->SetText(FText::FromString(FString::Printf(TEXT("%d %%"), FMath::RoundToInt(MasterVolume * 100.f))));
	}
	OnVolumeChanged.ExecuteIfBound(MasterVolume);
}

void SNWSStoryPause::HandleFov(float Value)
{
	FieldOfView = FMath::Clamp(Value, 75.f, 105.f);
	if (FovValue.IsValid())
	{
		FovValue->SetText(FText::FromString(FString::Printf(TEXT("%d°"), FMath::RoundToInt(FieldOfView))));
	}
	OnFovChanged.ExecuteIfBound(FieldOfView);
}

FReply SNWSStoryPause::OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
	if (InKeyEvent.GetKey() == EKeys::Escape)
	{
		OnResume.ExecuteIfBound();
		return FReply::Handled();
	}
	return SCompoundWidget::OnKeyDown(MyGeometry, InKeyEvent);
}
