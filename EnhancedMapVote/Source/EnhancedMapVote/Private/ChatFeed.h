// The game's chat, received the way the stock chat panel receives it: a subscription to the local player's chat
// archive delegate. Keeps the last lines for the whole session, so the window opens with the recent chat.
#pragma once

#include "CoreMinimal.h"
#include "UObject/WeakObjectPtr.h"
#include "ChatTypes.h"

DECLARE_DELEGATE_OneParam(FOnChatLine, const FChatLine&);

class FChatFeed
{
public:
	static const int32 MaxLines = 200;

	void Subscribe(UObject* LocalPlayer);
	void Unsubscribe();
	bool IsSubscribed() const { return Player.IsValid(); }
	// False once messages failed the layout check before any passed: the chat panel must then stay off.
	bool IsHealthy() const { return !bBroken; }
	const TArray<FChatLine>& GetLines() const { return Lines; }

	FOnChatLine OnLine;

	// How a message reads in our window. Public for the self-test.
	static FChatLine Format(FName Type, const FString& Sender, const FString& Message, const FLinearColor& Color, bool bMine,
		uint8 TeamNum);
	// The color of a speaker's name: their team's, or green without a team (deathmatch, hub messages).
	static FLinearColor NameColor(uint8 TeamNum);
	static void SelfTest();

private:
	void Receive(UUTLocalPlayer* LocalPlayer, TSharedPtr<FStoredChatMessage> Message);

	TWeakObjectPtr<UObject> Player;
	FDelegateHandle Handle;
	TArray<FChatLine> Lines;
	int32 Passed = 0;
	int32 Failed = 0;
	int32 Dropped = 0;
	bool bBroken = false;
};
