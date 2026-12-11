#include "SMapVoteWindow.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SDPIScaler.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SScrollBar.h"
#include "ChatFeed.h"
#include "Rules.h"
#include "Thumbnails.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Images/SImage.h"
#include "Framework/Application/SlateApplication.h"
#include "InputCoreTypes.h"
#include "Styling/CoreStyle.h"
#include "SNullWidget.h"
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
	const FLinearColor MapName(0.831f, 0.799f, 0.716f, 1.0f);  // map names, in tiles and rows: off-white #EBE7DC (linear values)
	const FLinearColor Dim(0.65f, 0.65f, 0.7f, 1.0f);
	const FLinearColor MineTint(0.25f, 0.55f, 0.25f, 1.0f);
	const FLinearColor RowTint(0.18f, 0.18f, 0.22f, 1.0f);

	// the favorite button (linear values). Gold at 65% when the map is a favorite, dark when not; more solid under the
	// mouse. The star on it is a tinted picture: dark and filled, or a pale outline.
	const FLinearColor StarOnFill(1.0f, 0.539f, 0.0103f, 0.65f);   // #FFC21A
	const FLinearColor StarOffFill(0.008f, 0.0075f, 0.011f, 0.6f); // #16151B
	const FLinearColor StarOnInk(0.0232f, 0.016f, 0.0015f, 1.0f);  // #2A2205
	const FLinearColor StarOffInk(1.0f, 1.0f, 1.0f, 0.7f);
	const float StarHoverAlpha = 0.85f;

	const FLinearColor BoxFill(0.022f, 0.022f, 0.032f, 1.0f);  // chat and player boxes: darker than the panel
	const FLinearColor BoxEdge(0.12f, 0.12f, 0.16f, 1.0f);

	// layout in slate units (before the scale)
	const float PanelPadX = 24.0f;
	// The map list's scroll bar sits in a gutter outside the content. Every other part keeps the same distance from the
	// panel's right side, so search row, maps, timer and footer buttons end on one line.
	const float Gutter = 20.0f;
	const float MinRowWidth = 520.0f;
	const float ColumnGap = 8.0f;
	const float TileMinWidth = 266.0f;  // thumbnails stretch from here to fill the row
	const float TileChrome = 10.0f;     // button border around a tile's picture
	const float TileCaption = 26.0f;
	const float TileAspect = 132.0f / 256.0f;
	const float HeadRowHeight = 36.0f;  // the search row and the CHAT and PLAYERS titles share this line
	const float HeadRowGap = 12.0f;
	const float SideGap = 4.0f;         // after the gutter, before the chat
	const float ChatPanelWidth = 424.0f;
	const float PlayerListWidth = 200.0f;  // right of the chat, shown and hidden with it
	const float PlayerListGap = 12.0f;
	const float SideWidth = SideGap + ChatPanelWidth + PlayerListGap + PlayerListWidth + Gutter;
	const float TypingRowHeight = 32.0f;
	const float PlayerTextWidth = 156.0f;  // room for a name and its tags inside the player box, beside a scroll bar
	const float AdminTagWidth = 48.0f;
	const float SpecTagWidth = 40.0f;
	const FLinearColor HeadingText(0.3f, 0.3f, 0.36f, 1.0f);  // team headings in the player list
	const int32 MaxChatInput = 384;  // UT's MAX_CHAT_TEXT_SIZE
	const float MaxNameWidth = 170.0f;  // a longer name wraps, so the message keeps room
}

void SMapVoteWindow::Construct(const FArguments& InArgs)
{
	OnVote = InArgs._OnVote;
	OnClose = InArgs._OnClose;
	OnChat = InArgs._OnChat;
	ConsoleOpen = InArgs._ConsoleOpen;

	Settings = FMapVoteSettings::Load();
	ChatBrush = ColorBrush(FLinearColor(1.0f, 1.0f, 1.0f, 1.0f));
	PanelBrush = ColorBrush(FLinearColor(0.05f, 0.05f, 0.07f, 1.0f));
	RowBrush = ColorBrush(FLinearColor(1.0f, 1.0f, 1.0f, 1.0f));
	PlaceholderBrush = ColorBrush(FLinearColor(0.09f, 0.09f, 0.12f, 1.0f));
	FontTitle = Lato(true, 28);
	FontTimer = Lato(true, 24);
	FontLabel = Lato(true, 14);
	FontRow = Lato(false, 19);
	FontRowSmall = Lato(false, 13);
	FontChatName = Lato(true, 13);
	FontTag = Lato(false, 11);
	FontGroup = Lato(false, 10);
	SAssignNew(MapBar, SScrollBar);
	FontTile = Lato(true, 18);
	FontStar = Lato(true, 24);

	// one opaque panel over UT's whole 16:9 box: it hides the stock window, whose mouse cursor and input mode we use
	ChildSlot
	[
			SNew(SDPIScaler)
			.DPIScale(this, &SMapVoteWindow::UiScale)
			[
				SNew(SBorder)
				.BorderImage(&PanelBrush)
				.Padding(FMargin(PanelPadX, 18.0f, PanelPadX - Gutter, 18.0f))
				[
					SNew(SVerticalBox)
					// header: title, phase, countdown
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, Gutter, 10)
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
					// maps on the left, chat and players on the right
					+ SVerticalBox::Slot().FillHeight(1.0f)
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().FillWidth(1.0f)
						[
							SNew(SVerticalBox)
							// search row: box, count, view toggle, chat toggle
							+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, Gutter, HeadRowGap)
							[
								SNew(SBox).HeightOverride(HeadRowHeight)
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
											SAssignNew(ToggleLabel, STextBlock).Font(FontRowSmall)
												.Text(FText::FromString(Settings.bThumbnails ? TEXT("Compact list") : TEXT("Thumbnails")))
										]
									]
									+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(8, 0, 0, 0)
									[
										SNew(SButton)
										.ContentPadding(FMargin(12.0f, 4.0f))
										.OnClicked(this, &SMapVoteWindow::OnToggleChat)
										[
											SAssignNew(ChatToggleLabel, STextBlock).Font(FontRowSmall)
										]
									]
								]
							]
							// nominated maps
							+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, Gutter, 4)
							[
								SNew(STextBlock).Text(FText::FromString(TEXT("NOMINATED"))).Font(FontLabel).ColorAndOpacity(FSlateColor(Dim))
							]
							+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, Gutter, 12)
							[
								SAssignNew(NominatedBox, SWrapBox).UseAllottedWidth(true).InnerSlotPadding(FVector2D(8.0f, 6.0f))
							]
							// all maps
							+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, Gutter, 4)
							[
								SNew(STextBlock).Text(FText::FromString(TEXT("ALL MAPS"))).Font(FontLabel).ColorAndOpacity(FSlateColor(Dim))
							]
							+ SVerticalBox::Slot().FillHeight(1.0f)
							[
								SNew(SHorizontalBox)
								+ SHorizontalBox::Slot().FillWidth(1.0f)
								[
									SAssignNew(Scroll, SScrollBox).ExternalScrollbar(MapBar)
								]
								+ SHorizontalBox::Slot().AutoWidth()
								[
									SNew(SBox).WidthOverride(Gutter).HAlign(HAlign_Center)
									[
										MapBar.ToSharedRef()
									]
								]
							]
						]
						+ SHorizontalBox::Slot().AutoWidth()
						[
							MakeChatColumn()
						]
					]
					// footer
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 12, Gutter, 0)
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
						[
							SAssignNew(MyVoteText, STextBlock).Font(FontRowSmall).ColorAndOpacity(FSlateColor(Dim))
						]
						+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0, 0, 0)
						[
							SNew(SButton).ContentPadding(FMargin(14.0f, 6.0f)).OnClicked(this, &SMapVoteWindow::OnCloseClicked)
							[
								SNew(STextBlock).Font(FontRowSmall).Text(FText::FromString(TEXT("Close")))
							]
						]
					]
				]
			]
	];
	UpdateChatToggle();
	ApplyLayout();
	RebuildList();
	RebuildNominated();
}

TSharedRef<SWidget> SMapVoteWindow::MakeChatColumn()
{
	return SAssignNew(ChatColumn, SBox)
		.WidthOverride(SideWidth)
		.Padding(FMargin(SideGap, 0.0f, Gutter, 0.0f))
		.Visibility(Settings.bShowChat ? EVisibility::Visible : EVisibility::Collapsed)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().FillHeight(1.0f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.0f)
				[
					MakeChatPanel()
				]
				+ SHorizontalBox::Slot().AutoWidth().Padding(PlayerListGap, 0.0f, 0.0f, 0.0f)
				[
					SNew(SBox).WidthOverride(PlayerListWidth)
					[
						MakePlayerPanel()
					]
				]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 8, 0, 0)
			[
				MakeTypingRow()
			]
		];
}

// A title on the search row's line, and under it a dark box with a thin edge.
TSharedRef<SWidget> SMapVoteWindow::MakeSidePanel(TSharedRef<STextBlock> Title, TSharedRef<SWidget> Content)
{
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, HeadRowGap)
		[
			SNew(SBox).HeightOverride(HeadRowHeight).VAlign(VAlign_Center)
			[
				Title
			]
		]
		+ SVerticalBox::Slot().FillHeight(1.0f)
		[
			SNew(SBorder).BorderImage(&ChatBrush).BorderBackgroundColor(FSlateColor(BoxEdge)).Padding(1.0f)
			[
				SNew(SBorder).BorderImage(&ChatBrush).BorderBackgroundColor(FSlateColor(BoxFill)).Padding(8.0f)
				[
					Content
				]
			]
		];
}

TSharedRef<SWidget> SMapVoteWindow::MakeChatPanel()
{
	SAssignNew(ChatBar, SScrollBar);
	return MakeSidePanel(
		SNew(STextBlock).Text(FText::FromString(TEXT("CHAT"))).Font(FontLabel).ColorAndOpacity(FSlateColor(Dim)),
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.0f)
		[
			SAssignNew(ChatScroll, SScrollBox).ExternalScrollbar(ChatBar)
			.OnUserScrolled(this, &SMapVoteWindow::OnChatScrolled)
		]
		+ SHorizontalBox::Slot().AutoWidth()
		[
			ChatBar.ToSharedRef()
		]);
}

TSharedRef<SWidget> SMapVoteWindow::MakePlayerPanel()
{
	TSharedRef<STextBlock> Title = SAssignNew(PlayerCountLabel, STextBlock).Text(FText::FromString(TEXT("PLAYERS")))
		.Font(FontLabel).ColorAndOpacity(FSlateColor(Dim));
	return MakeSidePanel(Title, SAssignNew(PlayerScroll, SScrollBox));
}

// All, Team and the text field in one row under both boxes; a notice takes its place when chat is unavailable.
TSharedRef<SWidget> SMapVoteWindow::MakeTypingRow()
{
	return SNew(SBox).HeightOverride(TypingRowHeight)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(STextBlock).Font(FontRowSmall).ColorAndOpacity(FSlateColor(Gold)).AutoWrapText(true)
				.Text(FText::FromString(TEXT("Chat unavailable. Close this window to chat from the classic one.")))
				.Visibility(this, &SMapVoteWindow::ChatUnavailableVisibility)
			]
			+ SVerticalBox::Slot().FillHeight(1.0f)
			[
				SNew(SHorizontalBox)
				.Visibility(this, &SMapVoteWindow::ChatInputVisibility)
				+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 6, 0)
				[
					SNew(SButton).ContentPadding(FMargin(12.0f, 0.0f)).VAlign(VAlign_Center)
					.ButtonColorAndOpacity(this, &SMapVoteWindow::ChatModeColor, false)
					.OnClicked(this, &SMapVoteWindow::OnChatMode, false)
					[
						SNew(STextBlock).Font(FontRowSmall).Text(FText::FromString(TEXT("All")))
					]
				]
				+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 6, 0)
				[
					SNew(SButton).ContentPadding(FMargin(12.0f, 0.0f)).VAlign(VAlign_Center)
					.Visibility(this, &SMapVoteWindow::TeamButtonVisibility)
					.ButtonColorAndOpacity(this, &SMapVoteWindow::ChatModeColor, true)
					.OnClicked(this, &SMapVoteWindow::OnChatMode, true)
					[
						SNew(STextBlock).Font(FontRowSmall).Text(FText::FromString(TEXT("Team")))
					]
				]
				+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
				[
					SAssignNew(ChatInput, SEditableTextBox)
					.Font(FontRowSmall)
					.HintText(FText::FromString(TEXT("Say something, then press Enter")))
					.ClearKeyboardFocusOnCommit(false)
					.OnTextChanged(this, &SMapVoteWindow::OnChatTextChanged)
					.OnTextCommitted(this, &SMapVoteWindow::OnChatCommitted)
				]
			]
		];
}

bool SMapVoteWindow::SetPlayers(const TArray<FPlayerRow>& Players)
{
	// the count leads, so an empty list still differs from "nothing drawn yet"
	FString Signature = FString::Printf(TEXT("%d %d"), Players.Num(), bTeamGame ? 1 : 0);
	for (const FPlayerRow& P : Players)
	{
		Signature += FString::Printf(TEXT("\n%d%d%d%d%d %s"), (int32)P.TeamNum, P.bAdmin ? 1 : 0, P.bSpectator ? 1 : 0,
			P.bBot ? 1 : 0, P.bMine ? 1 : 0, *P.Name);
	}
	if (Signature == LastPlayerSignature)
	{
		return false;
	}
	LastPlayerSignature = Signature;

	PlayerCountLabel->SetText(FText::FromString(FString::Printf(TEXT("PLAYERS (%d)"), Players.Num())));
	PlayerScroll->ClearChildren();
	if (Players.Num() == 0)
	{
		PlayerScroll->AddSlot()
		[
			SNew(STextBlock).Font(FontRowSmall).ColorAndOpacity(FSlateColor(Dim)).Text(FText::FromString(TEXT("No players")))
		];
	}
	FString Group;
	for (int32 i = 0; i < Players.Num(); ++i)
	{
		const FString Heading = PlayerList::Heading(Players[i], bTeamGame);
		if (!Heading.IsEmpty() && Heading != Group)
		{
			// the rows are sorted by group, so the group's rows follow each other
			int32 Count = 0;
			while (i + Count < Players.Num() && PlayerList::Heading(Players[i + Count], bTeamGame) == Heading)
			{
				++Count;
			}
			const bool bTeamHeading = !Players[i].bSpectator && Players[i].TeamNum != 255;
			// quieter than the names: small grey text, then a faint rule that carries the team color
			FLinearColor Rule = bTeamHeading ? FChatFeed::NameColor(Players[i].TeamNum) : Dim;
			Rule.A = 0.35f;
			PlayerScroll->AddSlot().Padding(FMargin(4.0f, i > 0 ? 10.0f : 0.0f, 4.0f, 2.0f))
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					SNew(STextBlock).Font(FontGroup).ColorAndOpacity(FSlateColor(HeadingText))
					.Text(FText::FromString(FString::Printf(TEXT("%s (%d)"), *Heading, Count)))
				]
				+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center).Padding(6.0f, 0.0f, 0.0f, 0.0f)
				[
					SNew(SBox).HeightOverride(1.0f)
					[
						SNew(SBorder).BorderImage(&ChatBrush).BorderBackgroundColor(FSlateColor(Rule)).Padding(0.0f)
					]
				]
			];
		}
		Group = Heading;
		PlayerScroll->AddSlot()[MakePlayerRow(Players[i])];
	}
	return true;
}

// The name in its team color, the (admin) and (spec) tags small and grey beside it.
TSharedRef<SWidget> SMapVoteWindow::MakePlayerRow(const FPlayerRow& Player)
{
	const FString Tags = PlayerList::Tags(Player);
	const float TagRoom = (Player.bAdmin ? AdminTagWidth : 0.0f) + (Player.bSpectator ? SpecTagWidth : 0.0f);
	TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
		[
			SNew(STextBlock).Font(FontChatName).ColorAndOpacity(FSlateColor(FChatFeed::NameColor(Player.TeamNum)))
			.WrapTextAt(PlayerTextWidth - TagRoom)
			.WrappingPolicy(ETextWrappingPolicy::AllowPerCharacterWrapping)
			.Text(FText::FromString(Player.Name))
		];
	if (!Tags.IsEmpty())
	{
		Row->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(5.0f, 0.0f, 0.0f, 0.0f)
		[
			SNew(STextBlock).Font(FontTag).ColorAndOpacity(FSlateColor(Dim)).Text(FText::FromString(Tags))
		];
	}
	return SNew(SBorder)
		.BorderImage(&ChatBrush)
		.BorderBackgroundColor(FSlateColor(FLinearColor(1.0f, 1.0f, 1.0f, Player.bMine ? 0.07f : 0.0f)))
		.Padding(FMargin(4.0f, 3.0f))
		[
			Row
		];
}

void SMapVoteWindow::SetChatHistory(const TArray<FChatLine>& History)
{
	for (const FChatLine& Line : History)
	{
		AppendChatWidget(Line);
	}
	ChatFollow.Resume();
}

void SMapVoteWindow::AddChatLine(const FChatLine& Line)
{
	AppendChatWidget(Line);
	if (!Settings.bShowChat)
	{
		++UnreadChat;
		UpdateChatToggle();
	}
}

void SMapVoteWindow::AppendChatWidget(const FChatLine& Line)
{
	if (ChatWidgets.Num() >= FChatFeed::MaxLines)
	{
		ChatScroll->RemoveSlot(ChatWidgets[0]);
		ChatWidgets.RemoveAt(0);
	}
	// plain text blocks: what players type is never read as markup. The name sits left of the message in its own
	// color; the message wraps beside it.
	TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
	if (!Line.Name.IsEmpty())
	{
		Row->AddSlot().AutoWidth().VAlign(VAlign_Top).Padding(0.0f, 0.0f, 6.0f, 0.0f)
		[
			SNew(STextBlock).Font(FontChatName).ColorAndOpacity(FSlateColor(Line.NameColor))
			.WrapTextAt(MaxNameWidth)
			.WrappingPolicy(ETextWrappingPolicy::AllowPerCharacterWrapping)
			.Text(FText::FromString(Line.Name))
		];
	}
	Row->AddSlot().FillWidth(1.0f).VAlign(VAlign_Top)
	[
		SNew(STextBlock).Font(FontRowSmall).ColorAndOpacity(FSlateColor(Line.Color)).AutoWrapText(true)
		.WrappingPolicy(ETextWrappingPolicy::AllowPerCharacterWrapping)
		.Text(FText::FromString(Line.Text))
	];
	TSharedRef<SWidget> Widget = SNew(SBorder)
		.BorderImage(&ChatBrush)
		.BorderBackgroundColor(FSlateColor(FLinearColor(1.0f, 1.0f, 1.0f, Line.bMine ? 0.07f : 0.0f)))
		.Padding(FMargin(4.0f, 3.0f))
		[
			Row
		];
	ChatScroll->AddSlot()[Widget];
	ChatWidgets.Add(Widget);
}

void SMapVoteWindow::OnChatScrolled(float Offset)
{
	ChatFollow.PlayerScrolled();
}

// Every frame, not only when a line arrives: a line's height is known only after it has been drawn once.
void SMapVoteWindow::FollowChat()
{
	if (ChatScroll.IsValid() && ChatBar.IsValid()
		&& ChatFollow.Frame(!ChatBar->IsNeeded() || ChatBar->DistanceFromBottom() < 0.005f))
	{
		ChatScroll->ScrollToEnd();
	}
}

void SMapVoteWindow::SetChatState(bool bAvailable, bool bInTeamGame)
{
	bChatAvailable = bAvailable;
	bTeamGame = bInTeamGame;
	bTeamChat = bTeamChat && bTeamGame;
}

void SMapVoteWindow::UpdateChatToggle()
{
	const FString Label = Settings.bShowChat ? FString(TEXT("Hide chat"))
		: UnreadChat > 0 ? FString::Printf(TEXT("Chat (%d)"), UnreadChat) : FString(TEXT("Chat"));
	ChatToggleLabel->SetText(FText::FromString(Label));
}

FReply SMapVoteWindow::OnToggleChat()
{
	Settings.bShowChat = !Settings.bShowChat;
	Settings.Save();
	UnreadChat = 0;
	ChatColumn->SetVisibility(Settings.bShowChat ? EVisibility::Visible : EVisibility::Collapsed);
	UpdateChatToggle();
	if (Settings.bShowChat)
	{
		ChatFollow.Resume();
	}
	ApplyLayout();
	RebuildList();
	return FReply::Handled();
}

FReply SMapVoteWindow::OnChatMode(bool bTeam)
{
	bTeamChat = bTeam;
	return FReply::Handled().SetUserFocus(ChatInput.ToSharedRef(), EFocusCause::SetDirectly);
}

void SMapVoteWindow::OnChatTextChanged(const FText& Text)
{
	const FString Value = Text.ToString();
	if (Value.Len() > MaxChatInput)
	{
		ChatInput->SetText(FText::FromString(Value.Left(MaxChatInput)));
	}
}

void SMapVoteWindow::OnChatCommitted(const FText& Text, ETextCommit::Type CommitType)
{
	if (CommitType != ETextCommit::OnEnter)
	{
		return;
	}
	const FString Value = FText::TrimPrecedingAndTrailing(Text).ToString();
	if (Value.IsEmpty())
	{
		return;
	}
	OnChat.ExecuteIfBound(Value, bTeamGame && bTeamChat);
	ChatInput->SetText(FText::GetEmpty());
}

FSlateColor SMapVoteWindow::ChatModeColor(bool bTeam) const
{
	return FSlateColor(bTeam == bTeamChat ? MineTint : RowTint);
}

EVisibility SMapVoteWindow::TeamButtonVisibility() const
{
	return bTeamGame ? EVisibility::Visible : EVisibility::Collapsed;
}

EVisibility SMapVoteWindow::ChatInputVisibility() const
{
	return bChatAvailable ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed;
}

EVisibility SMapVoteWindow::ChatUnavailableVisibility() const
{
	return bChatAvailable ? EVisibility::Collapsed : EVisibility::Visible;
}

float SMapVoteWindow::UiScale() const
{
	return Rules::ScalerInBox(PixelSize.Y, BoxScale);
}

void SMapVoteWindow::ApplyLayout()
{
	const float Width = PixelSize.X / Rules::ScaleForHeight(PixelSize.Y) - 2.0f * PanelPadX - (Settings.bShowChat ? SideWidth : 0.0f);
	Columns = FMath::Max(1, FMath::FloorToInt((Width + ColumnGap) / (MinRowWidth + ColumnGap)));
	RowWidth = FMath::FloorToFloat((Width - (Columns - 1) * ColumnGap) / Columns) - 1.0f;
	const int32 Tiles = FMath::Max(1, FMath::FloorToInt((Width + ColumnGap) / (TileMinWidth + ColumnGap)));
	TileWidth = FMath::FloorToFloat((Width - (Tiles - 1) * ColumnGap) / Tiles) - 1.0f;
}

// The console reads its keys from the game viewport. If the keyboard sits on part of this window instead, typed
// letters still get through to the console, but Slate uses the arrow keys to move between widgets, so the command
// history never opens. So while the console is open the game has the keyboard.
void SMapVoteWindow::YieldKeyboardToConsole()
{
	const bool bOpen = ConsoleOpen.IsBound() && ConsoleOpen.Execute();
	const TSharedPtr<SWidget> Focused = FSlateApplication::Get().GetKeyboardFocusedWidget();
	const bool bGameHasIt = Focused.IsValid() && Focused->GetType() == FName(TEXT("SViewport"));
	if (bOpen && !bGameHasIt)
	{
		FSlateApplication::Get().SetAllUserFocusToGameViewport(EFocusCause::SetDirectly);
		bGaveKeyboardToConsole = true;
	}
	else if (!bOpen && bGaveKeyboardToConsole)
	{
		bGaveKeyboardToConsole = false;
		if (bGameHasIt)  // the console did not hand it back to one of our widgets
		{
			FocusSearch();
		}
	}
}

void SMapVoteWindow::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	YieldKeyboardToConsole();
	FollowChat();
	const FVector2D Now = AllottedGeometry.Size * AllottedGeometry.Scale;
	if (Now.X > 1.0f && Now.Y > 1.0f && !Now.Equals(PixelSize, 0.5f))
	{
		PixelSize = Now;
		BoxScale = AllottedGeometry.Scale;
		ApplyLayout();
		RebuildList();
	}
}

FReply SMapVoteWindow::OnPreviewKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
	if (InKeyEvent.GetKey() != EKeys::Escape)
	{
		return FReply::Unhandled();
	}
	if (!InKeyEvent.IsRepeat())
	{
		bEscapeDown = true;
	}
	return FReply::Handled();
}

FReply SMapVoteWindow::OnKeyUp(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
	if (InKeyEvent.GetKey() != EKeys::Escape)
	{
		return FReply::Unhandled();
	}
	if (bEscapeDown)
	{
		bEscapeDown = false;
		OnClose.ExecuteIfBound();  // the same as the Close button; the module removes us on its next tick
	}
	return FReply::Handled();
}

bool SMapVoteWindow::IsFavorite(const FString& Package) const
{
	return Settings.Favorites.Contains(Package);
}

FReply SMapVoteWindow::OnStarClicked(FString Package)
{
	if (Settings.Favorites.Remove(Package) == 0)
	{
		Settings.Favorites.Add(Package);
	}
	Settings.Save();
	LastListSignature.Empty();
	RebuildList();
	return FReply::Handled();
}

TSharedRef<SWidget> SMapVoteWindow::MakeStar(const FString& Package)
{
	const bool bFavorite = IsFavorite(Package);
	const TSharedPtr<FSlateBrush> Icon = Thumbnails::PluginIcon(bFavorite ? TEXT("Star") : TEXT("StarOutline"));
	TSharedRef<SWidget> Star = SNullWidget::NullWidget;
	if (Icon.IsValid())
	{
		Star = SNew(SBox).WidthOverride(26.0f).HeightOverride(26.0f)
			[
				SNew(SImage).Image(Icon.Get()).ColorAndOpacity(FSlateColor(bFavorite ? StarOnInk : StarOffInk))
			];
	}
	else
	{
		// the pictures were not unzipped with the plugin: an asterisk, so the button still says what it is
		Star = SNew(STextBlock).Font(FontStar).Text(FText::FromString(TEXT("*")))
			.ColorAndOpacity(FSlateColor(bFavorite ? StarOnInk : StarOffInk));
	}

	// no button picture of its own: UT's would darken the gold
	TSharedRef<SButton> Button = SNew(SButton)
		.ButtonStyle(FCoreStyle::Get(), "NoBorder")
		.ContentPadding(FMargin(0.0f))
		.HAlign(HAlign_Fill)
		.VAlign(VAlign_Fill)
		.OnClicked(this, &SMapVoteWindow::OnStarClicked, Package);
	const TWeakPtr<SButton> Weak = Button;
	const FLinearColor Fill = bFavorite ? StarOnFill : StarOffFill;
	Button->SetContent(
		SNew(SBox).WidthOverride(34.0f).HeightOverride(38.0f)
		[
			SNew(SBorder)
			.BorderImage(&ChatBrush)  // plain white, colored here
			.BorderBackgroundColor_Lambda([Weak, Fill]()
			{
				const TSharedPtr<SButton> Pinned = Weak.Pin();
				FLinearColor Color = Fill;
				if (Pinned.IsValid() && Pinned->IsHovered())
				{
					Color.A = StarHoverAlpha;
				}
				return FSlateColor(Color);
			})
			.Padding(0.0f)
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			[
				Star
			]
		]);
	return Button;
}

TArray<const FMapVoteEntry*> SMapVoteWindow::Rank(const TArray<FMapVoteEntry>& Sorted, const FString& NormQuery, const TArray<FString>& Favorites)
{
	TArray<const FMapVoteEntry*> Out;
	for (int32 Tier = 0; Tier <= 3; ++Tier)
	{
		for (int32 Starred = 1; Starred >= 0; --Starred)
		{
			for (const FMapVoteEntry& E : Sorted)
			{
				if (Favorites.Contains(E.Package) == (Starred == 1) && MatchTier(NormQuery, E.Title, E.ShortName) == Tier)
				{
					Out.Add(&E);
				}
			}
		}
	}
	return Out;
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
	bFinalRound = SecondsLeft <= 10;
	PhaseText->SetText(FText::FromString(bFinalRound ? TEXT("FINAL ROUND") : TEXT("")));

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
	FString ListSig = FString::Printf(TEXT("%d|%s|%s|"), UseThumbnails() ? 1 : 0, *Query, *MyVote);
	FString NomSig = FString::Printf(TEXT("%d|"), UseThumbnails() ? 1 : 0) + MyVote + TEXT("|");
	for (const FMapVoteEntry& E : Entries)
	{
		ListSig += FString::Printf(TEXT("%s=%d,"), *E.Package, E.Votes);
		if (E.Votes > 0)
		{
			NomSig += FString::Printf(TEXT("%s=%d,"), *E.Package, E.Votes);
		}
	}
	CheckLatePictures();
	if (ListSig != LastListSignature)
	{
		LastListSignature = ListSig;
		RebuildList();
	}
	// (an emptied signature, from CheckLatePictures, redraws too)
	if (NomSig != LastNominatedSignature)
	{
		LastNominatedSignature = NomSig;
		RebuildNominated();
	}
}

// A map's picture can finish loading after its tile was drawn. When that happens, forget what was drawn so Update
// redraws both the list and the nominated strip. The compact view shows no pictures.
void SMapVoteWindow::CheckLatePictures()
{
	if (!UseThumbnails())
	{
		return;
	}
	FString Pictures;
	for (const FMapVoteEntry& E : Entries)
	{
		Pictures.AppendChar(E.Screenshot.IsValid() ? TEXT('1') : TEXT('0'));
	}
	const double Now = FPlatformTime::Seconds();
	if (!Rules::PictureRedrawDue(Pictures != DrawnPictures, Now, LastPictureRedraw))
	{
		return;
	}
	DrawnPictures = Pictures;
	LastPictureRedraw = Now;
	LastListSignature.Empty();
	LastNominatedSignature.Empty();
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
	// The console key types a backtick (or tilde with shift) into the box: drop it, keep the cursor out of the way.
	FString Typed = Text.ToString();
	if (Typed.Contains(TEXT("`")) || Typed.Contains(TEXT("~")))
	{
		Typed = Typed.Replace(TEXT("`"), TEXT("")).Replace(TEXT("~"), TEXT(""));
		SearchBox->SetText(FText::FromString(Typed));  // calls this function again with the clean text
		return;
	}
	Query = Normalize(Typed);
	LastListSignature.Empty();
	RebuildList();
	Scroll->ScrollToStart();
}

FReply SMapVoteWindow::OnToggleView()
{
	Settings.bThumbnails = !Settings.bThumbnails;
	Settings.Save();
	ToggleLabel->SetText(FText::FromString(Settings.bThumbnails ? TEXT("Compact list") : TEXT("Thumbnails")));
	LastListSignature.Empty();
	RebuildList();
	return FReply::Handled();
}

FReply SMapVoteWindow::OnEntryClicked(FString Package)
{
	OnVote.ExecuteIfBound(Package);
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
		// no map pak: our own picture, if we ship one (a missing one is remembered as null). With the pak, the name
		// tile shows until the game's picture has loaded.
		TSharedPtr<FSlateBrush>* Known = FileBrushes.Find(Entry.Package);
		if (!Known)
		{
			TSharedPtr<FSlateBrush> Ours;
			if (!Thumbnails::GameHasPicture(Entry.ScreenshotRef))
			{
				Ours = Thumbnails::Load(Entry.ShortName);
			}
			Known = &FileBrushes.Add(Entry.Package, Ours);
		}
		return Known->Get();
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
	TSharedRef<SWidget> Vote = SNew(SButton)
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
				SNew(STextBlock).Font(FontRow).ColorAndOpacity(FSlateColor(MapName)).Text(FText::FromString(Entry.Title))
			]
			// The grey package name after the title ran into long titles; left out for now (user, 2026-12-06), as in
			// the stock window. Kept to bring back in another form (thumbnail captions?).
			// + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			// [
			// 	SNew(STextBlock).Font(FontRowSmall).ColorAndOpacity(FSlateColor(Dim))
			// 	.Text(FText::FromString(Entry.ShortName != Entry.Title ? Entry.ShortName : FString()))
			// ]
		];
	return SNew(SBox).WidthOverride(RowWidth)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.0f)[Vote]
			+ SHorizontalBox::Slot().AutoWidth()[MakeStar(Entry.Package)]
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
		// no screenshot at all (no map pak, no picture file): a dark tile with the map's name instead of a black image
		Face->AddSlot()
		[
			SNew(SBorder).BorderImage(&PlaceholderBrush).HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(8.0f)
			[
				SNew(STextBlock).Font(FontTile).AutoWrapText(true).Justification(ETextJustify::Center)
				.ColorAndOpacity(FSlateColor(MapName))
				.Text(FText::FromString(Entry.Title))
			]
		];
	}
	TSharedRef<SWidget> Vote = SNew(SButton)
		.ButtonColorAndOpacity(bMine ? MineTint : RowTint)
		.ContentPadding(FMargin(3.0f))
		.OnClicked(this, &SMapVoteWindow::OnEntryClicked, Entry.Package)
		[
			SNew(SBox).HeightOverride(FMath::RoundToFloat((TileWidth - TileChrome) * TileAspect) + TileCaption)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().FillHeight(1.0f)[Face]
				+ SVerticalBox::Slot().AutoHeight().Padding(4, 3)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.0f)
					[
						SNew(STextBlock).Font(FontRowSmall).ColorAndOpacity(FSlateColor(MapName))
						.Text(FText::FromString(Entry.Title))
					]
					+ SHorizontalBox::Slot().AutoWidth()
					[
						SNew(STextBlock).Font(FontRowSmall).ColorAndOpacity(FSlateColor(Entry.Votes > 0 ? Gold : Dim))
						.Text(FText::FromString(FString::FromInt(Entry.Votes)))
					]
				]
			]
		];
	return SNew(SBox).WidthOverride(TileWidth)
		[
			SNew(SOverlay)
			+ SOverlay::Slot()[Vote]
			+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(6.0f)[MakeStar(Entry.Package)]
		];
}

void SMapVoteWindow::RebuildList()
{
	if (!Scroll.IsValid())
	{
		return;
	}
	const TArray<const FMapVoteEntry*> Ranked = Rank(Entries, Query, Settings.Favorites);
	ShownCount = Ranked.Num();
	CountLabel->SetText(CountText());

	// compact rows have a fixed width, so the wrap box puts them in columns, ordered left to right, then down
	TSharedRef<SWrapBox> Wrap = SNew(SWrapBox).UseAllottedWidth(true)
		.InnerSlotPadding(UseThumbnails() ? FVector2D(ColumnGap, 8.0f) : FVector2D(ColumnGap, 4.0f));
	for (const FMapVoteEntry* E : Ranked)
	{
		Wrap->AddSlot()[UseThumbnails() ? MakeTile(*E) : MakeRow(*E)];
	}
	Scroll->ClearChildren();
	Scroll->AddSlot()[Wrap];
	if (Ranked.Num() == 0)
	{
		Scroll->AddSlot()
		[
			SNew(STextBlock).Font(FontRow).ColorAndOpacity(FSlateColor(Dim))
			.Text(FText::FromString(Entries.Num() > 0 ? TEXT("No map matches the search.") : TEXT("Receiving the map list...")))
		];
	}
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
		if (UseThumbnails())
		{
			NominatedBox->AddSlot()[MakeTile(*E)];
			continue;
		}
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
					SNew(STextBlock).Font(FontRow).ColorAndOpacity(FSlateColor(MapName)).Text(FText::FromString(E->Title))
				]
			]
		];
	}
}

FText SMapVoteWindow::CountText() const
{
	return FText::FromString(FString::Printf(TEXT("%d of %d maps"), ShownCount, Entries.Num()));
}
