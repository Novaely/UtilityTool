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
	struct FKey
	{
		TWeakObjectPtr<UWidget> Widget;
		EAnimType Type = EAnimType::Fade;
		
		bool operator==(const FKey& Other) const { return Widget == Other.Widget && Type == Other.Type; }
		friend uint32 GetTypeHash(const FKey& Key)
		{
			return HashCombine(GetTypeHash(Key.Widget), static_cast<uint32>(Key.Type));
		}
	};
	
	struct  FActiveAnim
	{
		FTSTicker::FDelegateHandle Handle;
		TFunction<void(UWidget*)> Restore;
	};
	
	static TMap<FKey,FActiveAnim> ActiveAnim;
	
	static void Cancel(UWidget* Widget, EAnimType Type, bool bRestoreState)
	{
		FActiveAnim Anim;
		if (ActiveAnim.RemoveAndCopyValue(FKey(Widget,Type),Anim))
		{
			FTSTicker::GetCoreTicker().RemoveTicker(Anim.Handle);
			if (bRestoreState && Anim.Restore)
			{
				Anim.Restore(Widget);
			}
		}
	}
	
	static void RunTween(UWidget* Widget, EAnimType Type, float Duration, FOnUiAnimFinished OnFinished, TFunction<void(UWidget*, float /*Alpha*/, float /*Elapsed*/ )> Update, TFunction<void(UWidget*)> Restore = nullptr)
	{
		if (!Widget) return;
		
		Cancel(Widget, Type, false);
		
		if (FMath::IsNearlyZero(Duration))
		{
			Update(Widget,1.0f,0.0f);
			if (Restore) Restore(Widget);
			OnFinished.ExecuteIfBound(Widget);
			return;
		}
		
		const FKey Key{Widget,Type};
		const bool bInfinite = Duration < 0.0f;
		
		FActiveAnim Anim;
		Anim.Restore = Restore;
		Anim.Handle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Key,Duration,bInfinite,OnFinished,Update, Restore,Elapsed = 0.0f](float DeltaTime) mutable -> bool
		{
			UWidget* Widget = Key.Widget.Get();
			if (!Widget)
			{
				ActiveAnim.Remove(Key);
				return false;
			}
			
			Elapsed += DeltaTime;
			const float Alpha = bInfinite ? 0.0f : FMath::Min(Elapsed / Duration,1.0f);
			Update(Widget,Alpha,Elapsed);
			
			if (Alpha < 1.0f) return true;
			
			if (Restore) Restore(Widget);
			ActiveAnim.Remove(Key);
			OnFinished.ExecuteIfBound(Widget);
			return false;
		}));
		ActiveAnim.Add(Key,Anim);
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
	
	const UiAnim::FCurveEval Eval = UiAnim::MakeEval(Curve);
	Widget->SetRenderOpacity(From);
	
	UiAnim::RunTween(Widget, EAnimType::Fade, FMath::Max(Duration, 0.0f), OnFinished,
		[Eval, From, To](UWidget* Widget,float Alpha,float Elapsed)
		{
			const float Value = (Alpha >= 1.0f) ? To : FMath::Lerp(From, To, Eval(Alpha));
			Widget->SetRenderOpacity(FMath::Clamp(Value,0.0f,1.0f));
		});
}
	

void UUiUtillities::ShakeWidget(UWidget* Widget, FOnUiAnimFinished OnFinished, const FUiAnimCurve& Curve,float Intensity, float Duration, float Frequency, FVector2D Direction)
{
	if (!Widget) return;
	
	UiAnim::Cancel(Widget,EAnimType::Shake,true);

	const UiAnim::FCurveEval Eval = UiAnim::MakeEval(Curve);
	const FVector2D Origin = Widget->GetRenderTransform().Translation;
	const FVector2D Dir = Direction.GetSafeNormal();

	UiAnim::RunTween(Widget, EAnimType::Shake, FMath::Max(Duration,0.0f), OnFinished,
		[Eval, Origin, Dir, Intensity,Frequency](UWidget* Widget,float Alpha,float Elapsed)
		{
			const float Decay = FMath::Max(0.0f,1.0f - Eval(Alpha));
			const float Wave = FMath::Sin(Elapsed * Frequency * UE_PI * 2);
			Widget->SetRenderTranslation(Origin + Dir * (Intensity * Decay * Wave));
		});
}


void UUiUtillities::PulseWidget(UWidget* Widget, FOnUiAnimFinished OnFinished, const FUiAnimCurve& Curve,float MinScale, float MaxScale, float Speed, int32 NumPulses)
{
	if (!Widget || Speed <= KINDA_SMALL_NUMBER) return;
	
	UiAnim::Cancel(Widget,EAnimType::Pulse,true);
	
	const UiAnim::FCurveEval Eval = UiAnim::MakeEval(Curve);
	const FVector2D Origin = Widget->GetRenderTransform().Scale;
	const float Duration = (NumPulses > 0) ? NumPulses / Speed : -1.0f; 

	UiAnim::RunTween(Widget,EAnimType::Pulse, Duration, OnFinished,
		[Eval, MinScale, MaxScale,Speed](UWidget* Widget,float Alpha,float Elapsed)
		{
			const float Phase = FMath::Frac(Elapsed * Speed);
			const float Tri = (Phase < 0.5f) ? Phase * 2.0f : (1.0f - Phase) * 2.0f;
			const float Scale = FMath::Lerp(MinScale, MaxScale, Eval(Tri));
			Widget->SetRenderScale(FVector2D(Scale,Scale));
		});
}

void UUiUtillities::StopWidgetAnimation(UWidget* Widget, EAnimType AnimType, bool bRestoreState)
{
	if (!Widget) return;
	
	if (AnimType == EAnimType::All)
	{
		for (const EAnimType Type :{ EAnimType::Fade, EAnimType::Shake, EAnimType::Pulse})
		{
			UiAnim::Cancel(Widget, Type,bRestoreState);
		}
	}
	else
	{
		UiAnim::Cancel(Widget, AnimType,bRestoreState);
	}
}
