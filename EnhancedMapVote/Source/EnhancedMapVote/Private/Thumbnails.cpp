#include "Thumbnails.h"
#include "ThumbnailRules.h"
#include "Windows/WindowsHWrapper.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"

DECLARE_LOG_CATEGORY_EXTERN(LogEnhancedMapVote, Log, All);

namespace
{
	// Slate reads the file itself, on first draw, when a brush is marked dynamically loaded and its resource name is
	// the path. PNG only. This adds no data to FSlateBrush, whose size is checked against the game at startup.
	struct FFileBrush : public FSlateBrush
	{
		explicit FFileBrush(const FString& Path)
		{
			DrawAs = ESlateBrushDrawType::Image;
			ImageSize = FVector2D(256.0f, 128.0f);
			ResourceName = FName(*Path);
			bIsDynamicallyLoaded = true;
		}
	};

	// The folder this plugin was loaded from, wherever the player unzipped it: our DLL is in <plugin>/Binaries/Win64.
	// Empty when it cannot be found.
	FString FindPluginFolder()
	{
		HMODULE Self = nullptr;
		WCHAR Dll[1024] = {};
		if (!::GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
				(LPCWSTR)&FindPluginFolder, &Self) ||
			::GetModuleFileNameW(Self, Dll, ARRAY_COUNT(Dll)) == 0)
		{
			return FString();
		}
		FString Path(Dll);
		Path.ReplaceInline(TEXT("\\"), TEXT("/"));
		return FPaths::GetPath(FPaths::GetPath(FPaths::GetPath(Path)));
	}

	const FString& Folder()
	{
		static bool bLooked = false;
		static FString Found;
		if (!bLooked)
		{
			bLooked = true;
			const FString Plugin = FindPluginFolder();
			Found = Plugin.IsEmpty() ? FString() : Plugin / TEXT("Thumbnails");
			// not the path itself: it can hold the user's name
			UE_LOG(LogEnhancedMapVote, Log, TEXT("thumbnail folder %s"),
				!Found.IsEmpty() && IFileManager::Get().DirectoryExists(*Found) ? TEXT("found") : TEXT("not there"));
		}
		return Found;
	}

	// The brush for a file that is there, or null when the file is bad.
	TSharedPtr<FSlateBrush> Check(const FString& Path, const FString& MapName)
	{
		const char* Problem = "could not be read";
		TArray<uint8> Bytes;
		if (IFileManager::Get().FileSize(*Path) > (int64)ThumbnailRules::MaxPngBytes)
		{
			Problem = "file too large";
		}
		else if (FFileHelper::LoadFileToArray(Bytes, *Path))
		{
			Problem = ThumbnailRules::CheckPng(Bytes.GetData(), Bytes.Num());
		}
		if (Problem)
		{
			UE_LOG(LogEnhancedMapVote, Warning, TEXT("thumbnail not used: %s (%s)"), *MapName, ANSI_TO_TCHAR(Problem));
			return nullptr;
		}
		UE_LOG(LogEnhancedMapVote, Log, TEXT("thumbnail from file: %s"), *MapName);
		return MakeShareable(new FFileBrush(Path));
	}
}

namespace Thumbnails
{
	bool GameHasPicture(const FString& ScreenshotReference)
	{
		// "/Game/Some/Texture.Texture" is the file Content/Some/Texture.uasset, loose or inside a mounted pak.
		// Not FPackageName::DoesPackageExist: it asserts on a malformed name, and this one comes from the server.
		FString Package = ScreenshotReference;
		int32 Dot;
		if (Package.FindChar(TEXT('.'), Dot))
		{
			Package = Package.Left(Dot);
		}
		if (!Package.StartsWith(TEXT("/Game/")))
		{
			return false;
		}
		return FPaths::FileExists(FPaths::GameContentDir() / Package.Mid(6) + TEXT(".uasset"));
	}

	TSharedPtr<FSlateBrush> Load(const FString& MapName)
	{
		if (!ThumbnailRules::IsSafeMapName(*MapName) || Folder().IsEmpty())
		{
			return nullptr;
		}
		const FString Path = Folder() / (MapName + TEXT(".png"));
		// a longer path does not fit in the brush's name; a missing file is checked here because Slate would retry it
		// every frame
		if (Path.Len() > 1000 || !FPaths::FileExists(Path))
		{
			return nullptr;
		}
		// each file is read and checked once per game session, not at every vote. Never freed: freeing it when the
		// DLL unloads would run after the engine has shut down.
		static TMap<FString, TSharedPtr<FSlateBrush>>& Checked = *new TMap<FString, TSharedPtr<FSlateBrush>>();
		if (const TSharedPtr<FSlateBrush>* Known = Checked.Find(MapName))
		{
			return *Known;
		}
		return Checked.Add(MapName, Check(Path, MapName));
	}

	TSharedPtr<FSlateBrush> PluginIcon(const FString& Name)
	{
		// looked up once per game session, found or not; never freed, as above
		static TMap<FString, TSharedPtr<FSlateBrush>>& Icons = *new TMap<FString, TSharedPtr<FSlateBrush>>();
		if (const TSharedPtr<FSlateBrush>* Known = Icons.Find(Name))
		{
			return *Known;
		}
		const FString Plugin = FindPluginFolder();
		const FString Path = Plugin / TEXT("Icons") / (Name + TEXT(".png"));
		TSharedPtr<FSlateBrush> Brush;
		if (!Plugin.IsEmpty() && Path.Len() <= 1000 && FPaths::FileExists(Path))
		{
			Brush = Check(Path, Name);
		}
		else
		{
			UE_LOG(LogEnhancedMapVote, Warning, TEXT("icon not there: %s"), *Name);
		}
		return Icons.Add(Name, Brush);
	}
}
