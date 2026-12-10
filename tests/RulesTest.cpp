// Offline tests of Rules.h. Run: python -B tests/run_tests.py
#include "Rules.h"
#include <stdio.h>

static int Checks = 0;
static int Failures = 0;

#define CHECK(x) do { ++Checks; if (!(x)) { ++Failures; printf("FAILED line %d: %s\n", __LINE__, #x); } } while (0)

static bool Known(const wchar_t* Type)
{
	return Rules::IsKnownChatType([Type](const wchar_t* Name) { return wcscmp(Name, Type) == 0; });
}

static bool Near(float A, float B)
{
	return fabsf(A - B) < 0.001f;
}

static void ChatTypes()
{
	CHECK(Known(L"CHAT_Local"));
	CHECK(Known(L"CHAT_MOTD"));
	CHECK(Known(L"CHAT_Instance"));
	CHECK(!Known(L"CHAT_Nothing"));
	CHECK(!Known(L""));
}

static void ChatGate()
{
	// a hub lobby whose first message is an instance message
	Rules::FChatGate Lobby;
	CHECK(Lobby.Admit(true, Known(L"CHAT_Instance")));
	CHECK(!Lobby.bBroken);

	// before anything passed, three unknown types turn chat off, and it stays off
	Rules::FChatGate Bad;
	CHECK(!Bad.Admit(true, false));
	CHECK(!Bad.Admit(false, true));
	CHECK(!Bad.bBroken);
	CHECK(!Bad.Admit(true, false));
	CHECK(Bad.bBroken);
	CHECK(!Bad.Admit(true, true));

	// once a message passed (a welcome line counts), unknown types are accepted and bad strings never turn chat off
	Rules::FChatGate Good;
	CHECK(Good.Admit(true, Known(L"CHAT_MOTD")));
	CHECK(Good.Admit(true, false));
	for (int i = 0; i < 5; ++i)
	{
		CHECK(!Good.Admit(false, true));
	}
	CHECK(!Good.bBroken);
	CHECK(Good.Passed == 2 && Good.Failed == 5);
}

static void DropRule()
{
	// the welcome type is always dropped
	CHECK(Rules::DropChatLine(true, false, L"Bob", false));
	CHECK(Rules::DropChatLine(true, true, L"Player", true));
	// server text with markup: no speaker, so the game calls the sender "Player"
	CHECK(Rules::DropChatLine(false, true, L"Player", false));
	// what a person types is shown, markup or not
	CHECK(!Rules::DropChatLine(false, true, L"Bob", false));
	CHECK(!Rules::DropChatLine(false, true, L"Player", true));
	CHECK(!Rules::DropChatLine(false, true, L"Players", false));
	CHECK(!Rules::DropChatLine(false, true, L"", false));
	// server text without markup is shown
	CHECK(!Rules::DropChatLine(false, false, L"Player", false));
}

static void PictureTiming()
{
	const double Never = -1000.0;
	CHECK(Rules::PictureRedrawDue(true, 0.0, Never));
	CHECK(!Rules::PictureRedrawDue(false, 100.0, Never));
	CHECK(!Rules::PictureRedrawDue(true, 10.25, 10.0));
	CHECK(!Rules::PictureRedrawDue(true, 10.99, 10.0));
	CHECK(Rules::PictureRedrawDue(true, 11.0, 10.0));
	CHECK(!Rules::PictureRedrawDue(false, 11.0, 10.0));
}

static void Scale()
{
	CHECK(Near(Rules::ScaleForHeight(1080.0f), 1.0f));
	CHECK(Near(Rules::ScaleForHeight(1440.0f), 1.1547f));
	CHECK(Near(Rules::ScaleForHeight(2160.0f), 1.4142f));
	CHECK(Near(Rules::ScaleForHeight(100.0f), 0.8f));
	CHECK(Near(Rules::ScaleForHeight(9000.0f), 2.0f));

	// UT's box: 1920 x 1080 scaled to fit the screen. Total = box scale x our scaler.
	struct FScreen { float Width, Height, BoxScale, Total, Scaler; };
	const FScreen Screens[] = {
		{ 1920, 1080, 1.0f, 1.0f, 1.0f },
		{ 2560, 1440, 1.3333f, 1.1547f, 0.8660f },
		{ 3840, 2160, 2.0f, 1.4142f, 0.7071f },
		{ 1920, 1200, 1.0f, 1.0f, 1.0f },
		{ 2560, 1080, 1.0f, 1.0f, 1.0f },
		{ 1280, 960, 0.6667f, 0.8165f, 1.2247f },
	};
	for (const FScreen& S : Screens)
	{
		const float ByWidth = S.Width / 1920.0f;
		const float ByHeight = S.Height / 1080.0f;
		const float Box = ByWidth < ByHeight ? ByWidth : ByHeight;
		const float BoxHeight = 1080.0f * Box;
		const float Scaler = Rules::ScalerInBox(BoxHeight, Box);
		CHECK(Near(Box, S.BoxScale));
		CHECK(Near(Scaler, S.Scaler));
		CHECK(Near(Box * Scaler, S.Total));
		// on a 16:9 screen the window is exactly as before the move into UT's box
		if (Near(S.Width * 9.0f, S.Height * 16.0f))
		{
			CHECK(Near(Box * Scaler, Rules::ScaleForHeight(S.Height)));
		}
	}
}

int main()
{
	ChatTypes();
	ChatGate();
	DropRule();
	PictureTiming();
	Scale();
	printf("%d of %d checks passed\n", Checks - Failures, Checks);
	return Failures ? 1 : 0;
}
