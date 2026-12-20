// Fill out your copyright notice in the Description page of Project Settings.



#include "UiUtillities.h"


#include "OpenGLShaderResources.h"
#include "Containers/Ticker.h"
#include "Components/Widget.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Blueprint/UserWidget.h"


namespace UiAnim
{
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
	
		// Cancel //
	
	static void Cancel(UWidget* Widget, const EAnimType Type, const bool bRestoreState)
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
	
	static bool Matches(const FKey& Key, const UWidget* Widget, const EAnimType Type)
	{
		return (!Widget || Key.Widget.Get() == Widget) && (Type == EAnimType::All || Key.Type == Type);
	}
	
	static void CancelMatching(const UWidget* Widget, EAnimType Type, bool bRestoreState)
	{
		TArray<FKey> Keys;
		for (const TPair<FKey,FActiveAnim>& Pair : ActiveAnim)
		{
			if (Matches(Pair.Key, Widget, Type))
			{
				Keys.Add(Pair.Key);
			}
		}
		for (const FKey& Key : Keys)
		{
			Cancel(&(*Key.Widget),Key.Type,bRestoreState);
		}
	}
	
		// Execution //
	
	static void RunTween(UWidget* Widget, const EAnimType Type, float Duration, FOnUiAnimFinished OnFinished, TFunction<void(UWidget*, float /*Alpha*/, float /*Elapsed*/ )> Update, TFunction<void(UWidget*)> Restore = nullptr)
	{
		if (!Widget) return;
		
		Cancel(Widget, Type, false);
		
		if (Duration <= KINDA_SMALL_NUMBER)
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
	
	template<typename T>
	static void TweenValue(UWidget* Widget, EAnimType Type, const float Duration, FOnUiAnimFinished OnFinished, const FUiAnimCurve& Curve, const T& From, const T& To, TFunction<void(UWidget*, const T&)> Apply)
	{
		const FCurveEval Eval = MakeEval(Curve);
		Apply(Widget,From);
		
		RunTween(Widget, Type, FMath::Max(Duration,0.0f), OnFinished,[Eval,From,To,Apply](UWidget* Widget,float Alpha,float Elapsed)
		{
			Apply(Widget, (Alpha >= 1.0f) ? To : T(From + (To - From) * Eval(Alpha)));
		});
	}
	
		// Text //
	
	static float PauseAfter(const TCHAR C, float const Pause)
	{
		switch (C)
		{
		case '.' : case '!' : case '?' : 
			return Pause;
		case ',' : case ';' : case ':' :
			return Pause * 0.5f;
		default:
			return 0.0f;
		}
	}
	
	static TMap<TWeakObjectPtr<UWidget>, FString> TypewriterTargets;
	
	static void StartTypewriter(UTextBlock* TextBlock, FOnUiAnimFinished OnFinished, FOnUiTyperwriterUnit OnUnitTyped, const FText& FinalText, const FString& Full, int32 StartIndex, const ETypewriterMode Mode, const float CharaPerSecond,  float PunctuationPause)
	{
		const TWeakObjectPtr<UWidget> Key(TextBlock);
		const int32 Num = Full.Len();
		
		if (StartIndex >= Num || CharaPerSecond <= KINDA_SMALL_NUMBER)
		{
			Cancel(TextBlock,EAnimType::Typewriter,false);
			TypewriterTargets.Remove(Key);
			TextBlock->SetText(FinalText);
			OnFinished.ExecuteIfBound(TextBlock);
			return;
		}
		
		const float Step = 1.0f / CharaPerSecond;
		TArray<float> CharTimes;
		CharTimes.SetNumZeroed(Num);
		
		float Time = 0.0f;
		for (int32 i = StartIndex; i < Num; i++)
		{
			CharTimes[i] = Time;
			Time += Step + PauseAfter(Full[i],PunctuationPause);
		}
		
		const float Duration = Time;
		
		const TSharedRef<TArray<float>> Times = MakeShared<TArray<float>>();
		const TSharedRef<TArray<int32>> Ends = MakeShared<TArray<int32>>();
		
		for (int32 i = StartIndex; i < Num;)
		{
			const int32 UnitStart = i;
			if (Mode == ETypewriterMode::PerWord)
			{
				while (i < Num && !FChar::IsWhitespace(Full[i])) ++i;
				while (i < Num && FChar::IsWhitespace(Full[i])) ++i;
			}
			else
			{
				++i;
			}
			Times->Add(CharTimes[UnitStart]);
			Ends->Add(i);
		}
		
		const TSharedRef<int32> LastCount = MakeShared<int32>(0);
		
		TextBlock->SetText(FText::FromString(Full.Left(StartIndex)));
		TypewriterTargets.Add(Key,Full);
		
		RunTween(TextBlock, EAnimType::Typewriter, Duration, OnFinished,
			[Times, Ends, LastCount, Full,StartIndex, OnUnitTyped](UWidget* Widget, float Alpha, float Elapsed)
			{
				const int32 Count = Algo::UpperBound(*Times,Elapsed);
				if (Count == *LastCount) return;
				*LastCount = Count;
				
				const int32 End = (*Ends)[Count - 1];
				const int32 Start = (Count >= 2) ? (*Ends)[Count - 2] : StartIndex;
			
				CastChecked<UTextBlock>(Widget)->SetText(FText::FromString(Full.Left(End)));
				OnUnitTyped.ExecuteIfBound(Start , Full.Mid(Start, End - Start));				
			},
			[FinalText, Key](UWidget* Widget)
			{
				TypewriterTargets.Remove(Key);
				CastChecked<UTextBlock>(Widget)->SetText(FinalText);
			});
	}	
	
	// Color //
	
	static bool ApplyColor(UWidget* Widget, const FLinearColor& Color)
	{
		if (UImage* Image = Cast<UImage>(Widget))		Image->SetColorAndOpacity(Color);
		else if (UTextBlock* Text = Cast<UTextBlock>(Widget))		Text->SetColorAndOpacity(FSlateColor(Color));
		else if (UBorder* Border = Cast<UBorder>(Widget))		Border->SetBrushColor(Color);
		else if (UButton* Button = Cast<UButton>(Widget))		Button->SetBackgroundColor(Color);
		else if (UUserWidget* User = Cast<UUserWidget>(Widget))		User->SetColorAndOpacity(Color);
		else return false;
		return true;
	}
	
	static TOptional<FLinearColor> GetColor(UWidget* Widget)
	{
		if (UImage* Image = Cast<UImage>(Widget))		return Image->ColorAndOpacity;
		if (UTextBlock* Text = Cast<UTextBlock>(Widget))		return Text->ColorAndOpacity.GetSpecifiedColor();
		if (UBorder* Border = Cast<UBorder>(Widget))		return Border->BrushColor;
		if (UButton* Button = Cast<UButton>(Widget))		return Button->BackgroundColor;
		if (UUserWidget* User = Cast<UUserWidget>(Widget))		return User->ColorAndOpacity;
		return TOptional<FLinearColor>(); 
	}
}


// General Function // 

UCanvasPanelSlot* UUiUtillities::AddChildAndSetParams(UCanvasPanel* Target, UWidget* Content, const FVector2D AnchorMin, const FVector2D AnchorMax, const FVector2D Alignment,const bool AutoSize,const FVector2D Size, const int InZOrder)
{
	if (!Target || !Content) return nullptr;
	
	UCanvasPanelSlot* CanvasPanelSlot = Target->AddChildToCanvas(Content);
	CanvasPanelSlot->SetAnchors(FAnchors(AnchorMin.X, AnchorMin.Y, AnchorMax.X, AnchorMax.Y));
	CanvasPanelSlot->SetZOrder(InZOrder);
	CanvasPanelSlot->SetAlignment(Alignment);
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
 
	// Set Value //

void UUiUtillities::FadeWidget(UWidget* Widget, const FOnUiAnimFinished OnFinished, const FUiAnimCurve& Curve, const float From, const float To, const float Duration, const bool bFromCurrent)
{
	if (!Widget) return;
	
	const float Start = bFromCurrent ? Widget->GetRenderOpacity() : From;
	
	UiAnim::TweenValue<float>(Widget,EAnimType::Fade,Duration,OnFinished,Curve,Start,To,
		[](UWidget* W,const float& Value)
		{
			W->SetRenderOpacity(FMath::Clamp(Value,0.0f,1.0f));
		});
}

void UUiUtillities::SetColorWidget(UWidget* Widget, const FOnUiAnimFinished OnFinished, const FUiAnimCurve& Curve, const FLinearColor From, const FLinearColor To, const float Duration, const bool bFromCurrent)
{
	if (!Widget) return;
	
	const TOptional<FLinearColor> Current = UiAnim::GetColor(Widget);
	if (!Current.IsSet())
	{
		UE_LOG(LogTemp, Warning,TEXT("ColorWidget: type non supporté pour %s"), *GetNameSafe(Widget));
		return;
	}
	
	const FLinearColor Start = bFromCurrent ? Current.GetValue() : From;
	
	UiAnim::TweenValue<FLinearColor>(Widget, EAnimType::SetColor, Duration,OnFinished, Curve, Start, To,
		[](UWidget* W,const FLinearColor& Color)
		{
			UiAnim::ApplyColor(W, Color.GetClamped());
		});
}

void UUiUtillities::SetScaleWidget(UWidget* Widget, const FOnUiAnimFinished OnFinished, const FUiAnimCurve& Curve, const FVector2D From, const FVector2D To, const float Duration, const bool bFromCurrent)
{
	if (!Widget) return;
	
	UiAnim::Cancel(Widget,EAnimType::Pulse, true);
	
	const FVector2D Start = bFromCurrent ? Widget->GetRenderTransform().Scale : From;
	
	UiAnim::TweenValue<FVector2D>(Widget,EAnimType::SetScale,Duration,OnFinished,Curve,Start,To,
		[](UWidget* W,const FVector2D& Value)
		{
			W->SetRenderScale(Value);
		});
}

void UUiUtillities::MoveWidget(UWidget* Widget, const FOnUiAnimFinished OnFinished, const FUiAnimCurve& Curve, const FVector2D From, const FVector2D To, const float Duration, const bool bRelative, const bool bFromCurrent)
{
	if (!Widget) return;
	
	UiAnim::Cancel(Widget,EAnimType::Shake, true);
	
	
	const FVector2D Current = Widget->GetRenderTransform().Translation;
	const FVector2D Base = bRelative ? Widget->GetRenderTransform().Translation : FVector2D::ZeroVector;
	
	const FVector2D Start = bFromCurrent ? Current : From + Base;
	const FVector2D End = To + Base;
	
	UiAnim::TweenValue<FVector2D>(Widget,EAnimType::Move,Duration,OnFinished,Curve,Start,End,
		[](UWidget* W,const FVector2D& Value)
		{
			W->SetRenderTranslation(Value);
		});
}

	// Other //

void UUiUtillities::ShakeWidget(UWidget* Widget, const FOnUiAnimFinished OnFinished, const FUiAnimCurve& Curve, const float Intensity, const float Duration, const float Frequency, const FVector2D Direction)
{
	if (!Widget) return;
	
	UiAnim::Cancel(Widget,EAnimType::Shake,true);

	const UiAnim::FCurveEval Eval = UiAnim::MakeEval(Curve);
	const FVector2D Origin = Widget->GetRenderTransform().Translation;
	const FVector2D Dir = Direction.GetSafeNormal();

	UiAnim::RunTween(Widget, EAnimType::Shake, FMath::Max(Duration,0.0f), OnFinished,
		[Eval, Origin, Dir, Intensity,Frequency](UWidget* W, const float Alpha, const float Elapsed)
		{
			const float Decay = FMath::Max(0.0f,1.0f - Eval(Alpha));
			const float Wave = FMath::Sin(Elapsed * Frequency * UE_PI * 2);
			W->SetRenderTranslation(Origin + Dir * (Intensity * Decay * Wave));
		},
		[Origin](UWidget* W)
		{
			W->SetRenderTranslation(Origin);
		});
}

void UUiUtillities::PulseWidget(UWidget* Widget, const FOnUiAnimFinished OnFinished, const FUiAnimCurve& Curve,float MinScale, float MaxScale, float Speed, const int32 NumPulses)
{
	if (!Widget || Speed <= KINDA_SMALL_NUMBER) return;
	
	UiAnim::Cancel(Widget,EAnimType::Pulse,true);
	
	const UiAnim::FCurveEval Eval = UiAnim::MakeEval(Curve);
	const FVector2D Origin = Widget->GetRenderTransform().Scale;
	const float Duration = (NumPulses > 0) ? NumPulses / Speed : -1.0f; 

	UiAnim::RunTween(Widget,EAnimType::Pulse, Duration, OnFinished,
		[Eval, MinScale, MaxScale,Speed](UWidget* W, const float Alpha, const float Elapsed)
		{
			const float Phase = FMath::Frac(Elapsed * Speed);
			const float Tri = (Phase < 0.5f) ? Phase * 2.0f : (1.0f - Phase) * 2.0f;
			const float Scale = FMath::Lerp(MinScale, MaxScale, Eval(Tri));
			W->SetRenderScale(FVector2D(Scale,Scale));
		},
		[Origin](UWidget* W)
		{
			W->SetRenderScale(Origin);
		});
}

void UUiUtillities::StopWidgetAnimation(UWidget* Widget, const EAnimType AnimType, const bool bRestoreState)
{
	if (!Widget) return;
	
	if (AnimType == EAnimType::All)
	{
		for (const EAnimType Type :{ EAnimType::Fade, EAnimType::SetColor, EAnimType::SetScale, EAnimType::Move, EAnimType::Shake, EAnimType::Pulse})
		{
			UiAnim::Cancel(Widget, Type,bRestoreState);
		}
	}
	else
	{
		UiAnim::Cancel(Widget, AnimType,bRestoreState);
	}
}

	// Text //

void UUiUtillities::Typerwriter(UTextBlock* TextBlock, const FOnUiAnimFinished OnFinished, const FOnUiTyperwriterUnit OnUnitTyped, const FText Text, const ETypewriterMode Mode, const float CharsPerSecond, const float PunctuationPause)
{
	if (!TextBlock) return;
	
	UiAnim::StartTypewriter(TextBlock, OnFinished, OnUnitTyped, Text, Text.ToString(), 0, Mode, CharsPerSecond, PunctuationPause);}

void UUiUtillities::TyperwriterAppend(UTextBlock* TextBlock, const FOnUiAnimFinished OnFinished, const FOnUiTyperwriterUnit OnUnitTyped, const FText Text, const ETypewriterMode Mode, const float CharsPerSecond, const float PunctuationPause, const bool bNewLine)
{
	if (!TextBlock) return;
	
	const FString Displayed = TextBlock->GetText().ToString();
	
	const bool bRunning = UiAnim::ActiveAnim.Contains(UiAnim::FKey(TextBlock, EAnimType::Typewriter));
	const FString* Target = bRunning ? UiAnim::TypewriterTargets.Find(TWeakObjectPtr<UWidget>(TextBlock)) : nullptr;
	const FString Base = Target ? *Target : Displayed;
	
	FString Full = Base;
	if (bNewLine && !Base.IsEmpty())
	{
		Full += "\n";
	}
	Full += Text.ToString();
	
	UiAnim::StartTypewriter(TextBlock, OnFinished, OnUnitTyped, FText::FromString(Full), Full, Displayed.Len(), Mode, CharsPerSecond, PunctuationPause);
}

void UUiUtillities::SkipTypewriter(UTextBlock* TextBlock)
{
	if (!TextBlock) return;
	UiAnim::Cancel(TextBlock,EAnimType::Typewriter,true);
}

// Debug //

int32 UUiUtillities::GetActiveAnimationCount(UWidget* Widget, const EAnimType AnimType)
{
	int32 Count = 0;
	for (const TPair<UiAnim::FKey,UiAnim::FActiveAnim>& Pair : UiAnim::ActiveAnim)
	{
		if (Pair.Key.Widget.IsValid() && UiAnim::Matches(Pair.Key,Widget,AnimType))
		{
			++Count;
		}
	}
	return Count;
}

void UUiUtillities::StopAllWidgetAnimations(const EAnimType AnimType, const bool bRestoreState)
{
	UiAnim::CancelMatching(nullptr,AnimType,bRestoreState);
}