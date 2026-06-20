// Copyright (c) 2026
// Licensed under the MIT License.

#include "SlateInputDebuggerModule.h"

#include "SSlateInputDebugger.h"
#include "SlateInputTraceRecorder.h"
#include "Framework/Docking/TabManager.h"
#include "ToolMenus.h"
#include "Widgets/Docking/SDockTab.h"

#define LOCTEXT_NAMESPACE "SlateInputDebuggerModule"

namespace SlateInputDebugger
{
static const FName TabName(TEXT("SlateInputDebugger"));
}

void FSlateInputDebuggerModule::StartupModule()
{
	Recorder = MakeShared<FSlateInputTraceRecorder>();
	Recorder->Start();

	FGlobalTabmanager::Get()->RegisterNomadTabSpawner(SlateInputDebugger::TabName, FOnSpawnTab::CreateRaw(this, &FSlateInputDebuggerModule::SpawnDebuggerTab))
		.SetDisplayName(LOCTEXT("TabTitle", "Slate Input Debugger"))
		.SetTooltipText(LOCTEXT("TabTooltip", "Trace Slate and UMG input routing."));

	UToolMenus::RegisterStartupCallback(FSimpleMulticastDelegate::FDelegate::CreateRaw(this, &FSlateInputDebuggerModule::RegisterMenus));
}

void FSlateInputDebuggerModule::ShutdownModule()
{
	UToolMenus::UnRegisterStartupCallback(this);
	UToolMenus::UnregisterOwner(this);

	FGlobalTabmanager::Get()->UnregisterNomadTabSpawner(SlateInputDebugger::TabName);

	if (Recorder.IsValid())
	{
		Recorder->Stop();
		Recorder.Reset();
	}
}

void FSlateInputDebuggerModule::RegisterMenus()
{
	FToolMenuOwnerScoped OwnerScoped(this);

	UToolMenu* Menu = UToolMenus::Get()->ExtendMenu("LevelEditor.MainMenu.Window");
	FToolMenuSection& Section = Menu->FindOrAddSection("DeveloperTools");
	Section.AddMenuEntry(
		"SlateInputDebugger",
		LOCTEXT("MenuEntry", "Slate Input Debugger"),
		LOCTEXT("MenuEntryTooltip", "Open the Slate Input Debugger."),
		FSlateIcon(),
		FUIAction(FExecuteAction::CreateRaw(this, &FSlateInputDebuggerModule::OpenDebuggerTab))
	);
}

void FSlateInputDebuggerModule::OpenDebuggerTab()
{
	FGlobalTabmanager::Get()->TryInvokeTab(SlateInputDebugger::TabName);
}

TSharedRef<SDockTab> FSlateInputDebuggerModule::SpawnDebuggerTab(const FSpawnTabArgs& Args)
{
	TSharedRef<SSlateInputDebugger> DebuggerWidget = SNew(SSlateInputDebugger)
		.Recorder(Recorder);

	if (Recorder.IsValid())
	{
		Recorder->SetDebuggerRoot(DebuggerWidget);
	}

	return SNew(SDockTab)
		.TabRole(ETabRole::NomadTab)
		[
			DebuggerWidget
		];
}

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(FSlateInputDebuggerModule, SlateInputDebugger)
