#include "CramwichReviewer.h"
#include "HAL/FileManager.h"
#include "Misc/Compression.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

// ------------------------------------------------------------------------------------------------ zip

namespace
{
	uint16 Rd16(const TArray<uint8>& B, int64 At) { return (uint16)(B[At] | (B[At + 1] << 8)); }
	uint32 Rd32(const TArray<uint8>& B, int64 At) { return (uint32)B[At] | ((uint32)B[At + 1] << 8) | ((uint32)B[At + 2] << 16) | ((uint32)B[At + 3] << 24); }

	struct FZipEntry
	{
		FString Name;
		uint16 Method = 0;
		uint32 CompSize = 0;
		uint32 Size = 0;
		uint32 LocalOffset = 0;
	};

	/** The central directory of a zip archive (no zip64: Office files are far smaller than 4 GB). */
	bool ReadCentralDirectory(const TArray<uint8>& Zip, TArray<FZipEntry>& Out)
	{
		Out.Reset();
		const int64 N = Zip.Num();
		if (N < 22)
		{
			return false;
		}
		int64 Eocd = -1;
		for (int64 i = N - 22; i >= FMath::Max<int64>(0, N - 22 - 65535); --i)
		{
			if (Rd32(Zip, i) == 0x06054b50)
			{
				Eocd = i;
				break;
			}
		}
		if (Eocd < 0)
		{
			return false;
		}
		const int32 Count = Rd16(Zip, Eocd + 10);
		int64 At = Rd32(Zip, Eocd + 16);
		for (int32 e = 0; e < Count; ++e)
		{
			if (At + 46 > N || Rd32(Zip, At) != 0x02014b50)
			{
				return false;
			}
			FZipEntry Entry;
			Entry.Method = Rd16(Zip, At + 10);
			Entry.CompSize = Rd32(Zip, At + 20);
			Entry.Size = Rd32(Zip, At + 24);
			const uint16 NameLen = Rd16(Zip, At + 28);
			const uint16 ExtraLen = Rd16(Zip, At + 30);
			const uint16 CommentLen = Rd16(Zip, At + 32);
			Entry.LocalOffset = Rd32(Zip, At + 42);
			if (At + 46 + NameLen > N)
			{
				return false;
			}
			FUTF8ToTCHAR Conv((const ANSICHAR*)Zip.GetData() + At + 46, NameLen);
			Entry.Name = FString(Conv.Length(), Conv.Get());
			Out.Add(Entry);
			At += 46 + NameLen + ExtraLen + CommentLen;
		}
		return true;
	}

	FString Utf8ToString(const TArray<uint8>& Bytes)
	{
		int32 Skip = (Bytes.Num() >= 3 && Bytes[0] == 0xEF && Bytes[1] == 0xBB && Bytes[2] == 0xBF) ? 3 : 0;
		FUTF8ToTCHAR Conv((const ANSICHAR*)Bytes.GetData() + Skip, Bytes.Num() - Skip);
		return FString(Conv.Length(), Conv.Get());
	}
}

namespace Cramwich
{
	TArray<FString> ZipEntryNames(const TArray<uint8>& Zip)
	{
		TArray<FZipEntry> Entries;
		TArray<FString> Names;
		if (ReadCentralDirectory(Zip, Entries))
		{
			for (const FZipEntry& E : Entries) Names.Add(E.Name);
		}
		return Names;
	}

	bool UnzipEntry(const TArray<uint8>& Zip, const FString& Name, TArray<uint8>& Out)
	{
		TArray<FZipEntry> Entries;
		if (!ReadCentralDirectory(Zip, Entries))
		{
			return false;
		}
		const FZipEntry* E = Entries.FindByPredicate([&](const FZipEntry& X) { return X.Name == Name; });
		if (!E || E->Size == 0xFFFFFFFF || E->CompSize == 0xFFFFFFFF)
		{
			return false;
		}
		const int64 L = E->LocalOffset;
		if (L + 30 > Zip.Num() || Rd32(Zip, L) != 0x04034b50)
		{
			return false;
		}
		// sizes come from the central directory: a local header written with a data descriptor holds zeros
		const int64 Data = L + 30 + Rd16(Zip, L + 26) + Rd16(Zip, L + 28);
		if (Data + E->CompSize > Zip.Num())
		{
			return false;
		}
		Out.SetNumUninitialized(E->Size);
		if (E->Method == 0)
		{
			if (E->CompSize != E->Size) return false;
			FMemory::Memcpy(Out.GetData(), Zip.GetData() + Data, E->Size);
			return true;
		}
		if (E->Method == 8)
		{
			// a negative zlib window means raw deflate, which is what zip stores
			return E->Size == 0 || FCompression::UncompressMemory(NAME_Zlib, Out.GetData(), E->Size, Zip.GetData() + Data, E->CompSize, COMPRESS_NoFlags, (uintptr_t)(intptr_t)-15);
		}
		return false;
	}

	// -------------------------------------------------------------------------------------------- Office XML

	static FString UnescapeXml(const FString& S)
	{
		if (!S.Contains(TEXT("&"), ESearchCase::CaseSensitive))
		{
			return S;
		}
		FString Out;
		Out.Reserve(S.Len());
		for (int32 i = 0; i < S.Len(); ++i)
		{
			if (S[i] != TEXT('&'))
			{
				Out.AppendChar(S[i]);
				continue;
			}
			const int32 Semi = S.Find(TEXT(";"), ESearchCase::CaseSensitive, ESearchDir::FromStart, i);
			if (Semi < 0 || Semi - i > 10)
			{
				Out.AppendChar(S[i]);
				continue;
			}
			const FString Ent = S.Mid(i + 1, Semi - i - 1);
			if (Ent == TEXT("amp")) Out.AppendChar(TEXT('&'));
			else if (Ent == TEXT("lt")) Out.AppendChar(TEXT('<'));
			else if (Ent == TEXT("gt")) Out.AppendChar(TEXT('>'));
			else if (Ent == TEXT("quot")) Out.AppendChar(TEXT('"'));
			else if (Ent == TEXT("apos")) Out.AppendChar(TEXT('\''));
			else if (Ent.StartsWith(TEXT("#x")) || Ent.StartsWith(TEXT("#X"))) Out.AppendChar((TCHAR)FParse::HexNumber(*Ent.Mid(2)));
			else if (Ent.StartsWith(TEXT("#"))) Out.AppendChar((TCHAR)FCString::Atoi(*Ent.Mid(1)));
			else { Out.AppendChar(S[i]); continue; }
			i = Semi;
		}
		return Out;
	}

	/**
	 * Word and PowerPoint share one shape: paragraphs (w:p / a:p) of text runs (w:t / a:t), tables of rows of cells.
	 * Prefix is "w" or "a".
	 */
	static FString OfficeXmlToText(const FString& Xml, const TCHAR* Prefix)
	{
		const FString P = Prefix;
		const FString TagP = P + TEXT(":p"), TagT = P + TEXT(":t"), TagTab = P + TEXT(":tab"), TagTabs = P + TEXT(":tabs"), TagBr = P + TEXT(":br"),
			TagCr = P + TEXT(":cr"), TagTr = P + TEXT(":tr"), TagTc = P + TEXT(":tc"), TagNum = P + TEXT(":numPr"), TagBu = P + TEXT(":buChar");
		FString Out, Para, Cell;
		TArray<FString> Cells;
		bool bInText = false, bInTabs = false, bList = false;
		int32 CellDepth = 0;

		const int32 N = Xml.Len();
		int32 i = 0;
		while (i < N)
		{
			if (Xml[i] != TEXT('<'))
			{
				const int32 Lt = Xml.Find(TEXT("<"), ESearchCase::CaseSensitive, ESearchDir::FromStart, i);
				const int32 End = Lt < 0 ? N : Lt;
				if (bInText)
				{
					Para += UnescapeXml(Xml.Mid(i, End - i));
				}
				i = End;
				continue;
			}
			if (Xml.Mid(i, 4) == TEXT("<!--"))
			{
				const int32 E = Xml.Find(TEXT("-->"), ESearchCase::CaseSensitive, ESearchDir::FromStart, i);
				i = E < 0 ? N : E + 3;
				continue;
			}
			const int32 Gt = Xml.Find(TEXT(">"), ESearchCase::CaseSensitive, ESearchDir::FromStart, i);
			if (Gt < 0)
			{
				break;
			}
			const bool bEnd = Xml[i + 1] == TEXT('/');
			const bool bSelf = Xml[Gt - 1] == TEXT('/');
			int32 NameStart = i + (bEnd ? 2 : 1);
			int32 NameEnd = NameStart;
			while (NameEnd < Gt && !FChar::IsWhitespace(Xml[NameEnd]) && Xml[NameEnd] != TEXT('/'))
			{
				++NameEnd;
			}
			const FString Name = Xml.Mid(NameStart, NameEnd - NameStart);
			i = Gt + 1;
			if (Name.IsEmpty() || Name[0] == TEXT('?') || Name[0] == TEXT('!'))
			{
				continue;
			}

			if (Name == TagT)
			{
				bInText = !bEnd && !bSelf;
			}
			else if (Name == TagTabs)
			{
				bInTabs = !bEnd && !bSelf;
			}
			else if (Name == TagTab && !bEnd && !bInTabs)
			{
				Para.AppendChar(TEXT('\t'));
			}
			else if ((Name == TagBr || Name == TagCr) && !bEnd)
			{
				Para.AppendChar(TEXT('\n'));
			}
			else if ((Name == TagNum || Name == TagBu) && !bEnd)
			{
				bList = true;
			}
			else if (Name == TagP)
			{
				if (!bEnd && !bSelf)
				{
					Para.Reset();
					bList = false;
				}
				else if (bEnd)
				{
					FString Line = Para;
					Line.TrimStartAndEndInline();
					if (!Line.IsEmpty() && bList)
					{
						Line = TEXT("- ") + Line;
					}
					if (CellDepth > 0)
					{
						if (!Line.IsEmpty()) Cell += (Cell.IsEmpty() ? TEXT("") : TEXT(" ")) + Line;
					}
					else if (!Line.IsEmpty())
					{
						Out += Line + TEXT("\n");
					}
					Para.Reset();
				}
			}
			else if (Name == TagTc && !bSelf)
			{
				if (!bEnd)
				{
					if (++CellDepth == 1) Cell.Reset();
				}
				else if (CellDepth > 0)
				{
					if (CellDepth-- == 1)
					{
						Cell.TrimStartAndEndInline();
						Cells.Add(Cell);
					}
				}
			}
			else if (Name == TagTr && !bSelf && CellDepth == 0)
			{
				if (!bEnd)
				{
					Cells.Reset();
				}
				else
				{
					Cells.RemoveAll([](const FString& C) { return C.IsEmpty(); });
					if (Cells.Num() > 0) Out += FString::Join(Cells, TEXT(" | ")) + TEXT("\n");
					Cells.Reset();
				}
			}
		}
		return Out;
	}

	FString DocxXmlToText(const FString& Xml)
	{
		return OfficeXmlToText(Xml, TEXT("w"));
	}

	FString PptxSlideXmlToText(const FString& Xml)
	{
		return OfficeXmlToText(Xml, TEXT("a"));
	}

	// -------------------------------------------------------------------------------------------- quotes

	FString NormalizeForQuote(const FString& S)
	{
		FString Out;
		Out.Reserve(S.Len());
		bool bSpace = true;
		for (TCHAR C : S.ToLower())
		{
			if (FChar::IsAlnum(C))
			{
				Out.AppendChar(C);
				bSpace = false;
			}
			else if (!bSpace)
			{
				Out.AppendChar(TEXT(' '));
				bSpace = true;
			}
		}
		Out.TrimEndInline();
		return Out;
	}

	bool QuoteFound(const FString& NormalizedSource, const FString& Quote)
	{
		// "..." or "…" in a quote stands for words left out: every piece has to be there, in order
		TArray<FString> Parts;
		Quote.Replace(TEXT("…"), TEXT("...")).ParseIntoArray(Parts, TEXT("..."), true);
		int32 From = 0;
		int32 Found = 0;
		for (const FString& Part : Parts)
		{
			const FString N = NormalizeForQuote(Part);
			if (N.IsEmpty()) continue;
			const int32 At = NormalizedSource.Find(N, ESearchCase::CaseSensitive, ESearchDir::FromStart, From);
			if (At < 0)
			{
				return false;
			}
			From = At + N.Len();
			++Found;
		}
		return Found > 0;
	}

	int32 CountQuotesFound(const FString& Source, const TArray<FString>& Quotes)
	{
		const FString NS = NormalizeForQuote(Source);
		int32 Count = 0;
		for (const FString& Q : Quotes)
		{
			Count += QuoteFound(NS, Q) ? 1 : 0;
		}
		return Count;
	}

	// -------------------------------------------------------------------------------------------- reading a reviewer

	static FString TidyText(FString T)
	{
		T.ReplaceInline(TEXT("\r\n"), TEXT("\n"));
		T.ReplaceInline(TEXT("\r"), TEXT("\n"));
		while (T.Contains(TEXT("\n\n\n")))
		{
			T.ReplaceInline(TEXT("\n\n\n"), TEXT("\n\n"));
		}
		T.TrimStartAndEndInline();
		return T;
	}

	static int32 CountPdfPages(const TArray<uint8>& B)
	{
		// "/Type /Page" (but not "/Pages"); compressed object streams hide some, so this is a floor
		int32 Pages = 0;
		const int32 N = B.Num();
		for (int32 i = 0; i + 10 < N; ++i)
		{
			if (B[i] != '/' || B[i + 1] != 'T' || FMemory::Memcmp(&B[i], "/Type", 5) != 0) continue;
			int32 j = i + 5;
			while (j < N && (B[j] == ' ' || B[j] == '\r' || B[j] == '\n')) ++j;
			if (j + 5 <= N && FMemory::Memcmp(&B[j], "/Page", 5) == 0 && (j + 5 >= N || B[j + 5] != 's'))
			{
				++Pages;
			}
		}
		return Pages;
	}

	bool ReadReviewer(const FString& Path, FCwReviewerFile& Out, FString& Error)
	{
		Out = FCwReviewerFile();
		Out.Path = Path;
		Out.Name = FPaths::GetCleanFilename(Path);
		Out.Type = FPaths::GetExtension(Path).ToLower();
		if (!FPaths::FileExists(Path))
		{
			Error = TEXT("Can't find that file.");
			return false;
		}
		const int64 Size = IFileManager::Get().FileSize(*Path);
		if (Out.Type == TEXT("doc") || Out.Type == TEXT("ppt"))
		{
			Error = Out.Type == TEXT("doc")
				? TEXT("That's an old Word file (.doc). Save it as .docx or PDF in Word, then upload that.")
				: TEXT("That's an old PowerPoint file (.ppt). Save it as .pptx or PDF in PowerPoint, then upload that.");
			return false;
		}

		if (Out.Type == TEXT("pdf"))
		{
			if (Size > MaxPdfBytes)
			{
				Error = FString::Printf(TEXT("That PDF is %.0f MB. The most Cramwich can send is 20 MB, so split it into smaller files."), Size / (1024.0 * 1024.0));
				return false;
			}
			if (!FFileHelper::LoadFileToArray(Out.Pdf, *Path))
			{
				Error = TEXT("Couldn't open that file. Is it open in another app?");
				return false;
			}
			const int32 Scan = FMath::Min(1024, Out.Pdf.Num() - 5);
			bool bPdf = false;
			for (int32 i = 0; i < Scan && !bPdf; ++i)
			{
				bPdf = FMemory::Memcmp(Out.Pdf.GetData() + i, "%PDF-", 5) == 0;
			}
			if (!bPdf)
			{
				Error = TEXT("That file ends in .pdf but isn't a PDF.");
				Out.Pdf.Empty();
				return false;
			}
			Out.Kind = EReviewerKind::Pdf;
			Out.Parts = CountPdfPages(Out.Pdf);
			return true;
		}

		FString Text;
		if (Out.Type == TEXT("docx") || Out.Type == TEXT("pptx"))
		{
			TArray<uint8> Zip;
			if (Size > 200 * 1024 * 1024 || !FFileHelper::LoadFileToArray(Zip, *Path))
			{
				Error = TEXT("Couldn't open that file. Is it open in another app?");
				return false;
			}
			if (Zip.Num() < 4 || Zip[0] != 'P' || Zip[1] != 'K')
			{
				Error = FString::Printf(TEXT("That file ends in .%s but isn't a real %s file. Try saving it again, or export a PDF."), *Out.Type,
					Out.Type == TEXT("docx") ? TEXT("Word") : TEXT("PowerPoint"));
				return false;
			}
			if (Out.Type == TEXT("docx"))
			{
				TArray<uint8> Xml;
				if (!UnzipEntry(Zip, TEXT("word/document.xml"), Xml))
				{
					Error = TEXT("Couldn't read the text inside that Word file. Try exporting it as a PDF.");
					return false;
				}
				Text = DocxXmlToText(Utf8ToString(Xml));
				TArray<FString> Lines;
				Text.ParseIntoArrayLines(Lines);
				Out.Parts = Lines.Num();
			}
			else
			{
				TArray<TPair<int32, FString>> Slides;
				for (const FString& N : ZipEntryNames(Zip))
				{
					if (N.StartsWith(TEXT("ppt/slides/slide")) && N.EndsWith(TEXT(".xml")))
					{
						const FString Num = N.Mid(16, N.Len() - 20);
						if (!Num.IsEmpty() && Num.IsNumeric()) Slides.Add({ FCString::Atoi(*Num), N });
					}
				}
				Slides.Sort([](const TPair<int32, FString>& A, const TPair<int32, FString>& B) { return A.Key < B.Key; });
				for (const TPair<int32, FString>& S : Slides)
				{
					TArray<uint8> Xml;
					if (UnzipEntry(Zip, S.Value, Xml))
					{
						const FString SlideText = PptxSlideXmlToText(Utf8ToString(Xml));
						Text += FString::Printf(TEXT("Slide %d\n%s\n"), S.Key, *SlideText);
					}
				}
				Out.Parts = Slides.Num();
				if (Slides.Num() == 0)
				{
					Error = TEXT("That PowerPoint file has no slides Cramwich can read. Try exporting it as a PDF.");
					return false;
				}
			}
		}
		else if (Out.Type == TEXT("txt") || Out.Type == TEXT("md") || Out.Type == TEXT("markdown"))
		{
			if (Size > 8 * 1024 * 1024 || !FFileHelper::LoadFileToString(Text, *Path))
			{
				Error = Size > 8 * 1024 * 1024 ? TEXT("That text file is too big. Split it into smaller files.") : TEXT("Couldn't open that file.");
				return false;
			}
			TArray<FString> Lines;
			Text.ParseIntoArrayLines(Lines);
			Out.Parts = Lines.Num();
		}
		else
		{
			Error = TEXT("Cramwich reads PDF, Word (.docx), PowerPoint (.pptx), .txt and .md files.");
			return false;
		}

		Out.Kind = EReviewerKind::Text;
		Out.Text = TidyText(Text);
		if (Out.Text.Len() < MinReviewerChars)
		{
			Error = TEXT("That file has almost no text in it. If it's scanned pages or pictures, export it as a PDF and upload that.");
			return false;
		}
		if (Out.Text.Len() > MaxReviewerChars)
		{
			Error = FString::Printf(TEXT("That reviewer is very long (%d characters). Split it into files under 600,000 characters."), Out.Text.Len());
			return false;
		}
		return true;
	}
}
