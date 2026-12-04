// MapVotePlus, stage 2: the replacement vote window.
//
// During a stock map vote the stock dialog stays open underneath (it keeps UT's UI input mode and mouse cursor);
// our window is laid over it in the game viewport. Votes are the stock RegisterVote, so they count exactly like
// votes cast in the stock window, and players without the plugin are unaffected. Classic removes our layer and
// shows the stock window; Close removes both.

#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"
#include "Containers/Ticker.h"
#include "MapVoteGame.h"
#include "SMapVoteWindow.h"

DECLARE_LOG_CATEGORY_EXTERN(LogMapVotePlus, Log, All);
DEFINE_LOG_CATEGORY(LogMapVotePlus);

using namespace MapVoteGame;

namespace
{
	const int32 WindowZOrder = 250;  // above UT dialogs (UUTLocalPlayer::OpenDialog uses 200)

	void SelfTestSearch()
	{
		struct FCase { const TCHAR* Query; const TCHAR* Title; const TCHAR* Short; int32 Expected; };
		const FCase Cases[] = {
			{ TEXT(""), TEXT("Chill"), TEXT("DM-Chill"), 0 },
			{ TEXT("chi"), TEXT("Chill"), TEXT("DM-Chill"), 1 },
			{ TEXT("dm-ch"), TEXT("Chill"), TEXT("DM-Chill"), 1 },
			{ TEXT("tower"), TEXT("The Bio Tower"), TEXT("DM-BioTower"), 2 },
			{ TEXT("fce"), TEXT("Face"), TEXT("CTF-Face"), 3 },
			{ TEXT("xyz"), TEXT("Chill"), TEXT("DM-Chill"), -1 },
		};
		int32 Failures = 0;
		for (const FCase& C : Cases)
		{
			const int32 Got = SMapVoteWindow::MatchTier(SMapVoteWindow::Normalize(C.Query), C.Title, C.Short);
			if (Got != C.Expected)
			{
				++Failures;
				UE_LOG(LogMapVotePlus, Warning, TEXT("search self-test: '%s' vs %s gave %d, expected %d"), C.Query, C.Title, Got, C.Expected);
			}
		}
		UE_LOG(LogMapVotePlus, Log, TEXT("search self-test: %d of %d passed"), (int32)ARRAY_COUNT(Cases) - Failures, (int32)ARRAY_COUNT(Cases));
	}
}

class FMapVotePlusModule : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
		UE_LOG(LogMapVotePlus, Log, TEXT("MapVotePlus loaded (stage 2 window)"));
		bExportsOk = ResolveExports();
		SelfTestSearch();
		TickHandle = FTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateRaw(this, &FMapVotePlusModule::Tick), 0.25f);
	}

	virtual void ShutdownModule() override
	{
		FTicker::GetCoreTicker().RemoveTicker(TickHandle);
		CloseWindow();
	}

private:
	enum class EPending { None, Classic, Close };

	bool Tick(float DeltaTime)
	{
		if (!bStructsChecked && FindNativeClass(TEXT("UTGameState")))
		{
			bStructsChecked = true;
			bStructsOk = CheckStructSizes();
			UE_LOG(LogMapVotePlus, Log, TEXT("window %s"), bExportsOk && bStructsOk ? TEXT("enabled") :
				TEXT("DISABLED for this session (the stock vote window stays)"));
		}

		UObject* GameState = FindLiveInstance(FindNativeClass(TEXT("UTGameState")));
		const FName MatchState = ReadName(GameState, TEXT("MatchState"));
		if (MatchState != LastMatchState)
		{
			LastMatchState = MatchState;
			UE_LOG(LogMapVotePlus, Log, TEXT("match state %s"), *MatchState.ToString());
		}
		if (!GameState || MatchState != FName(TEXT("MapVoteHappening")))
		{
			CloseWindow();
			bDismissed = false;
			MyVote.Empty();
			return true;
		}
		if (!bExportsOk || !bStructsOk)
		{
			return true;
		}

		UObject* LocalPlayer = FindLiveInstance(FindNativeClass(TEXT("UTLocalPlayer")));
		UObject* Controller = ReadObject(LocalPlayer, TEXT("PlayerController"));
		UObject* PlayerState = ReadObject(Controller, TEXT("PlayerState"));

		if (Pending != EPending::None)
		{
			const EPending Action = Pending;
			Pending = EPending::None;
			CloseWindow();
			bDismissed = true;
			if (Action == EPending::Close && Controller)
			{
				ClientHideMapVote(Controller);  // runs locally: closes the stock window too
			}
			UE_LOG(LogMapVotePlus, Log, TEXT("%s"), Action == EPending::Close ? TEXT("closed by the player") : TEXT("classic vote window chosen"));
			return true;
		}

		const TArray<UObject*> List = ReadObjectArray(GameState, TEXT("MapVoteList"));
		const int32 Expected = ReadInt(GameState, TEXT("MapVoteListCount"));
		const bool bComplete = List.Num() > 0 && List.Num() == Expected && !List.Contains(nullptr);

		if (!Window.IsValid() && !bDismissed && bComplete && LocalPlayer && Controller && PlayerState && !IsSpectator(PlayerState))
		{
			OpenWindow(LocalPlayer, GameState);
		}
		if (Window.IsValid())
		{
			TArray<FMapVoteEntry> Entries;
			for (UObject* Info : List)
			{
				if (!Info)
				{
					continue;
				}
				FMapVoteEntry E;
				E.Info = Info;
				E.Title = ReadString(Info, TEXT("Title"));
				E.Package = ReadString(Info, TEXT("MapPackageName"));
				int32 Slash;
				E.ShortName = E.Package.FindLastChar(TEXT('/'), Slash) ? E.Package.Mid(Slash + 1) : E.Package;
				if (E.Title.IsEmpty())
				{
					E.Title = E.ShortName;
				}
				E.Votes = FMath::Max(ReadInt(Info, TEXT("VoteCount")), 0);
				E.Screenshot = ReadObject(Info, TEXT("MapScreenshot"));
				Entries.Add(E);
			}
			Window->Update(Entries, ReadInt(GameState, TEXT("VoteTimer")), MyVote);
		}
		return true;
	}

	bool IsSpectator(UObject* PlayerState)
	{
		UBoolProperty* P = FindField<UBoolProperty>(PlayerState->GetClass(), TEXT("bOnlySpectator"));
		return P && P->GetPropertyValue_InContainer(PlayerState);
	}

	void OpenWindow(UObject* LocalPlayer, UObject* GameState)
	{
		UObject* Viewport = ReadObject(LocalPlayer, TEXT("ViewportClient"));
		if (!Viewport)
		{
			return;
		}
		SAssignNew(Window, SMapVoteWindow)
			.OnVote(FOnMapVoteChosen::CreateRaw(this, &FMapVotePlusModule::OnVote))
			.OnClassic(FSimpleDelegate::CreateRaw(this, &FMapVotePlusModule::OnClassic))
			.OnClose(FSimpleDelegate::CreateRaw(this, &FMapVotePlusModule::OnClose));
		ViewportClient = Viewport;
		OpenMapVote(LocalPlayer, GameState);  // the stock dialog underneath keeps UT's UI mode and cursor; no-op if open
		AddViewportWidgetContent(Viewport, Window.ToSharedRef(), WindowZOrder);
		Window->FocusSearch();
		UE_LOG(LogMapVotePlus, Log, TEXT("window opened over the stock vote window"));
	}

	void CloseWindow()
	{
		if (Window.IsValid())
		{
			if (UObject* Viewport = ViewportClient.Get())
			{
				RemoveViewportWidgetContent(Viewport, Window.ToSharedRef());
			}
			Window.Reset();
			UE_LOG(LogMapVotePlus, Log, TEXT("window removed"));
		}
	}

	void OnVote(const FString& Package)
	{
		UObject* GameState = FindLiveInstance(FindNativeClass(TEXT("UTGameState")));
		UObject* LocalPlayer = FindLiveInstance(FindNativeClass(TEXT("UTLocalPlayer")));
		UObject* PlayerState = ReadObject(ReadObject(LocalPlayer, TEXT("PlayerController")), TEXT("PlayerState"));
		for (UObject* Info : ReadObjectArray(GameState, TEXT("MapVoteList")))
		{
			if (Info && PlayerState && ReadString(Info, TEXT("MapPackageName")) == Package)
			{
				RegisterVote(PlayerState, Info);
				MyVote = Package;
				UE_LOG(LogMapVotePlus, Log, TEXT("voted for %s"), *Package);
				return;
			}
		}
		UE_LOG(LogMapVotePlus, Warning, TEXT("vote for %s not cast: map no longer in the list"), *Package);
	}

	void OnClassic() { Pending = EPending::Classic; }
	void OnClose() { Pending = EPending::Close; }

	FDelegateHandle TickHandle;
	TSharedPtr<SMapVoteWindow> Window;
	TWeakObjectPtr<UObject> ViewportClient;
	FName LastMatchState;
	FString MyVote;
	EPending Pending = EPending::None;
	bool bExportsOk = false;
	bool bStructsChecked = false;
	bool bStructsOk = false;
	bool bDismissed = false;
};

IMPLEMENT_MODULE(FMapVotePlusModule, MapVotePlus)
