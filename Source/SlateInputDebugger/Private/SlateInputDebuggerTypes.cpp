// Copyright (c) 2026
// Licensed under the MIT License.

#include "SlateInputDebuggerTypes.h"

#include "Components/Widget.h"
#include "Internationalization/Text.h"

namespace SlateInputDebugger
{
FString JoinEffects(const TArray<FSlateInputReplyEffect>& Effects)
{
	if (Effects.IsEmpty())
	{
		return TEXT("");
	}

	TArray<FString> Parts;
	Parts.Reserve(Effects.Num());
	for (const FSlateInputReplyEffect& Effect : Effects)
	{
		Parts.Add(Effect.Summary);
	}
	return FString::Join(Parts, TEXT(", "));
}
}

FString FSlateInputWidgetInfo::GetSlateLabel() const
{
	if (WidgetType.IsEmpty())
	{
		return WidgetAddressText.IsEmpty() ? TEXT("<No Slate Widget>") : WidgetAddressText;
	}

	if (!WidgetTag.IsEmpty())
	{
		return FString::Printf(TEXT("%s [%s] %s"), *WidgetType, *WidgetTag, *WidgetAddressText);
	}

	return FString::Printf(TEXT("%s %s"), *WidgetType, *WidgetAddressText);
}

FString FSlateInputWidgetInfo::GetUMGLabel() const
{
	if (!UMGName.IsEmpty())
	{
		return FString::Printf(TEXT("%s / %s"), *UMGClass, *UMGName);
	}

	return TEXT("<No UMG Owner>");
}

FString FSlateInputWidgetInfo::GetMixedLabel() const
{
	if (!UMGName.IsEmpty())
	{
		return FString::Printf(TEXT("%s  ->  %s / %s"), *GetSlateLabel(), *UMGClass, *UMGName);
	}

	return GetSlateLabel();
}

FString FSlateInputRouteStep::GetSummary() const
{
	const FString EffectSummary = SlateInputDebugger::JoinEffects(this->Effects);
	if (EffectSummary.IsEmpty())
	{
		return FString::Printf(TEXT("[%s] %s"), *LexToString(ReplyState), *Handler.GetMixedLabel());
	}

	return FString::Printf(TEXT("[%s] %s | %s"), *LexToString(ReplyState), *Handler.GetMixedLabel(), *EffectSummary);
}

FString FSlateInputTraceFrame::GetTitle() const
{
	const FString CountSuffix = AggregatedCount > 1 ? FString::Printf(TEXT(" x%d"), AggregatedCount) : TEXT("");
	const FString Summary = InputSummary.IsEmpty() ? EventName : FString::Printf(TEXT("%s - %s"), *EventName, *InputSummary);
	if (bHighFrequency && ContinuousOwner.IsValid())
	{
		return FString::Printf(TEXT("#%llu %s%s | Continuous: %s"), Id, *Summary, *CountSuffix, *ContinuousOwner.GetMixedLabel());
	}
	if (HandledBy.IsValid())
	{
		return FString::Printf(TEXT("#%llu %s%s | Handled: %s"), Id, *Summary, *CountSuffix, *HandledBy.GetMixedLabel());
	}
	if (ContinuousOwner.IsValid())
	{
		return FString::Printf(TEXT("#%llu %s%s | Continuous: %s"), Id, *Summary, *CountSuffix, *ContinuousOwner.GetMixedLabel());
	}
	if (RouteOwner.IsValid())
	{
		return FString::Printf(TEXT("#%llu %s%s | Routed by: %s"), Id, *Summary, *CountSuffix, *RouteOwner.GetMixedLabel());
	}

	return FString::Printf(TEXT("#%llu %s%s"), Id, *Summary, *CountSuffix);
}

FString FSlateInputTraceFrame::ToDetailString() const
{
	FString Out;
	Out += FString::Printf(TEXT("Event #%llu\n"), Id);
	Out += FString::Printf(TEXT("Type: %s\n"), *EventName);
	if (!InputSummary.IsEmpty())
	{
		Out += FString::Printf(TEXT("Input: %s\n"), *InputSummary);
	}
	if (!RouteReason.IsEmpty())
	{
		Out += FString::Printf(TEXT("Route reason: %s\n"), *RouteReason);
	}
	if (RouteOwner.IsValid())
	{
		Out += FString::Printf(TEXT("Route owner Slate: %s\n"), *RouteOwner.GetSlateLabel());
		Out += FString::Printf(TEXT("Route owner UMG: %s\n"), *RouteOwner.GetUMGLabel());
	}
	if (ContinuousOwner.IsValid())
	{
		Out += FString::Printf(TEXT("Continuous owner Slate: %s\n"), *ContinuousOwner.GetSlateLabel());
		Out += FString::Printf(TEXT("Continuous owner UMG: %s\n"), *ContinuousOwner.GetUMGLabel());
	}
	if (!ContinuousReason.IsEmpty())
	{
		Out += FString::Printf(TEXT("Continuous reason: %s\n"), *ContinuousReason);
	}
	if (AggregatedCount > 1)
	{
		Out += FString::Printf(TEXT("Aggregated samples: %d\n"), AggregatedCount);
	}
	if (HandledBy.IsValid())
	{
		Out += FString::Printf(TEXT("Handled by Slate: %s\n"), *HandledBy.GetSlateLabel());
		Out += FString::Printf(TEXT("Handled by UMG: %s\n"), *HandledBy.GetUMGLabel());
	}

	if (!PreProcessors.IsEmpty())
	{
		Out += TEXT("\nPre-processors:\n");
		for (const FSlateInputPreProcessorStep& Step : PreProcessors)
		{
			Out += FString::Printf(TEXT("  [%s] %s\n"), Step.bHandled ? TEXT("Handled") : TEXT("Unhandled"), *Step.Name);
		}
	}

	if (!EventPath.IsEmpty())
	{
		Out += TEXT("\nEvent path:\n");
		for (int32 Index = 0; Index < EventPath.Num(); ++Index)
		{
			Out += FString::Printf(TEXT("  %02d %s\n"), Index, *EventPath[Index].GetMixedLabel());
		}
	}

	if (!Segments.IsEmpty())
	{
		Out += TEXT("\nRoute steps:\n");
		for (const FSlateInputRouteSegment& Segment : Segments)
		{
			Out += FString::Printf(TEXT("  Route %s (%s)\n"), *Segment.EventName, *Segment.RoutingType.ToString());
			for (const FSlateInputRouteStep& Step : Segment.Steps)
			{
				Out += FString::Printf(TEXT("    %s\n"), *Step.GetSummary());
				for (const FSlateInputReplyEffect& Effect : Step.Effects)
				{
					Out += FString::Printf(TEXT("      Effect: %s\n"), *Effect.Summary);
				}
			}
		}
	}

	if (!FrameEffects.IsEmpty())
	{
		Out += TEXT("\nState changes:\n");
		for (const FSlateInputReplyEffect& Effect : FrameEffects)
		{
			Out += FString::Printf(TEXT("  %s\n"), *Effect.Summary);
		}
	}

	return Out;
}

FString FSlateInputTreeItem::GetDisplayLabel(ESlateInputDebuggerViewMode ViewMode) const
{
	if (!Label.IsEmpty())
	{
		if (bUMGGroup && OwnedSlateCount > 0)
		{
			return FString::Printf(TEXT("%s  (%d Slate)"), *Label, OwnedSlateCount);
		}
		return Label;
	}

	switch (ViewMode)
	{
	case ESlateInputDebuggerViewMode::UMG:
		return Widget.GetUMGLabel();
	case ESlateInputDebuggerViewMode::Mixed:
		return Widget.GetMixedLabel();
	case ESlateInputDebuggerViewMode::Slate:
	default:
		return Widget.GetSlateLabel();
	}
}

FString LexToString(ESlateInputReplyState State)
{
	switch (State)
	{
	case ESlateInputReplyState::Handled:
		return TEXT("Handled");
	case ESlateInputReplyState::NoReply:
		return TEXT("NoReply");
	case ESlateInputReplyState::Unhandled:
	default:
		return TEXT("Unhandled");
	}
}

FString SlateInputDebuggerEventToString(ESlateDebuggingInputEvent InputEventType)
{
	if (const UEnum* Enum = StaticEnum<ESlateDebuggingInputEvent>())
	{
		return Enum->GetNameStringByValue(static_cast<int64>(InputEventType));
	}

	return FString::Printf(TEXT("InputEvent_%d"), static_cast<int32>(InputEventType));
}
