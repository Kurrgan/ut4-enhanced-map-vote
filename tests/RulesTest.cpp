// Offline tests of Rules.h and ThumbnailRules.h. Run: python -B tests/run_tests.py [thumbnail.png ...]
#include "Rules.h"
#include "ThumbnailRules.h"
#include <stdio.h>
#include <string>
#include <vector>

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

static void ChatScrolling()
{
	// follows from the start, also when a wrapped line has left the view short of the end
	Rules::FChatFollow Chat;
	CHECK(Chat.Frame(true));
	CHECK(Chat.Frame(false));
	CHECK(Chat.Frame(false));

	// the player scrolls up: it stops at once, even while the scroll bar still shows the old place at the end
	Chat.PlayerScrolled();
	CHECK(!Chat.Frame(true));
	CHECK(!Chat.Frame(true));
	CHECK(!Chat.Frame(false));
	CHECK(!Chat.Frame(false));

	// scrolled back down to the end: it follows again, and keeps following
	Chat.PlayerScrolled();
	CHECK(!Chat.Frame(false));
	CHECK(!Chat.Frame(true));
	CHECK(Chat.Frame(true));
	CHECK(Chat.Frame(false));

	// scrolling without a pause keeps pushing the decision back
	for (int i = 0; i < 5; ++i)
	{
		Chat.PlayerScrolled();
		CHECK(!Chat.Frame(true));
	}

	// showing the chat again goes to the newest line
	Chat.PlayerScrolled();
	Chat.Resume();
	CHECK(Chat.Frame(false));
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

static void MapNames()
{
	using ThumbnailRules::IsSafeMapName;
	const wchar_t* Good[] = { L"DM-Chill", L"DM-FaceMash-03", L"DM-Erase_B9", L"DM-Deck (fixed)", L"CTF-Face[v2]+",
		L"DM-A=B{1}", L"DM-100%", L"DM-v1.2", L"Console", L"COMET", L"NULL", L"COMA" };
	for (const wchar_t* Name : Good)
	{
		CHECK(IsSafeMapName(Name));
	}
	const wchar_t* Bad[] = { L"", L"..", L"..\\x", L"a/b", L"a\\b", L"C:x", L"a*", L"a?", L"a\"", L"a<", L"a>", L"a|",
		L"a\nb", L"CON", L"nul", L"Aux", L"PRN", L"COM1", L"lpt9", L"NUL.x", L"CON " };
	for (const wchar_t* Name : Bad)
	{
		CHECK(!IsSafeMapName(Name));
	}
	CHECK(IsSafeMapName(std::wstring(128, L'a').c_str()));
	CHECK(!IsSafeMapName(std::wstring(129, L'a').c_str()));
}

typedef std::vector<unsigned char> FBytes;

static void AddBigEndian(FBytes& Out, unsigned int V)
{
	for (int Shift = 24; Shift >= 0; Shift -= 8)
	{
		Out.push_back((unsigned char)(V >> Shift));
	}
}

static void AddChunk(FBytes& Out, const char* Type, const FBytes& Body)
{
	AddBigEndian(Out, (unsigned int)Body.size());
	const size_t Start = Out.size();
	Out.insert(Out.end(), Type, Type + 4);
	Out.insert(Out.end(), Body.begin(), Body.end());
	AddBigEndian(Out, ThumbnailRules::Crc32(Out.data() + Start, Out.size() - Start));
}

// A structurally correct PNG (the pixel data is filler: the check does not decompress it)
static FBytes Png(unsigned int Width, unsigned int Height, unsigned char Depth = 8, unsigned char Color = 2,
	unsigned char Interlace = 0, const char* Extra = nullptr)
{
	FBytes Out = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n' };
	FBytes Header;
	AddBigEndian(Header, Width);
	AddBigEndian(Header, Height);
	const unsigned char Rest[] = { Depth, Color, 0, 0, Interlace };
	Header.insert(Header.end(), Rest, Rest + 5);
	AddChunk(Out, "IHDR", Header);
	if (Extra)
	{
		AddChunk(Out, Extra, FBytes(4, 1));
	}
	AddChunk(Out, "IDAT", FBytes(100, 7));
	AddChunk(Out, "IEND", FBytes());
	return Out;
}

static bool Usable(const FBytes& File)
{
	return ThumbnailRules::CheckPng(File.data(), File.size()) == nullptr;
}

static void PngFiles()
{
	// the standard check value of this CRC
	CHECK(ThumbnailRules::Crc32((const unsigned char*)"123456789", 9) == 0xCBF43926u);

	const FBytes Good = Png(512, 256);
	CHECK(Usable(Good));
	CHECK(Usable(Png(1024, 1024, 8, 6)));
	CHECK(Usable(Png(1, 1)));
	CHECK(Usable(Png(512, 256, 8, 2, 0, "gAMA")));      // extra information a reader may skip

	// cut off anywhere, including inside the closing chunk
	for (size_t Length = 0; Length < Good.size(); ++Length)
	{
		CHECK(!Usable(FBytes(Good.begin(), Good.begin() + Length)));
	}
	// any single damaged byte
	for (size_t i = 0; i < Good.size(); ++i)
	{
		FBytes Damaged = Good;
		Damaged[i] ^= 0x01;
		CHECK(!Usable(Damaged));
	}
	FBytes Longer = Good;
	Longer.push_back(0);
	CHECK(!Usable(Longer));

	const unsigned char Jpeg[] = { 0xFF, 0xD8, 0xFF, 0xE0, 0, 16, 'J', 'F', 'I', 'F', 0, 1, 1, 0, 0, 1 };
	CHECK(!Usable(FBytes(Jpeg, Jpeg + sizeof(Jpeg))));
	CHECK(!Usable(Png(20000, 20000)));
	CHECK(!Usable(Png(1025, 16)));
	CHECK(!Usable(Png(16, 1025)));
	CHECK(!Usable(Png(0, 16)));
	CHECK(!Usable(Png(16, 16, 16)));                    // 16 bits per channel
	CHECK(!Usable(Png(16, 16, 8, 3)));                  // palette
	CHECK(!Usable(Png(16, 16, 8, 2, 1)));               // interlaced
	CHECK(!Usable(Png(16, 16, 8, 2, 0, "ABCD")));       // a chunk the reader would have to understand
	CHECK(!Usable(Png(16, 16, 8, 2, 0, "IHDR")));       // a second header
}

// Files named on the command line must pass: the real pictures from the extractor
static void RealFiles(int Count, char** Paths)
{
	for (int i = 0; i < Count; ++i)
	{
		FILE* File = nullptr;
		CHECK(fopen_s(&File, Paths[i], "rb") == 0);
		if (!File)
		{
			continue;
		}
		FBytes Bytes;
		int C;
		while ((C = fgetc(File)) != EOF)
		{
			Bytes.push_back((unsigned char)C);
		}
		fclose(File);
		const char* Problem = ThumbnailRules::CheckPng(Bytes.data(), Bytes.size());
		printf("%s: %s\n", Paths[i], Problem ? Problem : "usable");
		CHECK(!Problem);
	}
}

int main(int ArgCount, char** Args)
{
	ChatTypes();
	ChatGate();
	DropRule();
	ChatScrolling();
	PictureTiming();
	Scale();
	MapNames();
	PngFiles();
	RealFiles(ArgCount - 1, Args + 1);
	printf("%d of %d checks passed\n", Checks - Failures, Checks);
	return Failures ? 1 : 0;
}
