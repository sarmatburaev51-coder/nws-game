#pragma once

#include "Brushes/SlateColorBrush.h"
#include "CoreMinimal.h"
#include "Engine/Texture2D.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateBrush.h"
#include "Styling/SlateTypes.h"

/** Shared palette, typography and brush helpers for the NWS Slate screens. */
namespace NWSStyle
{
	inline FLinearColor Accent()
	{
		return FLinearColor(0.80f, 0.012f, 0.012f, 1.0f);
	}

	inline FLinearColor AccentBright()
	{
		return FLinearColor(0.95f, 0.04f, 0.03f, 1.0f);
	}

	inline FLinearColor AccentDim()
	{
		return FLinearColor(0.42f, 0.025f, 0.025f, 1.0f);
	}

	inline FLinearColor TextDim()
	{
		return FLinearColor(0.48f, 0.055f, 0.05f, 1.0f);
	}

	inline FLinearColor TextLight()
	{
		return FLinearColor(0.86f, 0.72f, 0.68f, 1.0f);
	}

	inline FLinearColor PanelBlack()
	{
		return FLinearColor(0.0f, 0.0f, 0.0f, 1.0f);
	}

	inline FLinearColor PanelFill(float Alpha = 0.72f)
	{
		return FLinearColor(0.006f, 0.004f, 0.005f, Alpha);
	}

	inline FLinearColor Success()
	{
		return FLinearColor(0.82f, 0.76f, 0.72f, 1.0f);
	}

	inline FSlateFontInfo Font(const FName& Typeface, float Size, int32 LetterSpacing = 0)
	{
		FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle(Typeface, Size);
		Font.LetterSpacing = LetterSpacing;
		return Font;
	}

	inline FSlateBrush MakeImageBrush(UTexture2D* Texture)
	{
		FSlateBrush Brush;
		if (Texture)
		{
			Brush.SetResourceObject(Texture);
			Brush.ImageSize = FVector2D(Texture->GetSurfaceWidth(), Texture->GetSurfaceHeight());
			Brush.DrawAs = ESlateBrushDrawType::Image;
			Brush.Tiling = ESlateBrushTileType::NoTile;
		}
		return Brush;
	}

	inline const FButtonStyle& ButtonStyle()
	{
		static const FButtonStyle Style = []()
		{
			FButtonStyle Result;
			Result.SetNormal(FSlateColorBrush(FLinearColor(0.012f, 0.012f, 0.012f, 1.0f)));
			Result.SetHovered(FSlateColorBrush(Accent()));
			Result.SetPressed(FSlateColorBrush(FLinearColor(0.62f, 0.02f, 0.02f, 1.0f)));
			Result.SetDisabled(FSlateColorBrush(FLinearColor(0.025f, 0.025f, 0.025f, 1.0f)));
			Result.SetNormalPadding(FMargin(0.f));
			Result.SetPressedPadding(FMargin(0.f));
			return Result;
		}();
		return Style;
	}

	inline const FButtonStyle& DisabledButtonStyle()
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
}
