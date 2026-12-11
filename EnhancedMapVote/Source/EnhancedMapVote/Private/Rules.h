// Decisions that need nothing from the game, so tests/RulesTest.cpp can check them without it: which chat messages
// are read and shown, when the chat follows new lines, when a late picture redraws the thumbnails, and the window's
// scale.
#pragma once

#include <math.h>
#include <wchar.h>

namespace Rules
{
	// ChatDestinations in the mirror's UTATypes.h
	static const wchar_t* const ChatTypes[] = {
		L"CHAT_Local", L"CHAT_Team", L"CHAT_System", L"CHAT_MOTD", L"CHAT_Whisper",
		L"CHAT_Lobby", L"CHAT_Global", L"CHAT_Match", L"CHAT_Friends", L"CHAT_Instance",
	};

	// IsSame(name) says whether a message's type is that name (the plugin compares FNames, the test compares text).
	template <typename Compare>
	bool IsKnownChatType(Compare IsSame)
	{
		for (const wchar_t* Name : ChatTypes)
		{
			if (IsSame(Name))
			{
				return true;
			}
		}
		return false;
	}

	// A message is read only after it passes a layout check. Until one has passed its type must be a known one, and
	// three failures with no success turn the chat panel off.
	struct FChatGate
	{
		int Passed = 0;
		int Failed = 0;
		bool bBroken = false;

		bool Admit(bool bStringsOk, bool bKnownType)
		{
			if (!bBroken && bStringsOk && (Passed > 0 || bKnownType))
			{
				++Passed;
				return true;
			}
			++Failed;
			bBroken = Passed == 0 && Failed >= 3;
			return false;
		}
	};

	// The server's welcome text stays out of our panel: it is rich text we cannot draw. The welcome type is always
	// dropped. Rich-text markup drops a line only when no person sent it (the game then names the sender "Player"),
	// so what a player types is shown.
	inline bool DropChatLine(bool bWelcomeType, bool bHasMarkup, const wchar_t* Sender, bool bMine)
	{
		return bWelcomeType || (bHasMarkup && !bMine && wcscmp(Sender, L"Player") == 0);
	}

	// The chat view stays on the newest line until the player scrolls away, and again once they scroll back to the end.
	// Where the view happens to be cannot decide this: a new line counts as one row until it has been drawn, so a line
	// that wraps leaves the view short of the end by itself.
	struct FChatFollow
	{
		bool bFollow = true;
		int Settle = 0;  // frames until the scroll bar shows where the player's scroll ended

		void PlayerScrolled() { bFollow = false; Settle = 2; }
		void Resume() { bFollow = true; Settle = 0; }

		// Once a frame, with what the scroll bar shows. True when the view should be moved to the end.
		bool Frame(bool bAtEnd)
		{
			if (Settle > 0)
			{
				--Settle;
				return false;
			}
			bFollow = bFollow || bAtEnd;
			return bFollow;
		}
	};

	// A picture that finishes loading redraws the thumbnails, at most once a second.
	inline bool PictureRedrawDue(bool bPicturesChanged, double Now, double LastRedraw)
	{
		return bPicturesChanged && Now - LastRedraw >= 1.0;
	}

	// Interface scale for a height in pixels: 1.00 at 1080p, 1.15 at 1440p, 1.41 at 4K.
	inline float ScaleForHeight(float PixelHeight)
	{
		const float Scale = sqrtf((PixelHeight > 1.0f ? PixelHeight : 1.0f) / 1080.0f);
		return Scale < 0.8f ? 0.8f : Scale > 2.0f ? 2.0f : Scale;
	}

	// Our window sits in UT's 16:9 box, which UT has already scaled by BoxScale. This is what our own scaler applies
	// on top, so that the total is ScaleForHeight of the box's height.
	inline float ScalerInBox(float BoxPixelHeight, float BoxScale)
	{
		return ScaleForHeight(BoxPixelHeight) / (BoxScale > 0.01f ? BoxScale : 1.0f);
	}
}
