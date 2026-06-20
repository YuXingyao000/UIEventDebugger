// Copyright (c) 2026
// Licensed under the MIT License.

#pragma once

#include "CoreMinimal.h"
#include "Input/Reply.h"
#include "SlateInputDebuggerTypes.h"

class FDragDropOperation;
class FWidgetPath;
class SWidget;
class UWidget;

class FSlateInputWidgetResolver
{
public:
	FSlateInputWidgetInfo MakeSlateWidgetInfo(const TSharedPtr<SWidget>& Widget);
	FSlateInputWidgetInfo MakeSlateWidgetInfo(const TSharedPtr<const SWidget>& Widget);
	FSlateInputWidgetInfo MakeSlateWidgetInfo(const SWidget* Widget);
	FSlateInputWidgetInfo MakeWidgetInfo(const TSharedPtr<SWidget>& Widget);
	FSlateInputWidgetInfo MakeWidgetInfo(const TSharedPtr<const SWidget>& Widget);
	FSlateInputWidgetInfo MakeWidgetInfo(const SWidget* Widget);
	FSlateInputWidgetInfo MakeWidgetInfoWithUMGOwner(const SWidget* Widget, UWidget* UMGOwner, bool bExactMatch);

	TArray<FSlateInputWidgetInfo> MakePathInfo(const FWidgetPath* Path);
	TArray<FSlateInputReplyEffect> DescribeReplyEffects(const FReply& Reply);
	FString DescribeDragDropOperation(const TSharedPtr<FDragDropOperation>& Operation) const;

	void RebuildUMGIndex();
	void ClearCache();
	UWidget* FindIndexedUMGOwner(const SWidget* Widget, bool& bOutExactMatch);
	bool IsDescendantOf(const TSharedPtr<SWidget>& Root, const TSharedPtr<SWidget>& Candidate) const;
	bool IsDescendantOf(const SWidget* Root, const SWidget* Candidate) const;

private:
	struct FUMGResolveResult
	{
		TWeakObjectPtr<UWidget> Widget;
		int32 Distance = TNumericLimits<int32>::Max();
		bool bExactMatch = false;
	};

	void EnsureUMGIndexBuilt();
	FUMGResolveResult ResolveUMGOwner(const SWidget* Widget);
	FUMGResolveResult ResolveFromCachedWidgets(const SWidget* Widget);
	FUMGResolveResult ResolveFromWidgetPath(const SWidget* Widget);
	int32 FindDistanceToWidget(const SWidget* Root, const SWidget* Target, int32 Depth, int32 MaxDepth) const;
	void FillUMGInfo(FSlateInputWidgetInfo& Info, const FUMGResolveResult& Result) const;
	void AddEffect(TArray<FSlateInputReplyEffect>& Effects, ESlateInputReplyEffectType Type, const FString& Summary, const TSharedPtr<SWidget>& TargetWidget = TSharedPtr<SWidget>(), const FString& Extra = FString());

private:
	TMap<const SWidget*, FSlateInputWidgetInfo> SlateInfoCache;
	TMap<const SWidget*, FSlateInputWidgetInfo> WidgetInfoCache;
	TMap<const SWidget*, FUMGResolveResult> UMGOwnerCache;
	TMap<const SWidget*, TWeakObjectPtr<UWidget>> ExactUMGOwnerIndex;
	bool bUMGIndexBuilt = false;
};
