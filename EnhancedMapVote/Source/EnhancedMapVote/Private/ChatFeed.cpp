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

	// Stock chat renders rich text such as "<UT.Font.NormalText.Tiny.Bold.Gold>text</>" (hub MOTDs use it). Our panel
	// is plain text, so drop the tags, keep the words, and squeeze runs of blank lines.
	FString StripMarkup(const FString& In)
	{
		FString Out;
		const int32 Len = In.Len();
		for (int32 i = 0; i < Len; ++i)
		{
			if (In[i] == TEXT('<'))
			{
				int32 End = i + 1;
				while (End < Len && In[End] != TEXT('>') && In[End] != TEXT('<') && End - i < 80)
				{
					++End;
				}
				const bool bClosed = End < Len && In[End] == TEXT('>');
				const bool bTag = bClosed && (End == i + 2 ? In[i + 1] == TEXT('/') : (End > i + 2 && FChar::IsAlpha(In[i + 1])
					&& !In.Mid(i + 1, End - i - 1).Contains(TEXT(" "))));
				if (bTag)
				{
					i = End;
					continue;
				}
			}
			Out.AppendChar(In[i]);
		}
		// literal "\n" (ini text that was not unescaped) becomes a line break
		Out = Out.Replace(TEXT("\\n"), TEXT("\n"));
		while (Out.Contains(TEXT("\n\n\n")))
		{
			Out = Out.Replace(TEXT("\n\n\n"), TEXT("\n\n"));
		}
		return Out.Trim().TrimTrailing();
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
	// The server's welcome text is not shown in our panel. A hub may send it as CHAT_MOTD or in another type (seen on
	// a live hub, 2026-12-06: it arrived as plain lines with rich-text markup), so also drop anything carrying
	// UT font markup, which we cannot draw anyway. Dropped lines are logged with their type.
	const bool bMotdType = Message->Type == FName(TEXT("CHAT_MOTD"));
	if (bMotdType || Message->Message.Contains(TEXT("<UT.")))
	{
		++Dropped;
		if (Dropped <= 10)
		{
			UE_LOG(LogEnhancedMapVote, Log, TEXT("chat feed: dropped a server text line (type %s, %d chars): %s"),
				*Message->Type.ToString(), Message->Message.Len(), *Message->Message.Left(60).Replace(TEXT("\n"), TEXT(" ")));
		}
		return;
	}
	if (++Passed == 1)
	{
		UE_LOG(LogEnhancedMapVote, Log, TEXT("chat feed: first message passed the layout check"));
	}
	const FChatLine Line = Format(Message->Type, Message->Sender, Message->Message, Message->Color, Message->bMyChat,
		Message->TeamNum);
	if (Lines.Num() >= MaxLines)
	{
		Lines.RemoveAt(0);
	}
	Lines.Add(Line);
	OnLine.ExecuteIfBound(Line);
}

FLinearColor FChatFeed::NameColor(uint8 TeamNum)
{
	// UT's team order (red, blue, green, gold), lightened to read on the dark panel
	switch (TeamNum)
	{
	case 0: return FLinearColor(1.0f, 0.16f, 0.12f, 1.0f);
	case 1: return FLinearColor(0.16f, 0.42f, 1.0f, 1.0f);
	case 3: return FLinearColor(1.0f, 0.75f, 0.1f, 1.0f);
	default: return FLinearColor(0.15f, 0.85f, 0.2f, 1.0f);  // no team (255), and the third team
	}
}

FChatLine FChatFeed::Format(FName Type, const FString& Sender, const FString& Message, const FLinearColor& Color, bool bMine,
	uint8 TeamNum)
{
	FChatLine Line;
	Line.bMine = bMine;
	if (Type == FName(TEXT("CHAT_System")) || Type == FName(TEXT("CHAT_MOTD")))
	{
		Line.Text = StripMarkup(Message);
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
	Line.Name = (bTeam ? FString(TEXT("[Team] ")) : FString()) + (Name.IsEmpty() ? FString() : Name + TEXT(":"));
	Line.NameColor = NameColor(TeamNum);
	Line.Text = Tag + Body;
	return Line;
}

void FChatFeed::SelfTest()
{
	struct FCase { const TCHAR* Type; const TCHAR* Sender; const TCHAR* Message; const TCHAR* Name; const TCHAR* Text; };
	const FCase Cases[] = {
		{ TEXT("CHAT_Local"), TEXT("Bob"), TEXT("gg"), TEXT("Bob:"), TEXT("gg") },
		{ TEXT("CHAT_Team"), TEXT("Bob"), TEXT("gg"), TEXT("[Team] Bob:"), TEXT("gg") },
		{ TEXT("CHAT_Whisper"), TEXT("Bob"), TEXT("psst"), TEXT("Bob:"), TEXT("[whisper] psst") },
		{ TEXT("CHAT_System"), TEXT("Bob"), TEXT("Server notice"), TEXT(""), TEXT("Server notice") },
		{ TEXT("CHAT_System"), TEXT(""), TEXT("<UT.Font.NormalText.Huge.Bold>Hub</>\n\n\n\n<UT.Font.Tiny.Gold>a < b</>"), TEXT(""), TEXT("Hub\n\na < b") },
		{ TEXT("CHAT_Lobby"), TEXT(""), TEXT("[Amy] hello"), TEXT("Amy:"), TEXT("(from Game) hello") },
	};
	int32 Failures = 0;
	for (const FCase& C : Cases)
	{
		const FChatLine Got = Format(FName(C.Type), C.Sender, C.Message, FLinearColor::White, false, 255);
		if (Got.Name != C.Name || Got.Text != C.Text)
		{
			++Failures;
			UE_LOG(LogEnhancedMapVote, Warning, TEXT("chat format self-test: got '%s' '%s', expected '%s' '%s'"), *Got.Name, *Got.Text,
				C.Name, C.Text);
		}
	}
	UE_LOG(LogEnhancedMapVote, Log, TEXT("chat format self-test: %d of %d passed"), (int32)ARRAY_COUNT(Cases) - Failures, (int32)ARRAY_COUNT(Cases));
	const FLinearColor Red = NameColor(0), Blue = NameColor(1), Green = NameColor(255);
	const bool bColors = Red.R > Red.G && Red.R > Red.B && Blue.B > Blue.R && Blue.B > Blue.G && Green.G > Green.R && Green.G > Green.B;
	UE_LOG(LogEnhancedMapVote, Log, TEXT("chat name color self-test: %s"), bColors ? TEXT("passed") : TEXT("FAILED"));
}
