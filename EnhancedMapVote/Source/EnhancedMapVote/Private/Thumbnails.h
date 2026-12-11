// Map pictures shipped with the plugin, for maps whose pak the player does not have:
// <plugin folder>/Thumbnails/<MapName>.png
#pragma once

#include "CoreMinimal.h"
#include "Styling/SlateBrush.h"

namespace Thumbnails
{
	// True when the picture the game would show (the map's MapScreenshotReference) is on this PC, loaded yet or not.
	bool GameHasPicture(const FString& ScreenshotReference);

	// A brush that draws the map's picture, or null when there is no usable file for it.
	TSharedPtr<FSlateBrush> Load(const FString& MapName);

	// A brush for <plugin folder>/Icons/<Name>.png, or null when there is no usable file.
	TSharedPtr<FSlateBrush> PluginIcon(const FString& Name);
}
