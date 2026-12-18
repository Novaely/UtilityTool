// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "UiUtillities.generated.h"


class UCurveFloat;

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
	Shake,
	Pulse,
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

/**
 * 
 */
UCLASS()
class UTILITYTOOL_API UUiUtillities : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()
	
	// General Function // 
	
	UFUNCTION(BlueprintCallable, Category = "UI Utilities")
	static UCanvasPanelSlot* AddChildAndSetParams(UCanvasPanel* Target, UWidget* Content, FVector2D AnchorMin,FVector2D AnchorMax,FVector2D Aligment,bool AutoSize,FVector2D Size,int InZOrder);
	
	
	// Animation Function // 
	
	UFUNCTION(BlueprintCallable, Category = "UI Utilities|Animation")
	static void FadeWidget(UWidget* Widget, FOnUiAnimFinished OnFinished, const FUiAnimCurve& Curve, float From = 0.0f, float To = 1.0f, float Duration = 1.0f);
	
	UFUNCTION(BlueprintCallable, Category = "UI Utilities|Animation")
	static void ShakeWidget(UWidget* Widget, FOnUiAnimFinished OnFinished, const FUiAnimCurve& Curve, float Intensity = 10.0f, float Duration = 0.4f, float Frequency = 12.0f, FVector2D Direction = FVector2D(1.0f,0.0f));
	
	UFUNCTION(BlueprintCallable, Category = "UI Utilities|Animation")
	static void PulseWidget(UWidget* Widget, FOnUiAnimFinished OnFinished, const FUiAnimCurve& Curve, float MinScale = 1.0f, float MaxScale = 1.0f, float Speed = 2.0f, int32 NumPulses = 0);
	
	UFUNCTION(BlueprintCallable, Category = "UI Utilities|Animation")
	static void StopWidgetAnimation(UWidget* Widget, EAnimType AnimType = EAnimType::All, bool bRestoreState = true); 
};
