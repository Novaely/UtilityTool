// Fill out your copyright notice in the Description page of Project Settings.



#include "UiUtillities.h"

#include "Containers/Ticker.h"
#include "Components/Widget.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"


namespace UiAnim
{
	struct  FActiveAnim
	{
		FTSTicker::FDelegateHandle Handle;
		FVector2D Origin = FVector2D::ZeroVector;
	};
	using FAnimMap = TMap<TWeakObjectPtr<UWidget>,FActiveAnim>;
	
	static FAnimMap FadeAnims;
	static FAnimMap ShakeAnims;
	static FAnimMap PulseAnims;
	
	static TOptional<FVector2D> Cancel(FAnimMap& Map, UWidget* Widget)
	{
		const TWeakObjectPtr<UWidget> Key(Widget);
		if (FActiveAnim* Active = Map.Find(Key))
		{
			FTSTicker::GetCoreTicker().RemoveTicker(Active->Handle);
			const FVector2D Origin = Active->Origin;
			Map.Remove(Key);
			return Origin;
		}
		return TOptional<FVector2D>();
	}	
}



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


// Animation Function // 

void UUiUtillities::FadeWidget(UWidget* Widget,float From, float To, float Duration)
{
	if (!Widget) return;
	
	UiAnim::Cancel(UiAnim::FadeAnims, Widget);
	Widget->SetRenderOpacity(From);
	
	if (Duration <= KINDA_SMALL_NUMBER)
	{
		Widget->SetRenderOpacity(To);
		return;
	}
		
	const TWeakObjectPtr<UWidget> WeakWidget(Widget);
	UiAnim::FActiveAnim Anim;
	Anim.Handle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakWidget, From, To, Duration,Elapsed = 0.0f](float DeltaTime) mutable-> bool
	{
		UWidget* W = WeakWidget.Get();
		if (!W)
		{
			UiAnim::FadeAnims.Remove(WeakWidget);
			return false;
		}
			
		Elapsed += DeltaTime;
		const float Alpha = FMath::Clamp((Elapsed / Duration), 0.0f, 1.0f);
		W->SetRenderOpacity(FMath::Lerp(From, To, FMath::InterpEaseInOut(0.0f,1.0f,Alpha,2.0f)));
			
		if (Alpha >= 1.0f)
		{
			UiAnim::FadeAnims.Remove(WeakWidget);
			return false;
		}
		return true;
	}));
		
	UiAnim::FadeAnims.Add(WeakWidget,Anim);
}
	

void UUiUtillities::ShakeWidget(UWidget* Widget,float Intensity, float Duration, float Frequency, FVector2D Direction)
{
	
}


void UUiUtillities::PulseWidget(UWidget* Widget,float MinScale, float MaxScale, float Speed, int32 NumPulses)
{
	
}
