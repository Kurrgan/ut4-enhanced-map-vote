#include "MapVoteGame.h"
#include "Windows/WindowsHWrapper.h"
#include "Styling/SlateBrush.h"
#include "Styling/SlateColor.h"
#include "Styling/SlateTypes.h"
#include "Fonts/SlateFontInfo.h"
#include "Layout/Margin.h"
#include "Widgets/Layout/SDPIScaler.h"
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

	// x64 MSVC member functions take `this` in the first argument register, so a plain function pointer with the
	// object first calls the exported entry directly. By-value TSharedRef parameters follow the same rules on both
	// sides (caller makes the copy, callee destroys it).
	namespace
	{
		typedef void (*FClientHideMapVote)(UObject*);
		typedef void (*FOpenMapVote)(UObject*, UObject*);
		typedef void (*FRegisterVote)(UObject*, UObject*);
		typedef void (*FAddViewportWidgetContent)(UObject*, TSharedRef<SWidget>, int32);
		typedef void (*FRemoveViewportWidgetContent)(UObject*, TSharedRef<SWidget>);

		FClientHideMapVote PClientHideMapVote = nullptr;
		FOpenMapVote POpenMapVote = nullptr;
		FRegisterVote PRegisterVote = nullptr;
		FAddViewportWidgetContent PAddViewportWidgetContent = nullptr;
		FRemoveViewportWidgetContent PRemoveViewportWidgetContent = nullptr;

		void* Export(const wchar_t* Module, const char* Decorated)
		{
			HMODULE Handle = ::GetModuleHandleW(Module);
			return Handle ? (void*)::GetProcAddress(Handle, Decorated) : nullptr;
		}
	}

	bool ResolveExports()
	{
		const wchar_t* UT = L"UE4-UnrealTournament-Win64-Shipping.dll";
		const wchar_t* Engine = L"UE4-Engine-Win64-Shipping.dll";
		PClientHideMapVote = (FClientHideMapVote)Export(UT, "?ClientHideMapVote@AUTPlayerController@@UEAAXXZ");
		POpenMapVote = (FOpenMapVote)Export(UT, "?OpenMapVote@UUTLocalPlayer@@UEAAXPEAVAUTGameState@@@Z");
		PRegisterVote = (FRegisterVote)Export(UT, "?RegisterVote@AUTPlayerState@@UEAAXPEAVAUTReplicatedMapInfo@@@Z");
		PAddViewportWidgetContent = (FAddViewportWidgetContent)Export(Engine,
			"?AddViewportWidgetContent@UGameViewportClient@@UEAAXV?$TSharedRef@VSWidget@@$0A@@@H@Z");
		PRemoveViewportWidgetContent = (FRemoveViewportWidgetContent)Export(Engine,
			"?RemoveViewportWidgetContent@UGameViewportClient@@UEAAXV?$TSharedRef@VSWidget@@$0A@@@@Z");
		const bool bOk = PClientHideMapVote && POpenMapVote && PRegisterVote && PAddViewportWidgetContent && PRemoveViewportWidgetContent;
		UE_LOG(LogEnhancedMapVote, Log, TEXT("exports %s (hide %d, open %d, vote %d, add %d, remove %d)"), bOk ? TEXT("ok") : TEXT("MISSING"),
			PClientHideMapVote != nullptr, POpenMapVote != nullptr, PRegisterVote != nullptr,
			PAddViewportWidgetContent != nullptr, PRemoveViewportWidgetContent != nullptr);
		return bOk;
	}

	void ClientHideMapVote(UObject* PlayerController) { PClientHideMapVote(PlayerController); }
	void OpenMapVote(UObject* LocalPlayer, UObject* GameState) { POpenMapVote(LocalPlayer, GameState); }
	void RegisterVote(UObject* PlayerState, UObject* MapInfo) { PRegisterVote(PlayerState, MapInfo); }
	void AddViewportWidgetContent(UObject* Viewport, TSharedRef<SWidget> Widget, int32 ZOrder) { PAddViewportWidgetContent(Viewport, Widget, ZOrder); }
	void RemoveViewportWidgetContent(UObject* Viewport, TSharedRef<SWidget> Widget) { PRemoveViewportWidgetContent(Viewport, Widget); }

	// SDPIScaler is a class, so reflection cannot report its size. Let the game's own constructor build one inside a
	// larger buffer and look for writes past our compiled size. (It can only see members the constructor writes.)
	static bool CheckScalerSize()
	{
		const int32 Size = (int32)sizeof(SDPIScaler);
		__declspec(align(16)) static uint8 Buffer[sizeof(SDPIScaler) * 2];
		FMemory::Memset(Buffer, 0xCD, sizeof(Buffer));
		SDPIScaler* Scaler = ::new ((void*)Buffer) SDPIScaler();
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
			Scaler->~SDPIScaler();
		}
		UE_LOG(LogEnhancedMapVote, Log, TEXT("class SDPIScaler: compiled %d, constructor writes up to %d %s"), Size, Written, bOk ? TEXT("") : TEXT("MISMATCH"));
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
		bAll &= CheckScalerSize();
		return bAll;
	}
}
