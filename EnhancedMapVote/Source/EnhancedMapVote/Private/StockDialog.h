// Is the stock map vote window on screen? Found by looking through the Slate widget tree: UT keeps the dialog in a
// member that reflection cannot see, and we do not hook the function that opens it.
#pragma once

#include "CoreMinimal.h"

namespace StockDialog
{
	// Searches the interactive windows for a widget of the stock map vote dialog's type. Searched is the number of
	// widgets looked at, for the log.
	bool IsMapVoteOpen(int32& Searched);
}
