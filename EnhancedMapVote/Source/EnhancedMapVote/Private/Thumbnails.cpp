#include "Thumbnails.h"
#include "Misc/Paths.h"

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

	// The map name comes from the server and becomes part of a file path.
	bool IsPlainName(const FString& Name)
	{
		if (Name.IsEmpty() || Name.Len() > 128 || Name.Contains(TEXT("..")))
		{
			return false;
		}
		for (int32 i = 0; i < Name.Len(); ++i)
		{
			const TCHAR C = Name[i];
			if (!FChar::IsAlnum(C) && C != TEXT('-') && C != TEXT('_') && C != TEXT('.'))
			{
				return false;
			}
		}
		return true;
	}
}

namespace Thumbnails
{
	TSharedPtr<FSlateBrush> Load(const FString& MapName)
	{
		if (!IsPlainName(MapName))
		{
			return nullptr;
		}
		const FString Path = FPaths::GamePluginsDir() / TEXT("EnhancedMapVote/Thumbnails") / (MapName + TEXT(".png"));
		// checked here because Slate would retry a missing file every frame
		if (!FPaths::FileExists(Path))
		{
			return nullptr;
		}
		UE_LOG(LogEnhancedMapVote, Log, TEXT("thumbnail from file: %s"), *MapName);
		return MakeShareable(new FFileBrush(Path));
	}
}
