// Chat data shared by the feed, the game access and the window.
#pragma once

#include "CoreMinimal.h"
#include "Templates/SharedPointer.h"
#include "Delegates/Delegate.h"

class UUTLocalPlayer;  // only passed through; never dereferenced

// UT's chat message, copied from the mirror (UnrealTournament/Public/UTLocalPlayer.h). It is a plain C++ class that
// reflection cannot describe, so this layout was checked against the shipped client (build 3525360): the function
// that builds it allocates 0x50 bytes and stores each field at the offset asserted below (library
// docs/plugin-workflow.md). We only read these objects; the game creates and frees them.
class FStoredChatMessage : public TSharedFromThis<FStoredChatMessage>
{
public:
	FName Type;          // ChatDestinations, e.g. CHAT_Local
	FString Sender;
	FString Message;
	FLinearColor Color;  // team color for team messages
	int32 Timestamp;
	bool bMyChat;
	uint8 TeamNum;
};

static_assert(STRUCT_OFFSET(FStoredChatMessage, Type) == 0x10, "chat message layout");
static_assert(STRUCT_OFFSET(FStoredChatMessage, Sender) == 0x18, "chat message layout");
static_assert(STRUCT_OFFSET(FStoredChatMessage, Message) == 0x28, "chat message layout");
static_assert(STRUCT_OFFSET(FStoredChatMessage, Color) == 0x38, "chat message layout");
static_assert(STRUCT_OFFSET(FStoredChatMessage, Timestamp) == 0x48, "chat message layout");
static_assert(STRUCT_OFFSET(FStoredChatMessage, bMyChat) == 0x4C, "chat message layout");
static_assert(STRUCT_OFFSET(FStoredChatMessage, TeamNum) == 0x4D, "chat message layout");
static_assert(sizeof(FStoredChatMessage) == 0x50, "chat message size");

// The delegate type of UUTLocalPlayer::ChatArchiveChanged.
typedef TBaseDelegate<void, UUTLocalPlayer*, TSharedPtr<FStoredChatMessage>> FChatArchiveDelegate;

// One chat line as the window shows it (our own copy; holds nothing of the game's).
struct FChatLine
{
	FString Name;  // the speaker as shown, e.g. "Bob:" or "[Team] Bob:"; empty for system lines
	FString Text;
	FLinearColor NameColor = FLinearColor::White;  // the speaker's team; green without one
	FLinearColor Color = FLinearColor::White;      // the message
	bool bMine = false;
};
