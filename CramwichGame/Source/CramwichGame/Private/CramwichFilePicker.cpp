// The system "Open" window for choosing a reviewer. Unreal's own file dialogs live in an editor-only module, so a
// packaged game opens the platform's picker itself: NSOpenPanel on a Mac, GetOpenFileNameW on Windows.
// Also the Dock icon while playing from the editor build on a Mac (a packaged app has its own icon).
#include "CramwichReviewer.h"
#include "Misc/Paths.h"

#if PLATFORM_MAC
#include "Apple/ScopeAutoreleasePool.h"
#include "Mac/CocoaThread.h"
#include "Mac/MacApplication.h"
#import <AppKit/AppKit.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#elif PLATFORM_WINDOWS
#include "Windows/AllowWindowsPlatformTypes.h"
#include <commdlg.h>
#include "Windows/HideWindowsPlatformTypes.h"
#endif

bool Cramwich::PickReviewerFile(FString& OutPath)
{
#if PLATFORM_MAC
	if (MacApplication)
	{
		MacApplication->SetCapture(nullptr);
	}
	// AppKit windows belong to the main thread; the game thread waits here until the player picks or cancels
	NSString* Picked = MainThreadReturn(^NSString*() {
		SCOPED_AUTORELEASE_POOL;
		NSOpenPanel* Panel = [NSOpenPanel openPanel];
		[Panel setCanChooseFiles:YES];
		[Panel setCanChooseDirectories:NO];
		[Panel setAllowsMultipleSelection:NO];
		[Panel setTitle:@"Upload your reviewer"];
		[Panel setMessage:@"Choose a PDF, Word (.docx), PowerPoint (.pptx), .txt or .md file."];
		[Panel setPrompt:@"Upload"];
		NSMutableArray* Types = [NSMutableArray array];
		for (NSString* Ext in @[@"pdf", @"docx", @"pptx", @"txt", @"md"])
		{
			if (UTType* T = [UTType typeWithFilenameExtension:Ext])
			{
				[Types addObject:T];
			}
		}
		[Panel setAllowedContentTypes:Types];
		NSWindow* GameWindow = [NSApp keyWindow];
		const NSInteger Result = [Panel runModal];
		[GameWindow makeKeyAndOrderFront:nil];
		if (Result == NSModalResponseOK && Panel.URLs.count > 0)
		{
			// kept past the autorelease pool, released below
			return [[[Panel.URLs objectAtIndex:0] path] retain];
		}
		return (NSString*)nil;
	});
	if (!Picked)
	{
		return false;
	}
	OutPath = FString(UTF8_TO_TCHAR([Picked UTF8String]));
	[Picked release];
	return !OutPath.IsEmpty();

#elif PLATFORM_WINDOWS
	// The game thread waits here until the player picks or cancels, as on the Mac. Checked on Windows 11.
	WCHAR Buffer[4096] = { 0 };
	OPENFILENAMEW Ofn = {};
	Ofn.lStructSize = sizeof(Ofn);
	Ofn.hwndOwner = ::GetActiveWindow();
	Ofn.lpstrFilter = L"Reviewers (PDF, Word, PowerPoint, text)\0*.pdf;*.docx;*.pptx;*.txt;*.md\0All files\0*.*\0";
	Ofn.lpstrFile = Buffer;
	Ofn.nMaxFile = UE_ARRAY_COUNT(Buffer);
	Ofn.lpstrTitle = L"Upload your reviewer";
	Ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_EXPLORER;
	if (::GetOpenFileNameW(&Ofn))
	{
		OutPath = FString(Buffer);
		return true;
	}
	return false;

#else
	return false;
#endif
}

namespace Cramwich
{
	void SetDockIcon(const FString& PngPath);
}

void Cramwich::SetDockIcon(const FString& PngPath)
{
#if PLATFORM_MAC
	const FString Full = FPaths::ConvertRelativePathToFull(PngPath);
	if (!FPaths::FileExists(Full))
	{
		return;
	}
	NSString* Path = [[NSString alloc] initWithUTF8String:TCHAR_TO_UTF8(*Full)];
	MainThreadCall(^{
		SCOPED_AUTORELEASE_POOL;
		if (NSImage* Image = [[NSImage alloc] initWithContentsOfFile:Path])
		{
			[NSApp setApplicationIconImage:Image];
			[Image release];
		}
		[Path release];
	}, false, NSDefaultRunLoopMode);
#endif
}
