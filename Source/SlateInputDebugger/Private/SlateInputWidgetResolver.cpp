// Copyright (c) 2026
// Licensed under the MIT License.

#include "SlateInputWidgetResolver.h"

#include "Blueprint/DragDropOperation.h"
#include "Blueprint/UserWidget.h"
#include "Components/Widget.h"
#include "Debugging/SlateDebugging.h"
#include "Framework/Application/SlateApplication.h"
#include "Input/DragAndDrop.h"
#include "Layout/Children.h"
#include "Layout/Visibility.h"
#include "Slate/SObjectWidget.h"
#include "Slate/UMGDragDropOp.h"
#include "UObject/UObjectIterator.h"
#include "Widgets/SWidget.h"

namespace SlateInputDebugger
{
FString PointerAddressToString(const void* Ptr)
{
	return FString::Printf(TEXT("0x%p"), Ptr);
}

bool IsUsableWidgetObject(const UWidget* Widget)
{
	return Widget && !Widget->HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject);
}

FString NavigationSummary(const FReply& Reply)
{
	const EUINavigation NavigationType = Reply.GetNavigationType();
	const bool bHasNavigationType = NavigationType != EUINavigation::Invalid;
	const bool bHasNavigationDestination = Reply.GetNavigationDestination().IsValid();
	if (!bHasNavigationType && !bHasNavigationDestination)
	{
		return FString();
	}

	const UEnum* NavigationEnum = StaticEnum<EUINavigation>();
	const FString NavigationName = NavigationEnum ? NavigationEnum->GetNameStringByValue(static_cast<int64>(NavigationType)) : FString::Printf(TEXT("%d"), static_cast<int32>(NavigationType));
	return bHasNavigationDestination
		? FString::Printf(TEXT("Navigation -> %s"), *PointerAddressToString(Reply.GetNavigationDestination().Get()))
		: FString::Printf(TEXT("Navigation -> %s"), *NavigationName);
}

FString FocusCauseToString(EFocusCause FocusCause)
{
	if (const UEnum* FocusCauseEnum = StaticEnum<EFocusCause>())
	{
		return FocusCauseEnum->GetNameStringByValue(static_cast<int64>(FocusCause));
	}

	return FString::Printf(TEXT("%d"), static_cast<int32>(FocusCause));
}
}

FSlateInputWidgetInfo FSlateInputWidgetResolver::MakeSlateWidgetInfo(const TSharedPtr<SWidget>& Widget)
{
	return MakeSlateWidgetInfo(Widget.Get());
}

FSlateInputWidgetInfo FSlateInputWidgetResolver::MakeSlateWidgetInfo(const TSharedPtr<const SWidget>& Widget)
{
	return MakeSlateWidgetInfo(const_cast<SWidget*>(Widget.Get()));
}

FSlateInputWidgetInfo FSlateInputWidgetResolver::MakeSlateWidgetInfo(const SWidget* Widget)
{
	if (!Widget)
	{
		return FSlateInputWidgetInfo();
	}

	if (const FSlateInputWidgetInfo* Cached = SlateInfoCache.Find(Widget))
	{
		return *Cached;
	}

	FSlateInputWidgetInfo Info;
	Info.Widget = const_cast<SWidget*>(Widget)->AsShared();
	Info.WidgetAddress = Widget;
	Info.WidgetAddressText = SlateInputDebugger::PointerAddressToString(Widget);
	Info.WidgetType = Widget->GetTypeAsString();
	Info.WidgetTag = Widget->GetTag().IsNone() ? FString() : Widget->GetTag().ToString();
	Info.bEnabled = Widget->IsEnabled();
	Info.bVisible = Widget->GetVisibility().IsVisible();
	Info.bFocusable = Widget->SupportsKeyboardFocus();
	Info.bInteractable = Widget->IsInteractable();

	SlateInfoCache.Add(Widget, Info);
	return Info;
}

FSlateInputWidgetInfo FSlateInputWidgetResolver::MakeWidgetInfo(const TSharedPtr<SWidget>& Widget)
{
	return MakeWidgetInfo(Widget.Get());
}

FSlateInputWidgetInfo FSlateInputWidgetResolver::MakeWidgetInfo(const TSharedPtr<const SWidget>& Widget)
{
	return MakeWidgetInfo(const_cast<SWidget*>(Widget.Get()));
}

FSlateInputWidgetInfo FSlateInputWidgetResolver::MakeWidgetInfo(const SWidget* Widget)
{
	if (!Widget)
	{
		return FSlateInputWidgetInfo();
	}

	if (const FSlateInputWidgetInfo* Cached = WidgetInfoCache.Find(Widget))
	{
		return *Cached;
	}

	FSlateInputWidgetInfo Info = MakeSlateWidgetInfo(Widget);
	const FUMGResolveResult UMGOwner = ResolveUMGOwner(Widget);
	FillUMGInfo(Info, UMGOwner);

	WidgetInfoCache.Add(Widget, Info);
	return Info;
}

FSlateInputWidgetInfo FSlateInputWidgetResolver::MakeWidgetInfoWithUMGOwner(const SWidget* Widget, UWidget* UMGOwner, bool bExactMatch)
{
	FSlateInputWidgetInfo Info = MakeSlateWidgetInfo(Widget);
	if (UMGOwner)
	{
		FUMGResolveResult Result;
		Result.Widget = UMGOwner;
		Result.Distance = bExactMatch ? 0 : 1;
		Result.bExactMatch = bExactMatch;
		FillUMGInfo(Info, Result);
	}
	return Info;
}

TArray<FSlateInputWidgetInfo> FSlateInputWidgetResolver::MakePathInfo(const FWidgetPath* Path)
{
	TArray<FSlateInputWidgetInfo> Result;
	if (!Path)
	{
		return Result;
	}

	Result.Reserve(Path->Widgets.Num());
	EnsureUMGIndexBuilt();
	UWidget* CurrentOwner = nullptr;
	for (int32 Index = 0; Index < Path->Widgets.Num(); ++Index)
	{
		const FArrangedWidget& ArrangedWidget = Path->Widgets[Index];
		bool bExactUMGMatch = false;
		if (UWidget* ExactOwner = FindIndexedUMGOwner(&ArrangedWidget.Widget.Get(), bExactUMGMatch))
		{
			CurrentOwner = ExactOwner;
		}

		Result.Add(CurrentOwner
			? MakeWidgetInfoWithUMGOwner(&ArrangedWidget.Widget.Get(), CurrentOwner, bExactUMGMatch)
			: MakeSlateWidgetInfo(&ArrangedWidget.Widget.Get()));
	}
	return Result;
}

TArray<FSlateInputReplyEffect> FSlateInputWidgetResolver::DescribeReplyEffects(const FReply& Reply)
{
	TArray<FSlateInputReplyEffect> Effects;

	if (TSharedPtr<SWidget> MouseCaptor = Reply.GetMouseCaptor())
	{
		AddEffect(Effects, ESlateInputReplyEffectType::CaptureMouse, TEXT("CaptureMouse"), MouseCaptor);
	}
	if (Reply.ShouldReleaseMouse())
	{
		AddEffect(Effects, ESlateInputReplyEffectType::ReleaseMouseCapture, TEXT("ReleaseMouseCapture"));
	}
	if (TSharedPtr<SWidget> DetectDrag = Reply.GetDetectDragRequest())
	{
		AddEffect(Effects, ESlateInputReplyEffectType::DetectDrag, FString::Printf(TEXT("DetectDrag(%s)"), *Reply.GetDetectDragRequestButton().ToString()), DetectDrag, Reply.GetDetectDragRequestButton().ToString());
	}
	if (TSharedPtr<FDragDropOperation> DragDropContent = Reply.GetDragDropContent())
	{
		AddEffect(Effects, ESlateInputReplyEffectType::BeginDragDrop, FString::Printf(TEXT("BeginDragDrop(%s)"), *DescribeDragDropOperation(DragDropContent)), TSharedPtr<SWidget>(), DescribeDragDropOperation(DragDropContent));
	}
	if (Reply.ShouldEndDragDrop())
	{
		AddEffect(Effects, ESlateInputReplyEffectType::EndDragDrop, TEXT("EndDragDrop"));
	}
	if (Reply.ShouldSetUserFocus())
	{
		AddEffect(Effects, ESlateInputReplyEffectType::SetUserFocus, FString::Printf(TEXT("SetUserFocus(%s)"), *SlateInputDebugger::FocusCauseToString(Reply.GetFocusCause())), Reply.GetUserFocusRecepient());
	}
	if (Reply.ShouldReleaseUserFocus())
	{
		AddEffect(Effects, ESlateInputReplyEffectType::ClearUserFocus, TEXT("ClearUserFocus"));
	}
	if (Reply.ShouldUseHighPrecisionMouse())
	{
		AddEffect(Effects, ESlateInputReplyEffectType::UseHighPrecisionMouse, TEXT("UseHighPrecisionMouse"));
	}
	if (TSharedPtr<SWidget> MouseLockWidget = Reply.GetMouseLockWidget())
	{
		AddEffect(Effects, ESlateInputReplyEffectType::LockMouseToWidget, TEXT("LockMouseToWidget"), MouseLockWidget);
	}
	if (Reply.ShouldReleaseMouseLock())
	{
		AddEffect(Effects, ESlateInputReplyEffectType::ReleaseMouseLock, TEXT("ReleaseMouseLock"));
	}
	if (Reply.GetRequestedMousePos().IsSet())
	{
		const FIntPoint MousePos = Reply.GetRequestedMousePos().GetValue();
		AddEffect(Effects, ESlateInputReplyEffectType::SetMousePos, FString::Printf(TEXT("SetMousePos(%d, %d)"), MousePos.X, MousePos.Y));
	}

	const FString Navigation = SlateInputDebugger::NavigationSummary(Reply);
	if (!Navigation.IsEmpty())
	{
		AddEffect(Effects, ESlateInputReplyEffectType::Navigation, Navigation, Reply.GetNavigationDestination());
	}

	return Effects;
}

FString FSlateInputWidgetResolver::DescribeDragDropOperation(const TSharedPtr<FDragDropOperation>& Operation) const
{
	if (!Operation.IsValid())
	{
		return TEXT("<none>");
	}

	if (Operation->IsOfType<FUMGDragDropOp>())
	{
		const TSharedPtr<FUMGDragDropOp> UMGDragDropOp = StaticCastSharedPtr<FUMGDragDropOp>(Operation);
		if (UDragDropOperation* DragOperation = UMGDragDropOp->GetOperation())
		{
			return FString::Printf(TEXT("UMG %s / %s"), *DragOperation->GetClass()->GetName(), *DragOperation->GetName());
		}
		return TEXT("UMG DragDropOp");
	}

	return FString::Printf(TEXT("SlateOp %s"), *SlateInputDebugger::PointerAddressToString(Operation.Get()));
}

void FSlateInputWidgetResolver::ClearCache()
{
	SlateInfoCache.Reset();
	WidgetInfoCache.Reset();
	UMGOwnerCache.Reset();
	ExactUMGOwnerIndex.Reset();
	bUMGIndexBuilt = false;
}

void FSlateInputWidgetResolver::RebuildUMGIndex()
{
	SlateInfoCache.Reset();
	ExactUMGOwnerIndex.Reset();
	UMGOwnerCache.Reset();
	WidgetInfoCache.Reset();

	for (TObjectIterator<UWidget> It; It; ++It)
	{
		UWidget* UMGWidget = *It;
		if (!SlateInputDebugger::IsUsableWidgetObject(UMGWidget))
		{
			continue;
		}

		TSharedPtr<SWidget> CachedWidget = UMGWidget->GetCachedWidget();
		if (CachedWidget.IsValid())
		{
			ExactUMGOwnerIndex.Add(CachedWidget.Get(), UMGWidget);
		}
	}

	bUMGIndexBuilt = true;
}

UWidget* FSlateInputWidgetResolver::FindIndexedUMGOwner(const SWidget* Widget, bool& bOutExactMatch)
{
	bOutExactMatch = false;
	if (!Widget)
	{
		return nullptr;
	}

	EnsureUMGIndexBuilt();
	if (TWeakObjectPtr<UWidget>* IndexedOwner = ExactUMGOwnerIndex.Find(Widget))
	{
		if (UWidget* Owner = IndexedOwner->Get())
		{
			bOutExactMatch = true;
			return Owner;
		}
	}

	return nullptr;
}

bool FSlateInputWidgetResolver::IsDescendantOf(const TSharedPtr<SWidget>& Root, const TSharedPtr<SWidget>& Candidate) const
{
	return IsDescendantOf(Root.Get(), Candidate.Get());
}

bool FSlateInputWidgetResolver::IsDescendantOf(const SWidget* Root, const SWidget* Candidate) const
{
	if (!Root || !Candidate)
	{
		return false;
	}

	return FindDistanceToWidget(Root, Candidate, 0, 128) != INDEX_NONE;
}

void FSlateInputWidgetResolver::EnsureUMGIndexBuilt()
{
	if (!bUMGIndexBuilt)
	{
		RebuildUMGIndex();
	}
}

FSlateInputWidgetResolver::FUMGResolveResult FSlateInputWidgetResolver::ResolveUMGOwner(const SWidget* Widget)
{
	if (!Widget)
	{
		return FUMGResolveResult();
	}

	if (const FUMGResolveResult* Cached = UMGOwnerCache.Find(Widget))
	{
		return *Cached;
	}

	EnsureUMGIndexBuilt();

	FUMGResolveResult Result;
	bool bExactUMGMatch = false;
	if (UWidget* ExactOwner = FindIndexedUMGOwner(Widget, bExactUMGMatch))
	{
		Result.Widget = ExactOwner;
		Result.Distance = 0;
		Result.bExactMatch = bExactUMGMatch;
		UMGOwnerCache.Add(Widget, Result);
		return Result;
	}

	Result = ResolveFromWidgetPath(Widget);
	if (!Result.Widget.IsValid())
	{
		Result = ResolveFromCachedWidgets(Widget);
	}

	UMGOwnerCache.Add(Widget, Result);
	return Result;
}

FSlateInputWidgetResolver::FUMGResolveResult FSlateInputWidgetResolver::ResolveFromCachedWidgets(const SWidget* Widget)
{
	FUMGResolveResult Best;

	for (TObjectIterator<UWidget> It; It; ++It)
	{
		UWidget* UMGWidget = *It;
		if (!SlateInputDebugger::IsUsableWidgetObject(UMGWidget))
		{
			continue;
		}

		TSharedPtr<SWidget> CachedWidget = UMGWidget->GetCachedWidget();
		if (!CachedWidget.IsValid())
		{
			continue;
		}

		const int32 Distance = FindDistanceToWidget(CachedWidget.Get(), Widget, 0, 64);
		if (Distance != INDEX_NONE && Distance < Best.Distance)
		{
			Best.Widget = UMGWidget;
			Best.Distance = Distance;
			Best.bExactMatch = Distance == 0;
			if (Distance == 0)
			{
				break;
			}
		}
	}

	return Best;
}

FSlateInputWidgetResolver::FUMGResolveResult FSlateInputWidgetResolver::ResolveFromWidgetPath(const SWidget* Widget)
{
	FUMGResolveResult Result;

	if (!Widget || !FSlateApplication::IsInitialized())
	{
		return Result;
	}

	FWidgetPath Path;
	if (!FSlateApplication::Get().GeneratePathToWidgetUnchecked(const_cast<SWidget*>(Widget)->AsShared(), Path, EVisibility::All))
	{
		return Result;
	}

	for (int32 Index = Path.Widgets.Num() - 1; Index >= 0; --Index)
	{
		const TSharedRef<SWidget>& PathWidget = Path.Widgets[Index].Widget;
		bool bExactUMGMatch = false;
		if (UWidget* IndexedOwner = FindIndexedUMGOwner(&PathWidget.Get(), bExactUMGMatch))
		{
			Result.Widget = IndexedOwner;
			Result.Distance = Path.Widgets.Num() - 1 - Index;
			Result.bExactMatch = bExactUMGMatch && &PathWidget.Get() == Widget;
			return Result;
		}

		if (PathWidget->GetTypeAsString() == TEXT("SObjectWidget"))
		{
			if (const SObjectWidget* ObjectWidget = static_cast<const SObjectWidget*>(&PathWidget.Get()))
			{
				if (UUserWidget* UserWidget = ObjectWidget->GetWidgetObject())
				{
					Result.Widget = UserWidget;
					Result.Distance = Path.Widgets.Num() - 1 - Index;
					Result.bExactMatch = &PathWidget.Get() == Widget;
					return Result;
				}
			}
		}
	}

	return Result;
}

int32 FSlateInputWidgetResolver::FindDistanceToWidget(const SWidget* Root, const SWidget* Target, int32 Depth, int32 MaxDepth) const
{
	if (!Root || !Target || Depth > MaxDepth)
	{
		return INDEX_NONE;
	}

	if (Root == Target)
	{
		return Depth;
	}

	FChildren* Children = const_cast<SWidget*>(Root)->Debug_GetChildrenForReflector();
	if (!Children)
	{
		return INDEX_NONE;
	}

	const int32 NumChildren = Children->Num();
	for (int32 Index = 0; Index < NumChildren; ++Index)
	{
		const TSharedRef<SWidget> Child = Children->GetChildAt(Index);
		const int32 ChildDistance = FindDistanceToWidget(&Child.Get(), Target, Depth + 1, MaxDepth);
		if (ChildDistance != INDEX_NONE)
		{
			return ChildDistance;
		}
	}

	return INDEX_NONE;
}

void FSlateInputWidgetResolver::FillUMGInfo(FSlateInputWidgetInfo& Info, const FUMGResolveResult& Result) const
{
	if (UWidget* UMGWidget = Result.Widget.Get())
	{
		Info.UMGWidget = UMGWidget;
		Info.UMGName = UMGWidget->GetName();
		Info.UMGClass = UMGWidget->GetClass() ? UMGWidget->GetClass()->GetName() : TEXT("<NoClass>");
		Info.bExactUMGMatch = Result.bExactMatch;
	}
}

void FSlateInputWidgetResolver::AddEffect(TArray<FSlateInputReplyEffect>& Effects, ESlateInputReplyEffectType Type, const FString& Summary, const TSharedPtr<SWidget>& TargetWidget, const FString& Extra)
{
	FSlateInputReplyEffect& Effect = Effects.AddDefaulted_GetRef();
	Effect.Type = Type;
	Effect.Summary = Summary;
	Effect.TargetWidget = MakeWidgetInfo(TargetWidget);
	Effect.Extra = Extra;

	if (TargetWidget.IsValid())
	{
		Effect.Summary += FString::Printf(TEXT(" -> %s"), *Effect.TargetWidget.GetMixedLabel());
	}
}
