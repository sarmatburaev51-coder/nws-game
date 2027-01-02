#include "SNWSStoryHud.h"

#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Engine/Texture2D.h"
#include "NWSStoryPlayerController.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateBrush.h"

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

	// Hand-drawn black-and-white school cutscene: full-screen ink painting,
	// gentle drift, paper fade between shots, captions and cinematic bars.
	if (Snapshot.bCutscene)
	{
		Fill(LayerId, 0.f, 0.f, static_cast<float>(Size.X), static_cast<float>(Size.Y), FLinearColor(0.f, 0.f, 0.f, 1.f));
		if (Snapshot.CutsceneTexture)
		{
			const float ShotU = Snapshot.CutsceneShotDuration > 0.001f
				? FMath::Clamp(Snapshot.CutsceneShotTime / Snapshot.CutsceneShotDuration, 0.f, 1.f) : 0.f;
			const float Zoom = 1.024f + 0.034f * ShotU;
			const float Dir = (Snapshot.CutsceneShotIndex % 2 == 0) ? 1.f : -1.f;
			const float DirY = ((Snapshot.CutsceneShotIndex / 2) % 2 == 0) ? 1.f : -1.f;
			const float PanX = Dir * (ShotU - 0.5f) * 15.f;
			const float PanY = DirY * (ShotU - 0.5f) * 8.f;
			const float DrawW = static_cast<float>(Size.X) * Zoom;
			const float DrawH = static_cast<float>(Size.Y) * Zoom;
			const float DrawX = (static_cast<float>(Size.X) - DrawW) * 0.5f + PanX;
			const float DrawY = (static_cast<float>(Size.Y) - DrawH) * 0.5f + PanY;
			FSlateBrush Brush;
			Brush.DrawAs = ESlateBrushDrawType::Image;
			Brush.SetResourceObject(Snapshot.CutsceneTexture);
			Brush.ImageSize = FVector2D(Snapshot.CutsceneTexture->GetSizeX(), Snapshot.CutsceneTexture->GetSizeY());
			Brush.Tiling = ESlateBrushTileType::NoTile;
			FSlateDrawElement::MakeBox(OutDrawElements, LayerId + 1,
				AllottedGeometry.ToPaintGeometry(FVector2f(DrawW, DrawH), FSlateLayoutTransform(FVector2f(DrawX, DrawY))),
				&Brush, ESlateDrawEffect::None, FLinearColor::White);

			float Env = 1.f;
			const float Dur = FMath::Max(0.01f, Snapshot.CutsceneShotDuration);
			if (Dur > 0.7f)
			{
				const float FadeIn = FMath::Clamp(Snapshot.CutsceneShotTime / FMath::Min(0.55f, Dur * 0.25f), 0.f, 1.f);
				const float FadeOut = FMath::Clamp((Dur - Snapshot.CutsceneShotTime) / FMath::Min(0.50f, Dur * 0.22f), 0.f, 1.f);
				Env = FMath::Min(FadeIn, FadeOut);
			}
			if (Env < 0.999f)
			{
				Fill(LayerId + 2, 0.f, 0.f, static_cast<float>(Size.X), static_cast<float>(Size.Y),
					FLinearColor(0.f, 0.f, 0.f, 1.f - Env));
			}
		}
		// Thin cinematic bars frame the drawing like a storybook page.
		Fill(LayerId + 3, 0.f, 0.f, static_cast<float>(Size.X), 28.f, FLinearColor(0.f, 0.f, 0.f, 0.86f));
		Fill(LayerId + 3, 0.f, static_cast<float>(Size.Y) - 32.f, static_cast<float>(Size.X), 32.f, FLinearColor(0.f, 0.f, 0.f, 0.86f));
		if (!Snapshot.CutsceneCaption.IsEmpty() && Snapshot.CutsceneCaptionAlpha > 0.01f)
		{
			const FSlateFontInfo CapFont = HudFont("Italic", 20.5f, 24);
			const FVector2D CapSize = MeasureHudText(Snapshot.CutsceneCaption, CapFont);
			const float CutCenterX = static_cast<float>(Size.X) * 0.5f;
			const float CapY = static_cast<float>(Size.Y) - 202.f;
			const float PlateW = FMath::Min(static_cast<float>(Size.X) - 60.f, static_cast<float>(CapSize.X) + 48.f);
			const float CapA = FMath::Clamp(Snapshot.CutsceneCaptionAlpha, 0.f, 1.f);
			Fill(LayerId + 4, CutCenterX - PlateW * 0.5f, CapY - 20.f, PlateW, 40.f, FLinearColor(0.f, 0.f, 0.f, 0.64f * CapA));
			DrawCenteredText(LayerId + 5, Snapshot.CutsceneCaption, CapFont, CutCenterX + 1.6f, CapY + 1.8f,
				FLinearColor(0.f, 0.f, 0.f, 0.9f * CapA));
			DrawCenteredText(LayerId + 6, Snapshot.CutsceneCaption, CapFont, CutCenterX, CapY,
				FLinearColor(0.96f, 0.95f, 0.90f, 0.98f * CapA));
		}
	}

	if (Snapshot.bEnding)
	{
		if (Snapshot.bParkCaughtEnding)
		{
			Fill(LayerId, 0.f, 0.f, static_cast<float>(Size.X), static_cast<float>(Size.Y), FLinearColor(0.f, 0.f, 0.f, 1.f));
			const float Raw = FMath::Clamp(Snapshot.EndingAlpha, 0.f, 1.f);
			const float TextAlpha = FMath::Clamp((Raw - 0.26f) / 0.48f, 0.f, 1.f);
			const float CX = static_cast<float>(Size.X) * 0.5f;
			const float CY = static_cast<float>(Size.Y) * 0.47f;
			Fill(LayerId + 2, CX - 112.f, CY - 88.f, 224.f, 2.f, FLinearColor(0.62f, 0.08f, 0.06f, 0.85f * TextAlpha));
			DrawCenteredText(LayerId + 3, TEXT("ГЛАВА II  /  НИКОГО НЕТ."), HudFont("Bold", 12.f, 240), CX, CY - 55.f,
				FLinearColor(0.62f, 0.17f, 0.14f, 0.88f * TextAlpha));
			DrawCenteredText(LayerId + 4, TEXT("на этом пока всё"), HudFont("Italic", 44.f, 20), CX, CY + 22.f,
				FLinearColor(0.96f, 0.94f, 0.90f, TextAlpha));
			DrawCenteredText(LayerId + 5, TEXT("ESC  —  В МЕНЮ"), HudFont("Bold", 11.f, 190), CX, static_cast<float>(Size.Y) - 52.f,
				FLinearColor(0.55f, 0.55f, 0.55f, 0.72f * TextAlpha));
			return LayerId + 8;
		}

		// Chapter one closing card: black, a narrow red rule, a quiet title slide-in.
		Fill(LayerId, 0.f, 0.f, static_cast<float>(Size.X), static_cast<float>(Size.Y),
			FLinearColor(0.f, 0.f, 0.f, 1.f));
		const float Raw = FMath::Clamp(Snapshot.EndingAlpha, 0.f, 1.f);
		const float Alpha = Raw * Raw * (3.f - 2.f * Raw);
		const float CX = static_cast<float>(Size.X) * 0.5f;
		const float CY = static_cast<float>(Size.Y) * 0.46f;
		const float Rise = (1.f - Alpha) * 16.f;
		const float H = static_cast<float>(Size.Y);

		// Almost invisible blood-red lamp behind the lettering, then thin ornamental rules.
		Fill(LayerId + 1, CX - 420.f, CY - 170.f, 840.f, 340.f, FLinearColor(0.045f, 0.004f, 0.006f, Alpha * 0.72f));
		Fill(LayerId + 1, CX - 420.f, CY - 170.f, 840.f, 1.f, FLinearColor(0.40f, 0.045f, 0.04f, Alpha * 0.55f));
		Fill(LayerId + 1, CX - 420.f, CY + 170.f, 840.f, 1.f, FLinearColor(0.40f, 0.045f, 0.04f, Alpha * 0.55f));
		Fill(LayerId + 1, CX - 420.f, CY - 170.f, 1.f, 340.f, FLinearColor(0.40f, 0.045f, 0.04f, Alpha * 0.35f));
		Fill(LayerId + 1, CX + 420.f, CY - 170.f, 1.f, 340.f, FLinearColor(0.40f, 0.045f, 0.04f, Alpha * 0.35f));
		// Centre medallion on the upper frame.
		Fill(LayerId + 2, CX - 4.f, CY - 174.f, 8.f, 8.f, FLinearColor(0.78f, 0.08f, 0.06f, Alpha));
		Fill(LayerId + 2, CX - 15.f, CY - 171.f, 8.f, 2.f, FLinearColor(0.78f, 0.08f, 0.06f, Alpha * 0.8f));
		Fill(LayerId + 2, CX + 7.f, CY - 171.f, 8.f, 2.f, FLinearColor(0.78f, 0.08f, 0.06f, Alpha * 0.8f));

		DrawCenteredText(LayerId + 3, TEXT("ГЛАВА I   /   ЭТИ СНЫ"), HudFont("Bold", 12.f, 240), CX, CY - 104.f + Rise,
			FLinearColor(0.74f, 0.105f, 0.085f, Alpha));
		// Main line: big, warm-white, widely spaced, rising into place.
		const FSlateFontInfo EndFont = HudFont("Black", 46.f, 55);
		const FString EndLine = TEXT("КОНЕЦ ПЕРВОЙ ГЛАВЫ...");
		const FVector2D EndSize = MeasureHudText(EndLine, EndFont);
		FSlateDrawElement::MakeText(OutDrawElements, LayerId + 4,
			RectGeo(CX - static_cast<float>(EndSize.X) * 0.5f + 2.f, CY - static_cast<float>(EndSize.Y) * 0.5f + Rise + 2.5f,
				static_cast<float>(EndSize.X) + 16.f, static_cast<float>(EndSize.Y) + 12.f),
			EndLine, EndFont, ESlateDrawEffect::None, FLinearColor(0.0f, 0.0f, 0.0f, Alpha * 0.9f));
		FSlateDrawElement::MakeText(OutDrawElements, LayerId + 5,
			RectGeo(CX - static_cast<float>(EndSize.X) * 0.5f, CY - static_cast<float>(EndSize.Y) * 0.5f + Rise,
				static_cast<float>(EndSize.X) + 16.f, static_cast<float>(EndSize.Y) + 12.f),
			EndLine, EndFont, ESlateDrawEffect::None, FLinearColor(0.955f, 0.945f, 0.905f, Alpha));

		// Red rule grows outwards under the title.
		const float RuleW = FMath::Lerp(36.f, 230.f, Alpha);
		Fill(LayerId + 4, CX - RuleW * 0.5f, CY + 37.f, RuleW, 2.4f, FLinearColor(0.80f, 0.075f, 0.06f, Alpha * 0.95f));
		Fill(LayerId + 5, CX - 3.5f, CY + 34.5f, 7.f, 7.f, FLinearColor(0.93f, 0.24f, 0.18f, Alpha));
		DrawCenteredText(LayerId + 4, TEXT("продолжение следует..."), HudFont("Italic", 16.f, 75), CX, CY + 80.f + Rise,
			FLinearColor(0.66f, 0.64f, 0.62f, Alpha * 0.88f));
		DrawCenteredText(LayerId + 4, TEXT("ESC  —  В МЕНЮ"), HudFont("Bold", 11.f, 190), CX, H - 52.f,
			FLinearColor(0.55f, 0.55f, 0.55f, Alpha * 0.72f));
		return LayerId + 8;
	}

	const float CrossAlpha = FMath::Clamp(Snapshot.CrosshairAlpha, 0.f, 1.f);
	const float CenterX = static_cast<float>(Size.X) * 0.5f;
	const float CenterY = static_cast<float>(Size.Y) * 0.5f;

	// Very quiet chapter / control captions, leaving the scene uncluttered.
	if (CrossAlpha > 0.01f)
	{
		const FString ControlsText = Snapshot.bParkMode
			? FString(TEXT("WASD — идти     SHIFT — бежать     ПРОБЕЛ — прыжок     ESC — пауза"))
			: Snapshot.bForestMode
			? FString(TEXT("WASD — идти     SHIFT — бежать     ПРОБЕЛ — прыжок     ESC — пауза"))
			: Snapshot.bHouseMode
			? FString(TEXT("WASD — идти     SHIFT — бежать     ПРОБЕЛ — прыжок     F — поднять     ПКМ — зажать и отпустить (бросок)     ESC — пауза"))
			: FString(TEXT("WASD — идти     МЫШЬ — смотреть     F — взаимодействовать     ESC — пауза"));
		const FSlateFontInfo TitleFont = HudFont("Bold", 11.f, 180);
		const FSlateFontInfo ControlFont = HudFont("Regular", 11.f, 85);
		const FString TitleText = Snapshot.bParkMode
			? FString(TEXT("ГЛАВА II  /  НИКОГО НЕТ."))
			: FString(TEXT("ГЛАВА I  /  ЭТИ СНЫ"));
		const float ControlsY = static_cast<float>(Size.Y) - 56.f;
		const float ControlsW = static_cast<float>(Size.X) - 104.f;
		if (Snapshot.bHouseMode || Snapshot.bParkMode)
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
		if (Snapshot.bParkMode)
		{
			const FString LocationText = TEXT("ПАРК ПОБЕДЫ  /  МОЗДОК");
			const FSlateFontInfo LocationFont = HudFont("Bold", 11.f, 170);
			const float LocationW = static_cast<float>(MeasureHudText(LocationText, LocationFont).X) + 14.f;
			FSlateDrawElement::MakeText(OutDrawElements, LayerId + 1,
				RectGeo(static_cast<float>(Size.X) - 52.f - LocationW, 34.f, LocationW, 26.f), LocationText, LocationFont,
				ESlateDrawEffect::None, FLinearColor(0.78f, 0.80f, 0.82f, 0.72f * CrossAlpha));
		}
	}

	// Chapter II objective: intentionally just three question marks.
	if (Snapshot.bParkMode && Snapshot.ParkObjectiveAlpha > 0.001f && !Snapshot.ParkObjective.IsEmpty())
	{
		const float A = FMath::Clamp(Snapshot.ParkObjectiveAlpha, 0.f, 1.f);
		Fill(LayerId + 1, 52.f, 76.f, 268.f, 94.f, FLinearColor(0.015f, 0.02f, 0.035f, 0.62f * A));
		Fill(LayerId + 2, 52.f, 76.f, 3.f, 94.f, FLinearColor(0.72f, 0.26f, 0.20f, 0.90f * A));
		FSlateDrawElement::MakeText(OutDrawElements, LayerId + 2, RectGeo(72.f, 86.f, 220.f, 22.f),
			TEXT("ЦЕЛЬ"), HudFont("Bold", 10.5f, 240), ESlateDrawEffect::None,
			FLinearColor(0.70f, 0.72f, 0.76f, 0.80f * A));
		FSlateDrawElement::MakeText(OutDrawElements, LayerId + 3, RectGeo(70.f, 108.f, 232.f, 52.f),
			Snapshot.ParkObjective, HudFont("Black", 34.f, 120), ESlateDrawEffect::None,
			FLinearColor(0.95f, 0.93f, 0.88f, 0.96f * A));
	}

	// Chapter II: a single quiet subtitle after the foggy park fades in.
	if (Snapshot.bParkMode && Snapshot.ParkSubtitleAlpha > 0.001f && !Snapshot.ParkSubtitle.IsEmpty())
	{
		const float A = FMath::Clamp(Snapshot.ParkSubtitleAlpha, 0.f, 1.f);
		const FString Speaker = TEXT("САРМАТ");
		const FSlateFontInfo SpeakerFont = HudFont("Bold", 10.5f, 220);
		const FSlateFontInfo SubtitleFont = HudFont("Italic", 27.f, 45);
		const FVector2D SubtitleSize = MeasureHudText(Snapshot.ParkSubtitle, SubtitleFont);
		const float PlateW = FMath::Min(static_cast<float>(Size.X) - 80.f,
			FMath::Max(static_cast<float>(SubtitleSize.X) + 180.f, 420.f));
		const float PlateY = static_cast<float>(Size.Y) - 186.f;
		Fill(LayerId + 7, CenterX - PlateW * 0.5f, PlateY, PlateW, 104.f, FLinearColor(0.f, 0.f, 0.f, 0.58f * A));
		Fill(LayerId + 7, CenterX - 34.f, PlateY, 68.f, 2.f, FLinearColor(0.62f, 0.50f, 0.42f, 0.75f * A));
		DrawCenteredText(LayerId + 8, Speaker, SpeakerFont, CenterX, PlateY + 21.f,
			FLinearColor(0.78f, 0.71f, 0.66f, 0.84f * A));
		DrawCenteredText(LayerId + 9, Snapshot.ParkSubtitle, SubtitleFont, CenterX, PlateY + 62.f,
			FLinearColor(0.97f, 0.95f, 0.90f, 0.97f * A));
	}

	// School-morning objective panel in the top-right corner.
	if (Snapshot.bHouseMode && Snapshot.ObjectiveAlpha > 0.001f)
	{
		const float A = FMath::Clamp(Snapshot.ObjectiveAlpha, 0.f, 1.f);
		const float PanelW = 466.f;
		const float Slide = (1.f - A) * 34.f;
		const float PanelX = static_cast<float>(Size.X) - 40.f - PanelW + Slide;
		const float PanelY = 34.f;
		const float InnerX = PanelX + 22.f;
		const float InnerW = PanelW - 44.f;
		const FSlateFontInfo HeadFont = HudFont("Bold", 11.f, 175);
		const FSlateFontInfo MainFont = HudFont("Black", 21.f, 24);
		const FSlateFontInfo DetailFont = HudFont("Regular", 12.8f, 22);

		auto WrapText = [&](const FString& Text, const FSlateFontInfo& Font, float MaxWidth)
		{
			TArray<FString> Lines;
			TArray<FString> Words;
			Text.ParseIntoArray(Words, TEXT(" "), true);
			FString Current;
			for (const FString& Word : Words)
			{
				const FString Candidate = Current.IsEmpty() ? Word : Current + TEXT(" ") + Word;
				if (!Current.IsEmpty() && static_cast<float>(MeasureHudText(Candidate, Font).X) > MaxWidth)
				{
					Lines.Add(Current);
					Current = Word;
				}
				else
				{
					Current = Candidate;
				}
			}
			if (!Current.IsEmpty()) { Lines.Add(Current); }
			return Lines;
		};
		const TArray<FString> DetailLines = Snapshot.ObjectiveDetail.IsEmpty()
			? TArray<FString>()
			: WrapText(Snapshot.ObjectiveDetail, DetailFont, InnerW);
		const int32 ItemCount = FMath::Min(Snapshot.ObjectiveItems.Num(), 3);
		const float DetailY = PanelY + 86.f + ItemCount * 27.f + (ItemCount > 0 ? 4.f : 0.f);
		const float PanelH = (DetailY - PanelY) + (DetailLines.Num() > 0 ? DetailLines.Num() * 19.f + 8.f : 0.f) + 16.f;
		Fill(LayerId + 1, PanelX, PanelY, PanelW, PanelH, FLinearColor(0.025f, 0.026f, 0.032f, 0.70f * A));
		Fill(LayerId + 2, PanelX, PanelY, 3.f, PanelH, FLinearColor(0.68f, 0.085f, 0.065f, 0.95f * A));
		Fill(LayerId + 2, PanelX + 22.f, PanelY + 72.f, 34.f, 2.f, FLinearColor(0.68f, 0.085f, 0.065f, 0.95f * A));

		FSlateDrawElement::MakeText(OutDrawElements, LayerId + 3, RectGeo(InnerX, PanelY + 14.f, InnerW, 18.f),
			TEXT("НОВАЯ ЦЕЛЬ"), HeadFont, ESlateDrawEffect::None, FLinearColor(0.86f, 0.24f, 0.20f, A));
		FSlateDrawElement::MakeText(OutDrawElements, LayerId + 3, RectGeo(InnerX, PanelY + 33.f, InnerW, 32.f),
			Snapshot.ObjectiveMain.IsEmpty() ? FString(TEXT("СОБРАТЬСЯ В ШКОЛУ")) : Snapshot.ObjectiveMain,
			MainFont, ESlateDrawEffect::None, FLinearColor(0.95f, 0.94f, 0.90f, A));

		for (int32 i = 0; i < Snapshot.ObjectiveItems.Num() && i < 3; ++i)
		{
			const float RowY = PanelY + 86.f + i * 27.f;
			const bool bDone = i < Snapshot.ObjectiveCurrent;
			const bool bCurrent = i == Snapshot.ObjectiveCurrent;
			const FName Face = bCurrent ? FName("Bold") : FName("Regular");
			const FSlateFontInfo RowFont = HudFont(Face, 15.5f, 8);
			const FLinearColor RowColor = bDone
				? FLinearColor(0.52f, 0.52f, 0.50f, 0.62f * A)
				: (bCurrent ? FLinearColor(0.97f, 0.96f, 0.92f, A) : FLinearColor(0.60f, 0.61f, 0.60f, 0.72f * A));
			// Small square / diamond marker.
			if (bCurrent)
			{
				Fill(LayerId + 3, InnerX, RowY + 9.f, 7.f, 7.f, FLinearColor(0.80f, 0.20f, 0.16f, A));
			}
			else
			{
				Fill(LayerId + 3, InnerX + 1.f, RowY + 10.f, 5.f, 5.f, RowColor);
			}
			const FString RowText = Snapshot.ObjectiveItems[i];
			FSlateDrawElement::MakeText(OutDrawElements, LayerId + 3,
				RectGeo(InnerX + 18.f, RowY, InnerW - 18.f, 24.f), RowText, RowFont, ESlateDrawEffect::None, RowColor);
			if (bDone)
			{
				const float TextW = FMath::Max(static_cast<float>(MeasureHudText(RowText, RowFont).X), 20.f);
				Fill(LayerId + 4, InnerX + 17.f, RowY + 14.f, TextW + 3.f, 1.6f,
					FLinearColor(0.80f, 0.25f, 0.20f, 0.85f * A));
			}
		}
		for (int32 i = 0; i < DetailLines.Num(); ++i)
		{
			FSlateDrawElement::MakeText(OutDrawElements, LayerId + 3,
				RectGeo(InnerX, DetailY + i * 19.f, InnerW, 20.f), DetailLines[i], DetailFont,
				ESlateDrawEffect::None, FLinearColor(0.76f, 0.75f, 0.70f, 0.92f * A));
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

		if (!Snapshot.TargetVerb.IsEmpty())
		{
			const FSlateFontInfo VerbFont = HudFont("Bold", 12.4f, 65);
			const float VerbW = FMath::Min(static_cast<float>(Size.X) - 32.f,
				static_cast<float>(MeasureHudText(Snapshot.TargetVerb, VerbFont).X) + 30.f);
			const float VerbH = 29.f;
			const float VerbX = FMath::Clamp(SafeKeyX, VerbW * 0.5f + 14.f, static_cast<float>(Size.X) - VerbW * 0.5f - 14.f);
			const float VerbY = FMath::Clamp(SafeKeyY + 44.f, 40.f, static_cast<float>(Size.Y) - 86.f);
			Fill(LayerId + 3, VerbX - VerbW * 0.5f, VerbY - VerbH * 0.5f, VerbW, VerbH,
				FLinearColor(0.015f, 0.015f, 0.018f, 0.78f * CrossAlpha));
			Fill(LayerId + 4, VerbX - VerbW * 0.5f, VerbY - VerbH * 0.5f, 3.f, VerbH,
				FLinearColor(0.74f, 0.11f, 0.085f, 0.95f * CrossAlpha));
			DrawCenteredText(LayerId + 5, Snapshot.TargetVerb, VerbFont, VerbX, VerbY - 0.5f,
				FLinearColor(0.97f, 0.96f, 0.92f, CrossAlpha));
		}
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

	// Hold-F preparation progress at the kitchen table.
	if (Snapshot.bShowHoldProgress)
	{
		const float BarW = 248.f;
		const float BarH = 9.f;
		const float BarX = CenterX - BarW * 0.5f;
		const float BarY = static_cast<float>(Size.Y) - 138.f;
		Fill(LayerId + 7, BarX - 2.f, BarY - 2.f, BarW + 4.f, BarH + 4.f,
			FLinearColor(0.f, 0.f, 0.f, 0.68f));
		StrokeRect(LayerId + 8, BarX - 2.f, BarY - 2.f, BarW + 4.f, BarH + 4.f,
			FLinearColor(1.f, 1.f, 1.f, 0.90f), 1.1f);
		Fill(LayerId + 9, BarX, BarY, BarW * FMath::Clamp(Snapshot.HoldProgress, 0.f, 1.f), BarH,
			FLinearColor(0.96f, 0.92f, 0.82f, 0.98f));
		const FString HoldText = Snapshot.HoldLabel.IsEmpty() ? FString(TEXT("ГОТОВИМ БУТЕРБРОД")) : Snapshot.HoldLabel;
		const FSlateFontInfo HoldFont = HudFont("Bold", 11.2f, 150);
		const float HoldTextW = FMath::Min(static_cast<float>(Size.X) - 24.f,
			static_cast<float>(MeasureHudText(HoldText, HoldFont).X) + 30.f);
		Fill(LayerId + 8, CenterX - HoldTextW * 0.5f, BarY - 35.f, HoldTextW, 25.f,
			FLinearColor(0.015f, 0.015f, 0.018f, 0.78f));
		DrawCenteredText(LayerId + 9, HoldText, HoldFont, CenterX, BarY - 22.f,
			FLinearColor(0.97f, 0.96f, 0.92f, 0.98f));
	}

	// Chapter II: colour glitch fragments strictly around the Безымянный's body.
	if (Snapshot.bParkMode && Snapshot.ParkGlitchAnchors.Num() > 0 && Snapshot.FadeAlpha < 0.98f)
	{
		static const FLinearColor GlitchPalette[5] = {
			FLinearColor(0.10f, 1.00f, 0.22f, 1.f),
			FLinearColor(1.00f, 0.82f, 0.08f, 1.f),
			FLinearColor(1.00f, 0.10f, 0.06f, 1.f),
			FLinearColor(0.12f, 0.82f, 1.00f, 1.f),
			FLinearColor(0.12f, 0.32f, 1.00f, 1.f)
		};
		auto Hash01 = [](uint32 V) -> float
		{
			V ^= V >> 16; V *= 0x7feb352du; V ^= V >> 15; V *= 0x846ca68bu; V ^= V >> 16;
			return static_cast<float>(V & 0x00FFFFFFu) / 16777215.f;
		};
		const int32 Step = FMath::FloorToInt(Snapshot.ParkGlitchTime * 14.f);
		const float Intensity = Snapshot.bParkEntityHunting ? 1.f : 0.82f;
		const int32 AnchorCount = Snapshot.ParkGlitchAnchors.Num();
		for (int32 i = 0; i < AnchorCount; ++i)
		{
			const FVector2D A = Snapshot.ParkGlitchAnchors[i];
			const float BaseX = static_cast<float>(A.X) * static_cast<float>(Size.X);
			const float BaseY = static_cast<float>(A.Y) * static_cast<float>(Size.Y);
			if (BaseX < -180.f || BaseX > static_cast<float>(Size.X) + 180.f ||
				BaseY < -180.f || BaseY > static_cast<float>(Size.Y) + 180.f)
			{
				continue;
			}
			for (int32 k = 0; k < 2; ++k)
			{
				const uint32 Seed = static_cast<uint32>(i * 97 + Step * 131 + k * 53 + 17);
				const float R1 = Hash01(Seed);
				const float R2 = Hash01(Seed ^ 0x9e3779b9u);
				const float R3 = Hash01(Seed ^ 0x85ebca6bu);
				const float R4 = Hash01(Seed ^ 0xc2b2ae35u);
				if (R1 < 0.18f) { continue; }
				const float W = 18.f + R3 * 128.f;
				const float H = 2.f + R4 * 4.5f;
				const float X = BaseX + (R1 - 0.5f) * (150.f + 90.f * k) - W * 0.5f;
				const float Y = BaseY + (R2 - 0.5f) * (58.f + 28.f * k);
				const FLinearColor C = GlitchPalette[(i + Step * 2 + k) % 5];
				Fill(LayerId + 12 + k, X, Y, W, H,
					FLinearColor(C.R, C.G, C.B, Intensity * (0.35f + R4 * 0.62f)));
			}
			if (i % 5 == 0)
			{
				const uint32 Seed = static_cast<uint32>(i * 131 + Step * 59);
				const float R1 = Hash01(Seed);
				const float R2 = Hash01(Seed ^ 0x27d4eb2fu);
				Fill(LayerId + 14, BaseX + (R1 - 0.5f) * 130.f, BaseY + (R2 - 0.5f) * 72.f, 3.f + R1 * 4.f, 8.f + R2 * 20.f,
					FLinearColor(1.f, 1.f, 1.f, Intensity * (0.28f + R1 * 0.38f)));
			}
		}
	}

	// Analogue TV static gradually taking over the whole screen at the end of the forest.
	if (Snapshot.bForestMode && Snapshot.ForestStaticAlpha > 0.001f && Snapshot.ForestStaticTexture)
	{
		FSlateBrush NoiseBrush;
		NoiseBrush.DrawAs = ESlateBrushDrawType::Image;
		NoiseBrush.SetResourceObject(Snapshot.ForestStaticTexture);
		NoiseBrush.ImageSize = FVector2D(640.f, 360.f);
		NoiseBrush.Tiling = ESlateBrushTileType::NoTile;
		const float StaticA = FMath::Clamp(Snapshot.ForestStaticAlpha, 0.f, 1.f);
		FSlateDrawElement::MakeBox(OutDrawElements, LayerId + 19,
			AllottedGeometry.ToPaintGeometry(FVector2f(static_cast<float>(Size.X), static_cast<float>(Size.Y)), FSlateLayoutTransform(FVector2f(0.f, 0.f))),
			&NoiseBrush, ESlateDrawEffect::None, FLinearColor(1.f, 1.f, 1.f, StaticA));
	}

	// Opening fade from black and the knife-impact fade to black.
	if (Snapshot.FadeAlpha > 0.001f)
	{
		Fill(LayerId + 20, 0.f, 0.f, static_cast<float>(Size.X), static_cast<float>(Size.Y),
			FLinearColor(0.f, 0.f, 0.f, FMath::Clamp(Snapshot.FadeAlpha, 0.f, 1.f)));
	}
	return LayerId + 24;
}
