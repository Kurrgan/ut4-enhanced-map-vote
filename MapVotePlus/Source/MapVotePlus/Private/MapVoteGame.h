// Access to UT game objects without UT or Engine headers: CoreUObject reflection for data, and the game's own
// exported functions (found by their decorated names) for calls. No game class layout or vtable order is compiled
// in. Background: docs/plugin-workflow.md in the library repo.
#pragma once

#include "CoreMinimal.h"
#include "UObject/UObjectIterator.h"
#include "UObject/UnrealType.h"
#include "UObject/Package.h"
#include "Templates/SharedPointer.h"

class SWidget;

namespace MapVoteGame
{
	UClass* FindNativeClass(const TCHAR* Name);
	UObject* FindLiveInstance(UClass* Class);
	FString ReadString(UObject* Obj, const TCHAR* Prop);
	int32 ReadInt(UObject* Obj, const TCHAR* Prop);
	FName ReadName(UObject* Obj, const TCHAR* Prop);
	UObject* ReadObject(UObject* Obj, const TCHAR* Prop);
	TArray<UObject*> ReadObjectArray(UObject* Obj, const TCHAR* Prop);

	// The game's exported functions. ResolveExports() must succeed before any of these is called.
	bool ResolveExports();
	void ClientHideMapVote(UObject* PlayerController);
	void OpenMapVote(UObject* LocalPlayer, UObject* GameState);
	void RegisterVote(UObject* PlayerState, UObject* MapInfo);
	void AddViewportWidgetContent(UObject* GameViewportClient, TSharedRef<SWidget> Widget, int32 ZOrder);
	void RemoveViewportWidgetContent(UObject* GameViewportClient, TSharedRef<SWidget> Widget);

	// Compares the compiled size of every Slate struct we hand to the engine with the size the running game reports
	// through reflection. A mismatch means our headers differ from build 3525360: the caller must not open our UI.
	bool CheckStructSizes();
}
