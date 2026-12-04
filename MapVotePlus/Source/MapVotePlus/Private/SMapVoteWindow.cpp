#include "SMapVoteWindow.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Images/SImage.h"
#include "Framework/Application/SlateApplication.h"
#include "Misc/Paths.h"

namespace
{
	FSlateBrush ColorBrush(const FLinearColor& Color)
	{
		FSlateBrush B;
		B.DrawAs = ESlateBrushDrawType::Image;
		B.TintColor = FSlateColor(Color);
		return B;
	}

	FSlateFontInfo Lato(bool bBold, int32 Size)
	{
		// UT's own font files, as SUTStyle uses them (GameContentDir/RestrictedAssets/Slate/UTStyle/Fonts/Lato).
		return FSlateFontInfo(FPaths::GameContentDir() / TEXT("RestrictedAssets/Slate/UTStyle/Fonts/Lato") /
			(bBold ? TEXT("Lato-Bold.ttf") : TEXT("Lato-Regular.ttf")), (uint16)Size);
	}

	const FLinearColor Gold(1.0f, 0.78f, 0.2f, 1.0f);
	const FLinearColor Dim(0.65f, 0.65f, 0.7f, 1.0f);
	const FLinearColor MineTint(0.25f, 0.55f, 0.25f, 1.0f);
	const FLinearColor RowTint(0.18f, 0.18f, 0.22f, 1.0f);
}

void SMapVoteWindow::Construct(const FArguments& InArgs)
{
	OnVote = InArgs._OnVote;
	OnClassic = InArgs._OnClassic;
	OnClose = InArgs._OnClose;

	ShadeBrush = ColorBrush(FLinearColor(0.0f, 0.0f, 0.0f, 0.75f));
	PanelBrush = ColorBrush(FLinearColor(0.05f, 0.05f, 0.07f, 0.97f));
	RowBrush = ColorBrush(FLinearColor(1.0f, 1.0f, 1.0f, 1.0f));
	PlaceholderBrush = ColorBrush(FLinearColor(0.09f, 0.09f, 0.12f, 1.0f));
	FontTitle = Lato(true, 28);
	FontTimer = Lato(true, 24);
	FontLabel = Lato(true, 14);
	FontRow = Lato(false, 15);
	FontRowSmall = Lato(false, 11);
	FontTile = Lato(true, 18);

	ChildSlot
	[
		SNew(SBorder)
		.BorderImage(&ShadeBrush)
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			SNew(SBox)
			.WidthOverride(1200.0f)
			.HeightOverride(860.0f)
			[
				SNew(SBorder)
				.BorderImage(&PanelBrush)
				.Padding(FMargin(24.0f, 18.0f))
				[
					SNew(SVerticalBox)
					// header: title, phase, countdown
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 10)
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
						[
							SNew(STextBlock).Text(FText::FromString(TEXT("MAP VOTE"))).Font(FontTitle)
						]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 18, 0)
						[
							SAssignNew(PhaseText, STextBlock).Font(FontLabel).ColorAndOpacity(FSlateColor(Gold))
						]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
						[
							SAssignNew(TimerText, STextBlock).Font(FontTimer).ColorAndOpacity(FSlateColor(Gold))
						]
					]
					// search row: box, count, view toggle
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 12)
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
						[
							SAssignNew(SearchBox, SEditableTextBox)
							.Font(FontRow)
							.HintText(FText::FromString(TEXT("Search maps (try part of a name, e.g. fce)")))
							.OnTextChanged(this, &SMapVoteWindow::OnSearchChanged)
						]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(14, 0)
						[
							SAssignNew(CountLabel, STextBlock).Font(FontRowSmall).ColorAndOpacity(FSlateColor(Dim))
						]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
						[
							SNew(SButton)
							.ContentPadding(FMargin(12.0f, 4.0f))
							.OnClicked(this, &SMapVoteWindow::OnToggleView)
							[
								SAssignNew(ToggleLabel, STextBlock).Font(FontRowSmall).Text(FText::FromString(TEXT("Thumbnails")))
							]
						]
					]
					// nominated maps
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
					[
						SNew(STextBlock).Text(FText::FromString(TEXT("NOMINATED"))).Font(FontLabel).ColorAndOpacity(FSlateColor(Dim))
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 12)
					[
						SAssignNew(NominatedBox, SWrapBox).UseAllottedWidth(true).InnerSlotPadding(FVector2D(8.0f, 6.0f))
					]
					// all maps
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
					[
						SNew(STextBlock).Text(FText::FromString(TEXT("ALL MAPS"))).Font(FontLabel).ColorAndOpacity(FSlateColor(Dim))
					]
					+ SVerticalBox::Slot().FillHeight(1.0f)
					[
						SAssignNew(ListHolder, SBox)
					]
					// footer
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 12, 0, 0)
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
						[
							SAssignNew(MyVoteText, STextBlock).Font(FontRowSmall).ColorAndOpacity(FSlateColor(Dim))
						]
						+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0)
						[
							SNew(SButton).ContentPadding(FMargin(14.0f, 6.0f)).OnClicked(this, &SMapVoteWindow::OnClassicClicked)
							[
								SNew(STextBlock).Font(FontRowSmall).Text(FText::FromString(TEXT("Classic vote")))
							]
						]
						+ SHorizontalBox::Slot().AutoWidth()
						[
							SNew(SButton).ContentPadding(FMargin(14.0f, 6.0f)).OnClicked(this, &SMapVoteWindow::OnCloseClicked)
							[
								SNew(STextBlock).Font(FontRowSmall).Text(FText::FromString(TEXT("Close")))
							]
						]
					]
				]
			]
		]
	];
	RebuildList();
	RebuildNominated();
}

SMapVoteWindow::~SMapVoteWindow()
{
	for (UObject* Tex : RootedTextures)
	{
		Tex->RemoveFromRoot();
	}
}

FString SMapVoteWindow::Normalize(const FString& In)
{
	FString Out;
	Out.Reserve(In.Len());
	for (TCHAR C : In)
	{
		if (FChar::IsAlnum(C))
		{
			Out.AppendChar(FChar::ToLower(C));
		}
	}
	return Out;
}

int32 SMapVoteWindow::MatchTier(const FString& NormQuery, const FString& Title, const FString& ShortName)
{
	if (NormQuery.IsEmpty())
	{
		return 0;
	}
	FString Bare = ShortName;  // DM-Chill -> Chill
	int32 Dash;
	if (Bare.FindChar(TEXT('-'), Dash))
	{
		Bare = Bare.Mid(Dash + 1);
	}
	const FString Keys[] = { Normalize(Title), Normalize(Bare), Normalize(ShortName) };
	for (const FString& K : Keys)
	{
		if (K.StartsWith(NormQuery))
		{
			return 1;
		}
	}
	for (const FString& K : Keys)
	{
		if (K.Contains(NormQuery))
		{
			return 2;
		}
	}
	for (const FString& K : Keys)
	{
		int32 Pos = 0;
		bool bAll = true;
		for (TCHAR C : NormQuery)
		{
			int32 Found = INDEX_NONE;
			for (int32 i = Pos; i < K.Len(); ++i)
			{
				if (K[i] == C)
				{
					Found = i;
					break;
				}
			}
			if (Found == INDEX_NONE)
			{
				bAll = false;
				break;
			}
			Pos = Found + 1;
		}
		if (bAll)
		{
			return 3;
		}
	}
	return -1;
}

void SMapVoteWindow::Update(const TArray<FMapVoteEntry>& NewEntries, int32 SecondsLeft, const FString& MyVotePackage)
{
	Entries = NewEntries;
	Entries.Sort([](const FMapVoteEntry& A, const FMapVoteEntry& B) { return A.Title.Compare(B.Title, ESearchCase::IgnoreCase) < 0; });
	MyVote = MyVotePackage;

	TimerText->SetText(FText::FromString(FString::Printf(TEXT("%d:%02d"), FMath::Max(SecondsLeft, 0) / 60, FMath::Max(SecondsLeft, 0) % 60)));
	PhaseText->SetText(FText::FromString(SecondsLeft <= 10 ? TEXT("FINAL ROUND") : TEXT("")));

	FString MyTitle;
	for (const FMapVoteEntry& E : Entries)
	{
		if (E.Package == MyVote)
		{
			MyTitle = E.Title;
		}
	}
	MyVoteText->SetText(FText::FromString(MyTitle.IsEmpty() ? TEXT("Click a map to vote. You can change your vote.")
		: FString::Printf(TEXT("Your vote: %s"), *MyTitle)));

	// rebuild only what changed: the list on new maps, votes, my vote, query or view; the strip on votes
	FString ListSig = FString::Printf(TEXT("%d|%s|%s|"), bThumbnails ? 1 : 0, *Query, *MyVote);
	FString NomSig = MyVote + TEXT("|");
	for (const FMapVoteEntry& E : Entries)
	{
		ListSig += FString::Printf(TEXT("%s=%d,"), *E.Package, E.Votes);
		if (E.Votes > 0)
		{
			NomSig += FString::Printf(TEXT("%s=%d,"), *E.Package, E.Votes);
		}
	}
	if (ListSig != LastListSignature)
	{
		LastListSignature = ListSig;
		RebuildList();
	}
	if (NomSig != LastNominatedSignature)
	{
		LastNominatedSignature = NomSig;
		RebuildNominated();
	}
}

void SMapVoteWindow::FocusSearch()
{
	if (SearchBox.IsValid())
	{
		FSlateApplication::Get().SetKeyboardFocus(SearchBox, EFocusCause::SetDirectly);
	}
}

void SMapVoteWindow::OnSearchChanged(const FText& Text)
{
	Query = Normalize(Text.ToString());
	LastListSignature.Empty();
	RebuildList();
}

FReply SMapVoteWindow::OnToggleView()
{
	bThumbnails = !bThumbnails;
	ToggleLabel->SetText(FText::FromString(bThumbnails ? TEXT("Compact list") : TEXT("Thumbnails")));
	LastListSignature.Empty();
	RebuildList();
	return FReply::Handled();
}

FReply SMapVoteWindow::OnEntryClicked(FString Package)
{
	OnVote.ExecuteIfBound(Package);
	return FReply::Handled();
}

FReply SMapVoteWindow::OnClassicClicked()
{
	OnClassic.ExecuteIfBound();
	return FReply::Handled();
}

FReply SMapVoteWindow::OnCloseClicked()
{
	OnClose.ExecuteIfBound();
	return FReply::Handled();
}

const FSlateBrush* SMapVoteWindow::ScreenshotBrush(const FMapVoteEntry& Entry)
{
	UObject* Tex = Entry.Screenshot.Get();
	if (!Tex)
	{
		return nullptr;
	}
	TSharedPtr<FSlateBrush>& Brush = ShotBrushes.FindOrAdd(Entry.Package);
	if (!Brush.IsValid())
	{
		// keep the texture alive while we draw it: the map info that holds it may be destroyed by the cull
		Tex->AddToRoot();
		RootedTextures.Add(Tex);
		Brush = MakeShareable(new FSlateBrush());
		Brush->DrawAs = ESlateBrushDrawType::Image;
		Brush->ImageSize = FVector2D(256.0f, 128.0f);
		Brush->SetResourceObject(Tex);
	}
	return Brush.Get();
}

TSharedRef<SWidget> SMapVoteWindow::MakeRow(const FMapVoteEntry& Entry)
{
	const bool bMine = Entry.Package == MyVote;
	return SNew(SButton)
		.ButtonColorAndOpacity(bMine ? MineTint : RowTint)
		.ContentPadding(FMargin(10.0f, 5.0f))
		.OnClicked(this, &SMapVoteWindow::OnEntryClicked, Entry.Package)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).WidthOverride(48.0f)
				[
					SNew(STextBlock).Font(FontRow).ColorAndOpacity(FSlateColor(Entry.Votes > 0 ? Gold : Dim))
					.Text(FText::FromString(FString::FromInt(Entry.Votes)))
				]
			]
			+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
			[
				SNew(STextBlock).Font(FontRow).Text(FText::FromString(Entry.Title))
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(STextBlock).Font(FontRowSmall).ColorAndOpacity(FSlateColor(Dim))
				.Text(FText::FromString(Entry.ShortName != Entry.Title ? Entry.ShortName : FString()))
			]
		];
}

TSharedRef<SWidget> SMapVoteWindow::MakeTile(const FMapVoteEntry& Entry)
{
	const bool bMine = Entry.Package == MyVote;
	const FSlateBrush* Shot = ScreenshotBrush(Entry);
	TSharedRef<SOverlay> Face = SNew(SOverlay);
	if (Shot)
	{
		Face->AddSlot()[SNew(SImage).Image(Shot)];
	}
	else
	{
		// no screenshot (map pak not installed): a dark tile with the map's name instead of a black image
		Face->AddSlot()
		[
			SNew(SBorder).BorderImage(&PlaceholderBrush).HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(8.0f)
			[
				SNew(STextBlock).Font(FontTile).AutoWrapText(true).Justification(ETextJustify::Center)
				.Text(FText::FromString(Entry.Title))
			]
		];
	}
	return SNew(SButton)
		.ButtonColorAndOpacity(bMine ? MineTint : RowTint)
		.ContentPadding(FMargin(3.0f))
		.OnClicked(this, &SMapVoteWindow::OnEntryClicked, Entry.Package)
		[
			SNew(SBox).WidthOverride(256.0f).HeightOverride(158.0f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().FillHeight(1.0f)[Face]
				+ SVerticalBox::Slot().AutoHeight().Padding(4, 3)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.0f)
					[
						SNew(STextBlock).Font(FontRowSmall).Text(FText::FromString(Entry.Title))
					]
					+ SHorizontalBox::Slot().AutoWidth()
					[
						SNew(STextBlock).Font(FontRowSmall).ColorAndOpacity(FSlateColor(Entry.Votes > 0 ? Gold : Dim))
						.Text(FText::FromString(FString::FromInt(Entry.Votes)))
					]
				]
			]
		];
}

void SMapVoteWindow::RebuildList()
{
	if (!ListHolder.IsValid())
	{
		return;
	}
	TArray<const FMapVoteEntry*> Ranked;
	for (int32 Tier = 0; Tier <= 3; ++Tier)
	{
		for (const FMapVoteEntry& E : Entries)
		{
			if (MatchTier(Query, E.Title, E.ShortName) == Tier)
			{
				Ranked.Add(&E);
			}
		}
	}
	ShownCount = Ranked.Num();
	CountLabel->SetText(CountText());

	TSharedRef<SScrollBox> Scroll = SNew(SScrollBox);
	if (bThumbnails)
	{
		TSharedRef<SWrapBox> Wrap = SNew(SWrapBox).UseAllottedWidth(true).InnerSlotPadding(FVector2D(8.0f, 8.0f));
		for (const FMapVoteEntry* E : Ranked)
		{
			Wrap->AddSlot()[MakeTile(*E)];
		}
		Scroll->AddSlot()[Wrap];
	}
	else
	{
		TSharedRef<SVerticalBox> Rows = SNew(SVerticalBox);
		for (const FMapVoteEntry* E : Ranked)
		{
			Rows->AddSlot().AutoHeight().Padding(0, 0, 0, 3)[MakeRow(*E)];
		}
		Scroll->AddSlot()[Rows];
	}
	if (Ranked.Num() == 0 && Entries.Num() > 0)
	{
		Scroll->AddSlot()
		[
			SNew(STextBlock).Font(FontRow).ColorAndOpacity(FSlateColor(Dim)).Text(FText::FromString(TEXT("No map matches the search.")))
		];
	}
	else if (Entries.Num() == 0)
	{
		Scroll->AddSlot()
		[
			SNew(STextBlock).Font(FontRow).ColorAndOpacity(FSlateColor(Dim)).Text(FText::FromString(TEXT("Receiving the map list...")))
		];
	}
	ListHolder->SetContent(Scroll);
}

void SMapVoteWindow::RebuildNominated()
{
	if (!NominatedBox.IsValid())
	{
		return;
	}
	NominatedBox->ClearChildren();
	TArray<const FMapVoteEntry*> Voted;
	for (const FMapVoteEntry& E : Entries)
	{
		if (E.Votes > 0)
		{
			Voted.Add(&E);
		}
	}
	Voted.Sort([](const FMapVoteEntry& A, const FMapVoteEntry& B)
	{
		return A.Votes != B.Votes ? A.Votes > B.Votes : A.Title.Compare(B.Title, ESearchCase::IgnoreCase) < 0;
	});
	if (Voted.Num() == 0)
	{
		NominatedBox->AddSlot()
		[
			SNew(STextBlock).Font(FontRowSmall).ColorAndOpacity(FSlateColor(Dim)).Text(FText::FromString(TEXT("No votes yet.")))
		];
		return;
	}
	for (const FMapVoteEntry* E : Voted)
	{
		const bool bMine = E->Package == MyVote;
		NominatedBox->AddSlot()
		[
			SNew(SButton)
			.ButtonColorAndOpacity(bMine ? MineTint : RowTint)
			.ContentPadding(FMargin(10.0f, 4.0f))
			.OnClicked(this, &SMapVoteWindow::OnEntryClicked, E->Package)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 8, 0)
				[
					SNew(STextBlock).Font(FontRow).ColorAndOpacity(FSlateColor(Gold)).Text(FText::FromString(FString::FromInt(E->Votes)))
				]
				+ SHorizontalBox::Slot().AutoWidth()
				[
					SNew(STextBlock).Font(FontRow).Text(FText::FromString(E->Title))
				]
			]
		];
	}
}

FText SMapVoteWindow::CountText() const
{
	return FText::FromString(FString::Printf(TEXT("%d of %d maps"), ShownCount, Entries.Num()));
}
