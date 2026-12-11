// Checks for shipped thumbnails that need nothing from the game, so tests/RulesTest.cpp can run them without it:
// which map names may become a file name, and which PNG files are safe to give to the engine.
#pragma once

#include <stddef.h>
#include <wchar.h>

namespace ThumbnailRules
{
	// The map name comes from the server and becomes part of a file path. Everything a Windows file name allows is
	// fine, so brackets, plus signs and the like work.
	inline bool IsSafeMapName(const wchar_t* Name)
	{
		const size_t Length = wcslen(Name);
		if (Length == 0 || Length > 128 || wcsstr(Name, L".."))
		{
			return false;
		}
		for (size_t i = 0; i < Length; ++i)
		{
			if (Name[i] < 32 || wcschr(L"\\/:*?\"<>|", Name[i]))
			{
				return false;
			}
		}
		// Windows device names (CON, NUL, COM1...) are devices even with an extension
		size_t Stem = wcscspn(Name, L".");
		while (Stem > 0 && Name[Stem - 1] == L' ')
		{
			--Stem;
		}
		wchar_t Upper[5] = {};
		if (Stem == 3 || Stem == 4)
		{
			for (size_t i = 0; i < Stem; ++i)
			{
				Upper[i] = Name[i] >= L'a' && Name[i] <= L'z' ? (wchar_t)(Name[i] - 32) : Name[i];
			}
			if (Stem == 3)
			{
				return wcscmp(Upper, L"CON") != 0 && wcscmp(Upper, L"PRN") != 0 && wcscmp(Upper, L"AUX") != 0 &&
					wcscmp(Upper, L"NUL") != 0;
			}
			const bool bPort = wcsncmp(Upper, L"COM", 3) == 0 || wcsncmp(Upper, L"LPT", 3) == 0;
			return !(bPort && Upper[3] >= L'0' && Upper[3] <= L'9');
		}
		return true;
	}

	static const size_t MaxPngBytes = 4 * 1024 * 1024;
	static const unsigned int MaxPngSide = 1024;

	inline unsigned int BigEndian(const unsigned char* P)
	{
		return ((unsigned int)P[0] << 24) | ((unsigned int)P[1] << 16) | ((unsigned int)P[2] << 8) | P[3];
	}

	// The CRC of the PNG format
	inline unsigned int Crc32(const unsigned char* Data, size_t Size)
	{
		unsigned int Table[16];
		for (unsigned int i = 0; i < 16; ++i)
		{
			unsigned int C = i;
			for (int Bit = 0; Bit < 4; ++Bit)
			{
				C = (C & 1) ? 0xEDB88320u ^ (C >> 1) : C >> 1;
			}
			Table[i] = C;
		}
		unsigned int Crc = 0xFFFFFFFFu;
		for (size_t i = 0; i < Size; ++i)
		{
			Crc ^= Data[i];
			Crc = Table[Crc & 15] ^ (Crc >> 4);
			Crc = Table[Crc & 15] ^ (Crc >> 4);
		}
		return Crc ^ 0xFFFFFFFFu;
	}

	// Null when the file is safe to give to the engine, else what is wrong with it.
	// The engine's PNG reader does not survive a bad file: a cut-off one fails an assertion (checks are on in UT's
	// shipping build) and a damaged header throws with nothing to catch it. So the whole structure is checked first.
	inline const char* CheckPng(const unsigned char* Data, size_t Size)
	{
		static const unsigned char Signature[8] = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n' };
		if (Size > MaxPngBytes)
		{
			return "file too large";
		}
		if (Size < sizeof(Signature))
		{
			return "not a PNG";
		}
		for (size_t i = 0; i < sizeof(Signature); ++i)
		{
			if (Data[i] != Signature[i])
			{
				return "not a PNG";
			}
		}
		size_t Pos = sizeof(Signature);
		bool bFirst = true;
		bool bHasPixels = false;
		for (;;)
		{
			// a chunk is: length, type, data, CRC of type and data
			if (Size - Pos < 12)
			{
				return "cut off";
			}
			const size_t Length = BigEndian(Data + Pos);
			if (Length > Size - Pos - 12)
			{
				return "cut off";
			}
			const unsigned char* Type = Data + Pos + 4;
			for (int i = 0; i < 4; ++i)
			{
				const bool bLetter = (Type[i] >= 'A' && Type[i] <= 'Z') || (Type[i] >= 'a' && Type[i] <= 'z');
				if (!bLetter)
				{
					return "damaged chunk";
				}
			}
			if (Crc32(Type, Length + 4) != BigEndian(Type + 4 + Length))
			{
				return "checksum mismatch";
			}
			auto Is = [Type](const char* Name) {
				return Type[0] == Name[0] && Type[1] == Name[1] && Type[2] == Name[2] && Type[3] == Name[3];
			};
			if (bFirst)
			{
				if (!Is("IHDR") || Length != 13)
				{
					return "no header";
				}
				const unsigned char* Header = Type + 4;
				const unsigned int Width = BigEndian(Header);
				const unsigned int Height = BigEndian(Header + 4);
				if (Width == 0 || Height == 0 || Width > MaxPngSide || Height > MaxPngSide)
				{
					return "picture larger than 1024 x 1024";
				}
				// 8 bits per channel, RGB or RGBA, standard compression and filtering, not interlaced
				if (Header[8] != 8 || (Header[9] != 2 && Header[9] != 6) || Header[10] != 0 || Header[11] != 0 || Header[12] != 0)
				{
					return "not a plain 8-bit RGB or RGBA picture";
				}
				bFirst = false;
			}
			else if (Is("IEND"))
			{
				if (Length != 0 || Pos + 12 != Size || !bHasPixels)
				{
					return "bad end";
				}
				return nullptr;
			}
			else if (Is("IDAT"))
			{
				bHasPixels = true;
			}
			else if (!(Type[0] & 0x20))
			{
				// an upper-case first letter marks a chunk the reader must understand
				return "unexpected chunk";
			}
			Pos += 12 + Length;
		}
	}
}
