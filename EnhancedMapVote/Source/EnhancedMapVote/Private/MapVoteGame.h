// Access to UT game objects without UT or Engine headers: CoreUObject reflection for data, and the game's own
// exported functions (found by their decorated names) for calls. No game class layout or vtable order is compiled
// in. Background: docs/plugin-workflow.md in the library repo.
#pragma once

#include "CoreMinimal.h"
#include "UObject/UObjectIterator.h"
#include "UObject/UnrealType.h"
#include "UObject/Package.h"
#include "UObject/WeakObjectPtr.h"
#include "Templates/SharedPointer.h"
#include "ChatTypes.h"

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
	bool ReadBool(UObject* Obj, const TCHAR* Prop);
	uint8 ReadByte(UObject* Obj, const TCHAR* Prop);  // 255 when missing
	bool HasProperty(UClass* Class, const TCHAR* Prop);

	// The running match, as the local player's screen shows it.
	struct FLiveMatch
	{
		UObject* LocalPlayer = nullptr;
		UObject* GameState = nullptr;    // the UTGameState of the world on screen; stays the live match during a replay
		UObject* Controller = nullptr;   // the player's controller in that world; null until one has been seen
		UObject* PlayerState = nullptr;  // that controller's
	};

	// Reads the live match from the local player: ViewportClient -> World -> GameState. An instant replay runs in a
	// second world with its own game state, which is why the match is never searched for. The local player itself is
	// searched for only when we have none, at most once a second.
	class FMatchFinder
	{
	public:
		FLiveMatch Find();

	private:
		UObject* FindLocalPlayer();

		TWeakObjectPtr<UObject> LocalPlayer;
		TWeakObjectPtr<UObject> LastController;  // the last controller seen inside the live world
		double LastScan = -1000.0;
		int32 Scans = 0;
		int32 ControllerSource = -1;  // for the log: 0 none, 1 the player's current one, 2 the last good one
	};

	// Whether the running game has every property FMatchFinder reads. Call once the UT classes exist.
	bool CheckMatchProperties();

	// TEMPORARY (until the hub test of the replay fix): logs how many game state objects exist and whether the first
	// one, which the old code used, is the live one.
	void LogGameStateCopies(UObject* LiveGameState);

	// Chat. Resolved apart from the vote exports: if any is missing only the chat panel is off.
	// ResolveChatExports() must succeed before the other three are called.
	bool ResolveChatExports();
	FDelegateHandle RegisterChat(UObject* LocalPlayer, const FChatArchiveDelegate& Delegate);
	void RemoveChat(UObject* LocalPlayer, FDelegateHandle Handle);
	// Calls a UFunction of an actor that takes exactly one string (the player controller's Say and TeamSay).
	bool CallStringFunction(UObject* Actor, const TCHAR* Function, const FString& Value);

	// The game's exported functions. ResolveExports() must succeed before any of these is called.
	bool ResolveExports();
	void OpenMapVote(UObject* LocalPlayer, UObject* GameState);
	void RegisterVote(UObject* PlayerState, UObject* MapInfo);
	// These two are UUTGameViewportClient's: the object passed must be one (IsUTViewport).
	void AddViewportWidgetContent(UObject* GameViewportClient, TSharedRef<SWidget> Widget, int32 ZOrder);
	void RemoveViewportWidgetContent(UObject* GameViewportClient, TSharedRef<SWidget> Widget);
	bool IsUTViewport(UObject* Object);
	// Whether the viewport's console is open. False if the game's function for it was not found.
	bool IsConsoleOpen(UObject* GameViewportClient);

	// Compares the compiled size of every Slate struct we hand to the engine with the size the running game reports
	// through reflection. A mismatch means our headers differ from build 3525360: the caller must not open our UI.
	bool CheckStructSizes();
}
