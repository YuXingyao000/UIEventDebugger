// Copyright (c) 2026
// Licensed under the MIT License.

#pragma once

#include "CoreMinimal.h"
#include "Debugging/SlateDebugging.h"
#include "Input/Reply.h"

class FDragDropOperation;
class SWidget;
class UWidget;

enum class ESlateInputDebuggerViewMode : uint8
{
	Slate,
	UMG,
	Mixed
};

enum class ESlateInputReplyState : uint8
{
	Unhandled,
	Handled,
	NoReply
};

enum class ESlateInputReplyEffectType : uint8
{
	CaptureMouse,
	ReleaseMouseCapture,
	DetectDrag,
	BeginDragDrop,
	EndDragDrop,
	SetUserFocus,
	ClearUserFocus,
	UseHighPrecisionMouse,
	LockMouseToWidget,
	ReleaseMouseLock,
	SetMousePos,
	Navigation
};

struct FSlateInputWidgetInfo
{
	TWeakPtr<SWidget> Widget;
	const SWidget* WidgetAddress = nullptr;
	FString WidgetType;
	FString WidgetTag;
	FString WidgetAddressText;
	bool bEnabled = false;
	bool bVisible = false;
	bool bFocusable = false;
	bool bInteractable = false;

	TWeakObjectPtr<UWidget> UMGWidget;
	FString UMGName;
	FString UMGClass;
	bool bExactUMGMatch = false;

	bool IsValid() const
	{
		return WidgetAddress != nullptr || UMGWidget.IsValid();
	}

	FString GetSlateLabel() const;
	FString GetUMGLabel() const;
	FString GetMixedLabel() const;
};

struct FSlateInputReplyEffect
{
	ESlateInputReplyEffectType Type = ESlateInputReplyEffectType::CaptureMouse;
	FString Summary;
	FSlateInputWidgetInfo TargetWidget;
	FString Extra;
};

struct FSlateInputRouteStep
{
	FSlateInputWidgetInfo Handler;
	ESlateInputReplyState ReplyState = ESlateInputReplyState::Unhandled;
	TArray<FSlateInputReplyEffect> Effects;

	FString GetSummary() const;
};

struct FSlateInputRouteSegment
{
	FString EventName;
	FName RoutingType;
	TArray<FSlateInputRouteStep> Steps;
};

struct FSlateInputPreProcessorStep
{
	FString Name;
	bool bHandled = false;
};

struct FSlateInputTraceFrame : public TSharedFromThis<FSlateInputTraceFrame>
{
	uint64 Id = 0;
	double StartTimeSeconds = 0.0;
	double LastUpdateTimeSeconds = 0.0;
	FString EventName;
	FString InputSummary;
	FString RouteReason;
	FString ContinuousReason;
	TArray<FSlateInputWidgetInfo> EventPath;
	TArray<FSlateInputPreProcessorStep> PreProcessors;
	TArray<FSlateInputRouteSegment> Segments;
	TArray<FSlateInputReplyEffect> FrameEffects;
	FSlateInputWidgetInfo HandledBy;
	FSlateInputWidgetInfo RouteOwner;
	FSlateInputWidgetInfo ContinuousOwner;
	int32 AggregatedCount = 1;
	bool bIgnored = false;
	bool bHighFrequency = false;

	FString GetTitle() const;
	FString ToDetailString() const;
};

struct FSlateInputTreeItem : public TSharedFromThis<FSlateInputTreeItem>
{
	FSlateInputWidgetInfo Widget;
	FString Label;
	bool bUMGGroup = false;
	int32 OwnedSlateCount = 0;
	TArray<TSharedPtr<FSlateInputTreeItem>> Children;

	FString GetDisplayLabel(ESlateInputDebuggerViewMode ViewMode) const;
};

FString LexToString(ESlateInputReplyState State);
FString SlateInputDebuggerEventToString(ESlateDebuggingInputEvent InputEventType);
