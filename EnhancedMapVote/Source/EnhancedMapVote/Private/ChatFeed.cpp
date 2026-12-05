#include "ChatFeed.h"
#include "MapVoteGame.h"

DECLARE_LOG_CATEGORY_EXTERN(LogEnhancedMapVote, Log, All);

namespace
{
	const int32 MaxStringLen = 4096;  // UT clamps chat to 384; anything far beyond that is not a chat string

	// ChatDestinations in the mirror's UTATypes.h
	const TCHAR* const KnownTypes[] = {
		TEXT("CHAT_Local"), TEXT("CHAT_Team"), TEXT("CHAT_System"), TEXT("CHAT_MOTD"), TEXT("CHAT_Whisper"),
		TEXT("CHAT_Lobby"), TEXT("CHAT_Global"), TEXT("CHAT_Match"), TEXT("CHAT_Friends"),
	};

	bool IsKnownType(FName Type)
	{
		for (const TCHAR* Name : KnownTypes)
		{
			if (Type == FName(Name))  // compares two integers; safe even if Type were not really a name
			{
				return true;
			}
		}
		return false;
	}

	bool LooksLikeString(const FString& S)
	{
		const TArray<TCHAR>& Chars = S.GetCharArray();
		const int32 Num = Chars.Num();
		if (Num < 0 || Num > MaxStringLen + 1 || Chars.Max() < Num)
		{
			return false;
		}
		return Num == 0 || (Chars.GetData() != nullptr && Chars.GetData()[Num - 1] == 0);
	}
}

void FChatFeed::Subscribe(UObject* LocalPlayer)
{
	Unsubscribe();
	if (!LocalPlayer)
	{
		return;
	}
	Handle = MapVoteGame::RegisterChat(LocalPlayer, FChatArchiveDelegate::CreateRaw(this, &FChatFeed::Receive));
	Player = LocalPlayer;
	UE_LOG(LogEnhancedMapVote, Log, TEXT("chat feed subscribed"));
}

void FChatFeed::Unsubscribe()
{
	// also while pending kill: the object still holds our delegate
	if (UObject* LocalPlayer = Player.Get(true))
	{
		MapVoteGame::RemoveChat(LocalPlayer, Handle);
	}
	Player.Reset();
	Handle.Reset();
}

void FChatFeed::Receive(UUTLocalPlayer* LocalPlayer, TSharedPtr<FStoredChatMessage> Message)
{
	if (bBroken || !Message.IsValid())
	{
		return;
	}
	// Check before reading any string. An unknown type is accepted once real messages have passed.
	const bool bPlausible = LooksLikeString(Message->Sender) && LooksLikeString(Message->Message)
		&& (Passed > 0 || IsKnownType(Message->Type));
	if (!bPlausible)
	{
		++Failed;
		bBroken = Passed == 0 && Failed >= 3;
		UE_LOG(LogEnhancedMapVote, Warning, TEXT("chat message failed the layout check (%d)%s"), Failed,
			bBroken ? TEXT("; chat panel off for this session") : TEXT(""));
		return;
	}
	if (++Passed == 1)
	{
		UE_LOG(LogEnhancedMapVote, Log, TEXT("chat feed: first message passed the layout check"));
	}
	const FChatLine Line = Format(Message->Type, Message->Sender, Message->Message, Message->Color, Message->bMyChat);
	if (Lines.Num() >= MaxLines)
	{
		Lines.RemoveAt(0);
	}
	Lines.Add(Line);
	OnLine.ExecuteIfBound(Line);
}

FChatLine FChatFeed::Format(FName Type, const FString& Sender, const FString& Message, const FLinearColor& Color, bool bMine)
{
	FChatLine Line;
	Line.bMine = bMine;
	if (Type == FName(TEXT("CHAT_System")) || Type == FName(TEXT("CHAT_MOTD")))
	{
		Line.Text = Message;
		Line.Color = FLinearColor(0.65f, 0.65f, 0.7f, 1.0f);
		return Line;
	}
	FString Name = Sender;
	FString Body = Message;
	if (Type == FName(TEXT("CHAT_Lobby")))
	{
		// as the stock panel: a hub message carries the name as "[name] text"
		int32 Pos;
		if (Body.FindChar(TEXT(']'), Pos) && Pos > 0)
		{
			Name = Body.Mid(1, Pos - 1);
			Body = FString(TEXT("(from Game) ")) + Body.Mid(Pos + 1).Trim();
		}
	}
	FString Tag;
	if (Type == FName(TEXT("CHAT_Whisper")))
	{
		Tag = TEXT("[whisper] ");
		Line.Color = FLinearColor(0.85f, 0.65f, 1.0f, 1.0f);
	}
	const bool bTeam = Type == FName(TEXT("CHAT_Team"));
	if (bTeam)
	{
		Line.Color = FMath::Lerp(Color, FLinearColor::White, 0.4f);  // dark team colors stay readable
		Line.Color.A = 1.0f;
	}
	Line.Text = (bTeam ? FString(TEXT("[Team] ")) : FString())
		+ (Name.IsEmpty() ? Tag + Body : Name + TEXT(": ") + Tag + Body);
	return Line;
}

void FChatFeed::SelfTest()
{
	struct FCase { const TCHAR* Type; const TCHAR* Sender; const TCHAR* Message; const TCHAR* Expected; };
	const FCase Cases[] = {
		{ TEXT("CHAT_Local"), TEXT("Bob"), TEXT("gg"), TEXT("Bob: gg") },
		{ TEXT("CHAT_Team"), TEXT("Bob"), TEXT("gg"), TEXT("[Team] Bob: gg") },
		{ TEXT("CHAT_Whisper"), TEXT("Bob"), TEXT("psst"), TEXT("Bob: [whisper] psst") },
		{ TEXT("CHAT_System"), TEXT("Bob"), TEXT("Server notice"), TEXT("Server notice") },
		{ TEXT("CHAT_Lobby"), TEXT(""), TEXT("[Amy] hello"), TEXT("Amy: (from Game) hello") },
	};
	int32 Failures = 0;
	for (const FCase& C : Cases)
	{
		const FString Got = Format(FName(C.Type), C.Sender, C.Message, FLinearColor::White, false).Text;
		if (Got != C.Expected)
		{
			++Failures;
			UE_LOG(LogEnhancedMapVote, Warning, TEXT("chat format self-test: got '%s', expected '%s'"), *Got, C.Expected);
		}
	}
	UE_LOG(LogEnhancedMapVote, Log, TEXT("chat format self-test: %d of %d passed"), (int32)ARRAY_COUNT(Cases) - Failures, (int32)ARRAY_COUNT(Cases));
}
