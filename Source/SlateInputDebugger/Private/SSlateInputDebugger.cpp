// Copyright (c) 2026
// Licensed under the MIT License.

#include "SSlateInputDebugger.h"

#include "SlateInputTraceRecorder.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Input/SMultiLineEditableTextBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SSplitter.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Views/SListView.h"
#include "Widgets/Views/STreeView.h"

#define LOCTEXT_NAMESPACE "SlateInputDebugger"

namespace SlateInputDebugger
{
FText BoolLabel(const TCHAR* Label)
{
	return FText::FromString(Label);
}

FString ViewModeName(ESlateInputDebuggerViewMode ViewMode)
{
	switch (ViewMode)
	{
	case ESlateInputDebuggerViewMode::UMG:
		return TEXT("UMG");
	case ESlateInputDebuggerViewMode::Mixed:
		return TEXT("Mixed");
	case ESlateInputDebuggerViewMode::Slate:
	default:
		return TEXT("Slate");
	}
}
}

void SSlateInputDebugger::Construct(const FArguments& InArgs)
{
	Recorder = InArgs._Recorder;

	ChildSlot
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(4.0f)
		[
			BuildToolbar()
		]
		+ SVerticalBox::Slot()
		.FillHeight(1.0f)
		[
			SNew(SSplitter)
			+ SSplitter::Slot()
			.Value(0.36f)
			[
				SNew(SBorder)
				.Padding(4.0f)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot()
					.AutoHeight()
					.Padding(0.0f, 0.0f, 0.0f, 4.0f)
					[
						SNew(STextBlock)
						.Text_Lambda([this]()
						{
							const FString Selection = SelectedTreeItem.IsValid() ? FString::Printf(TEXT(" | Selected: %s"), *SelectedTreeItem->GetDisplayLabel(ViewMode)) : FString();
							return FText::FromString(FString::Printf(TEXT("%s Tree%s"), *SlateInputDebugger::ViewModeName(ViewMode), *Selection));
						})
					]
					+ SVerticalBox::Slot()
					.FillHeight(1.0f)
					[
						SAssignNew(TreeView, STreeView<TSharedPtr<FSlateInputTreeItem>>)
						.TreeItemsSource(&TreeRoots)
						.OnGenerateRow(this, &SSlateInputDebugger::GenerateTreeRow)
						.OnGetChildren(this, &SSlateInputDebugger::GetTreeChildren)
						.OnSelectionChanged(this, &SSlateInputDebugger::OnTreeSelectionChanged)
					]
				]
			]
			+ SSplitter::Slot()
			.Value(0.64f)
			[
				SNew(SSplitter)
				.Orientation(Orient_Vertical)
				+ SSplitter::Slot()
				.Value(0.46f)
				[
					SNew(SBorder)
					.Padding(4.0f)
					[
						SAssignNew(FrameListView, SListView<TSharedPtr<FSlateInputTraceFrame>>)
						.ListItemsSource(&FrameItems)
						.OnGenerateRow(this, &SSlateInputDebugger::GenerateFrameRow)
						.OnSelectionChanged(this, &SSlateInputDebugger::OnFrameSelectionChanged)
					]
				]
				+ SSplitter::Slot()
				.Value(0.54f)
				[
					SNew(SBorder)
					.Padding(4.0f)
					[
						SAssignNew(DetailText, SMultiLineEditableTextBox)
						.IsReadOnly(true)
						.AlwaysShowScrollbars(true)
						.Text(LOCTEXT("NoEventSelected", "Select an input event to inspect route steps, handled widget, and reply effects."))
					]
				]
			]
		]
	];

	if (Recorder.IsValid())
	{
		Recorder->OnTraceUpdated().AddSP(this, &SSlateInputDebugger::OnTraceUpdated);
	}

	RefreshTree();
	RefreshFrames();
}

SSlateInputDebugger::~SSlateInputDebugger()
{
	if (Recorder.IsValid())
	{
		Recorder->OnTraceUpdated().RemoveAll(this);
	}
}

void SSlateInputDebugger::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);

	if (!bTreeRefreshPending || FPlatformTime::Seconds() < NextTreeRefreshTime)
	{
		return;
	}

	if (Recorder.IsValid() && Recorder->IsFrozen())
	{
		return;
	}

	RefreshTree();
}

TSharedRef<SWidget> SSlateInputDebugger::BuildToolbar()
{
	return SNew(SHorizontalBox)
		+ SHorizontalBox::Slot()
		.AutoWidth()
		.Padding(2.0f)
		[
			SNew(SButton)
			.Text(LOCTEXT("SlateView", "Slate"))
			.OnClicked(this, &SSlateInputDebugger::SetViewMode, ESlateInputDebuggerViewMode::Slate)
		]
		+ SHorizontalBox::Slot()
		.AutoWidth()
		.Padding(2.0f)
		[
			SNew(SButton)
			.Text(LOCTEXT("UMGView", "UMG"))
			.OnClicked(this, &SSlateInputDebugger::SetViewMode, ESlateInputDebuggerViewMode::UMG)
		]
		+ SHorizontalBox::Slot()
		.AutoWidth()
		.Padding(12.0f, 2.0f, 2.0f, 2.0f)
		[
			SNew(SButton)
			.Text(LOCTEXT("Clear", "Clear"))
			.OnClicked(this, &SSlateInputDebugger::ClearEvents)
		]
		+ SHorizontalBox::Slot()
		.AutoWidth()
		.Padding(8.0f, 2.0f)
		[
			SNew(SCheckBox)
			.IsChecked(this, &SSlateInputDebugger::IsFrozenChecked)
			.OnCheckStateChanged(this, &SSlateInputDebugger::OnFreezeChanged)
			[
				SNew(STextBlock).Text(LOCTEXT("Freeze", "Freeze"))
			]
		]
		+ SHorizontalBox::Slot()
		.AutoWidth()
		.Padding(8.0f, 2.0f)
		[
			SNew(SCheckBox)
			.IsChecked(this, &SSlateInputDebugger::IsIgnoreDebuggerChecked)
			.OnCheckStateChanged(this, &SSlateInputDebugger::OnIgnoreDebuggerChanged)
			[
				SNew(STextBlock).Text(LOCTEXT("IgnoreSelf", "Ignore Debugger"))
			]
		]
		+ SHorizontalBox::Slot()
		.AutoWidth()
		.Padding(8.0f, 2.0f)
		[
			SNew(SCheckBox)
			.IsChecked(this, &SSlateInputDebugger::IsHandledOnlyChecked)
			.OnCheckStateChanged(this, &SSlateInputDebugger::OnHandledOnlyChanged)
			[
				SNew(STextBlock).Text(LOCTEXT("HandledOnly", "Handled Only"))
			]
		]
		+ SHorizontalBox::Slot()
		.AutoWidth()
		.Padding(8.0f, 2.0f)
		[
			SNew(SCheckBox)
			.IsChecked(this, &SSlateInputDebugger::IsEffectsOnlyChecked)
			.OnCheckStateChanged(this, &SSlateInputDebugger::OnEffectsOnlyChanged)
			[
				SNew(STextBlock).Text(LOCTEXT("EffectsOnly", "Effects Only"))
			]
		]
		+ SHorizontalBox::Slot()
		.AutoWidth()
		.Padding(8.0f, 2.0f)
		[
			SNew(SCheckBox)
			.IsChecked(this, &SSlateInputDebugger::IsPauseHandledChecked)
			.OnCheckStateChanged(this, &SSlateInputDebugger::OnPauseHandledChanged)
			[
				SNew(STextBlock).Text(LOCTEXT("PauseHandled", "Pause on Handled"))
			]
		]
		+ SHorizontalBox::Slot()
		.AutoWidth()
		.Padding(8.0f, 2.0f)
		[
			SNew(SCheckBox)
			.IsChecked(this, &SSlateInputDebugger::IsPauseEffectsChecked)
			.OnCheckStateChanged(this, &SSlateInputDebugger::OnPauseEffectsChanged)
			[
				SNew(STextBlock).Text(LOCTEXT("PauseEffects", "Pause on Effect"))
			]
		]
		+ SHorizontalBox::Slot()
		.AutoWidth()
		.Padding(8.0f, 2.0f)
		[
			SNew(SCheckBox)
			.IsChecked(this, &SSlateInputDebugger::IsVerboseContinuousChecked)
			.OnCheckStateChanged(this, &SSlateInputDebugger::OnVerboseContinuousChanged)
			[
				SNew(STextBlock).Text(LOCTEXT("VerboseContinuous", "Verbose Continuous"))
			]
		]
		+ SHorizontalBox::Slot()
		.AutoWidth()
		.Padding(8.0f, 2.0f)
		[
			SNew(SCheckBox)
			.IsChecked(this, &SSlateInputDebugger::IsAutoFocusHandledChecked)
			.OnCheckStateChanged(this, &SSlateInputDebugger::OnAutoFocusHandledChanged)
			[
				SNew(STextBlock).Text(LOCTEXT("AutoFocusHandled", "Auto Focus Handled"))
			]
		]
		+ SHorizontalBox::Slot()
		.AutoWidth()
		.Padding(8.0f, 2.0f)
		[
			SNew(SCheckBox)
			.IsChecked(this, &SSlateInputDebugger::IsAutoFocusContinuousChecked)
			.OnCheckStateChanged(this, &SSlateInputDebugger::OnAutoFocusContinuousChanged)
			[
				SNew(STextBlock).Text(LOCTEXT("AutoFocusContinuous", "Auto Focus Continuous"))
			]
		];
}

TSharedRef<ITableRow> SSlateInputDebugger::GenerateTreeRow(TSharedPtr<FSlateInputTreeItem> Item, const TSharedRef<STableViewBase>& OwnerTable)
{
	return SNew(STableRow<TSharedPtr<FSlateInputTreeItem>>, OwnerTable)
		[
			SNew(STextBlock)
			.Text(FText::FromString(Item.IsValid() ? Item->GetDisplayLabel(ViewMode) : TEXT("<invalid>")))
		];
}

void SSlateInputDebugger::GetTreeChildren(TSharedPtr<FSlateInputTreeItem> Item, TArray<TSharedPtr<FSlateInputTreeItem>>& OutChildren) const
{
	if (Item.IsValid())
	{
		OutChildren.Append(Item->Children);
	}
}

TSharedRef<ITableRow> SSlateInputDebugger::GenerateFrameRow(TSharedPtr<FSlateInputTraceFrame> Frame, const TSharedRef<STableViewBase>& OwnerTable)
{
	return SNew(STableRow<TSharedPtr<FSlateInputTraceFrame>>, OwnerTable)
		[
			SNew(STextBlock)
			.Text(FText::FromString(Frame.IsValid() ? Frame->GetTitle() : TEXT("<invalid>")))
		];
}

void SSlateInputDebugger::RefreshTree()
{
	bTreeRefreshPending = false;
	TreeRoots.Reset();
	if (Recorder.IsValid())
	{
		TreeRoots = Recorder->BuildWidgetTree(ViewMode);
	}

	if (TreeView.IsValid())
	{
		TreeView->RequestTreeRefresh();
	}

	if (PendingFocusWidget.IsValid() && TrySelectWidgetInTree(PendingFocusWidget))
	{
		PendingFocusWidget = FSlateInputWidgetInfo();
	}
}

void SSlateInputDebugger::RequestTreeRefresh(double DelaySeconds)
{
	bTreeRefreshPending = true;
	NextTreeRefreshTime = FPlatformTime::Seconds() + DelaySeconds;
}

void SSlateInputDebugger::RefreshFrames()
{
	FrameItems.Reset();
	if (Recorder.IsValid())
	{
		for (TSharedPtr<FSlateInputTraceFrame> Frame : Recorder->GetFramesSnapshot())
		{
			if (PassesFrameFilters(Frame))
			{
				FrameItems.Add(Frame);
			}
		}
	}

	if (FrameListView.IsValid())
	{
		FrameListView->RequestListRefresh();
		if (!FrameItems.IsEmpty())
		{
			FrameListView->RequestScrollIntoView(FrameItems.Last());
		}
	}

	UpdateDetailText();
}

bool SSlateInputDebugger::PassesFrameFilters(const TSharedPtr<FSlateInputTraceFrame>& Frame) const
{
	if (!Frame.IsValid())
	{
		return false;
	}

	if (bHandledOnly && !Frame->HandledBy.IsValid())
	{
		return false;
	}

	if (bEffectsOnly && Frame->FrameEffects.IsEmpty())
	{
		return false;
	}

	return true;
}

bool SSlateInputDebugger::FrameTouchesSelectedWidget(const TSharedPtr<FSlateInputTraceFrame>& Frame) const
{
	if (!Frame.IsValid() || !SelectedTreeItem.IsValid())
	{
		return true;
	}

	const SWidget* SelectedSlate = SelectedTreeItem->Widget.WidgetAddress;
	UWidget* SelectedUMG = SelectedTreeItem->Widget.UMGWidget.Get();

	auto Matches = [SelectedSlate, SelectedUMG](const FSlateInputWidgetInfo& Info)
	{
		const bool bSlateMatches = SelectedSlate && Info.WidgetAddress == SelectedSlate;
		const bool bUMGMatches = SelectedUMG && Info.UMGWidget.Get() == SelectedUMG;
		return bSlateMatches || bUMGMatches;
	};

	if (Matches(Frame->HandledBy))
	{
		return true;
	}

	for (const FSlateInputWidgetInfo& PathWidget : Frame->EventPath)
	{
		if (Matches(PathWidget))
		{
			return true;
		}
	}

	for (const FSlateInputRouteSegment& Segment : Frame->Segments)
	{
		for (const FSlateInputRouteStep& Step : Segment.Steps)
		{
			if (Matches(Step.Handler))
			{
				return true;
			}
			for (const FSlateInputReplyEffect& Effect : Step.Effects)
			{
				if (Matches(Effect.TargetWidget))
				{
					return true;
				}
			}
		}
	}

	return false;
}

void SSlateInputDebugger::AutoFocusFrame(const TSharedPtr<FSlateInputTraceFrame>& Frame)
{
	if (!Frame.IsValid())
	{
		return;
	}

	const FSlateInputWidgetInfo* Target = nullptr;
	if (bAutoFocusContinuousOwner && Frame->ContinuousOwner.IsValid())
	{
		Target = &Frame->ContinuousOwner;
	}
	else if (bAutoFocusHandledWidget && !Frame->bHighFrequency && Frame->HandledBy.IsValid())
	{
		Target = &Frame->HandledBy;
	}

	if (!Target || !Target->IsValid())
	{
		return;
	}

	PendingFocusWidget = *Target;
	if (TrySelectWidgetInTree(*Target))
	{
		PendingFocusWidget = FSlateInputWidgetInfo();
		return;
	}

	if (!Frame->bHighFrequency)
	{
		RequestTreeRefresh(0.35);
	}
}

bool SSlateInputDebugger::TrySelectWidgetInTree(const FSlateInputWidgetInfo& Widget)
{
	if (!TreeView.IsValid() || !Widget.IsValid())
	{
		return false;
	}

	TArray<TSharedPtr<FSlateInputTreeItem>> Path;
	if (!FindTreeItemForWidget(TreeRoots, Widget, Path) || Path.IsEmpty())
	{
		return false;
	}

	for (int32 Index = 0; Index < Path.Num() - 1; ++Index)
	{
		TreeView->SetItemExpansion(Path[Index], true);
	}

	TSharedPtr<FSlateInputTreeItem> Target = Path.Last();
	bSelectingTreeFromAutoFocus = true;
	TreeView->SetSelection(Target, ESelectInfo::Direct);
	TreeView->RequestScrollIntoView(Target);
	bSelectingTreeFromAutoFocus = false;
	SelectedTreeItem = Target;
	return true;
}

bool SSlateInputDebugger::FindTreeItemForWidget(const TArray<TSharedPtr<FSlateInputTreeItem>>& Items, const FSlateInputWidgetInfo& Widget, TArray<TSharedPtr<FSlateInputTreeItem>>& OutPath) const
{
	for (const TSharedPtr<FSlateInputTreeItem>& Item : Items)
	{
		if (!Item.IsValid())
		{
			continue;
		}

		const bool bSlateMatches = Widget.WidgetAddress && Item->Widget.WidgetAddress == Widget.WidgetAddress;
		const bool bUMGMatches = Widget.UMGWidget.IsValid() && Item->Widget.UMGWidget == Widget.UMGWidget;
		if ((ViewMode == ESlateInputDebuggerViewMode::UMG && bUMGMatches) || (ViewMode == ESlateInputDebuggerViewMode::Slate && bSlateMatches) || bSlateMatches || bUMGMatches)
		{
			OutPath.Add(Item);
			return true;
		}

		OutPath.Add(Item);
		if (FindTreeItemForWidget(Item->Children, Widget, OutPath))
		{
			return true;
		}
		OutPath.Pop();
	}

	return false;
}

void SSlateInputDebugger::UpdateDetailText()
{
	if (!DetailText.IsValid())
	{
		return;
	}

	if (SelectedFrame.IsValid())
	{
		DetailText->SetText(FText::FromString(SelectedFrame->ToDetailString()));
	}
	else
	{
		DetailText->SetText(LOCTEXT("NoEventSelectedDetail", "Select an input event to inspect route steps, handled widget, and reply effects."));
	}
}

FReply SSlateInputDebugger::SetViewMode(ESlateInputDebuggerViewMode InViewMode)
{
	ViewMode = InViewMode;
	SelectedTreeItem.Reset();
	RefreshTree();
	RefreshFrames();
	return FReply::Handled();
}

FReply SSlateInputDebugger::ClearEvents()
{
	if (Recorder.IsValid())
	{
		Recorder->Clear();
	}
	SelectedFrame.Reset();
	SelectedTreeItem.Reset();
	PendingFocusWidget = FSlateInputWidgetInfo();
	RefreshFrames();
	RequestTreeRefresh(0.0);
	return FReply::Handled();
}

void SSlateInputDebugger::OnTraceUpdated()
{
	RefreshFrames();
	if (Recorder.IsValid())
	{
		AutoFocusFrame(Recorder->GetLatestFrame());
	}
}

void SSlateInputDebugger::OnTreeSelectionChanged(TSharedPtr<FSlateInputTreeItem> Item, ESelectInfo::Type SelectInfo)
{
	SelectedTreeItem = Item;
}

void SSlateInputDebugger::OnFrameSelectionChanged(TSharedPtr<FSlateInputTraceFrame> Frame, ESelectInfo::Type SelectInfo)
{
	SelectedFrame = Frame;
	UpdateDetailText();
}

void SSlateInputDebugger::OnFreezeChanged(ECheckBoxState NewState)
{
	if (Recorder.IsValid())
	{
		Recorder->SetFrozen(NewState == ECheckBoxState::Checked);
	}
}

void SSlateInputDebugger::OnIgnoreDebuggerChanged(ECheckBoxState NewState)
{
	if (Recorder.IsValid())
	{
		Recorder->SetIgnoreDebuggerEvents(NewState == ECheckBoxState::Checked);
	}
}

void SSlateInputDebugger::OnHandledOnlyChanged(ECheckBoxState NewState)
{
	bHandledOnly = NewState == ECheckBoxState::Checked;
	RefreshFrames();
}

void SSlateInputDebugger::OnEffectsOnlyChanged(ECheckBoxState NewState)
{
	bEffectsOnly = NewState == ECheckBoxState::Checked;
	RefreshFrames();
}

void SSlateInputDebugger::OnPauseHandledChanged(ECheckBoxState NewState)
{
	if (Recorder.IsValid())
	{
		Recorder->SetPauseOnHandled(NewState == ECheckBoxState::Checked);
	}
}

void SSlateInputDebugger::OnPauseEffectsChanged(ECheckBoxState NewState)
{
	if (Recorder.IsValid())
	{
		Recorder->SetPauseOnReplyEffect(NewState == ECheckBoxState::Checked);
	}
}

void SSlateInputDebugger::OnVerboseContinuousChanged(ECheckBoxState NewState)
{
	if (Recorder.IsValid())
	{
		Recorder->SetVerboseContinuousEvents(NewState == ECheckBoxState::Checked);
	}
}

void SSlateInputDebugger::OnAutoFocusHandledChanged(ECheckBoxState NewState)
{
	bAutoFocusHandledWidget = NewState == ECheckBoxState::Checked;
}

void SSlateInputDebugger::OnAutoFocusContinuousChanged(ECheckBoxState NewState)
{
	bAutoFocusContinuousOwner = NewState == ECheckBoxState::Checked;
}

ECheckBoxState SSlateInputDebugger::IsFrozenChecked() const
{
	return Recorder.IsValid() && Recorder->IsFrozen() ? ECheckBoxState::Checked : ECheckBoxState::Unchecked;
}

ECheckBoxState SSlateInputDebugger::IsIgnoreDebuggerChecked() const
{
	return Recorder.IsValid() && Recorder->ShouldIgnoreDebuggerEvents() ? ECheckBoxState::Checked : ECheckBoxState::Unchecked;
}

ECheckBoxState SSlateInputDebugger::IsHandledOnlyChecked() const
{
	return bHandledOnly ? ECheckBoxState::Checked : ECheckBoxState::Unchecked;
}

ECheckBoxState SSlateInputDebugger::IsEffectsOnlyChecked() const
{
	return bEffectsOnly ? ECheckBoxState::Checked : ECheckBoxState::Unchecked;
}

ECheckBoxState SSlateInputDebugger::IsPauseHandledChecked() const
{
	return Recorder.IsValid() && Recorder->ShouldPauseOnHandled() ? ECheckBoxState::Checked : ECheckBoxState::Unchecked;
}

ECheckBoxState SSlateInputDebugger::IsPauseEffectsChecked() const
{
	return Recorder.IsValid() && Recorder->ShouldPauseOnReplyEffect() ? ECheckBoxState::Checked : ECheckBoxState::Unchecked;
}

ECheckBoxState SSlateInputDebugger::IsVerboseContinuousChecked() const
{
	return Recorder.IsValid() && Recorder->ShouldVerboseContinuousEvents() ? ECheckBoxState::Checked : ECheckBoxState::Unchecked;
}

ECheckBoxState SSlateInputDebugger::IsAutoFocusHandledChecked() const
{
	return bAutoFocusHandledWidget ? ECheckBoxState::Checked : ECheckBoxState::Unchecked;
}

ECheckBoxState SSlateInputDebugger::IsAutoFocusContinuousChecked() const
{
	return bAutoFocusContinuousOwner ? ECheckBoxState::Checked : ECheckBoxState::Unchecked;
}

#undef LOCTEXT_NAMESPACE
