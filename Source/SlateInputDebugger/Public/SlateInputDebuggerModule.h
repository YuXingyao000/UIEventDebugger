// Copyright (c) 2026
// Licensed under the MIT License.

#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"

class FSlateInputTraceRecorder;

class FSlateInputDebuggerModule : public IModuleInterface
{
public:
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;

private:
	void RegisterMenus();
	void OpenDebuggerTab();
	TSharedRef<class SDockTab> SpawnDebuggerTab(const class FSpawnTabArgs& Args);

private:
	TSharedPtr<FSlateInputTraceRecorder> Recorder;
};
