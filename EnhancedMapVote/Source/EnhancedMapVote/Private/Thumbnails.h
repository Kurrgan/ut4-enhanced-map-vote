// Map pictures shipped with the plugin, for maps whose pak the player does not have:
// <game>/Plugins/EnhancedMapVote/Thumbnails/<MapName>.png
#pragma once

#include "CoreMinimal.h"
#include "Styling/SlateBrush.h"

namespace Thumbnails
{
	// A brush that draws the map's picture, or null when there is no file for it.
	TSharedPtr<FSlateBrush> Load(const FString& MapName);
}
