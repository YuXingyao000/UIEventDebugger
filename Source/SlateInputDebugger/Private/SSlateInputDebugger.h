// Copyright (c) 2026
// Licensed under the MIT License.

#pragma once

#include "CoreMinimal.h"
#include "SlateInputDebuggerTypes.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/Views/ITableRow.h"
#include "Widgets/Views/STableViewBase.h"

class FSlateInputTraceRecorder;
class SMultiLineEditableTextBox;
template <typename ItemType> class SListView;
template <typename ItemType> class STreeView;

class SSlateInputDebugger : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SSlateInputDebugger) {}
		SLATE_ARGUMENT(TSharedPtr<FSlateInputTraceRecorder>, Recorder)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual ~SSlateInputDebugger() override;
	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;

private:
	TSharedRef<SWidget> BuildToolbar();
	TSharedRef<ITableRow> GenerateTreeRow(TSharedPtr<FSlateInputTreeItem> Item, const TSharedRef<STableViewBase>& OwnerTable);
	void GetTreeChildren(TSharedPtr<FSlateInputTreeItem> Item, TArray<TSharedPtr<FSlateInputTreeItem>>& OutChildren) const;
	TSharedRef<ITableRow> GenerateFrameRow(TSharedPtr<FSlateInputTraceFrame> Frame, const TSharedRef<STableViewBase>& OwnerTable);

	void RefreshTree();
	void RequestTreeRefresh(double DelaySeconds = 0.0);
	void RefreshFrames();
	bool PassesFrameFilters(const TSharedPtr<FSlateInputTraceFrame>& Frame) const;
	bool FrameTouchesSelectedWidget(const TSharedPtr<FSlateInputTraceFrame>& Frame) const;
	void AutoFocusFrame(const TSharedPtr<FSlateInputTraceFrame>& Frame);
	bool TrySelectWidgetInTree(const FSlateInputWidgetInfo& Widget);
	bool FindTreeItemForWidget(const TArray<TSharedPtr<FSlateInputTreeItem>>& Items, const FSlateInputWidgetInfo& Widget, TArray<TSharedPtr<FSlateInputTreeItem>>& OutPath) const;
	void UpdateDetailText();

	FReply SetViewMode(ESlateInputDebuggerViewMode InViewMode);
	FReply ClearEvents();
	void OnTraceUpdated();
	void OnTreeSelectionChanged(TSharedPtr<FSlateInputTreeItem> Item, ESelectInfo::Type SelectInfo);
	void OnFrameSelectionChanged(TSharedPtr<FSlateInputTraceFrame> Frame, ESelectInfo::Type SelectInfo);
	void OnFreezeChanged(ECheckBoxState NewState);
	void OnIgnoreDebuggerChanged(ECheckBoxState NewState);
	void OnHandledOnlyChanged(ECheckBoxState NewState);
	void OnEffectsOnlyChanged(ECheckBoxState NewState);
	void OnPauseHandledChanged(ECheckBoxState NewState);
	void OnPauseEffectsChanged(ECheckBoxState NewState);
	void OnVerboseContinuousChanged(ECheckBoxState NewState);
	void OnAutoFocusHandledChanged(ECheckBoxState NewState);
	void OnAutoFocusContinuousChanged(ECheckBoxState NewState);

	ECheckBoxState IsFrozenChecked() const;
	ECheckBoxState IsIgnoreDebuggerChecked() const;
	ECheckBoxState IsHandledOnlyChecked() const;
	ECheckBoxState IsEffectsOnlyChecked() const;
	ECheckBoxState IsPauseHandledChecked() const;
	ECheckBoxState IsPauseEffectsChecked() const;
	ECheckBoxState IsVerboseContinuousChecked() const;
	ECheckBoxState IsAutoFocusHandledChecked() const;
	ECheckBoxState IsAutoFocusContinuousChecked() const;

private:
	TSharedPtr<FSlateInputTraceRecorder> Recorder;
	TArray<TSharedPtr<FSlateInputTreeItem>> TreeRoots;
	TArray<TSharedPtr<FSlateInputTraceFrame>> FrameItems;
	TSharedPtr<STreeView<TSharedPtr<FSlateInputTreeItem>>> TreeView;
	TSharedPtr<SListView<TSharedPtr<FSlateInputTraceFrame>>> FrameListView;
	TSharedPtr<SMultiLineEditableTextBox> DetailText;
	TSharedPtr<FSlateInputTraceFrame> SelectedFrame;
	TSharedPtr<FSlateInputTreeItem> SelectedTreeItem;
	FSlateInputWidgetInfo PendingFocusWidget;
	ESlateInputDebuggerViewMode ViewMode = ESlateInputDebuggerViewMode::Slate;
	bool bHandledOnly = false;
	bool bEffectsOnly = false;
	bool bAutoFocusHandledWidget = true;
	bool bAutoFocusContinuousOwner = true;
	bool bTreeRefreshPending = false;
	bool bSelectingTreeFromAutoFocus = false;
	double NextTreeRefreshTime = 0.0;
};
