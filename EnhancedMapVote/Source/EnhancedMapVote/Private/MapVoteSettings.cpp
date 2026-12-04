#include "MapVoteSettings.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Paths.h"

namespace
{
	const TCHAR* const Section = TEXT("EnhancedMapVote");
	const TCHAR* const ThumbnailsKey = TEXT("Thumbnails");
	const TCHAR* const FavoritesKey = TEXT("Favorites");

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
		if (GConfig->GetString(Section, FavoritesKey, Value, Path))
		{
			Value.ParseIntoArray(Out.Favorites, TEXT("|"), true);
		}
	}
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
	GConfig->SetString(Section, FavoritesKey, *FString::Join(Favorites, TEXT("|")), Path);
	GConfig->Flush(false, Path);
}
