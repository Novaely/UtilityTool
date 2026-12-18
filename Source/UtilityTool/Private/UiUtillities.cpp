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
		FVector2D Origin = FVector2D::ZeroVector;
	};
	
	static TMap<FKey,FActiveAnim> ActiveAnim;
	
	struct FTweenContext
	{
		UWidget* Widget = nullptr;
		float Alpha = 0.0f;
		float Elapsed = 0.0f;
		FVector2D Origin;
	};
	
	struct FTweenParams
	{
		EAnimType Type = EAnimType::Fade;
		float Duration = 0.3f;
		float StartDelay = 0.0f;
		bool BInfinite = false;
		FVector2D FallBackOrigin = FVector2D::ZeroVector;
	};
	
	static TOptional<FVector2D> Cancel(UWidget* Widget, EAnimType Type)
	{
		const FKey Key{Widget, Type}; 
		if (FActiveAnim* Active = ActiveAnim.Find(Key))
		{
			FTSTicker::GetCoreTicker().RemoveTicker(Active->Handle);
			const FVector2D Origin = Active->Origin;
			ActiveAnim.Remove(Key);
			return Origin;
		}
		return TOptional<FVector2D>();
	}
	
	static void RunTween(UWidget* Widget, FTweenParams Params, FOnUiAnimFinished OnFinished, TFunction<void(const FTweenContext&)> OnUpdate, TFunction<void(const FTweenContext&)> OnComplete = nullptr)
	{
		if (!Widget) return;
		
		const FVector2D Origin = Cancel(Widget,Params.Type).Get(Params.FallBackOrigin);
		
		if (!Params.BInfinite && Params.Duration <= KINDA_SMALL_NUMBER && Params.StartDelay <= KINDA_SMALL_NUMBER)
		{
			const FTweenContext Ctx{Widget,1.0f,0.0f,Origin};
			OnUpdate(Ctx);
			if (OnComplete) OnComplete(Ctx);
			OnFinished.ExecuteIfBound(Widget);
			return;
		}
		
		Params.Duration = FMath::Max(Params.Duration,KINDA_SMALL_NUMBER);
		
		const FKey Key{Widget,Params.Type};
		
		FActiveAnim Anim;
		Anim.Origin = Origin;
		Anim.Handle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Key,Params,Origin,OnFinished,OnUpdate = MoveTemp(OnUpdate), OnComplete = MoveTemp(OnComplete),Elapsed = -Params.StartDelay](float DeltaTime) mutable -> bool
		{
			UWidget* W = Key.Widget.Get();
			if (!W)
			{
				ActiveAnim.Remove(Key);
				return false;
			}
			
			Elapsed += DeltaTime;
			if (Elapsed < 0.0f) return true;
			
			const float Alpha = Params.BInfinite ? 0.0f : FMath::Clamp(Elapsed / Params.Duration,0.0f,1.0f);
			const FTweenContext Ctx{W,Alpha,Elapsed,Origin};
			
			OnUpdate(Ctx);
			
			if (!Params.BInfinite && Alpha >= 1.0f)
			{
				if (OnComplete) OnComplete(Ctx);
				ActiveAnim.Remove(Key);
				OnFinished.ExecuteIfBound(W);
				return false;
			}
			return true;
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
	
	UiAnim::FTweenParams P;
	P.Type = EAnimType::Fade;
	P.Duration = Duration;
	
	UiAnim::RunTween(Widget, P, OnFinished,
		[Eval, From, To](const UiAnim::FTweenContext& C)
		{
			C.Widget->SetRenderOpacity(FMath::Clamp(FMath::Lerp(From, To, Eval(C.Alpha)),0.0f,1.0f));
		},
		[To](const UiAnim::FTweenContext& C)
		{
		C.Widget->SetRenderOpacity(To);
		});
}
	

void UUiUtillities::ShakeWidget(UWidget* Widget, FOnUiAnimFinished OnFinished, const FUiAnimCurve& Curve,float Intensity, float Duration, float Frequency, FVector2D Direction)
{
	if (!Widget) return;

	const UiAnim::FCurveEval Eval = UiAnim::MakeEval(Curve);
	const FVector2D Dir = Direction.GetSafeNormal();

	UiAnim::FTweenParams P;
	P.Type = EAnimType::Shake;
	P.Duration = Duration;
	P.FallBackOrigin = Widget->GetRenderTransform().Translation;

	UiAnim::RunTween(Widget, P, OnFinished,
		[Eval, Dir, Intensity,Frequency](const UiAnim::FTweenContext& C)
		{
			const float Decay = FMath::Max(0.0f,1.0f - Eval(C.Alpha));
			const float Wave = FMath::Sin(C.Elapsed * Frequency * UE_PI * 2);
			C.Widget->SetRenderTranslation(C.Origin + Dir * (Intensity * Decay * Wave));
		},
		[](const UiAnim::FTweenContext& C)
		{
			C.Widget->SetRenderTranslation(C.Origin);
		});
}


void UUiUtillities::PulseWidget(UWidget* Widget, FOnUiAnimFinished OnFinished, const FUiAnimCurve& Curve,float MinScale, float MaxScale, float Speed, int32 NumPulses)
{
	if (!Widget || Speed <= KINDA_SMALL_NUMBER) return;
	
	const UiAnim::FCurveEval Eval = UiAnim::MakeEval(Curve);

	UiAnim::FTweenParams P;
	P.Type = EAnimType::Pulse;
	P.BInfinite = (NumPulses <= 0);
	P.Duration = P.BInfinite ? 0.0f : NumPulses/Speed;
	P.FallBackOrigin = Widget->GetRenderTransform().Scale;

	UiAnim::RunTween(Widget, P, OnFinished,
		[Eval, MinScale, MaxScale,Speed](const UiAnim::FTweenContext& C)
		{
			const float Phase = FMath::Frac(C.Elapsed * Speed);
			const float Tri = (Phase < 0.5f) ? Phase * 2.0f : (1.0f - Phase) * 2.0f;
			const float Scale = FMath::Lerp(MinScale, MaxScale, Eval(Tri));
			C.Widget->SetRenderScale(FVector2D(Scale,Scale));
		},
		[](const UiAnim::FTweenContext& C)
		{
			C.Widget->SetRenderScale(C.Origin);
		});
}

void UUiUtillities::StopWidgetAnimation(UWidget* Widget, EAnimType AnimType, bool bRestoreState)
{
	if (!Widget) return;
	
	auto StopOne = [Widget,bRestoreState](EAnimType Type)
	{
		const TOptional<FVector2D> Origin = UiAnim::Cancel(Widget, Type);
		if (!Origin.IsSet() || !bRestoreState) return;
		
		switch (Type)
		{
			case EAnimType::Shake: Widget->SetRenderTranslation(Origin.GetValue()); break;
			case EAnimType::Pulse: Widget->SetRenderScale(Origin.GetValue()); break;
			default: break;
		}
	};
	
	if (AnimType == EAnimType::All)
	{
		StopOne(EAnimType::Fade);
		StopOne(EAnimType::Shake);
		StopOne(EAnimType::Pulse);
	}
	else
	{
		StopOne(AnimType);
	}
}
