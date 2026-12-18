// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "UiUtillities.generated.h"

/**
 * 
 */
UCLASS()
class UTILITYTOOL_API UUiUtillities : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()
	
	UFUNCTION(BlueprintCallable, Category = "UI Utilities")
	static UCanvasPanelSlot* AddChildAndSetParams(UCanvasPanel* Target, UWidget* Content, FVector2D AnchorMin,FVector2D AnchorMax,FVector2D Aligment,bool AutoSize,FVector2D Size,int InZOrder);
	
};
