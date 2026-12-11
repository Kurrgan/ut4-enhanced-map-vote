// The EnhancedMapVote window (full screen): search, nominated maps on top, compact columns or thumbnails, starred
// maps first, a chat column on the right, and Close.
// Pure engine Slate (no UT Slate classes). It knows nothing about the game: the module feeds it entries and chat
// lines and handles the actions it reports.
#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Styling/SlateBrush.h"
#include "Fonts/SlateFontInfo.h"
#include "UObject/WeakObjectPtr.h"
#include "MapVoteSettings.h"
#include "ChatTypes.h"
#include "PlayerList.h"
#include "Rules.h"
#include "Framework/SlateDelegates.h"
#include "Styling/SlateTypes.h"

class STextBlock;
class SEditableTextBox;
class SVerticalBox;
class SWrapBox;
class SBox;
class SScrollBox;
class SScrollBar;
class SDPIScaler;

struct FMapVoteEntry
{
	TWeakObjectPtr<UObject> Info;   // the AUTReplicatedMapInfo
	FString Title;
	FString Package;                // /Game/.../DM-Chill
	FString ShortName;              // DM-Chill
	int32 Votes = 0;
	TWeakObjectPtr<UObject> Screenshot;  // UTexture2D, set when the map's pak is present and it has loaded
	FString ScreenshotRef;          // where the game loads that picture from
};

DECLARE_DELEGATE_OneParam(FOnMapVoteChosen, const FString& /*Package*/);
DECLARE_DELEGATE_TwoParams(FOnMapVoteChat, const FString& /*Text*/, bool /*bTeam*/);
DECLARE_DELEGATE_RetVal(bool, FIsConsoleOpen);

class SMapVoteWindow : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SMapVoteWindow) {}
		SLATE_EVENT(FOnMapVoteChosen, OnVote)
		SLATE_EVENT(FSimpleDelegate, OnClose)
		SLATE_EVENT(FOnMapVoteChat, OnChat)
		SLATE_EVENT(FIsConsoleOpen, ConsoleOpen)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;
	// Escape closes the window, even from a text box: it is taken before the focused box sees it, and acted on when
	// the key comes up.
	virtual FReply OnPreviewKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply OnKeyUp(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override;
	// So a click on empty space leaves the keyboard with this window, and Escape still reaches it.
	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual ~SMapVoteWindow();

	// Called by the module about four times a second with the live vote state.
	void Update(const TArray<FMapVoteEntry>& NewEntries, int32 SecondsLeft, const FString& MyVotePackage);
	void FocusSearch();

	// Chat. History is the lines from before the window opened; they do not count as unread.
	void SetChatHistory(const TArray<FChatLine>& History);
	void AddChatLine(const FChatLine& Line);
	// bAvailable false: the panel says so and takes no input. bTeamGame shows the Team button.
	void SetChatState(bool bAvailable, bool bTeamGame);

	// The player list beside the chat. Returns true when it changed and was redrawn.
	bool SetPlayers(const TArray<FPlayerRow>& Players);

	// Fuzzy match tier of an entry for a normalized query: 0 empty query, 1 prefix, 2 substring, 3 letters in
	// order, -1 no match. Public for the self-test in the module.
	static int32 MatchTier(const FString& NormQuery, const FString& Title, const FString& ShortName);
	static FString Normalize(const FString& In);

	// Display order of the entries (already sorted by title) for a normalized query: match tier first, and inside
	// each tier the starred maps lead. Public for the self-test.
	static TArray<const FMapVoteEntry*> Rank(const TArray<FMapVoteEntry>& Sorted, const FString& NormQuery, const TArray<FString>& Favorites);

private:
	void RebuildList();
	void CheckLatePictures();
	void YieldKeyboardToConsole();
	void ApplyLayout();
	float UiScale() const;
	bool IsFavorite(const FString& Package) const;
	FReply OnStarClicked(FString Package);
	TSharedRef<SWidget> MakeStar(const FString& Package);
	void RebuildNominated();
	bool UseThumbnails() const { return Settings.bThumbnails || bFinalRound; }  // the final round is always thumbnails
	void OnSearchChanged(const FText& Text);
	FReply OnToggleView();
	FReply OnEntryClicked(FString Package);
	FReply OnCloseClicked();
	TSharedRef<SWidget> MakeChatColumn();
	TSharedRef<SWidget> MakeChatPanel();
	TSharedRef<SWidget> MakePlayerPanel();
	TSharedRef<SWidget> MakeSidePanel(TSharedRef<STextBlock> Title, TSharedRef<SWidget> Content);
	TSharedRef<SWidget> MakeTypingRow();
	TSharedRef<SWidget> MakePlayerRow(const FPlayerRow& Player);
	void AppendChatWidget(const FChatLine& Line);
	void OnChatScrolled(float Offset);  // by the player
	void FollowChat();
	void UpdateChatToggle();
	FReply OnToggleChat();
	FReply OnChatMode(bool bTeam);
	void OnChatTextChanged(const FText& Text);
	void OnChatCommitted(const FText& Text, ETextCommit::Type CommitType);
	FSlateColor ChatModeColor(bool bTeam) const;
	EVisibility TeamButtonVisibility() const;
	EVisibility ChatInputVisibility() const;
	EVisibility ChatUnavailableVisibility() const;
	const FSlateBrush* ScreenshotBrush(const FMapVoteEntry& Entry);
	TSharedRef<SWidget> MakeRow(const FMapVoteEntry& Entry);
	TSharedRef<SWidget> MakeTile(const FMapVoteEntry& Entry);
	FText CountText() const;

	FOnMapVoteChosen OnVote;
	FSimpleDelegate OnClose;
	FOnMapVoteChat OnChat;
	FIsConsoleOpen ConsoleOpen;
	bool bGaveKeyboardToConsole = false;

	TSharedPtr<SBox> ChatColumn;
	TSharedPtr<SScrollBox> ChatScroll;
	TSharedPtr<SScrollBar> ChatBar;
	TSharedPtr<SEditableTextBox> ChatInput;
	TSharedPtr<STextBlock> ChatToggleLabel;
	TArray<TSharedRef<SWidget>> ChatWidgets;  // the lines in ChatScroll, oldest first
	Rules::FChatFollow ChatFollow;
	int32 UnreadChat = 0;
	bool bChatAvailable = true;
	bool bTeamGame = false;
	bool bTeamChat = false;

	TSharedPtr<SScrollBox> PlayerScroll;  // kept for the window's life, so redrawing keeps the position
	TSharedPtr<STextBlock> PlayerCountLabel;
	FString LastPlayerSignature;

	TArray<FMapVoteEntry> Entries;
	FString Query;
	FString MyVote;
	FMapVoteSettings Settings;
	FVector2D PixelSize = FVector2D(1920.0f, 1080.0f);  // our size on screen, from the last tick
	float BoxScale = 1.0f;  // what UT's container already scales us by, from the last tick
	int32 Columns = 3;       // compact list
	float RowWidth = 600.0f; // compact list, in slate units
	float TileWidth = 266.0f; // thumbnails
	TSharedPtr<SScrollBar> MapBar;
	int32 ShownCount = 0;

	TSharedPtr<STextBlock> TimerText;
	TSharedPtr<STextBlock> PhaseText;
	TSharedPtr<STextBlock> CountLabel;
	TSharedPtr<STextBlock> ToggleLabel;
	TSharedPtr<STextBlock> MyVoteText;
	TSharedPtr<SEditableTextBox> SearchBox;
	TSharedPtr<SWrapBox> NominatedBox;
	TSharedPtr<SScrollBox> Scroll;  // kept for the window's life, so rebuilding the list keeps the position

	FSlateBrush PanelBrush;
	FSlateBrush RowBrush;
	FSlateBrush PlaceholderBrush;
	FSlateBrush ChatBrush;
	TMap<FString, TSharedPtr<FSlateBrush>> ShotBrushes;
	TMap<FString, TSharedPtr<FSlateBrush>> FileBrushes;  // pictures shipped with the plugin
	TArray<UObject*> RootedTextures;

	FSlateFontInfo FontTitle, FontTimer, FontLabel, FontRow, FontRowSmall, FontTile, FontStar, FontChatName, FontTag, FontGroup;
	FString LastListSignature;
	FString LastNominatedSignature;
	FString DrawnPictures;                // which entries had their picture at the last picture check that redrew
	double LastPictureRedraw = -1000.0;
	bool bFinalRound = false;
	bool bEscapeDown = false;  // we saw Escape go down, so its release is ours
};
