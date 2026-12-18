// Fill out your copyright notice in the Description page of Project Settings.



#include "UiUtillities.h"

#include "OpenGLShaderResources.h"
#include "Containers/Ticker.h"
#include "Components/Widget.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"


namespace UiAnim
{
	// Anim //	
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
	
	// Curve //
	
	struct FCurveEval
	{
		EUiCurvePreset Preset = EUiCurvePreset::EaseInOut;
		TWeakObjectPtr<UCurveFloat> Curve;
		
		float operator()(float T)const
		{
			T = FMath::Clamp(T, 0.0f, 1.0f);
			switch (Preset)
			{
			case EUiCurvePreset::EaseIn: return FMath::InterpEaseIn(0.0f,1.0f,T,2.0f);
			case EUiCurvePreset::EaseOut: return FMath::InterpEaseOut(0.0f,1.0f,T,2.0f);
			case EUiCurvePreset::EaseInOut: return FMath::InterpEaseInOut(0.0f,1.0f,T,2.0f);
			case EUiCurvePreset::SinInOut: return FMath::InterpSinInOut(0.0f,1.0f,T);
			case EUiCurvePreset::Custom: 
				if (const UCurveFloat* C = Curve.Get())
				{
					return C->GetFloatValue(T);
				}
				return T;
			default: return T;
			}
		}
	};
	
	static FCurveEval MakeEval(const FUiAnimCurve& In)
	{
		FCurveEval E;
		E.Preset = In.Preset;
		E.Curve = In.CustomCurve;
		return E;
	}
	
}


// General Function // 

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

void UUiUtillities::FadeWidget(UWidget* Widget, FOnUiAnimFinished OnFinished, const FUiAnimCurve& Curve,float From, float To, float Duration)
{
	if (!Widget) return;
	
	UiAnim::Cancel(UiAnim::FadeAnims, Widget);
	Widget->SetRenderOpacity(From);
	
	if (Duration <= KINDA_SMALL_NUMBER)
	{
		Widget->SetRenderOpacity(To);
		OnFinished.ExecuteIfBound(Widget);
		return;
	}
		
	const TWeakObjectPtr<UWidget> WeakWidget(Widget);
	
	const UiAnim::FCurveEval Eval = UiAnim::MakeEval(Curve);
	
	
	UiAnim::FActiveAnim Anim;
	Anim.Handle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakWidget,OnFinished, Eval, From, To, Duration,Elapsed = 0.0f](float DeltaTime) mutable-> bool
	{
		UWidget* W = WeakWidget.Get();
		if (!W)
		{
			UiAnim::FadeAnims.Remove(WeakWidget);
			return false;
		}
			
		Elapsed += DeltaTime;
		const float Alpha = FMath::Clamp((Elapsed / Duration), 0.0f, 1.0f);
		const float Opacity = FMath::Lerp(From, To, Eval(Alpha));
		W->SetRenderOpacity(FMath::Clamp(Opacity,0.0f,1.0f));
			
		if (Alpha >= 1.0f)
		{
			UiAnim::FadeAnims.Remove(WeakWidget);
			OnFinished.ExecuteIfBound(W);
			return false;
		}
		return true;
	}));
		
	UiAnim::FadeAnims.Add(WeakWidget,Anim);
}
	

void UUiUtillities::ShakeWidget(UWidget* Widget, FOnUiAnimFinished OnFinished, const FUiAnimCurve& Curve,float Intensity, float Duration, float Frequency, FVector2D Direction)
{
	if (!Widget) return;
	
	if (Duration <= KINDA_SMALL_NUMBER)
	{
		OnFinished.ExecuteIfBound(Widget);
		return;
	}
	
	const FVector2D Origin = UiAnim::Cancel(UiAnim::ShakeAnims, Widget).Get(Widget->GetRenderTransform().Translation);
	
	const FVector2D Dir = Direction.GetSafeNormal(); 
	const TWeakObjectPtr<UWidget> WeakWidget(Widget);
	
	const UiAnim::FCurveEval Eval = UiAnim::MakeEval(Curve);
	
	UiAnim::FActiveAnim Anim;
	Anim.Origin = Origin;
	Anim.Handle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakWidget, OnFinished, Eval, Origin, Dir, Intensity, Duration, Frequency,Elapsed = 0.0f](float DeltaTime) mutable-> bool
	{
		UWidget* W = WeakWidget.Get();
		if (!W)
		{
			UiAnim::ShakeAnims.Remove(WeakWidget);
			return false;
		}
		Elapsed += DeltaTime;
		const float Alpha = FMath::Clamp((Elapsed / Duration), 0.0f, 1.0f);
		
		if (Alpha >= 1.0f)
		{
			W->SetRenderTranslation(Origin);
			UiAnim::ShakeAnims.Remove(WeakWidget);
			OnFinished.ExecuteIfBound(W);
			return false;
		}
		
		const float Decay = FMath::Max(0.0f,1.0f - Eval(Alpha));
		const float Wave = FMath::Sin(Elapsed * Frequency * UE_PI * 2);
		W->SetRenderTranslation(Origin + Dir * (Intensity * Decay * Wave));
		return true;
	}));
	UiAnim::ShakeAnims.Add(WeakWidget, Anim);
}


void UUiUtillities::PulseWidget(UWidget* Widget, FOnUiAnimFinished OnFinished, const FUiAnimCurve& Curve,float MinScale, float MaxScale, float Speed, int32 NumPulses)
{
	if (!Widget || Speed <= KINDA_SMALL_NUMBER) return;
	
	const FVector2D Origin = UiAnim::Cancel(UiAnim::PulseAnims, Widget).Get(Widget->GetRenderTransform().Scale);
	
	const float TotalTime = (NumPulses > 0) ? (NumPulses/Speed) : -1.0f;
	const TWeakObjectPtr<UWidget> WeakWidget(Widget);
	
	const UiAnim::FCurveEval Eval = UiAnim::MakeEval(Curve);
	
	UiAnim::FActiveAnim Anim;
	Anim.Origin = Origin;
	Anim.Handle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakWidget, OnFinished, Eval, Origin, MinScale, MaxScale, Speed, TotalTime,Elapsed = 0.0f](float DeltaTime) mutable-> bool
	{
		UWidget* W = WeakWidget.Get();
		if (!W)
		{
			UiAnim::PulseAnims.Remove(WeakWidget);
			return false;
		}
		
		Elapsed += DeltaTime;
		
		if (TotalTime > 0.0f && Elapsed >= TotalTime)
		{
			W->SetRenderScale(Origin);
			UiAnim::PulseAnims.Remove(WeakWidget);
			OnFinished.ExecuteIfBound(W);
			return false;
		}
		
		const float Phase = FMath::Frac(Elapsed * Speed);
		const float Tri = (Phase < 0.5f) ? Phase * 2.0f : (1.0f - Phase ) * 2.0f;
		const float Scale = FMath::Lerp(MinScale, MaxScale,Eval(Tri));
		W->SetRenderScale(FVector2D(Scale,Scale));
		return true;
	}));
	UiAnim::PulseAnims.Add(WeakWidget, Anim);
}

void UUiUtillities::StopWidgetAnimation(UWidget* Widget, EAnimType AnimType, bool bRestoreState)
{
	if (!Widget) return;
	

	
	const bool bAll = (AnimType == EAnimType::All);
	
	if (bAll || AnimType == EAnimType::Fade)
	{
		UiAnim::Cancel(UiAnim::FadeAnims, Widget);
	}
	
	if (bAll || AnimType == EAnimType::Shake)
	{
		const TOptional<FVector2D> ShakeOrigin = UiAnim::Cancel(UiAnim::ShakeAnims, Widget);
		if (ShakeOrigin.IsSet() && bRestoreState)
		{
			Widget->SetRenderTranslation(ShakeOrigin.GetValue());
		}
	}
	
	if (bAll || AnimType == EAnimType::Pulse)
	{
		const TOptional<FVector2D> PulseOrigin = UiAnim::Cancel(UiAnim::PulseAnims, Widget);
		if (PulseOrigin.IsSet() && bRestoreState)
		{
			Widget->SetRenderScale(PulseOrigin.GetValue());
		}
	}
}
