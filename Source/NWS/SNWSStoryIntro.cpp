#include "SNWSStoryIntro.h"

#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Math/RandomStream.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"

namespace
{
	const FString GStoryLines[3] = {
		TEXT("в последнее время, мне сняться странные сны..."),
		TEXT("мне всегда сниться что то страшное..."),
		TEXT("позволь мне их тебе показать."),
	};
	const float GTypeSeconds[3] = {0.060f, 0.060f, 0.060f};
	const float GHoldSeconds[3] = {1.30f, 1.30f, 1.80f};
	const float GEvapSeconds[3] = {1.00f, 1.00f, 1.10f};
	const float GFirstTextTime = 2.05f;
	const float GLineGap = 0.24f;

	struct FStoryLineTiming
	{
		float TypeStart;
		float TypeEnd;
		float EvapStart;
		float EvapEnd;
	};

	FStoryLineTiming GetLineTiming(int32 Index)
	{
		float T = GFirstTextTime;
		for (int32 i = 0; i < Index; ++i)
		{
			const float TypeDuration = GStoryLines[i].Len() * GTypeSeconds[i];
			T += TypeDuration + GHoldSeconds[i] + GEvapSeconds[i] + GLineGap;
		}
		FStoryLineTiming Result;
		Result.TypeStart = T;
		Result.TypeEnd = T + GStoryLines[Index].Len() * GTypeSeconds[Index];
		Result.EvapStart = Result.TypeEnd + GHoldSeconds[Index];
		Result.EvapEnd = Result.EvapStart + GEvapSeconds[Index];
		return Result;
	}

	float Smooth(float A, float B, float X)
	{
		const float T = FMath::Clamp((X - A) / FMath::Max(B - A, 0.0001f), 0.f, 1.f);
		return T * T * (3.f - 2.f * T);
	}

	FSlateFontInfo MakeIntroFont(const FName& Face, float Size, int32 LetterSpacing = 0)
	{
		FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle(Face, Size);
		Font.LetterSpacing = LetterSpacing;
		return Font;
	}
}

void SNWSStoryIntro::Construct(const FArguments& InArgs)
{
	SetCanTick(false);
}

float SNWSStoryIntro::GetVhsStartTime()
{
	return 1.30f;
}

float SNWSStoryIntro::GetTotalDuration()
{
	return GetLineTiming(2).EvapEnd + 0.85f;
}

void SNWSStoryIntro::SetElapsed(float InElapsed)
{
	Elapsed = FMath::Max(0.f, InElapsed);
	int32 Total = 0;
	for (int32 i = 0; i < 3; ++i)
	{
		const FStoryLineTiming Timing = GetLineTiming(i);
		const float Typed = FMath::FloorToFloat((Elapsed - Timing.TypeStart) / GTypeSeconds[i]);
		Total += FMath::Clamp(FMath::RoundToInt(Typed), 0, GStoryLines[i].Len());
	}
	TypedCharCount = Total;
}

FVector2D SNWSStoryIntro::ComputeDesiredSize(float LayoutScaleMultiplier) const
{
	return FVector2D(1600.f, 900.f);
}

int32 SNWSStoryIntro::OnPaint(
	const FPaintArgs& Args,
	const FGeometry& AllottedGeometry,
	const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements,
	int32 LayerId,
	const FWidgetStyle& InWidgetStyle,
	bool bParentEnabled) const
{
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

	const float VhsStart = GetVhsStartTime();
	const float Total = GetTotalDuration();
	const float BlackAlpha = Smooth(0.f, 1.12f, Elapsed);
	Fill(LayerId, 0.f, 0.f, Size.X, Size.Y, FLinearColor(0.f, 0.f, 0.f, BlackAlpha));
	if (Elapsed < VhsStart)
	{
		return LayerId + 1;
	}

	const float VhsIn = Smooth(VhsStart, VhsStart + 0.28f, Elapsed);
	const float VhsOut = 1.f - Smooth(Total - 0.85f, Total - 0.12f, Elapsed);
	const float VhsAlpha = VhsIn * VhsOut;
	const int32 FrameSeed = FMath::FloorToInt(Elapsed * 24.f);
	FRandomStream Rnd(FrameSeed * 7919 + 17);
	const float JitterX = FMath::Sin(Elapsed * 47.f) * 1.6f + FMath::Sin(Elapsed * 19.f) * 1.0f;
	const float JitterY = FMath::Sin(Elapsed * 33.f) * 1.4f;

	// Subtle horizontal VHS scanlines.
	for (float Y = 0.f; Y < Size.Y; Y += 5.f)
	{
		Fill(LayerId + 1, 0.f, Y, Size.X, 1.3f, FLinearColor(0.30f, 0.38f, 0.58f, 0.043f * VhsAlpha));
	}
	for (float Y = 23.f; Y < Size.Y; Y += 37.f)
	{
		Fill(LayerId + 1, 0.f, Y, Size.X, 2.2f, FLinearColor(0.42f, 0.50f, 0.72f, 0.025f * VhsAlpha));
	}

	// Static noise and tape tracking tears.
	const int32 NoiseBars = FMath::FloorToInt(66.f * VhsAlpha);
	for (int32 i = 0; i < NoiseBars; ++i)
	{
		const float X = Rnd.FRandRange(0.f, Size.X);
		const float Y = Rnd.FRandRange(0.f, Size.Y);
		const float W = Rnd.FRandRange(12.f, Size.X * 0.26f);
		const float H = Rnd.FRandRange(1.f, 2.4f);
		const float A = Rnd.FRandRange(0.012f, 0.070f) * VhsAlpha;
		Fill(LayerId + 2, X, Y, W, H, FLinearColor(0.74f, 0.82f, 0.95f, A));
	}
	for (int32 i = 0; i < 3; ++i)
	{
		const float Y = i == 0 ? Size.Y * 0.13f + Rnd.FRandRange(-22.f, 22.f)
			: Rnd.FRandRange(0.f, Size.Y);
		const float H = Rnd.FRandRange(1.8f, 9.f);
		Fill(LayerId + 2, 0.f, Y, Size.X, H, FLinearColor(0.08f, 0.10f, 0.16f, 0.42f * VhsAlpha));
		Fill(LayerId + 2, 0.f, Y, Size.X * Rnd.FRandRange(0.3f, 0.9f), 1.4f,
			FLinearColor(0.74f, 0.80f, 0.95f, 0.10f * VhsAlpha));
	}

	// VCR on-screen display.
	const FLinearColor OsdColor(0.85f, 0.89f, 0.95f, 0.72f * VhsAlpha);
	const FSlateFontInfo OsdFont = MakeIntroFont("Bold", 15.f, 120);
	auto DrawOsd = [&](float X, float Y, const FString& Text, const FLinearColor& Color)
	{
		FSlateDrawElement::MakeText(OutDrawElements, LayerId + 4,
			RectGeo(X + JitterX * 0.4f, Y, Size.X - X, 30.f), Text, OsdFont,
			ESlateDrawEffect::None, Color);
	};
	DrawOsd(48.f, 34.f, TEXT("PLAY"), OsdColor);
	DrawOsd(Size.X - 242.f, 34.f, TEXT("SP  00:00:00"), OsdColor);
	DrawOsd(48.f, Size.Y - 62.f, TEXT("NWS  /  HOME VIDEO"), OsdColor);
	Fill(LayerId + 4, Size.X - 116.f, Size.Y - 51.f, 12.f, 12.f, FLinearColor(0.82f, 0.09f, 0.07f, 0.9f * VhsAlpha));
	DrawOsd(Size.X - 96.f, Size.Y - 62.f, TEXT("REC"), OsdColor);
	// Small play triangle built from a few horizontal bars.
	for (int32 i = 0; i < 12; ++i)
	{
		Fill(LayerId + 4, 117.f + JitterX * 0.4f, 38.f + i, 1.f + i * 0.8f, 1.2f,
			FLinearColor(0.85f, 0.89f, 0.95f, 0.66f * VhsAlpha));
		Fill(LayerId + 4, 117.f + JitterX * 0.4f, 51.f - i, 1.f + i * 0.8f, 1.2f,
			FLinearColor(0.85f, 0.89f, 0.95f, 0.66f * VhsAlpha));
	}

	// Typewriter text with CRT chromatic ghosting.
	const FSlateFontInfo MainFont = MakeIntroFont("Regular", 33.f, 55);
	const float TextLeft = Size.X * 0.135f;
	const float TextTop = Size.Y * 0.475f;
	for (int32 i = 0; i < 3; ++i)
	{
		const FStoryLineTiming Timing = GetLineTiming(i);
		if (Elapsed < Timing.TypeStart || Elapsed > Timing.EvapEnd)
		{
			continue;
		}
		const float Typed = FMath::FloorToFloat((Elapsed - Timing.TypeStart) / GTypeSeconds[i]);
		const int32 Visible = FMath::Clamp(FMath::RoundToInt(Typed), 0, GStoryLines[i].Len());
		if (Visible <= 0)
		{
			continue;
		}
		float Alpha = 1.f;
		float Rise = 0.f;
		if (Elapsed > Timing.EvapStart)
		{
			const float U = FMath::Clamp((Elapsed - Timing.EvapStart) / GEvapSeconds[i], 0.f, 1.f);
			Alpha = 1.f - Smooth(0.f, 1.f, U);
			Rise = U * 30.f;
		}
		const FString Shown = GStoryLines[i].Left(Visible);
		const float X = TextLeft + JitterX * 1.5f;
		const float Y = TextTop - Rise + JitterY * 1.2f;
		const float LineWidth = Size.X - X - 40.f;

		// Faint red/cyan edge ghosts.
		FSlateDrawElement::MakeText(OutDrawElements, LayerId + 5,
			RectGeo(X - 2.6f, Y, LineWidth, 70.f), Shown, MainFont,
			ESlateDrawEffect::None, FLinearColor(0.85f, 0.10f, 0.14f, 0.27f * Alpha * VhsAlpha));
		FSlateDrawElement::MakeText(OutDrawElements, LayerId + 5,
			RectGeo(X + 2.6f, Y, LineWidth, 70.f), Shown, MainFont,
			ESlateDrawEffect::None, FLinearColor(0.10f, 0.48f, 0.92f, 0.22f * Alpha * VhsAlpha));
		FSlateDrawElement::MakeText(OutDrawElements, LayerId + 6,
			RectGeo(X, Y, LineWidth, 70.f), Shown, MainFont,
			ESlateDrawEffect::None, FLinearColor(0.98f, 0.98f, 0.96f, Alpha));

		if (Elapsed < Timing.TypeEnd + 0.18f
			&& FSlateApplication::IsInitialized())
		{
			const auto Renderer = FSlateApplication::Get().GetRenderer();
			if (Renderer != nullptr)
			{
				const auto FontMeasure = Renderer->GetFontMeasureService();
				const FVector2D TextSize = FontMeasure->Measure(Shown, MainFont, 1.f);
				const float Blink = 0.42f + 0.38f * FMath::Abs(FMath::Sin(Elapsed * 11.f));
				Fill(LayerId + 7, X + static_cast<float>(TextSize.X) + 5.f, Y + 6.f, 14.f, 37.f,
					FLinearColor(0.98f, 0.98f, 0.96f, Blink));
			}
		}
	}
	return LayerId + 10;
}
