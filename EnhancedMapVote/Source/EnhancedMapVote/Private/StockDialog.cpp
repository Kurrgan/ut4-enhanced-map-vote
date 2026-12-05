#include "StockDialog.h"
#include "Framework/Application/SlateApplication.h"
#include "Widgets/SWindow.h"
#include "Layout/Children.h"

namespace StockDialog
{
	bool IsMapVoteOpen(int32& Searched)
	{
		const int32 MaxWidgets = 5000;  // a limit on the work per call; the dialog sits near the top of the tree
		const FName Wanted(TEXT("SUTMapVoteDialog"));  // the type name SNew gives the stock dialog

		TArray<TSharedRef<SWidget>> Queue;
		for (const TSharedRef<SWindow>& Window : FSlateApplication::Get().GetInteractiveTopLevelWindows())
		{
			Queue.Add(Window);
		}
		// level by level, so shallow widgets are seen before the contents of large panels
		for (Searched = 0; Searched < Queue.Num(); )
		{
			const TSharedRef<SWidget> Widget = Queue[Searched++];
			if (Widget->GetType() == Wanted)
			{
				return true;
			}
			FChildren* Children = Widget->GetChildren();
			const int32 Count = Children ? Children->Num() : 0;
			for (int32 i = 0; i < Count && Queue.Num() < MaxWidgets; ++i)
			{
				Queue.Add(Children->GetChildAt(i));
			}
		}
		return false;
	}
}
