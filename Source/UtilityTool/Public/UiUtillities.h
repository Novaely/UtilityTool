// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "UiUtillities.generated.h"


class UCurveFloat;
class UTextBlock;

UENUM(BlueprintType)
enum class EUiCurvePreset : uint8
{
	Linear,
	EaseIn,
	EaseOut,
	EaseInOut,
	SinInOut,
	Custom
};

UENUM(BlueprintType)
enum class EAnimType : uint8
{
	All,
	Fade,
	SetColor,
	SetScale,
	Move,
	Shake,
	Pulse,
	Typewriter
};

UENUM(BlueprintType)
enum class ETypewriterMode : uint8
{
	PerCharacter,
	PerWord
};

USTRUCT(BlueprintType)
struct FUiAnimCurve
{
	GENERATED_BODY()
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Curve")
	EUiCurvePreset Preset = EUiCurvePreset::EaseInOut;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Curve", meta=(EditCondition="Preset == EUiCurvePreset::Custom", EditConditionHides))
	TObjectPtr<UCurveFloat> CustomCurve = nullptr;
};


DECLARE_DYNAMIC_DELEGATE_OneParam(FOnUiAnimFinished, UWidget*, Widget);
DECLARE_DYNAMIC_DELEGATE_TwoParams(FOnUiTyperwriterUnit, int32, Index, const FString&, Character);

/**
 * 
 */
UCLASS()
class UTILITYTOOL_API UUiUtillities : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()
	
	// General Function // 
	
	UFUNCTION(BlueprintCallable, Category = "UI Utilities")
	static UCanvasPanelSlot* AddChildAndSetParams(UCanvasPanel* Target, UWidget* Content, const FVector2D AnchorMin,const FVector2D AnchorMax, const FVector2D Alignment, const bool AutoSize, const FVector2D Size, const int InZOrder);
	
	
	// Animation Function // 
	
		// Set Value //
	
	UFUNCTION(BlueprintCallable, Category = "UI Utilities|Animation")
	static void FadeWidget(UWidget* Widget, FOnUiAnimFinished OnFinished, const FUiAnimCurve& Curve, float From = 0.0f, float To = 1.0f, float Duration = 1.0f, bool bFromCurrent = false);
	
	UFUNCTION(BlueprintCallable, Category = "UI Utilities|Animation")
	static void SetColorWidget(UWidget* Widget, FOnUiAnimFinished OnFinished, const FUiAnimCurve& Curve, FLinearColor From = FLinearColor(1.0f,1.0f,1.0f,1.0f), FLinearColor To = FLinearColor(1.0f,1.0f,1.0f,1.0f), float Duration = 0.3f, bool bFromCurrent = false);
	
	UFUNCTION(BlueprintCallable, Category = "UI Utilities|Animation")
	static void SetScaleWidget(UWidget* Widget, FOnUiAnimFinished OnFinished, const FUiAnimCurve& Curve, FVector2D From = FVector2D(1.0f,1.0f), FVector2D To = FVector2D(1.0f,1.0f), float Duration = 0.3f, bool bFromCurrent = false);
	
	UFUNCTION(BlueprintCallable, Category = "UI Utilities|Animation")
	static void MoveWidget(UWidget* Widget, FOnUiAnimFinished OnFinished, const FUiAnimCurve& Curve, FVector2D From = FVector2D(0.0f,0.0f), FVector2D To = FVector2D(0.0f,0.0f), float Duration = 1.0f, bool bRelative = true, bool bFromCurrent = false);
	
		// Other //
	
	UFUNCTION(BlueprintCallable, Category = "UI Utilities|Animation")
	static void ShakeWidget(UWidget* Widget, FOnUiAnimFinished OnFinished, const FUiAnimCurve& Curve, float Intensity = 10.0f, float Duration = 0.4f, float Frequency = 12.0f, FVector2D Direction = FVector2D(1.0f,0.0f));
	
	UFUNCTION(BlueprintCallable, Category = "UI Utilities|Animation")
	static void PulseWidget(UWidget* Widget, FOnUiAnimFinished OnFinished, const FUiAnimCurve& Curve, float MinScale = 1.0f, float MaxScale = 1.0f, float Speed = 2.0f, int32 NumPulses = 0);
		
	UFUNCTION(BlueprintCallable, Category = "UI Utilities|Animation")
	static void StopWidgetAnimation(UWidget* Widget, EAnimType AnimType = EAnimType::All, bool bRestoreState = true);
	
		// Text //
	
	UFUNCTION(BlueprintCallable, Category = "UI Utilities|Animation")
	static void Typerwriter(UTextBlock* TextBlock, FOnUiAnimFinished OnFinished, FOnUiTyperwriterUnit OnUnitTyped, FText Text, ETypewriterMode Mode = ETypewriterMode::PerCharacter, float CharsPerSecond = 30.0f, float PonctuationPause = 0.15f);
	
	UFUNCTION(BlueprintCallable, Category = "UI Utilities|Animation")
	static void TyperwriterAppend(UTextBlock* TextBlock, FOnUiAnimFinished OnFinished, FOnUiTyperwriterUnit OnUnitTyped, FText Text, ETypewriterMode Mode = ETypewriterMode::PerCharacter, float CharsPerSecond = 30.0f, float PunctuationPause = 0.15f, bool bNewLine = false);
	
	UFUNCTION(BlueprintCallable, Category = "UI Utilities|Animation")
	static void SkipTypewriter(UTextBlock* TextBlock);
	
		// Debug //
	
	UFUNCTION(BlueprintCallable, Category = "UI Utilities|Animation|Debug")
	static int32 GetActiveAnimationCount(UWidget* Widget = nullptr, EAnimType AnimType = EAnimType::All);
	
	UFUNCTION(BlueprintCallable, Category = "UI Utilities|Animation|Debug")
	static void StopAllWidgetAnimations(EAnimType AnimType = EAnimType::All, bool bRestoreState = true);
};