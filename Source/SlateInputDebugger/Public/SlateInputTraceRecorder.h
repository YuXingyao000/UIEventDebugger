// Copyright (c) 2026
// Licensed under the MIT License.

#pragma once

#include "CoreMinimal.h"
#include "Debugging/SlateDebugging.h"
#include "SlateInputDebuggerTypes.h"

class FSlateInputWidgetResolver;
class SWidget;

DECLARE_MULTICAST_DELEGATE(FSlateInputTraceUpdated);

class FSlateInputTraceRecorder : public FSlateDebugging::IWidgetInputRoutingEvent
{
public:
	FSlateInputTraceRecorder();
	virtual ~FSlateInputTraceRecorder();

	void Start();
	void Stop();

	void Clear();
	void SetFrozen(bool bInFrozen);
	bool IsFrozen() const { return bFrozen; }
	void SetIgnoreDebuggerEvents(bool bInIgnoreDebuggerEvents);
	bool ShouldIgnoreDebuggerEvents() const { return bIgnoreDebuggerEvents; }
	void SetDebuggerRoot(const TSharedPtr<SWidget>& InDebuggerRoot);

	void SetPauseOnHandled(bool bInPauseOnHandled) { bPauseOnHandled = bInPauseOnHandled; }
	bool ShouldPauseOnHandled() const { return bPauseOnHandled; }
	void SetPauseOnReplyEffect(bool bInPauseOnReplyEffect) { bPauseOnReplyEffect = bInPauseOnReplyEffect; }
	bool ShouldPauseOnReplyEffect() const { return bPauseOnReplyEffect; }
	void SetVerboseContinuousEvents(bool bInVerboseContinuousEvents) { bVerboseContinuousEvents = bInVerboseContinuousEvents; }
	bool ShouldVerboseContinuousEvents() const { return bVerboseContinuousEvents; }

	TArray<TSharedPtr<FSlateInputTraceFrame>> GetFramesSnapshot() const;
	TSharedPtr<FSlateInputTraceFrame> GetLatestFrame() const;
	TArray<TSharedPtr<FSlateInputTreeItem>> BuildWidgetTree(ESlateInputDebuggerViewMode ViewMode);

	FSlateInputTraceUpdated& OnTraceUpdated() { return TraceUpdated; }

	// FSlateDebugging::IWidgetInputRoutingEvent
	virtual void OnProcessInput(ESlateDebuggingInputEvent InputEventType, const FInputEvent& Event) override;
	virtual void OnPreProcessInput(ESlateDebuggingInputEvent InputEventType, const TCHAR* InputPrecessorName, bool bHandled) override;
	virtual void OnRouteInput(ESlateDebuggingInputEvent InputEventType, const FName& RoutedType) override;
	virtual void OnInputEvent(ESlateDebuggingInputEvent InputEventType, const FReply& InReply, const TSharedPtr<SWidget>& HandlerWidget) override;
	virtual void OnInputRouted(ESlateDebuggingInputEvent InputEventType) override;
	virtual void OnInputProcessed(ESlateDebuggingInputEvent InputEventType) override;

private:
	void HandleDebugInputEvent(const FSlateDebuggingInputEventArgs& EventArgs);
	void HandleMouseCaptureEvent(const FSlateDebuggingMouseCaptureEventArgs& EventArgs);
	void HandleFocusEvent(const FSlateDebuggingFocusEventArgs& EventArgs);

	void BeginFrame(ESlateDebuggingInputEvent InputEventType, const FInputEvent* Event);
	void FinishCurrentFrame();
	void AddFrame(TSharedPtr<FSlateInputTraceFrame> Frame);
	void AddStateChangeFrame(const FString& EventName, const FString& Summary, const FSlateInputWidgetInfo& Widget);
	void AppendFrameEffect(const FSlateInputReplyEffect& Effect);
	bool ShouldIgnoreWidget(const TSharedPtr<SWidget>& Widget) const;
	void UpdateContinuousStateFromStep(const FSlateInputRouteStep& Step, const TSharedPtr<SWidget>& HandlerWidget);
	void AnnotateContinuousState(const TSharedPtr<FSlateInputTraceFrame>& Frame);
	bool IsHighFrequencyEvent(const FString& EventName) const;
	bool TryAggregateHighFrequencyEvent(const TSharedPtr<FSlateInputTraceFrame>& Frame);
	const SWidget* GetAggregationKey(const TSharedPtr<FSlateInputTraceFrame>& Frame) const;
	void TrimToMaxFrames();
	void BroadcastUpdated();
	FSlateInputRouteSegment& GetOrAddCurrentSegment(ESlateDebuggingInputEvent InputEventType);
	FString MakeInputSummary(const FInputEvent* Event) const;

	TSharedPtr<FSlateInputTreeItem> BuildSlateTreeItem(const TSharedRef<SWidget>& Widget, int32 Depth, int32& NodeBudget);
	void BuildUMGTreeFromSlate(const TSharedRef<SWidget>& Widget, TArray<TSharedPtr<FSlateInputTreeItem>>& OutRoots, TSharedPtr<FSlateInputTreeItem> ParentItem, UWidget* CurrentOwner, int32 Depth, int32& NodeBudget);
	void AppendChildren(const TSharedRef<SWidget>& Widget, TArray<TSharedPtr<FSlateInputTreeItem>>& TargetChildren, ESlateInputDebuggerViewMode ViewMode, TSharedPtr<FSlateInputTreeItem> ParentItem, UWidget* CurrentOwner, int32 Depth, int32& NodeBudget);

private:
	TUniquePtr<FSlateInputWidgetResolver> Resolver;
	TArray<TSharedPtr<FSlateInputTraceFrame>> Frames;
	TSharedPtr<FSlateInputTraceFrame> CurrentFrame;
	int32 CurrentSegmentIndex = INDEX_NONE;
	TWeakPtr<SWidget> DebuggerRoot;
	TWeakPtr<const SWidget> MouseCaptor;
	TWeakPtr<const SWidget> PendingDragDetector;
	TWeakPtr<const SWidget> ActiveDragDropOwner;
	FSlateInputTraceUpdated TraceUpdated;
	uint64 NextFrameId = 1;
	int32 MaxFrames = 2000;
	bool bStarted = false;
	bool bFrozen = false;
	bool bIgnoreDebuggerEvents = true;
	bool bPauseOnHandled = false;
	bool bPauseOnReplyEffect = false;
	bool bVerboseContinuousEvents = false;
};
