// MapVotePlus, stage 1 "hello vote": during a stock map vote, log the list, close the stock window, reopen it,
// then cast one stock vote. Proves the takeover and voting paths before any UI is built.
//
// Uses only Core and CoreUObject headers. Game objects are found and read through reflection; the three UT
// functions we call are the game's own exported wrappers, called through their decorated names, so no UT or
// Engine class layout or vtable order is compiled in (docs/plugin-workflow.md in the library).

#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"
#include "Containers/Ticker.h"
#include "HAL/PlatformTime.h"
#include "UObject/UObjectIterator.h"
#include "UObject/UnrealType.h"
#include "UObject/Package.h"
#include "Windows/WindowsHWrapper.h"

DEFINE_LOG_CATEGORY_STATIC(LogMapVotePlus, Log, All);

// Offset of AUTGameState::MapVoteList in build 3525360's shipping client (tools/dll_reflect.py, client DLL).
static const int32 ExpectedMapVoteListOffset = 0xa30;

namespace
{
	// --- reflection helpers -------------------------------------------------------------------------------------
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

	// --- the game's exported functions --------------------------------------------------------------------------
	// x64 MSVC member functions take `this` in the first argument register, so a plain function pointer with the
	// object as first parameter calls the exported non-virtual entry directly (no vtable slot assumed).
	void* UTExport(const char* Decorated)
	{
		HMODULE UT = ::GetModuleHandleW(L"UE4-UnrealTournament-Win64-Shipping.dll");
		return UT ? (void*)::GetProcAddress(UT, Decorated) : nullptr;
	}

	typedef void (*FClientHideMapVote)(UObject* PlayerController);
	typedef void (*FOpenMapVote)(UObject* LocalPlayer, UObject* GameState);
	typedef void (*FRegisterVote)(UObject* PlayerState, UObject* MapInfo);

	FClientHideMapVote ClientHideMapVote = nullptr;
	FOpenMapVote OpenMapVote = nullptr;
	FRegisterVote RegisterVote = nullptr;

	bool ResolveExports()
	{
		ClientHideMapVote = (FClientHideMapVote)UTExport("?ClientHideMapVote@AUTPlayerController@@UEAAXXZ");
		OpenMapVote = (FOpenMapVote)UTExport("?OpenMapVote@UUTLocalPlayer@@UEAAXPEAVAUTGameState@@@Z");
		RegisterVote = (FRegisterVote)UTExport("?RegisterVote@AUTPlayerState@@UEAAXPEAVAUTReplicatedMapInfo@@@Z");
		UE_LOG(LogMapVotePlus, Log, TEXT("exports: ClientHideMapVote %s, OpenMapVote %s, RegisterVote %s"),
			ClientHideMapVote ? TEXT("ok") : TEXT("MISSING"), OpenMapVote ? TEXT("ok") : TEXT("MISSING"),
			RegisterVote ? TEXT("ok") : TEXT("MISSING"));
		return ClientHideMapVote && OpenMapVote && RegisterVote;
	}
}

class FMapVotePlusModule : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
		UE_LOG(LogMapVotePlus, Log, TEXT("MapVotePlus loaded (stage 1 hello vote)"));
		bExportsOk = ResolveExports();
		TickHandle = FTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateRaw(this, &FMapVotePlusModule::Tick), 0.25f);
	}

	virtual void ShutdownModule() override
	{
		FTicker::GetCoreTicker().RemoveTicker(TickHandle);
	}

private:
	enum class EStep { Idle, ListLogged, Closed, Reopened, Voted };

	bool Tick(float DeltaTime)
	{
		UClass* GameStateClass = FindNativeClass(TEXT("UTGameState"));
		if (GameStateClass && !bReportedOffset)
		{
			bReportedOffset = true;
			UArrayProperty* ListProp = FindField<UArrayProperty>(GameStateClass, TEXT("MapVoteList"));
			const int32 Offset = ListProp ? ListProp->GetOffset_ForInternal() : -1;
			UE_LOG(LogMapVotePlus, Log, TEXT("UTGameState.MapVoteList offset 0x%x (expected 0x%x): %s"),
				Offset, ExpectedMapVoteListOffset, Offset == ExpectedMapVoteListOffset ? TEXT("match") : TEXT("MISMATCH"));
		}

		UObject* GameState = FindLiveInstance(GameStateClass);
		if (!GameState)
		{
			return true;
		}
		const FName MatchState = ReadName(GameState, TEXT("MatchState"));
		if (MatchState != LastMatchState)
		{
			LastMatchState = MatchState;
			UE_LOG(LogMapVotePlus, Log, TEXT("match state %s"), *MatchState.ToString());
			if (MatchState != FName(TEXT("MapVoteHappening")))
			{
				Step = EStep::Idle;
			}
		}
		if (MatchState != FName(TEXT("MapVoteHappening")) || !bExportsOk)
		{
			return true;
		}

		const TArray<UObject*> List = ReadObjectArray(GameState, TEXT("MapVoteList"));
		const int32 Expected = ReadInt(GameState, TEXT("MapVoteListCount"));
		const bool bComplete = List.Num() > 0 && List.Num() == Expected && !List.Contains(nullptr);
		const double Now = FPlatformTime::Seconds();

		UObject* LocalPlayer = FindLiveInstance(FindNativeClass(TEXT("UTLocalPlayer")));
		UObject* Controller = ReadObject(LocalPlayer, TEXT("PlayerController"));
		UObject* PlayerState = ReadObject(Controller, TEXT("PlayerState"));

		switch (Step)
		{
		case EStep::Idle:
			if (bComplete)
			{
				FString Lines;
				for (UObject* Info : List)
				{
					Lines += FString::Printf(TEXT("\n  %s | %s | votes %d"), *ReadString(Info, TEXT("Title")),
						*ReadString(Info, TEXT("MapPackageName")), ReadInt(Info, TEXT("VoteCount")));
				}
				UE_LOG(LogMapVotePlus, Log, TEXT("vote list complete (%d), timer %d, player %s, controller %s, state %s:%s"),
					List.Num(), ReadInt(GameState, TEXT("VoteTimer")), *GetNameSafe(LocalPlayer), *GetNameSafe(Controller),
					*GetNameSafe(PlayerState), *Lines);
				Step = EStep::ListLogged;
				StepTime = Now;
			}
			break;
		case EStep::ListLogged:
			if (Controller && Now - StepTime > 3.0)
			{
				ClientHideMapVote(Controller);
				UE_LOG(LogMapVotePlus, Log, TEXT("closed the stock vote window (ClientHideMapVote on %s)"), *GetNameSafe(Controller));
				Step = EStep::Closed;
				StepTime = Now;
			}
			break;
		case EStep::Closed:
			if (LocalPlayer && Now - StepTime > 4.0)
			{
				OpenMapVote(LocalPlayer, GameState);
				UE_LOG(LogMapVotePlus, Log, TEXT("reopened the stock vote window (OpenMapVote)"));
				Step = EStep::Reopened;
				StepTime = Now;
			}
			break;
		case EStep::Reopened:
			if (PlayerState && Now - StepTime > 3.0)
			{
				UObject* Target = List[0];
				for (UObject* Info : List)
				{
					if (ReadString(Info, TEXT("MapPackageName")).EndsWith(TEXT("/DM-Chill")))
					{
						Target = Info;
					}
				}
				RegisterVote(PlayerState, Target);
				UE_LOG(LogMapVotePlus, Log, TEXT("voted for %s (%s) through RegisterVote on %s"),
					*ReadString(Target, TEXT("Title")), *ReadString(Target, TEXT("MapPackageName")), *GetNameSafe(PlayerState));
				Step = EStep::Voted;
				StepTime = Now;
			}
			break;
		case EStep::Voted:
			if (Now - StepTime > 2.0 && !bLoggedCount)
			{
				bLoggedCount = true;
				for (UObject* Info : List)
				{
					if (ReadInt(Info, TEXT("VoteCount")) > 0)
					{
						UE_LOG(LogMapVotePlus, Log, TEXT("client sees %s with %d vote(s)"), *ReadString(Info, TEXT("Title")),
							ReadInt(Info, TEXT("VoteCount")));
					}
				}
			}
			break;
		}
		return true;
	}

	FDelegateHandle TickHandle;
	FName LastMatchState;
	EStep Step = EStep::Idle;
	double StepTime = 0.0;
	bool bExportsOk = false;
	bool bReportedOffset = false;
	bool bLoggedCount = false;
};

IMPLEMENT_MODULE(FMapVotePlusModule, MapVotePlus)
