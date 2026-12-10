#include "MapVoteGame.h"
#include "Windows/WindowsHWrapper.h"
#include "Styling/SlateBrush.h"
#include "Styling/SlateColor.h"
#include "Styling/SlateTypes.h"
#include "Fonts/SlateFontInfo.h"
#include "Layout/Margin.h"
#include "Input/Events.h"
#include "InputCoreTypes.h"
#include "Widgets/Layout/SDPIScaler.h"
#include "Widgets/Layout/SScrollBar.h"
#include <new>

DECLARE_LOG_CATEGORY_EXTERN(LogEnhancedMapVote, Log, All);

namespace MapVoteGame
{
	UClass* FindNativeClass(const TCHAR* Name)
	{
		return FindObject<UClass>(ANY_PACKAGE, Name);
	}

	UObject* FindLiveInstance(UClass* Class)
	{
		if (!Class)
		{
			return nullptr;
		}
		for (TObjectIterator<UObject> It; It; ++It)
		{
			UObject* Obj = *It;
			if (Obj->IsA(Class) && !Obj->HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject) && !Obj->IsPendingKill())
			{
				return Obj;
			}
		}
		return nullptr;
	}

	FString ReadString(UObject* Obj, const TCHAR* Prop)
	{
		UStrProperty* P = Obj ? FindField<UStrProperty>(Obj->GetClass(), Prop) : nullptr;
		return P ? P->GetPropertyValue_InContainer(Obj) : FString();
	}

	int32 ReadInt(UObject* Obj, const TCHAR* Prop)
	{
		UIntProperty* P = Obj ? FindField<UIntProperty>(Obj->GetClass(), Prop) : nullptr;
		return P ? P->GetPropertyValue_InContainer(Obj) : -1;
	}

	FName ReadName(UObject* Obj, const TCHAR* Prop)
	{
		UNameProperty* P = Obj ? FindField<UNameProperty>(Obj->GetClass(), Prop) : nullptr;
		return P ? P->GetPropertyValue_InContainer(Obj) : NAME_None;
	}

	UObject* ReadObject(UObject* Obj, const TCHAR* Prop)
	{
		UObjectPropertyBase* P = Obj ? FindField<UObjectPropertyBase>(Obj->GetClass(), Prop) : nullptr;
		return P ? P->GetObjectPropertyValue_InContainer(Obj) : nullptr;
	}

	TArray<UObject*> ReadObjectArray(UObject* Obj, const TCHAR* Prop)
	{
		TArray<UObject*> Out;
		UArrayProperty* ListProp = Obj ? FindField<UArrayProperty>(Obj->GetClass(), Prop) : nullptr;
		UObjectPropertyBase* Inner = ListProp ? Cast<UObjectPropertyBase>(ListProp->Inner) : nullptr;
		if (ListProp && Inner)
		{
			FScriptArrayHelper List(ListProp, ListProp->ContainerPtrToValuePtr<void>(Obj));
			for (int32 i = 0; i < List.Num(); ++i)
			{
				Out.Add(Inner->GetObjectPropertyValue(List.GetRawPtr(i)));
			}
		}
		return Out;
	}

	bool ReadBool(UObject* Obj, const TCHAR* Prop)
	{
		UBoolProperty* P = Obj ? FindField<UBoolProperty>(Obj->GetClass(), Prop) : nullptr;
		return P && P->GetPropertyValue_InContainer(Obj);
	}

	uint8 ReadByte(UObject* Obj, const TCHAR* Prop)
	{
		UByteProperty* P = Obj ? FindField<UByteProperty>(Obj->GetClass(), Prop) : nullptr;
		return P ? P->GetPropertyValue_InContainer(Obj) : 255;
	}

	bool HasProperty(UClass* Class, const TCHAR* Prop)
	{
		return Class && FindField<UProperty>(Class, Prop) != nullptr;
	}

	namespace
	{
		bool IsInside(UObject* Object, UObject* World)
		{
			if (!Object || !World || Object->IsPendingKill())
			{
				return false;
			}
			for (UObject* Outer = Object->GetOuter(); Outer; Outer = Outer->GetOuter())
			{
				if (Outer == World)
				{
					return true;
				}
			}
			return false;
		}
	}

	UObject* FMatchFinder::FindLocalPlayer()
	{
		if (UObject* Player = LocalPlayer.Get())
		{
			return Player;
		}
		const double Now = FPlatformTime::Seconds();
		UClass* Class = Now - LastScan >= 1.0 ? FindNativeClass(TEXT("UTLocalPlayer")) : nullptr;
		if (!Class)
		{
			return nullptr;
		}
		LastScan = Now;
		UObject* Player = FindLiveInstance(Class);
		LocalPlayer = Player;
		++Scans;
		if (Scans <= 20 || Scans % 100 == 0)  // TEMPORARY count: it should stay very low
		{
			UE_LOG(LogEnhancedMapVote, Log, TEXT("temp: local player search %d: %s"), Scans, Player ? TEXT("found") : TEXT("not found"));
		}
		return Player;
	}

	FLiveMatch FMatchFinder::Find()
	{
		FLiveMatch Match;
		Match.LocalPlayer = FindLocalPlayer();
		UObject* World = ReadObject(ReadObject(Match.LocalPlayer, TEXT("ViewportClient")), TEXT("World"));
		UObject* State = ReadObject(World, TEXT("GameState"));
		UClass* StateClass = FindNativeClass(TEXT("UTGameState"));
		if (State && StateClass && State->IsA(StateClass) && !State->IsPendingKill())
		{
			Match.GameState = State;
		}

		// an instant replay briefly gives the local player a controller of the replay world
		UObject* Current = ReadObject(Match.LocalPlayer, TEXT("PlayerController"));
		const bool bCurrentIsLive = IsInside(Current, World);
		if (bCurrentIsLive)
		{
			LastController = Current;
		}
		UObject* Kept = LastController.Get();
		Match.Controller = IsInside(Kept, World) ? Kept : nullptr;
		Match.PlayerState = ReadObject(Match.Controller, TEXT("PlayerState"));

		const int32 Source = !Match.Controller ? 0 : bCurrentIsLive ? 1 : 2;
		if (World && Source != ControllerSource)  // TEMPORARY log
		{
			ControllerSource = Source;
			UE_LOG(LogEnhancedMapVote, Log, TEXT("temp: player controller: %s"),
				Source == 0 ? TEXT("none in the live world") : Source == 1 ? TEXT("current") : TEXT("last good one (the current one is elsewhere)"));
		}
		return Match;
	}

	bool CheckMatchProperties()
	{
		struct FField { const TCHAR* Class; const TCHAR* Property; };
		const FField Fields[] = {
			{ TEXT("LocalPlayer"), TEXT("ViewportClient") },
			{ TEXT("GameViewportClient"), TEXT("World") },
			{ TEXT("World"), TEXT("GameState") },
			{ TEXT("Player"), TEXT("PlayerController") },
			{ TEXT("Controller"), TEXT("PlayerState") },
		};
		int32 Found = 0;
		for (const FField& F : Fields)
		{
			if (HasProperty(FindNativeClass(F.Class), F.Property))
			{
				++Found;
			}
			else
			{
				UE_LOG(LogEnhancedMapVote, Warning, TEXT("match: field %s.%s not found"), F.Class, F.Property);
			}
		}
		UE_LOG(LogEnhancedMapVote, Log, TEXT("match fields: %d of %d found"), Found, (int32)ARRAY_COUNT(Fields));
		return Found == (int32)ARRAY_COUNT(Fields);
	}

	void LogGameStateCopies(UObject* LiveGameState)
	{
		UClass* Class = FindNativeClass(TEXT("UTGameState"));
		if (!Class)
		{
			return;
		}
		int32 Count = 0;
		UObject* First = nullptr;
		for (TObjectIterator<UObject> It; It; ++It)
		{
			UObject* Obj = *It;
			if (Obj->IsA(Class) && !Obj->HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject) && !Obj->IsPendingKill())
			{
				First = First ? First : Obj;
				++Count;
			}
		}
		UE_LOG(LogEnhancedMapVote, Log, TEXT("temp: %d game state object(s); first is live: %s"), Count,
			!LiveGameState ? TEXT("no live one") : First == LiveGameState ? TEXT("yes") : TEXT("no"));
	}

	// x64 MSVC member functions take `this` in the first argument register, so a plain function pointer with the
	// object first calls the exported entry directly. By-value TSharedRef parameters follow the same rules on both
	// sides (caller makes the copy, callee destroys it).
	namespace
	{
		typedef void (*FOpenMapVote)(UObject*, UObject*);
		typedef void (*FRegisterVote)(UObject*, UObject*);
		typedef void (*FAddViewportWidgetContent)(UObject*, TSharedRef<SWidget>, int32);
		typedef void (*FRemoveViewportWidgetContent)(UObject*, TSharedRef<SWidget>);

		FOpenMapVote POpenMapVote = nullptr;
		FRegisterVote PRegisterVote = nullptr;
		FAddViewportWidgetContent PAddViewportWidgetContent = nullptr;
		FRemoveViewportWidgetContent PRemoveViewportWidgetContent = nullptr;

		// A member function returning a class with a constructor (FDelegateHandle) takes a hidden result pointer as
		// its second argument, after `this` (checked in the shipped client's code).
		typedef void (*FRegisterChat)(UObject*, FDelegateHandle*, const FChatArchiveDelegate&);
		typedef void (*FRemoveChat)(UObject*, FDelegateHandle);
		typedef void (*FProcessEvent)(UObject*, UFunction*, void*);

		FRegisterChat PRegisterChat = nullptr;
		FRemoveChat PRemoveChat = nullptr;
		FProcessEvent PProcessEvent = nullptr;

		typedef bool (*FConsoleActive)(UObject*);
		FConsoleActive PConsoleActive = nullptr;  // optional: without it the console keeps its old behaviour

		void* Export(const wchar_t* Module, const char* Decorated)
		{
			HMODULE Handle = ::GetModuleHandleW(Module);
			return Handle ? (void*)::GetProcAddress(Handle, Decorated) : nullptr;
		}
	}

	bool ResolveExports()
	{
		const wchar_t* UT = L"UE4-UnrealTournament-Win64-Shipping.dll";
		POpenMapVote = (FOpenMapVote)Export(UT, "?OpenMapVote@UUTLocalPlayer@@UEAAXPEAVAUTGameState@@@Z");
		PRegisterVote = (FRegisterVote)Export(UT, "?RegisterVote@AUTPlayerState@@UEAAXPEAVAUTReplicatedMapInfo@@@Z");
		// UT's overrides, not the engine's: they put the widget in UT's own container, in order with its menus,
		// message boxes and notices
		PAddViewportWidgetContent = (FAddViewportWidgetContent)Export(UT,
			"?AddViewportWidgetContent@UUTGameViewportClient@@UEAAXV?$TSharedRef@VSWidget@@$0A@@@H@Z");
		PRemoveViewportWidgetContent = (FRemoveViewportWidgetContent)Export(UT,
			"?RemoveViewportWidgetContent@UUTGameViewportClient@@UEAAXV?$TSharedRef@VSWidget@@$0A@@@@Z");
		PConsoleActive = (FConsoleActive)Export(L"UE4-Engine-Win64-Shipping.dll", "?ConsoleActive@UConsole@@UEBA_NXZ");
		UE_LOG(LogEnhancedMapVote, Log, TEXT("console check %s"), PConsoleActive ? TEXT("ok") : TEXT("MISSING"));
		const bool bOk = POpenMapVote && PRegisterVote && PAddViewportWidgetContent && PRemoveViewportWidgetContent;
		UE_LOG(LogEnhancedMapVote, Log, TEXT("exports %s (open %d, vote %d, add %d, remove %d)"), bOk ? TEXT("ok") : TEXT("MISSING"),
			POpenMapVote != nullptr, PRegisterVote != nullptr,
			PAddViewportWidgetContent != nullptr, PRemoveViewportWidgetContent != nullptr);
		return bOk;
	}

	bool ResolveChatExports()
	{
		const wchar_t* UT = L"UE4-UnrealTournament-Win64-Shipping.dll";
		const wchar_t* Engine = L"UE4-Engine-Win64-Shipping.dll";
		PRegisterChat = (FRegisterChat)Export(UT, "?RegisterChatArchiveChangedDelegate@UUTLocalPlayer@@UEAA?AVFDelegateHandle@@AEBV?$TBaseDelegate@XPEAVUUTLocalPlayer@@V?$TSharedPtr@VFStoredChatMessage@@$0A@@@@@@Z");
		PRemoveChat = (FRemoveChat)Export(UT, "?RemoveChatArchiveChangedDelegate@UUTLocalPlayer@@UEAAXVFDelegateHandle@@@Z");
		PProcessEvent = (FProcessEvent)Export(Engine, "?ProcessEvent@AActor@@UEAAXPEAVUFunction@@PEAX@Z");
		const bool bOk = PRegisterChat && PRemoveChat && PProcessEvent;
		UE_LOG(LogEnhancedMapVote, Log, TEXT("chat exports %s (register %d, remove %d, call %d)"), bOk ? TEXT("ok") : TEXT("MISSING"),
			PRegisterChat != nullptr, PRemoveChat != nullptr, PProcessEvent != nullptr);
		return bOk;
	}

	FDelegateHandle RegisterChat(UObject* LocalPlayer, const FChatArchiveDelegate& Delegate)
	{
		FDelegateHandle Handle;
		PRegisterChat(LocalPlayer, &Handle, Delegate);
		return Handle;
	}

	void RemoveChat(UObject* LocalPlayer, FDelegateHandle Handle) { PRemoveChat(LocalPlayer, Handle); }

	bool CallStringFunction(UObject* Actor, const TCHAR* Function, const FString& Value)
	{
		UFunction* F = Actor && PProcessEvent ? Actor->FindFunction(FName(Function)) : nullptr;
		if (!F)
		{
			return false;
		}
		UStrProperty* Param = nullptr;
		int32 Count = 0;
		for (TFieldIterator<UProperty> It(F, EFieldIteratorFlags::ExcludeSuper); It && (It->PropertyFlags & CPF_Parm); ++It)
		{
			++Count;
			Param = Cast<UStrProperty>(*It);
		}
		if (Count != 1 || !Param)
		{
			return false;
		}
		TArray<uint8> Block;
		Block.AddZeroed(F->ParmsSize);
		FString* Slot = Param->ContainerPtrToValuePtr<FString>(Block.GetData());
		new (Slot) FString(Value);
		PProcessEvent(Actor, F, Block.GetData());
		Slot->~FString();
		return true;
	}

	bool IsUTViewport(UObject* Object)
	{
		UClass* Class = FindNativeClass(TEXT("UTGameViewportClient"));
		return Object && Class && Object->IsA(Class);
	}

	bool IsConsoleOpen(UObject* Viewport)
	{
		UObject* Console = ReadObject(Viewport, TEXT("ViewportConsole"));
		return Console && PConsoleActive && PConsoleActive(Console);
	}

	void OpenMapVote(UObject* LocalPlayer, UObject* GameState) { POpenMapVote(LocalPlayer, GameState); }
	void RegisterVote(UObject* PlayerState, UObject* MapInfo) { PRegisterVote(PlayerState, MapInfo); }
	void AddViewportWidgetContent(UObject* Viewport, TSharedRef<SWidget> Widget, int32 ZOrder) { PAddViewportWidgetContent(Viewport, Widget, ZOrder); }
	void RemoveViewportWidgetContent(UObject* Viewport, TSharedRef<SWidget> Widget) { PRemoveViewportWidgetContent(Viewport, Widget); }

	// Slate widgets are classes, so reflection cannot report their size, and we allocate some with our compiled size.
	// Let the game's own constructor build one inside a larger buffer and look for writes past that size. (It can only
	// see members the constructor writes.)
	template <typename WidgetType>
	static bool CheckClassSize(const TCHAR* Name)
	{
		const int32 Size = (int32)sizeof(WidgetType);
		__declspec(align(16)) static uint8 Buffer[sizeof(WidgetType) * 2];
		FMemory::Memset(Buffer, 0xCD, sizeof(Buffer));
		WidgetType* Widget = ::new ((void*)Buffer) WidgetType();
		int32 Written = 0;
		for (int32 i = 0; i < (int32)sizeof(Buffer); ++i)
		{
			if (Buffer[i] != 0xCD)
			{
				Written = i + 1;
			}
		}
		const bool bOk = Written <= Size;
		if (bOk)
		{
			Widget->~WidgetType();
		}
		UE_LOG(LogEnhancedMapVote, Log, TEXT("class %s: compiled %d, constructor writes up to %d %s"), Name, Size, Written, bOk ? TEXT("") : TEXT("MISMATCH"));
		return bOk;
	}

	bool CheckStructSizes()
	{
		struct FCheck { const TCHAR* Name; int32 Compiled; };
		const FCheck Checks[] = {
			{ TEXT("SlateBrush"), (int32)sizeof(FSlateBrush) },
			{ TEXT("SlateColor"), (int32)sizeof(FSlateColor) },
			{ TEXT("SlateFontInfo"), (int32)sizeof(FSlateFontInfo) },
			{ TEXT("Margin"), (int32)sizeof(FMargin) },
			{ TEXT("LinearColor"), (int32)sizeof(FLinearColor) },
			{ TEXT("Vector2D"), (int32)sizeof(FVector2D) },
			{ TEXT("ButtonStyle"), (int32)sizeof(FButtonStyle) },
			{ TEXT("TextBlockStyle"), (int32)sizeof(FTextBlockStyle) },
			{ TEXT("EditableTextBoxStyle"), (int32)sizeof(FEditableTextBoxStyle) },
			{ TEXT("ScrollBarStyle"), (int32)sizeof(FScrollBarStyle) },
			{ TEXT("ScrollBoxStyle"), (int32)sizeof(FScrollBoxStyle) },
			{ TEXT("Key"), (int32)sizeof(FKey) },
			{ TEXT("KeyEvent"), (int32)sizeof(FKeyEvent) },
		};
		bool bAll = true;
		for (const FCheck& C : Checks)
		{
			UScriptStruct* S = FindObject<UScriptStruct>(ANY_PACKAGE, C.Name);
			const int32 Live = S ? S->GetStructureSize() : -1;
			const bool bMatch = Live == C.Compiled;
			bAll &= bMatch;
			UE_LOG(LogEnhancedMapVote, Log, TEXT("struct %s: compiled %d, game %d %s"), C.Name, C.Compiled, Live, bMatch ? TEXT("") : TEXT("MISMATCH"));
		}
		bAll &= CheckClassSize<SDPIScaler>(TEXT("SDPIScaler"));
		bAll &= CheckClassSize<SScrollBar>(TEXT("SScrollBar"));
		return bAll;
	}
}
