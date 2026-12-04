// MapVotePlus, stage 0 hello module: proves the build kit (load, log, reflection reads).
// Uses only Core and CoreUObject headers; game objects are reached through reflection by class name, so no
// UnrealTournament or Engine header (and none of their layouts) is compiled in.

#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"
#include "Containers/Ticker.h"
#include "UObject/UObjectIterator.h"
#include "UObject/UnrealType.h"
#include "UObject/Package.h"

DEFINE_LOG_CATEGORY_STATIC(LogMapVotePlus, Log, All);

// Offset of AUTGameState::MapVoteList in build 3525360's shipping client (tools/dll_reflect.py, client DLL).
static const int32 ExpectedMapVoteListOffset = 0xa30;

namespace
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
		if (UStrProperty* P = FindField<UStrProperty>(Obj->GetClass(), Prop))
		{
			return P->GetPropertyValue_InContainer(Obj);
		}
		return TEXT("?");
	}

	int32 ReadInt(UObject* Obj, const TCHAR* Prop)
	{
		if (UIntProperty* P = FindField<UIntProperty>(Obj->GetClass(), Prop))
		{
			return P->GetPropertyValue_InContainer(Obj);
		}
		return -1;
	}

	FName ReadName(UObject* Obj, const TCHAR* Prop)
	{
		if (UNameProperty* P = FindField<UNameProperty>(Obj->GetClass(), Prop))
		{
			return P->GetPropertyValue_InContainer(Obj);
		}
		return NAME_None;
	}
}

class FMapVotePlusModule : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
		UE_LOG(LogMapVotePlus, Log, TEXT("MapVotePlus loaded (stage 0 hello)"));
		TickHandle = FTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateRaw(this, &FMapVotePlusModule::Tick), 1.0f);
	}

	virtual void ShutdownModule() override
	{
		FTicker::GetCoreTicker().RemoveTicker(TickHandle);
	}

private:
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
		}

		UArrayProperty* ListProp = FindField<UArrayProperty>(GameState->GetClass(), TEXT("MapVoteList"));
		UObjectProperty* Inner = ListProp ? Cast<UObjectProperty>(ListProp->Inner) : nullptr;
		if (!ListProp || !Inner)
		{
			return true;
		}
		FScriptArrayHelper List(ListProp, ListProp->ContainerPtrToValuePtr<void>(GameState));
		FString Summary;
		for (int32 i = 0; i < List.Num(); ++i)
		{
			UObject* Info = Inner->GetObjectPropertyValue(List.GetRawPtr(i));
			if (Info)
			{
				Summary += FString::Printf(TEXT(" [%s %s votes=%d]"), *ReadString(Info, TEXT("Title")),
					*ReadString(Info, TEXT("MapPackageName")), ReadInt(Info, TEXT("VoteCount")));
			}
		}
		if (Summary != LastSummary)
		{
			LastSummary = Summary;
			UE_LOG(LogMapVotePlus, Log, TEXT("vote list (%d) timer=%d:%s"), List.Num(), ReadInt(GameState, TEXT("VoteTimer")), *Summary);
		}
		return true;
	}

	FDelegateHandle TickHandle;
	FName LastMatchState;
	FString LastSummary;
	bool bReportedOffset = false;
};

IMPLEMENT_MODULE(FMapVotePlusModule, MapVotePlus)
