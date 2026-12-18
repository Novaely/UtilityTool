// Fill out your copyright notice in the Description page of Project Settings.



#include "UiUtillities.h"

#include "Components/Widget.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"

UCanvasPanelSlot* UUiUtillities::AddChildAndSetParams(UCanvasPanel* Target, UWidget* Content, FVector2D AnchorMin,FVector2D AnchorMax,FVector2D Aligment,bool AutoSize,FVector2D Size,int InZOrder)
{
	if (!Target || !Content) return nullptr;
	
	UCanvasPanelSlot* CanvasPanelSlot = Target->AddChildToCanvas(Content);
	CanvasPanelSlot->SetAnchors(FAnchors(AnchorMin.X, AnchorMin.Y, AnchorMax.X, AnchorMax.Y));
	CanvasPanelSlot->SetZOrder(InZOrder);
	CanvasPanelSlot->SetAlignment(Aligment);
	if (AutoSize)
	{
		CanvasPanelSlot->SetAutoSize(true);
	}
	else
	{
		CanvasPanelSlot->SetSize(Size);
	}
	
	return CanvasPanelSlot;
}