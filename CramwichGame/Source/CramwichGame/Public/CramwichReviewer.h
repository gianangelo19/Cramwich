// Reads the reviewer the player uploads. PDFs go to Gemini as they are (it reads scanned pages too); Word (.docx),
// PowerPoint (.pptx), .txt and .md files are turned into plain text here, so the game can also check that quotes
// the AI reports really appear in the file.
#pragma once

#include "CoreMinimal.h"

enum class EReviewerKind : uint8
{
	Pdf,
	Text
};

struct FCwReviewerFile
{
	FString Path;
	/** File name with its extension. */
	FString Name;
	/** Lower-case extension: pdf, docx, pptx, txt or md. */
	FString Type;
	EReviewerKind Kind = EReviewerKind::Text;
	/** Plain text (everything but PDFs). */
	FString Text;
	/** The PDF's bytes. */
	TArray<uint8> Pdf;
	/** Slides in a deck, paragraphs in a document. */
	int32 Parts = 0;
};

namespace Cramwich
{
	/** The largest PDF the game sends (the API takes 32 MB per request, and base64 adds a third). */
	constexpr int64 MaxPdfBytes = 20 * 1024 * 1024;
	/** About 150,000 tokens of text. */
	constexpr int32 MaxReviewerChars = 600000;
	/** Less than this is not a reviewer (a scanned Word file, an empty deck). */
	constexpr int32 MinReviewerChars = 200;

	/** Reads a reviewer from disk. On failure Error says why in words the player understands. */
	bool ReadReviewer(const FString& Path, FCwReviewerFile& Out, FString& Error);

	/** Zip archives (.docx and .pptx are zips). */
	TArray<FString> ZipEntryNames(const TArray<uint8>& Zip);
	bool UnzipEntry(const TArray<uint8>& Zip, const FString& Name, TArray<uint8>& Out);

	/** word/document.xml to text: one paragraph per line, table rows as "cell | cell", list items as "- ". */
	FString DocxXmlToText(const FString& Xml);
	/** ppt/slides/slideN.xml to text: one paragraph per line, table rows as "cell | cell". */
	FString PptxSlideXmlToText(const FString& Xml);

	/** Lower case, curly quotes and dashes made plain, punctuation dropped, single spaces: for comparing quotes. */
	FString NormalizeForQuote(const FString& S);
	/** How many of Quotes appear in Source, ignoring case, spacing and punctuation ("..." splits a quote into parts). */
	int32 CountQuotesFound(const FString& Source, const TArray<FString>& Quotes);
	bool QuoteFound(const FString& NormalizedSource, const FString& Quote);

	/** The system file picker, filtered to reviewer files. False if the player cancels. */
	bool PickReviewerFile(FString& OutPath);
}
