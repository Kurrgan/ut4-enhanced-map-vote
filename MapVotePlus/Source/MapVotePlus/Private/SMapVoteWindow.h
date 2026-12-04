// The MapVotePlus window: search, nominated maps on top, compact list or thumbnails, Classic and Close.
// Pure engine Slate (no UT Slate classes). It knows nothing about the game: the module feeds it entries and
// handles the three actions it reports.
#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Styling/SlateBrush.h"
#include "Fonts/SlateFontInfo.h"
#include "UObject/WeakObjectPtr.h"

class STextBlock;
class SEditableTextBox;
class SVerticalBox;
class SWrapBox;
class SBox;
class SScrollBox;

struct FMapVoteEntry
{
	TWeakObjectPtr<UObject> Info;   // the AUTReplicatedMapInfo
	FString Title;
	FString Package;                // /Game/.../DM-Chill
	FString ShortName;              // DM-Chill
	int32 Votes = 0;
	TWeakObjectPtr<UObject> Screenshot;  // UTexture2D, set when the map's pak is present
};

DECLARE_DELEGATE_OneParam(FOnMapVoteChosen, const FString& /*Package*/);

class SMapVoteWindow : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SMapVoteWindow) {}
		SLATE_EVENT(FOnMapVoteChosen, OnVote)
		SLATE_EVENT(FSimpleDelegate, OnClassic)
		SLATE_EVENT(FSimpleDelegate, OnClose)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual ~SMapVoteWindow();

	// Called by the module about four times a second with the live vote state.
	void Update(const TArray<FMapVoteEntry>& NewEntries, int32 SecondsLeft, const FString& MyVotePackage);
	void FocusSearch();

	// Fuzzy match tier of an entry for a normalized query: 0 empty query, 1 prefix, 2 substring, 3 letters in
	// order, -1 no match. Public for the self-test in the module.
	static int32 MatchTier(const FString& NormQuery, const FString& Title, const FString& ShortName);
	static FString Normalize(const FString& In);

private:
	void RebuildList();
	void RebuildNominated();
	void OnSearchChanged(const FText& Text);
	FReply OnToggleView();
	FReply OnEntryClicked(FString Package);
	FReply OnClassicClicked();
	FReply OnCloseClicked();
	const FSlateBrush* ScreenshotBrush(const FMapVoteEntry& Entry);
	TSharedRef<SWidget> MakeRow(const FMapVoteEntry& Entry);
	TSharedRef<SWidget> MakeTile(const FMapVoteEntry& Entry);
	FText CountText() const;

	FOnMapVoteChosen OnVote;
	FSimpleDelegate OnClassic;
	FSimpleDelegate OnClose;

	TArray<FMapVoteEntry> Entries;
	FString Query;
	FString MyVote;
	bool bThumbnails = false;
	int32 ShownCount = 0;

	TSharedPtr<STextBlock> TimerText;
	TSharedPtr<STextBlock> PhaseText;
	TSharedPtr<STextBlock> CountLabel;
	TSharedPtr<STextBlock> ToggleLabel;
	TSharedPtr<STextBlock> MyVoteText;
	TSharedPtr<SEditableTextBox> SearchBox;
	TSharedPtr<SWrapBox> NominatedBox;
	TSharedPtr<SBox> ListHolder;

	FSlateBrush ShadeBrush;
	FSlateBrush PanelBrush;
	FSlateBrush RowBrush;
	FSlateBrush PlaceholderBrush;
	TMap<FString, TSharedPtr<FSlateBrush>> ShotBrushes;
	TArray<UObject*> RootedTextures;

	FSlateFontInfo FontTitle, FontTimer, FontLabel, FontRow, FontRowSmall, FontTile;
	FString LastListSignature;
	FString LastNominatedSignature;
};
