// Copyright (c) 2026
// Licensed under the MIT License.

#include "SlateInputTraceRecorder.h"

#include "Framework/Application/SlateApplication.h"
#include "Input/Events.h"
#include "Layout/Children.h"
#include "SlateInputWidgetResolver.h"
#include "Widgets/SWindow.h"
#include "Widgets/SWidget.h"

FSlateInputTraceRecorder::FSlateInputTraceRecorder()
	: Resolver(MakeUnique<FSlateInputWidgetResolver>())
{
}

FSlateInputTraceRecorder::~FSlateInputTraceRecorder()
{
	Stop();
}

void FSlateInputTraceRecorder::Start()
{
	if (bStarted)
	{
		return;
	}

#if WITH_SLATE_DEBUGGING
	FSlateDebugging::RegisterWidgetInputRoutingEvent(this);
	FSlateDebugging::InputEvent.AddRaw(this, &FSlateInputTraceRecorder::HandleDebugInputEvent);
	FSlateDebugging::MouseCaptureEvent.AddRaw(this, &FSlateInputTraceRecorder::HandleMouseCaptureEvent);
	FSlateDebugging::FocusEvent.AddRaw(this, &FSlateInputTraceRecorder::HandleFocusEvent);
#endif
	bStarted = true;
}

void FSlateInputTraceRecorder::Stop()
{
	if (!bStarted)
	{
		return;
	}

#if WITH_SLATE_DEBUGGING
	FSlateDebugging::InputEvent.RemoveAll(this);
	FSlateDebugging::MouseCaptureEvent.RemoveAll(this);
	FSlateDebugging::FocusEvent.RemoveAll(this);
	FSlateDebugging::UnregisterWidgetInputRoutingEvent(this);
#endif
	bStarted = false;
}

void FSlateInputTraceRecorder::Clear()
{
	Frames.Reset();
	CurrentFrame.Reset();
	CurrentSegmentIndex = INDEX_NONE;
	MouseCaptor.Reset();
	PendingDragDetector.Reset();
	ActiveDragDropOwner.Reset();
	Resolver->ClearCache();
	BroadcastUpdated();
}

void FSlateInputTraceRecorder::SetFrozen(bool bInFrozen)
{
	bFrozen = bInFrozen;
	BroadcastUpdated();
}

void FSlateInputTraceRecorder::SetIgnoreDebuggerEvents(bool bInIgnoreDebuggerEvents)
{
	bIgnoreDebuggerEvents = bInIgnoreDebuggerEvents;
}

void FSlateInputTraceRecorder::SetDebuggerRoot(const TSharedPtr<SWidget>& InDebuggerRoot)
{
	DebuggerRoot = InDebuggerRoot;
}

TArray<TSharedPtr<FSlateInputTraceFrame>> FSlateInputTraceRecorder::GetFramesSnapshot() const
{
	return Frames;
}

TSharedPtr<FSlateInputTraceFrame> FSlateInputTraceRecorder::GetLatestFrame() const
{
	return Frames.IsEmpty() ? TSharedPtr<FSlateInputTraceFrame>() : Frames.Last();
}

TArray<TSharedPtr<FSlateInputTreeItem>> FSlateInputTraceRecorder::BuildWidgetTree(ESlateInputDebuggerViewMode ViewMode)
{
	TArray<TSharedPtr<FSlateInputTreeItem>> Roots;
	if (!FSlateApplication::IsInitialized())
	{
		return Roots;
	}

	TArray<TSharedRef<SWindow>> Windows;
	FSlateApplication::Get().GetAllVisibleWindowsOrdered(Windows);

	int32 NodeBudget = 4000;
	if (ViewMode == ESlateInputDebuggerViewMode::UMG)
	{
		Resolver->RebuildUMGIndex();
	}
	else
	{
		Resolver->ClearCache();
	}

	for (const TSharedRef<SWindow>& Window : Windows)
	{
		if (ShouldIgnoreWidget(Window))
		{
			continue;
		}

		if (ViewMode == ESlateInputDebuggerViewMode::UMG)
		{
			BuildUMGTreeFromSlate(Window, Roots, TSharedPtr<FSlateInputTreeItem>(), nullptr, 0, NodeBudget);
		}
		else
		{
			if (TSharedPtr<FSlateInputTreeItem> Item = BuildSlateTreeItem(Window, 0, NodeBudget))
			{
				Roots.Add(Item);
			}
		}

		if (NodeBudget <= 0)
		{
			break;
		}
	}

	return Roots;
}

void FSlateInputTraceRecorder::OnProcessInput(ESlateDebuggingInputEvent InputEventType, const FInputEvent& Event)
{
	if (bFrozen)
	{
		return;
	}

	BeginFrame(InputEventType, &Event);
}

void FSlateInputTraceRecorder::OnPreProcessInput(ESlateDebuggingInputEvent InputEventType, const TCHAR* InputPrecessorName, bool bHandled)
{
	if (bFrozen)
	{
		return;
	}

	if (!CurrentFrame.IsValid())
	{
		BeginFrame(InputEventType, nullptr);
	}

	FSlateInputPreProcessorStep& Step = CurrentFrame->PreProcessors.AddDefaulted_GetRef();
	Step.Name = InputPrecessorName ? InputPrecessorName : TEXT("<unknown>");
	Step.bHandled = bHandled;
}

void FSlateInputTraceRecorder::OnRouteInput(ESlateDebuggingInputEvent InputEventType, const FName& RoutedType)
{
	if (bFrozen)
	{
		return;
	}

	if (!CurrentFrame.IsValid())
	{
		BeginFrame(InputEventType, nullptr);
	}

	FSlateInputRouteSegment& Segment = CurrentFrame->Segments.AddDefaulted_GetRef();
	Segment.EventName = SlateInputDebuggerEventToString(InputEventType);
	Segment.RoutingType = RoutedType;
	CurrentSegmentIndex = CurrentFrame->Segments.Num() - 1;
	if (CurrentFrame->RouteReason.IsEmpty())
	{
		CurrentFrame->RouteReason = RoutedType.ToString();
	}
}

void FSlateInputTraceRecorder::OnInputEvent(ESlateDebuggingInputEvent InputEventType, const FReply& InReply, const TSharedPtr<SWidget>& HandlerWidget)
{
	if (bFrozen)
	{
		return;
	}

	if (!CurrentFrame.IsValid())
	{
		BeginFrame(InputEventType, nullptr);
	}

	if (ShouldIgnoreWidget(HandlerWidget))
	{
		CurrentFrame->bIgnored = true;
	}

	FSlateInputRouteStep& Step = GetOrAddCurrentSegment(InputEventType).Steps.AddDefaulted_GetRef();
	Step.Handler = Resolver->MakeWidgetInfo(HandlerWidget);
	Step.ReplyState = InReply.IsEventHandled() ? ESlateInputReplyState::Handled : ESlateInputReplyState::Unhandled;
	Step.Effects = Resolver->DescribeReplyEffects(InReply);
	UpdateContinuousStateFromStep(Step, HandlerWidget);

	if (InReply.IsEventHandled())
	{
		CurrentFrame->HandledBy = Step.Handler;
		if (bPauseOnHandled)
		{
			bFrozen = true;
		}
	}

	for (const FSlateInputReplyEffect& Effect : Step.Effects)
	{
		AppendFrameEffect(Effect);
	}

	if (!Step.Effects.IsEmpty() && bPauseOnReplyEffect)
	{
		bFrozen = true;
	}
}

void FSlateInputTraceRecorder::OnInputRouted(ESlateDebuggingInputEvent InputEventType)
{
	CurrentSegmentIndex = INDEX_NONE;
}

void FSlateInputTraceRecorder::OnInputProcessed(ESlateDebuggingInputEvent InputEventType)
{
	if (bFrozen && !CurrentFrame.IsValid())
	{
		return;
	}

	FinishCurrentFrame();
}

void FSlateInputTraceRecorder::HandleDebugInputEvent(const FSlateDebuggingInputEventArgs& EventArgs)
{
	if (bFrozen)
	{
		return;
	}

	if (!CurrentFrame.IsValid())
	{
		BeginFrame(EventArgs.InputEventType, EventArgs.InputEvent);
	}

	if (EventArgs.InputEvent)
	{
		CurrentFrame->InputSummary = MakeInputSummary(EventArgs.InputEvent);
		CurrentFrame->EventPath = Resolver->MakePathInfo(EventArgs.InputEvent->GetEventPath());
	}
}

void FSlateInputTraceRecorder::HandleMouseCaptureEvent(const FSlateDebuggingMouseCaptureEventArgs& EventArgs)
{
	if (bFrozen)
	{
		return;
	}

	const FString EventName = EventArgs.Captured ? TEXT("MouseCaptureGained") : TEXT("MouseCaptureLost");
	const FSlateInputWidgetInfo Widget = Resolver->MakeWidgetInfo(EventArgs.CaptureWidget);
	const FString Summary = FString::Printf(TEXT("%s User=%u Pointer=%u -> %s"), *EventName, EventArgs.UserIndex, EventArgs.PointerIndex, *Widget.GetMixedLabel());
	if (EventArgs.Captured)
	{
		MouseCaptor = EventArgs.CaptureWidget;
	}
	else
	{
		MouseCaptor.Reset();
	}
	AddStateChangeFrame(EventName, Summary, Widget);
}

void FSlateInputTraceRecorder::HandleFocusEvent(const FSlateDebuggingFocusEventArgs& EventArgs)
{
	if (bFrozen)
	{
		return;
	}

	const FString EventName = StaticEnum<ESlateDebuggingFocusEvent>()
		? StaticEnum<ESlateDebuggingFocusEvent>()->GetNameStringByValue(static_cast<int64>(EventArgs.FocusEventType))
		: TEXT("FocusEvent");
	const FSlateInputWidgetInfo Widget = Resolver->MakeWidgetInfo(EventArgs.NewFocusedWidget);
	const FString Summary = FString::Printf(TEXT("%s -> %s"), *EventName, *Widget.GetMixedLabel());
	AddStateChangeFrame(EventName, Summary, Widget);
}

void FSlateInputTraceRecorder::BeginFrame(ESlateDebuggingInputEvent InputEventType, const FInputEvent* Event)
{
	FinishCurrentFrame();

	CurrentFrame = MakeShared<FSlateInputTraceFrame>();
	CurrentFrame->Id = NextFrameId++;
	CurrentFrame->StartTimeSeconds = FPlatformTime::Seconds();
	CurrentFrame->LastUpdateTimeSeconds = CurrentFrame->StartTimeSeconds;
	CurrentFrame->EventName = SlateInputDebuggerEventToString(InputEventType);
	CurrentFrame->InputSummary = MakeInputSummary(Event);
	if (Event)
	{
		CurrentFrame->EventPath = Resolver->MakePathInfo(Event->GetEventPath());
	}
	CurrentSegmentIndex = INDEX_NONE;
}

void FSlateInputTraceRecorder::FinishCurrentFrame()
{
	if (!CurrentFrame.IsValid())
	{
		return;
	}

	CurrentFrame->LastUpdateTimeSeconds = FPlatformTime::Seconds();
	AnnotateContinuousState(CurrentFrame);
	if (!CurrentFrame->bIgnored)
	{
		AddFrame(CurrentFrame);
	}

	CurrentFrame.Reset();
	CurrentSegmentIndex = INDEX_NONE;
}

void FSlateInputTraceRecorder::AddFrame(TSharedPtr<FSlateInputTraceFrame> Frame)
{
	if (!Frame.IsValid())
	{
		return;
	}

	if (TryAggregateHighFrequencyEvent(Frame))
	{
		BroadcastUpdated();
		return;
	}

	Frames.Add(Frame);
	TrimToMaxFrames();
	BroadcastUpdated();
}

void FSlateInputTraceRecorder::AddStateChangeFrame(const FString& EventName, const FString& Summary, const FSlateInputWidgetInfo& Widget)
{
	TSharedPtr<FSlateInputTraceFrame> Frame = MakeShared<FSlateInputTraceFrame>();
	Frame->Id = NextFrameId++;
	Frame->StartTimeSeconds = FPlatformTime::Seconds();
	Frame->LastUpdateTimeSeconds = Frame->StartTimeSeconds;
	Frame->EventName = EventName;
	Frame->InputSummary = Summary;
	Frame->HandledBy = Widget;

	FSlateInputReplyEffect& Effect = Frame->FrameEffects.AddDefaulted_GetRef();
	Effect.Summary = Summary;
	Effect.TargetWidget = Widget;

	AddFrame(Frame);
}

void FSlateInputTraceRecorder::AppendFrameEffect(const FSlateInputReplyEffect& Effect)
{
	if (CurrentFrame.IsValid())
	{
		CurrentFrame->FrameEffects.Add(Effect);
	}
}

bool FSlateInputTraceRecorder::ShouldIgnoreWidget(const TSharedPtr<SWidget>& Widget) const
{
	if (!bIgnoreDebuggerEvents || !Widget.IsValid())
	{
		return false;
	}

	const TSharedPtr<SWidget> Root = DebuggerRoot.Pin();
	return Root.IsValid() && Resolver->IsDescendantOf(Root, Widget);
}

void FSlateInputTraceRecorder::UpdateContinuousStateFromStep(const FSlateInputRouteStep& Step, const TSharedPtr<SWidget>& HandlerWidget)
{
	for (const FSlateInputReplyEffect& Effect : Step.Effects)
	{
		switch (Effect.Type)
		{
		case ESlateInputReplyEffectType::CaptureMouse:
			MouseCaptor = Effect.TargetWidget.Widget;
			break;
		case ESlateInputReplyEffectType::ReleaseMouseCapture:
			MouseCaptor.Reset();
			break;
		case ESlateInputReplyEffectType::DetectDrag:
			PendingDragDetector = Effect.TargetWidget.Widget;
			break;
		case ESlateInputReplyEffectType::BeginDragDrop:
			if (HandlerWidget.IsValid())
			{
				ActiveDragDropOwner = HandlerWidget;
			}
			else
			{
				ActiveDragDropOwner = PendingDragDetector;
			}
			PendingDragDetector.Reset();
			break;
		case ESlateInputReplyEffectType::EndDragDrop:
			ActiveDragDropOwner.Reset();
			PendingDragDetector.Reset();
			break;
		default:
			break;
		}
	}
}

void FSlateInputTraceRecorder::AnnotateContinuousState(const TSharedPtr<FSlateInputTraceFrame>& Frame)
{
	if (!Frame.IsValid())
	{
		return;
	}

	Frame->bHighFrequency = IsHighFrequencyEvent(Frame->EventName);

	if (TSharedPtr<const SWidget> Captor = MouseCaptor.Pin())
	{
		Frame->RouteOwner = Resolver->MakeWidgetInfo(Captor);
		if (Frame->RouteReason.IsEmpty())
		{
			Frame->RouteReason = TEXT("MouseCapture");
		}
	}
	else if (TSharedPtr<const SWidget> DragOwner = ActiveDragDropOwner.Pin())
	{
		Frame->RouteOwner = Resolver->MakeWidgetInfo(DragOwner);
		if (Frame->RouteReason.IsEmpty())
		{
			Frame->RouteReason = TEXT("DragDrop");
		}
	}
	else if (TSharedPtr<const SWidget> DragDetector = PendingDragDetector.Pin())
	{
		Frame->RouteOwner = Resolver->MakeWidgetInfo(DragDetector);
		if (Frame->RouteReason.IsEmpty())
		{
			Frame->RouteReason = TEXT("DetectDrag");
		}
	}

	if (!Frame->bHighFrequency)
	{
		return;
	}

	if (Frame->EventName == TEXT("DragOver") && Frame->HandledBy.IsValid())
	{
		Frame->ContinuousOwner = Frame->HandledBy;
		Frame->ContinuousReason = TEXT("DragDrop target");
	}
	else if (TSharedPtr<const SWidget> Captor = MouseCaptor.Pin())
	{
		Frame->ContinuousOwner = Resolver->MakeWidgetInfo(Captor);
		Frame->ContinuousReason = TEXT("MouseCapture");
	}
	else if (TSharedPtr<const SWidget> DragDetector = PendingDragDetector.Pin())
	{
		Frame->ContinuousOwner = Resolver->MakeWidgetInfo(DragDetector);
		Frame->ContinuousReason = TEXT("DetectDrag");
	}
	else if (TSharedPtr<const SWidget> DragOwner = ActiveDragDropOwner.Pin())
	{
		Frame->ContinuousOwner = Resolver->MakeWidgetInfo(DragOwner);
		Frame->ContinuousReason = TEXT("DragDrop owner");
	}
}

bool FSlateInputTraceRecorder::IsHighFrequencyEvent(const FString& EventName) const
{
	return EventName == TEXT("MouseMove")
		|| EventName == TEXT("TouchMoved")
		|| EventName == TEXT("TouchFirstMove")
		|| EventName == TEXT("TouchForceChanged")
		|| EventName == TEXT("DragOver");
}

const SWidget* FSlateInputTraceRecorder::GetAggregationKey(const TSharedPtr<FSlateInputTraceFrame>& Frame) const
{
	if (!Frame.IsValid())
	{
		return nullptr;
	}

	if (Frame->ContinuousOwner.IsValid())
	{
		return Frame->ContinuousOwner.WidgetAddress;
	}
	if (Frame->HandledBy.IsValid())
	{
		return Frame->HandledBy.WidgetAddress;
	}
	if (Frame->RouteOwner.IsValid())
	{
		return Frame->RouteOwner.WidgetAddress;
	}
	return nullptr;
}

bool FSlateInputTraceRecorder::TryAggregateHighFrequencyEvent(const TSharedPtr<FSlateInputTraceFrame>& Frame)
{
	if (bVerboseContinuousEvents || !Frame.IsValid() || !Frame->bHighFrequency || Frames.IsEmpty())
	{
		return false;
	}

	TSharedPtr<FSlateInputTraceFrame> Previous = Frames.Last();
	if (!Previous.IsValid() || !Previous->bHighFrequency || Previous->EventName != Frame->EventName)
	{
		return false;
	}

	if (GetAggregationKey(Previous) != GetAggregationKey(Frame))
	{
		return false;
	}

	Previous->AggregatedCount += Frame->AggregatedCount;
	Previous->LastUpdateTimeSeconds = FPlatformTime::Seconds();
	Previous->InputSummary = Frame->InputSummary;
	Previous->RouteReason = Frame->RouteReason;
	Previous->ContinuousReason = Frame->ContinuousReason;
	Previous->EventPath = Frame->EventPath;
	Previous->Segments = Frame->Segments;
	Previous->FrameEffects = Frame->FrameEffects;
	Previous->HandledBy = Frame->HandledBy;
	Previous->RouteOwner = Frame->RouteOwner;
	Previous->ContinuousOwner = Frame->ContinuousOwner;
	return true;
}

void FSlateInputTraceRecorder::TrimToMaxFrames()
{
	if (Frames.Num() > MaxFrames)
	{
		Frames.RemoveAt(0, Frames.Num() - MaxFrames);
	}
}

void FSlateInputTraceRecorder::BroadcastUpdated()
{
	TraceUpdated.Broadcast();
}

FSlateInputRouteSegment& FSlateInputTraceRecorder::GetOrAddCurrentSegment(ESlateDebuggingInputEvent InputEventType)
{
	if (!CurrentFrame.IsValid())
	{
		BeginFrame(InputEventType, nullptr);
	}

	if (!CurrentFrame->Segments.IsValidIndex(CurrentSegmentIndex))
	{
		FSlateInputRouteSegment& Segment = CurrentFrame->Segments.AddDefaulted_GetRef();
		Segment.EventName = SlateInputDebuggerEventToString(InputEventType);
		Segment.RoutingType = TEXT("Direct");
		CurrentSegmentIndex = CurrentFrame->Segments.Num() - 1;
	}

	return CurrentFrame->Segments[CurrentSegmentIndex];
}

FString FSlateInputTraceRecorder::MakeInputSummary(const FInputEvent* Event) const
{
	if (!Event)
	{
		return FString();
	}

	FString Summary = Event->ToText().ToString();
	Summary.TrimStartAndEndInline();
	if (Summary.IsEmpty())
	{
		Summary = FString::Printf(TEXT("User=%d Repeat=%s"), Event->GetUserIndex(), Event->IsRepeat() ? TEXT("true") : TEXT("false"));
	}
	return Summary;
}

TSharedPtr<FSlateInputTreeItem> FSlateInputTraceRecorder::BuildSlateTreeItem(const TSharedRef<SWidget>& Widget, int32 Depth, int32& NodeBudget)
{
	if (NodeBudget <= 0 || Depth > 80 || ShouldIgnoreWidget(Widget))
	{
		return TSharedPtr<FSlateInputTreeItem>();
	}

	--NodeBudget;
	TSharedPtr<FSlateInputTreeItem> Item = MakeShared<FSlateInputTreeItem>();
	Item->Widget = Resolver->MakeSlateWidgetInfo(&Widget.Get());

	FChildren* Children = Widget->Debug_GetChildrenForReflector();
	if (!Children)
	{
		return Item;
	}

	const int32 NumChildren = Children->Num();
	for (int32 Index = 0; Index < NumChildren && NodeBudget > 0; ++Index)
	{
		if (TSharedPtr<FSlateInputTreeItem> Child = BuildSlateTreeItem(Children->GetChildAt(Index), Depth + 1, NodeBudget))
		{
			Item->Children.Add(Child);
		}
	}

	return Item;
}

void FSlateInputTraceRecorder::BuildUMGTreeFromSlate(const TSharedRef<SWidget>& Widget, TArray<TSharedPtr<FSlateInputTreeItem>>& OutRoots, TSharedPtr<FSlateInputTreeItem> ParentItem, UWidget* CurrentOwner, int32 Depth, int32& NodeBudget)
{
	if (NodeBudget <= 0 || Depth > 80 || ShouldIgnoreWidget(Widget))
	{
		return;
	}

	--NodeBudget;

	bool bExactUMGMatch = false;
	UWidget* Owner = Resolver->FindIndexedUMGOwner(&Widget.Get(), bExactUMGMatch);
	if (!Owner)
	{
		Owner = CurrentOwner;
	}

	TSharedPtr<FSlateInputTreeItem> EffectiveParent = ParentItem;

	if (Owner && Owner != CurrentOwner)
	{
		FSlateInputWidgetInfo Info = Resolver->MakeWidgetInfoWithUMGOwner(&Widget.Get(), Owner, bExactUMGMatch);
		TSharedPtr<FSlateInputTreeItem> Item = MakeShared<FSlateInputTreeItem>();
		Item->Widget = Info;
		Item->bUMGGroup = true;
		Item->OwnedSlateCount = 1;
		Item->Label = Info.GetUMGLabel();

		if (ParentItem.IsValid())
		{
			ParentItem->Children.Add(Item);
		}
		else
		{
			OutRoots.Add(Item);
		}

		EffectiveParent = Item;
		CurrentOwner = Owner;
	}
	else if (EffectiveParent.IsValid())
	{
		++EffectiveParent->OwnedSlateCount;
	}

	FChildren* Children = Widget->Debug_GetChildrenForReflector();
	if (!Children)
	{
		return;
	}

	const int32 NumChildren = Children->Num();
	for (int32 Index = 0; Index < NumChildren && NodeBudget > 0; ++Index)
	{
		BuildUMGTreeFromSlate(Children->GetChildAt(Index), OutRoots, EffectiveParent, CurrentOwner, Depth + 1, NodeBudget);
	}
}

void FSlateInputTraceRecorder::AppendChildren(const TSharedRef<SWidget>& Widget, TArray<TSharedPtr<FSlateInputTreeItem>>& TargetChildren, ESlateInputDebuggerViewMode ViewMode, TSharedPtr<FSlateInputTreeItem> ParentItem, UWidget* CurrentOwner, int32 Depth, int32& NodeBudget)
{
	// Reserved for richer tree-building modes.
}
