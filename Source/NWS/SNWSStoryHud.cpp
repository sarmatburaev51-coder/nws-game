#include "SNWSStoryHud.h"

#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "NWSStoryPlayerController.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"

namespace
{
	FSlateFontInfo HudFont(const FName& Face, float Size, int32 LetterSpacing = 0)
	{
		FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle(Face, Size);
		Font.LetterSpacing = LetterSpacing;
		return Font;
	}

	FVector2D MeasureHudText(const FString& Text, const FSlateFontInfo& Font)
	{
		if (FSlateApplication::IsInitialized())
		{
			const auto Renderer = FSlateApplication::Get().GetRenderer();
			if (Renderer != nullptr)
			{
				const auto Measure = Renderer->GetFontMeasureService();
				const auto Size = Measure->Measure(Text, Font, 1.f);
				return FVector2D(static_cast<float>(Size.X), static_cast<float>(Size.Y));
			}
		}
		return FVector2D::ZeroVector;
	}
}

void SNWSStoryHud::Construct(const FArguments& InArgs)
{
	Controller = InArgs._Controller;
	SetCanTick(false);
}

FVector2D SNWSStoryHud::ComputeDesiredSize(float LayoutScaleMultiplier) const
{
	return FVector2D(1600.f, 900.f);
}

int32 SNWSStoryHud::OnPaint(
	const FPaintArgs& Args,
	const FGeometry& AllottedGeometry,
	const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements,
	int32 LayerId,
	const FWidgetStyle& InWidgetStyle,
	bool bParentEnabled) const
{
	if (!Controller.IsValid())
	{
		return LayerId;
	}
	const FStoryHudSnapshot Snapshot = Controller->GetHudSnapshot();
	const FVector2D Size = AllottedGeometry.GetLocalSize();
	const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");
	auto RectGeo = [&AllottedGeometry](float X, float Y, float W, float H)
	{
		return AllottedGeometry.ToPaintGeometry(FVector2f(W, H), FSlateLayoutTransform(FVector2f(X, Y)));
	};
	auto Fill = [&](int32 Layer, float X, float Y, float W, float H, const FLinearColor& Color)
	{
		FSlateDrawElement::MakeBox(OutDrawElements, Layer, RectGeo(X, Y, W, H), White,
			ESlateDrawEffect::None, Color);
	};
	auto StrokeRect = [&](int32 Layer, float X, float Y, float W, float H, const FLinearColor& Color, float Thickness = 1.2f)
	{
		Fill(Layer, X, Y, W, Thickness, Color);
		Fill(Layer, X, Y + H - Thickness, W, Thickness, Color);
		Fill(Layer, X, Y, Thickness, H, Color);
		Fill(Layer, X + W - Thickness, Y, Thickness, H, Color);
	};
	auto DrawCenteredText = [&](int32 Layer, const FString& Text, const FSlateFontInfo& Font,
		float CenterX, float CenterY, const FLinearColor& Color)
	{
		const FVector2D TextSize = MeasureHudText(Text, Font);
		FSlateDrawElement::MakeText(OutDrawElements, Layer,
			RectGeo(CenterX - static_cast<float>(TextSize.X) * 0.5f, CenterY - static_cast<float>(TextSize.Y) * 0.5f,
				static_cast<float>(TextSize.X) + 12.f, static_cast<float>(TextSize.Y) + 8.f),
			Text, Font, ESlateDrawEffect::None, Color);
	};

	if (Snapshot.bEnding)
	{
		// The final card: a clean black screen with the chapter's closing line.
		Fill(LayerId, 0.f, 0.f, static_cast<float>(Size.X), static_cast<float>(Size.Y),
			FLinearColor(0.f, 0.f, 0.f, 1.f));
		const float Alpha = FMath::Clamp(Snapshot.EndingAlpha, 0.f, 1.f);
		const FSlateFontInfo EndFont = HudFont("Black", 58.f, 30);
		const FString EndLine = TEXT("на этом пока всё");
		const FVector2D EndSize = MeasureHudText(EndLine, EndFont);
		const float EndX = static_cast<float>(Size.X) * 0.5f;
		const float EndY = static_cast<float>(Size.Y) * 0.47f;
		FSlateDrawElement::MakeText(OutDrawElements, LayerId + 1,
			RectGeo(EndX - static_cast<float>(EndSize.X) * 0.5f, EndY - static_cast<float>(EndSize.Y) * 0.5f,
				static_cast<float>(EndSize.X) + 16.f, static_cast<float>(EndSize.Y) + 12.f),
			EndLine, EndFont, ESlateDrawEffect::None, FLinearColor(0.94f, 0.94f, 0.92f, Alpha));
		DrawCenteredText(LayerId + 1, TEXT("ГЛАВА I  /  ЭТИ СНЫ"), HudFont("Bold", 11.5f, 190),
			static_cast<float>(Size.X) * 0.5f, static_cast<float>(Size.Y) * 0.47f - 68.f,
			FLinearColor(0.58f, 0.07f, 0.06f, Alpha * 0.9f));
		Fill(LayerId + 1, static_cast<float>(Size.X) * 0.5f - 42.f, static_cast<float>(Size.Y) * 0.47f + 48.f,
			84.f, 3.5f, FLinearColor(0.78f, 0.035f, 0.03f, Alpha * 0.9f));
		DrawCenteredText(LayerId + 1, TEXT("продолжение следует..."), HudFont("Regular", 15.f, 80),
			static_cast<float>(Size.X) * 0.5f, static_cast<float>(Size.Y) * 0.47f + 92.f,
			FLinearColor(0.62f, 0.62f, 0.62f, Alpha * 0.8f));
		DrawCenteredText(LayerId + 1, TEXT("ESC  —  В МЕНЮ"), HudFont("Bold", 11.f, 170),
			static_cast<float>(Size.X) * 0.5f, static_cast<float>(Size.Y) - 52.f,
			FLinearColor(0.55f, 0.55f, 0.55f, Alpha * 0.72f));
		return LayerId + 5;
	}

	const float CrossAlpha = FMath::Clamp(Snapshot.CrosshairAlpha, 0.f, 1.f);
	const float CenterX = static_cast<float>(Size.X) * 0.5f;
	const float CenterY = static_cast<float>(Size.Y) * 0.5f;

	// Very quiet chapter / control captions, leaving the scene uncluttered.
	if (CrossAlpha > 0.01f)
	{
		const FString ControlsText = Snapshot.bHouseMode
			? FString(TEXT("WASD — идти     SHIFT — бежать     ПРОБЕЛ — прыжок     F — поднять     ПКМ — зажать и отпустить (бросок)     ESC — пауза"))
			: FString(TEXT("WASD — идти     МЫШЬ — смотреть     F — взаимодействовать     ESC — пауза"));
		const FSlateFontInfo TitleFont = HudFont("Bold", 11.f, 180);
		const FSlateFontInfo ControlFont = HudFont("Regular", 11.f, 85);
		const FString TitleText(TEXT("ГЛАВА I  /  ЭТИ СНЫ"));
		const float ControlsY = static_cast<float>(Size.Y) - 56.f;
		const float ControlsW = static_cast<float>(Size.X) - 104.f;
		if (Snapshot.bHouseMode)
		{
			// The house moves from bright walls to dark rooms, so use white lettering with a shadow.
			FSlateDrawElement::MakeText(OutDrawElements, LayerId + 1,
				RectGeo(53.4f, 35.4f, 500.f, 26.f), TitleText, TitleFont, ESlateDrawEffect::None,
				FLinearColor(0.f, 0.f, 0.f, 0.62f * CrossAlpha));
			FSlateDrawElement::MakeText(OutDrawElements, LayerId + 2,
				RectGeo(52.f, 34.f, 500.f, 26.f), TitleText, TitleFont, ESlateDrawEffect::None,
				FLinearColor(0.97f, 0.97f, 0.93f, 0.92f * CrossAlpha));
			FSlateDrawElement::MakeText(OutDrawElements, LayerId + 1,
				RectGeo(53.4f, ControlsY + 1.4f, ControlsW, 26.f), ControlsText, ControlFont, ESlateDrawEffect::None,
				FLinearColor(0.f, 0.f, 0.f, 0.65f * CrossAlpha));
			FSlateDrawElement::MakeText(OutDrawElements, LayerId + 2,
				RectGeo(52.f, ControlsY, ControlsW, 26.f), ControlsText, ControlFont, ESlateDrawEffect::None,
				FLinearColor(0.96f, 0.96f, 0.92f, 0.90f * CrossAlpha));
		}
		else
		{
			FSlateDrawElement::MakeText(OutDrawElements, LayerId + 1,
				RectGeo(52.f, 34.f, 500.f, 26.f), TitleText, TitleFont, ESlateDrawEffect::None,
				FLinearColor(0.035f, 0.04f, 0.055f, 0.74f * CrossAlpha));
			FSlateDrawElement::MakeText(OutDrawElements, LayerId + 1,
				RectGeo(52.f, ControlsY, ControlsW, 26.f), ControlsText, ControlFont, ESlateDrawEffect::None,
				FLinearColor(0.035f, 0.04f, 0.055f, 0.60f * CrossAlpha));
		}
	}

	// Thin white contour around the interactable object and the F keycap on it.
	if (Snapshot.bHasTarget && CrossAlpha > 0.01f)
	{
		const float MinX = static_cast<float>(Snapshot.TargetBox.Min.X) * static_cast<float>(Size.X);
		const float MinY = static_cast<float>(Snapshot.TargetBox.Min.Y) * static_cast<float>(Size.Y);
		const float MaxX = static_cast<float>(Snapshot.TargetBox.Max.X) * static_cast<float>(Size.X);
		const float MaxY = static_cast<float>(Snapshot.TargetBox.Max.Y) * static_cast<float>(Size.Y);
		const float MidX = (MinX + MaxX) * 0.5f;
		const float MidY = (MinY + MaxY) * 0.5f;
		const float RX = FMath::Max((MaxX - MinX) * 0.5f + 11.f, 20.f);
		const float RY = FMath::Max((MaxY - MinY) * 0.5f + 13.f, 20.f);
		TArray<FVector2D> Points;
		const int32 Segments = 48;
		for (int32 i = 0; i <= Segments; ++i)
		{
			const float A = static_cast<float>(i) * 2.f * PI / static_cast<float>(Segments);
			Points.Add(FVector2D(MidX + RX * FMath::Cos(A), MidY + RY * FMath::Sin(A)));
		}
		FSlateDrawElement::MakeLines(OutDrawElements, LayerId + 2, AllottedGeometry.ToPaintGeometry(),
			Points, ESlateDrawEffect::None, FLinearColor(1.f, 1.f, 1.f, 0.92f * CrossAlpha), true, 1.35f);
		FSlateDrawElement::MakeLines(OutDrawElements, LayerId + 2, AllottedGeometry.ToPaintGeometry(),
			Points, ESlateDrawEffect::None, FLinearColor(0.f, 0.f, 0.f, 0.28f * CrossAlpha), true, 3.2f);
		FSlateDrawElement::MakeLines(OutDrawElements, LayerId + 2, AllottedGeometry.ToPaintGeometry(),
			Points, ESlateDrawEffect::None, FLinearColor(1.f, 1.f, 1.f, 0.92f * CrossAlpha), true, 1.35f);

		const float KeyX = static_cast<float>(Snapshot.KeyPos.X) * static_cast<float>(Size.X);
		const float KeyY = static_cast<float>(Snapshot.KeyPos.Y) * static_cast<float>(Size.Y);
		// Keep the keycap on-screen if the object sits close to an edge.
		const float SafeKeyX = FMath::Clamp(KeyX, 34.f, static_cast<float>(Size.X) - 34.f);
		const float SafeKeyY = FMath::Clamp(KeyY, 34.f, static_cast<float>(Size.Y) - 34.f);
		Fill(LayerId + 3, SafeKeyX - 22.f, SafeKeyY - 22.f, 44.f, 44.f, FLinearColor(0.f, 0.f, 0.f, 0.58f * CrossAlpha));
		StrokeRect(LayerId + 4, SafeKeyX - 17.f, SafeKeyY - 17.f, 34.f, 34.f,
			FLinearColor(1.f, 1.f, 1.f, 0.95f * CrossAlpha), 1.3f);
		DrawCenteredText(LayerId + 4, TEXT("F"), HudFont("Bold", 20.f, 0), SafeKeyX, SafeKeyY - 1.f,
			FLinearColor(1.f, 1.f, 1.f, CrossAlpha));
	}

	if (Snapshot.bKillButton && CrossAlpha > 0.01f)
	{
		const float BtnW = 178.f;
		const float BtnH = 44.f;
		const float BtnX = CenterX - BtnW * 0.5f;
		const float BtnY = static_cast<float>(Size.Y) * 0.575f;
		Fill(LayerId + 2, BtnX, BtnY, BtnW, BtnH, FLinearColor(0.015f, 0.01f, 0.01f, 0.58f * CrossAlpha));
		StrokeRect(LayerId + 3, BtnX, BtnY, BtnW, BtnH, FLinearColor(0.96f, 0.96f, 0.94f, 0.86f * CrossAlpha), 1.35f);
		DrawCenteredText(LayerId + 4, TEXT("УБИТЬ"), HudFont("Bold", 21.f, 170),
			CenterX, BtnY + BtnH * 0.5f - 1.f, FLinearColor(0.97f, 0.97f, 0.95f, CrossAlpha));
	}

	// Transparent white dot at the exact viewport centre.
	if (CrossAlpha > 0.01f)
	{
		Fill(LayerId + 5, CenterX - 4.0f, CenterY - 4.0f, 8.0f, 8.0f, FLinearColor(0.f, 0.f, 0.f, 0.42f * CrossAlpha));
		Fill(LayerId + 6, CenterX - 2.2f, CenterY - 2.2f, 4.4f, 4.4f, FLinearColor(1.f, 1.f, 1.f, 0.82f * CrossAlpha));
	}

	// Subtitle strip at the bottom of the screen while the waking voice line plays.
	if (!Snapshot.SubtitleText.IsEmpty() && Snapshot.SubtitleAlpha > 0.001f)
	{
		const float A = FMath::Clamp(Snapshot.SubtitleAlpha, 0.f, 1.f);
		const float SubY = static_cast<float>(Size.Y) - 132.f;
		Fill(LayerId + 9, 0.f, SubY - 34.f, static_cast<float>(Size.X), 68.f,
			FLinearColor(0.f, 0.f, 0.f, 0.34f * A));
		const FSlateFontInfo SubFont = HudFont("Bold", 23.f, 35);
		DrawCenteredText(LayerId + 10, Snapshot.SubtitleText, SubFont, CenterX + 1.6f, SubY + 1.6f,
			FLinearColor(0.f, 0.f, 0.f, 0.86f * A));
		DrawCenteredText(LayerId + 11, Snapshot.SubtitleText, SubFont, CenterX, SubY,
			FLinearColor(0.98f, 0.97f, 0.92f, 0.98f * A));
	}

	// Player charges a throw by holding RMB, then releases it.
	if (Snapshot.bHouseMode && Snapshot.bCarryingItem && Snapshot.bChargingThrow && CrossAlpha > 0.01f)
	{
		const float BarW = 220.f;
		const float BarH = 8.f;
		const float BarX = CenterX - BarW * 0.5f;
		const float BarY = static_cast<float>(Size.Y) - 96.f;
		Fill(LayerId + 7, BarX - 2.f, BarY - 2.f, BarW + 4.f, BarH + 4.f,
			FLinearColor(0.f, 0.f, 0.f, 0.58f));
		StrokeRect(LayerId + 8, BarX - 2.f, BarY - 2.f, BarW + 4.f, BarH + 4.f,
			FLinearColor(1.f, 1.f, 1.f, 0.82f), 1.1f);
		const float FillW = BarW * FMath::Clamp(Snapshot.ThrowCharge, 0.f, 1.f);
		Fill(LayerId + 9, BarX, BarY, FillW, BarH, FLinearColor(0.93f, 0.93f, 0.88f, 0.95f));
		DrawCenteredText(LayerId + 9, TEXT("БРОСОК"), HudFont("Bold", 11.f, 170),
			CenterX, BarY - 19.f, FLinearColor(0.96f, 0.96f, 0.92f, 0.92f));
	}

	// Opening fade from black and the knife-impact fade to black.
	if (Snapshot.FadeAlpha > 0.001f)
	{
		Fill(LayerId + 20, 0.f, 0.f, static_cast<float>(Size.X), static_cast<float>(Size.Y),
			FLinearColor(0.f, 0.f, 0.f, FMath::Clamp(Snapshot.FadeAlpha, 0.f, 1.f)));
	}
	return LayerId + 24;
}
