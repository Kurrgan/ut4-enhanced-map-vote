#include "MapVoteSettings.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Paths.h"

DECLARE_LOG_CATEGORY_EXTERN(LogEnhancedMapVote, Log, All);

namespace
{
	const TCHAR* const Section = TEXT("EnhancedMapVote");
	const TCHAR* const ThumbnailsKey = TEXT("Thumbnails");
	const TCHAR* const ShowChatKey = TEXT("ShowChat");
	const TCHAR* const FavoritesKey = TEXT("Favorites");
	// Not '|' and not "//": the engine's ini reader ends the line at the first and drops the rest after the second.
	const TCHAR* const FavoritesSeparator = TEXT(";");

	FString ModIniPath()
	{
		return FPaths::GeneratedConfigDir() + TEXT("Mod.ini");
	}
}

FMapVoteSettings FMapVoteSettings::Load()
{
	FMapVoteSettings Out;
	if (GConfig)
	{
		const FString Path = ModIniPath();
		FString Value;
		if (GConfig->GetString(Section, ThumbnailsKey, Value, Path))
		{
			Out.bThumbnails = Value.Equals(TEXT("True"), ESearchCase::IgnoreCase);
		}
		if (GConfig->GetString(Section, ShowChatKey, Value, Path))
		{
			Out.bShowChat = Value.Equals(TEXT("True"), ESearchCase::IgnoreCase);
		}
		if (GConfig->GetString(Section, FavoritesKey, Value, Path))
		{
			Value.ParseIntoArray(Out.Favorites, FavoritesSeparator, true);
		}
	}
	UE_LOG(LogEnhancedMapVote, Log, TEXT("settings read: thumbnails %d, chat %d, %d starred"), Out.bThumbnails ? 1 : 0,
		Out.bShowChat ? 1 : 0, Out.Favorites.Num());
	return Out;
}

void FMapVoteSettings::Save() const
{
	if (!GConfig)
	{
		return;
	}
	const FString Path = ModIniPath();
	GConfig->SetString(Section, ThumbnailsKey, bThumbnails ? TEXT("True") : TEXT("False"), Path);
	GConfig->SetString(Section, ShowChatKey, bShowChat ? TEXT("True") : TEXT("False"), Path);
	GConfig->SetString(Section, FavoritesKey, *FString::Join(Favorites, FavoritesSeparator), Path);
	GConfig->Flush(false, Path);
	UE_LOG(LogEnhancedMapVote, Log, TEXT("settings saved: thumbnails %d, chat %d, %d starred"), bThumbnails ? 1 : 0,
		bShowChat ? 1 : 0, Favorites.Num());
}
