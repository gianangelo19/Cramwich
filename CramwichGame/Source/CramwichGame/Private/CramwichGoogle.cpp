#include "CramwichGoogle.h"
#include "Dom/JsonObject.h"
#include "GenericPlatform/GenericPlatformHttp.h"
#include "HAL/PlatformProcess.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "Misc/Base64.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Guid.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "SocketSubsystem.h"
#include "Sockets.h"
#include "IPAddress.h"

// ------------------------------------------------------------------------------------------------ SHA-256 and base64url

namespace
{
	constexpr uint32 ShaK[64] = {
		0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
		0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
		0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
		0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
		0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
		0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
		0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
		0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2 };

	uint32 Rotr(uint32 X, int32 N) { return (X >> N) | (X << (32 - N)); }
}

TArray<uint8> CwCrypto::Sha256(const uint8* Data, int64 Num)
{
	uint32 H[8] = { 0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19 };
	// the message, a 1 bit, zeros to 56 bytes mod 64, then its length in bits (big-endian)
	TArray<uint8> M;
	M.Reserve(Num + 72);
	M.Append(Data, Num);
	M.Add(0x80);
	while (M.Num() % 64 != 56)
	{
		M.Add(0);
	}
	const uint64 Bits = (uint64)Num * 8;
	for (int32 i = 7; i >= 0; --i)
	{
		M.Add((uint8)(Bits >> (i * 8)));
	}
	for (int32 Chunk = 0; Chunk < M.Num(); Chunk += 64)
	{
		uint32 W[64];
		for (int32 t = 0; t < 16; ++t)
		{
			const uint8* P = &M[Chunk + t * 4];
			W[t] = (uint32(P[0]) << 24) | (uint32(P[1]) << 16) | (uint32(P[2]) << 8) | uint32(P[3]);
		}
		for (int32 t = 16; t < 64; ++t)
		{
			const uint32 S0 = Rotr(W[t - 15], 7) ^ Rotr(W[t - 15], 18) ^ (W[t - 15] >> 3);
			const uint32 S1 = Rotr(W[t - 2], 17) ^ Rotr(W[t - 2], 19) ^ (W[t - 2] >> 10);
			W[t] = W[t - 16] + S0 + W[t - 7] + S1;
		}
		uint32 A = H[0], B = H[1], C = H[2], D = H[3], E = H[4], F = H[5], G = H[6], Hh = H[7];
		for (int32 t = 0; t < 64; ++t)
		{
			const uint32 T1 = Hh + (Rotr(E, 6) ^ Rotr(E, 11) ^ Rotr(E, 25)) + ((E & F) ^ (~E & G)) + ShaK[t] + W[t];
			const uint32 T2 = (Rotr(A, 2) ^ Rotr(A, 13) ^ Rotr(A, 22)) + ((A & B) ^ (A & C) ^ (B & C));
			Hh = G; G = F; F = E; E = D + T1; D = C; C = B; B = A; A = T1 + T2;
		}
		H[0] += A; H[1] += B; H[2] += C; H[3] += D; H[4] += E; H[5] += F; H[6] += G; H[7] += Hh;
	}
	TArray<uint8> Out;
	Out.SetNumUninitialized(32);
	for (int32 i = 0; i < 8; ++i)
	{
		Out[i * 4] = (uint8)(H[i] >> 24);
		Out[i * 4 + 1] = (uint8)(H[i] >> 16);
		Out[i * 4 + 2] = (uint8)(H[i] >> 8);
		Out[i * 4 + 3] = (uint8)H[i];
	}
	return Out;
}

TArray<uint8> CwCrypto::Sha256(const FString& Text)
{
	FTCHARToUTF8 Utf8(*Text);
	return Sha256(reinterpret_cast<const uint8*>(Utf8.Get()), Utf8.Length());
}

FString CwCrypto::Hex(const TArray<uint8>& Bytes)
{
	return BytesToHexLower(Bytes.GetData(), Bytes.Num());
}

FString CwCrypto::Base64Url(const TArray<uint8>& Bytes)
{
	FString S = FBase64::Encode(Bytes, EBase64Mode::UrlSafe);
	while (S.EndsWith(TEXT("=")))
	{
		S.LeftChopInline(1);
	}
	return S;
}

bool CwCrypto::Base64UrlDecode(const FString& In, TArray<uint8>& Out)
{
	FString S = In.Replace(TEXT("+"), TEXT("-")).Replace(TEXT("/"), TEXT("_"));
	while (S.Len() % 4 != 0)
	{
		S += TEXT("=");
	}
	return FBase64::Decode(S, Out, EBase64Mode::UrlSafe);
}

// ------------------------------------------------------------------------------------------------ small helpers

namespace
{
	TSharedPtr<FJsonObject> ParseObject(const FString& Json)
	{
		TSharedPtr<FJsonObject> O;
		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Json);
		return FJsonSerializer::Deserialize(Reader, O) ? O : nullptr;
	}

	FString Field(const TSharedPtr<FJsonObject>& O, const TCHAR* Name)
	{
		FString S;
		if (O.IsValid())
		{
			O->TryGetStringField(Name, S);
		}
		return S;
	}

	FString Encode(const FString& S)
	{
		return FGenericPlatformHttp::UrlEncode(S);
	}

	struct FFormField
	{
		const TCHAR* Key;
		FString Value;
	};

	FString Form(std::initializer_list<FFormField> Fields)
	{
		TArray<FString> Parts;
		for (const FFormField& F : Fields)
		{
			Parts.Add(FString(F.Key) + TEXT("=") + Encode(F.Value));
		}
		return FString::Join(Parts, TEXT("&"));
	}

	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> PostForm(const FString& Url, const FString& Body)
	{
		TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Req = FHttpModule::Get().CreateRequest();
		Req->SetURL(Url);
		Req->SetVerb(TEXT("POST"));
		Req->SetHeader(TEXT("Content-Type"), TEXT("application/x-www-form-urlencoded"));
		Req->SetContentAsString(Body);
		Req->SetTimeout(30.f);
		return Req;
	}

	/** A 32-character random hex string (from a version 4 GUID: the platform's random source). */
	FString RandomHex()
	{
		return FGuid::NewGuid().ToString(EGuidFormats::Digits).ToLower();
	}

	/** The [Google] keys of the -cramwichaiini test settings (keys lower case), or false outside tests. */
	bool ReadTestSettings(TMap<FString, FString>& Out)
	{
#if !UE_BUILD_SHIPPING
		FString Path;
		if (!FParse::Value(FCommandLine::Get(), TEXT("cramwichaiini="), Path))
		{
			return false;
		}
		FString Text;
		FFileHelper::LoadFileToString(Text, *Path.TrimQuotes());
		TArray<FString> Lines;
		Text.ParseIntoArrayLines(Lines);
		bool bGoogle = false;
		for (FString Line : Lines)
		{
			Line.TrimStartAndEndInline();
			if (Line.StartsWith(TEXT("[")))
			{
				bGoogle = Line.Equals(TEXT("[Google]"), ESearchCase::IgnoreCase);
				continue;
			}
			FString Key, Value;
			if (bGoogle && !Line.StartsWith(TEXT(";")) && Line.Split(TEXT("="), &Key, &Value))
			{
				Out.Add(Key.TrimStartAndEnd().ToLower(), Value.TrimStartAndEnd().TrimQuotes());
			}
		}
		return true;
#else
		return false;
#endif
	}

	/** The small page the browser shows once it is sent back to the game. */
	FString ReplyPage(const FString& Title, const FString& Line)
	{
		return FString::Printf(TEXT(
			"<!doctype html><html lang=\"en\"><head><meta charset=\"utf-8\"><title>Cramwich</title><style>"
			"html,body{height:100%%;margin:0}body{display:grid;place-items:center;background:#1c1022;color:#f6e7c8;"
			"font:18px/1.5 -apple-system,'Segoe UI',Roboto,sans-serif;text-align:center}"
			"h1{margin:0 0 8px;font-size:30px;color:#f2b632}p{margin:0;color:#d8c7ad}"
			"</style></head><body><main><h1>%s</h1><p>%s</p></main></body></html>"),
			*FGenericPlatformHttp::HtmlEncode(Title), *FGenericPlatformHttp::HtmlEncode(Line));
	}

	void Reply(FSocket* Socket, int32 Code, const FString& Html)
	{
		if (!Socket)
		{
			return;
		}
		FTCHARToUTF8 Body(*Html);
		const FString Head = FString::Printf(TEXT("HTTP/1.1 %d %s\r\nContent-Type: text/html; charset=utf-8\r\nContent-Length: %d\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n"),
			Code, Code == 200 ? TEXT("OK") : Code == 404 ? TEXT("Not Found") : TEXT("Bad Request"), Body.Length());
		FTCHARToUTF8 HeadUtf8(*Head);
		TArray<uint8> Bytes;
		Bytes.Append(reinterpret_cast<const uint8*>(HeadUtf8.Get()), HeadUtf8.Length());
		Bytes.Append(reinterpret_cast<const uint8*>(Body.Get()), Body.Length());
		// a few KB to a socket on this machine: it goes at once, but don't spin forever if it doesn't
		int32 Sent = 0;
		for (int32 Tries = 0; Sent < Bytes.Num() && Tries < 200; ++Tries)
		{
			int32 N = 0;
			if (!Socket->Send(Bytes.GetData() + Sent, Bytes.Num() - Sent, N))
			{
				FPlatformProcess::Sleep(0.005f);
			}
			Sent += N;
		}
		Socket->Close();
		ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM)->DestroySocket(Socket);
	}
}

// ------------------------------------------------------------------------------------------------ FCwGoogle

FString FCwGoogle::ClientPath()
{
	return FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir() / TEXT("Cramwich/Auth/GoogleClient.json"));
}

FCwGoogleClient FCwGoogle::LoadClient()
{
	FCwGoogleClient C;
	TMap<FString, FString> Test;
	if (ReadTestSettings(Test))
	{
		// tests never touch the real sign-in: no [Google] keys in their settings, no sign-in
		const auto Set = [&Test](const TCHAR* Key, FString& Into)
		{
			if (const FString* V = Test.Find(Key); V && !V->IsEmpty())
			{
				Into = *V;
			}
		};
		Set(TEXT("clientid"), C.ClientId);
		Set(TEXT("clientsecret"), C.ClientSecret);
		Set(TEXT("authurl"), C.AuthUrl);
		Set(TEXT("tokenurl"), C.TokenUrl);
		Set(TEXT("revokeurl"), C.RevokeUrl);
		Set(TEXT("scopes"), C.Scopes);
		if (const FString* Open = Test.Find(TEXT("openbrowser")))
		{
			C.bOpenBrowser = Open->ToBool();
		}
		return C;
	}
	FString Json;
	if (!FFileHelper::LoadFileToString(Json, *ClientPath()))
	{
		return C;
	}
	FString Error;
	if (!ParseClientJson(Json, C, Error))
	{
		UE_LOG(LogTemp, Warning, TEXT("[Cramwich] %s: %s"), *ClientPath(), *Error);
		return FCwGoogleClient();
	}
	return C;
}

bool FCwGoogle::ParseClientJson(const FString& Json, FCwGoogleClient& Out, FString& OutError)
{
	const TSharedPtr<FJsonObject> Root = ParseObject(Json);
	if (!Root.IsValid())
	{
		OutError = TEXT("not a JSON file");
		return false;
	}
	const TSharedPtr<FJsonObject>* Installed = nullptr;
	if (!Root->TryGetObjectField(TEXT("installed"), Installed) || !Installed)
	{
		OutError = Root->HasField(TEXT("web"))
			? TEXT("this is a \"Web application\" client; Cramwich needs a \"Desktop app\" one")
			: TEXT("no \"installed\" client in it; download the JSON of a \"Desktop app\" OAuth client");
		return false;
	}
	FCwGoogleClient C;
	C.ClientId = Field(*Installed, TEXT("client_id"));
	C.ClientSecret = Field(*Installed, TEXT("client_secret"));
	if (const FString A = Field(*Installed, TEXT("auth_uri")); !A.IsEmpty())
	{
		C.AuthUrl = A;
	}
	if (const FString T = Field(*Installed, TEXT("token_uri")); !T.IsEmpty())
	{
		C.TokenUrl = T;
	}
	// optional, beside "installed": the scopes to ask for, so a narrower set can be tried without rebuilding. The
	// sign-in needs openid and email to know whose profile to open, so those are always asked for.
	if (FString S = Field(Root, TEXT("cramwich_scopes")).TrimStartAndEnd(); !S.IsEmpty())
	{
		TArray<FString> Parts;
		S.ParseIntoArrayWS(Parts);
		for (const TCHAR* Need : { TEXT("email"), TEXT("openid") })
		{
			if (!Parts.Contains(Need)) Parts.Insert(Need, 0);
		}
		C.Scopes = FString::Join(Parts, TEXT(" "));
	}
	if (C.ClientId.IsEmpty())
	{
		OutError = TEXT("no client_id in it");
		return false;
	}
	Out = C;
	return true;
}

FString FCwGoogle::PkceChallenge(const FString& Verifier)
{
	return CwCrypto::Base64Url(CwCrypto::Sha256(Verifier));
}

FString FCwGoogle::MakeAuthUrl(const FCwGoogleClient& Client, const FString& RedirectUri, const FString& State, const FString& Challenge, const FString& LoginHint)
{
	FString Query = Form({
		{ TEXT("client_id"), Client.ClientId },
		{ TEXT("redirect_uri"), RedirectUri },
		{ TEXT("response_type"), TEXT("code") },
		{ TEXT("scope"), Client.Scopes },
		{ TEXT("code_challenge"), Challenge },
		{ TEXT("code_challenge_method"), TEXT("S256") },
		{ TEXT("state"), State },
		// offline + consent: a refresh token every time, so the sign-in lasts past this hour
		{ TEXT("access_type"), TEXT("offline") },
		{ TEXT("prompt"), TEXT("select_account consent") },
	});
	if (!LoginHint.IsEmpty())
	{
		Query += TEXT("&login_hint=") + Encode(LoginHint);
	}
	return Client.AuthUrl + (Client.AuthUrl.Contains(TEXT("?")) ? TEXT("&") : TEXT("?")) + Query;
}

bool FCwGoogle::ParseIdToken(const FString& IdToken, FCwGoogleUser& Out)
{
	TArray<FString> Parts;
	IdToken.ParseIntoArray(Parts, TEXT("."), false);
	TArray<uint8> Bytes;
	if (Parts.Num() < 2 || !CwCrypto::Base64UrlDecode(Parts[1], Bytes))
	{
		return false;
	}
	const FString Json = FString(FUTF8ToTCHAR(reinterpret_cast<const ANSICHAR*>(Bytes.GetData()), Bytes.Num()));
	const TSharedPtr<FJsonObject> Claims = ParseObject(Json);
	FCwGoogleUser U;
	U.Subject = Field(Claims, TEXT("sub"));
	U.Email = Field(Claims, TEXT("email"));
	U.Name = Field(Claims, TEXT("name"));
	if (U.Subject.IsEmpty())
	{
		return false;
	}
	Out = U;
	return true;
}

bool FCwGoogle::ParseTokenReply(const FString& Json, FCwGoogleTokens& Out, FString& OutError, FString& OutDescription)
{
	const TSharedPtr<FJsonObject> O = ParseObject(Json);
	OutError = Field(O, TEXT("error"));
	OutDescription = Field(O, TEXT("error_description"));
	FCwGoogleTokens T;
	T.AccessToken = Field(O, TEXT("access_token"));
	if (T.AccessToken.IsEmpty())
	{
		if (OutError.IsEmpty())
		{
			OutError = O.IsValid() ? TEXT("no access token") : TEXT("not JSON");
		}
		return false;
	}
	T.RefreshToken = Field(O, TEXT("refresh_token"));
	T.IdToken = Field(O, TEXT("id_token"));
	T.Scope = Field(O, TEXT("scope"));
	double ExpiresIn = 3600.0;
	O->TryGetNumberField(TEXT("expires_in"), ExpiresIn);
	T.ExpiresAt = FPlatformTime::Seconds() + FMath::Max(60.0, ExpiresIn);
	Out = T;
	return true;
}

bool FCwGoogle::ParseRequestLine(const FString& Line, FString& OutPath, TMap<FString, FString>& OutQuery)
{
	TArray<FString> Words;
	Line.TrimStartAndEnd().ParseIntoArrayWS(Words);
	if (Words.Num() < 2 || Words[0] != TEXT("GET"))
	{
		return false;
	}
	FString Query;
	if (!Words[1].Split(TEXT("?"), &OutPath, &Query))
	{
		OutPath = Words[1];
	}
	OutQuery.Reset();
	TArray<FString> Pairs;
	Query.ParseIntoArray(Pairs, TEXT("&"));
	for (const FString& Pair : Pairs)
	{
		FString K, V;
		if (!Pair.Split(TEXT("="), &K, &V))
		{
			K = Pair;
		}
		OutQuery.Add(FGenericPlatformHttp::UrlDecode(K.Replace(TEXT("+"), TEXT(" "))), FGenericPlatformHttp::UrlDecode(V.Replace(TEXT("+"), TEXT(" "))));
	}
	return true;
}

bool FCwGoogle::CanUseGemini(const FString& GrantedScopes)
{
	TArray<FString> Scopes;
	GrantedScopes.ParseIntoArrayWS(Scopes);
	for (const FString& S : Scopes)
	{
		if (S.EndsWith(TEXT("/auth/cloud-platform")) || S.Contains(TEXT("/auth/generative-language")))
		{
			return true;
		}
	}
	return false;
}

FString FCwGoogle::ProfileIdFor(const FString& Subject)
{
	return TEXT("g-") + CwCrypto::Hex(CwCrypto::Sha256(TEXT("cramwich-profile:") + Subject)).Left(16);
}

void FCwGoogle::Refresh(const FCwGoogleClient& Client, const FString& RefreshToken,
	TFunction<void(bool, const FCwGoogleTokens&, bool, const FString&)> OnDone)
{
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Req = PostForm(Client.TokenUrl, Form({
		{ TEXT("grant_type"), TEXT("refresh_token") },
		{ TEXT("refresh_token"), RefreshToken },
		{ TEXT("client_id"), Client.ClientId },
		{ TEXT("client_secret"), Client.ClientSecret },
	}));
	Req->OnProcessRequestComplete().BindLambda([OnDone](FHttpRequestPtr, FHttpResponsePtr Resp, bool bConnected)
	{
		const int32 Code = Resp.IsValid() ? Resp->GetResponseCode() : 0;
		if (!bConnected || Code == 0)
		{
			OnDone(false, FCwGoogleTokens(), false, TEXT("Couldn't reach Google to check your sign-in. Check your internet connection and try again."));
			return;
		}
		FCwGoogleTokens T;
		FString Error, Description;
		if (ParseTokenReply(Resp->GetContentAsString(), T, Error, Description))
		{
			OnDone(true, T, false, FString());
			return;
		}
		if (Error == TEXT("invalid_grant"))
		{
			OnDone(false, T, true, TEXT("Google ended your sign-in. Press SIGN IN to sign in again."));
			return;
		}
		OnDone(false, T, false, FString::Printf(TEXT("Google couldn't check your sign-in (%s)."),
			*(Description.IsEmpty() ? (Error.IsEmpty() ? FString::Printf(TEXT("HTTP %d"), Code) : Error) : Description)));
	});
	Req->ProcessRequest();
}

void FCwGoogle::Revoke(const FCwGoogleClient& Client, const FString& Token)
{
	if (Token.IsEmpty() || Client.RevokeUrl.IsEmpty())
	{
		return;
	}
	PostForm(Client.RevokeUrl, Form({ { TEXT("token"), Token } }))->ProcessRequest();
}

// ------------------------------------------------------------------------------------------------ FCwGoogleSignIn

FCwGoogleSignIn::~FCwGoogleSignIn()
{
	if (TickHandle.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(TickHandle);
	}
	if (Request.IsValid())
	{
		Request->OnProcessRequestComplete().Unbind();
		Request->CancelRequest();
	}
	CloseSockets();
}

bool FCwGoogleSignIn::Start(const FCwGoogleClient& InClient, const FString& LoginHint, FOnDone InOnDone, FString& OutError)
{
	if (bBusy)
	{
		OutError = TEXT("Already signing in.");
		return false;
	}
	if (!InClient.IsSet())
	{
		OutError = TEXT("Google sign-in isn't set up in this copy of Cramwich.");
		return false;
	}
	Client = InClient;

	// the browser comes back to a port of this machine's own address, opened for this one sign-in
	ISocketSubsystem* Sockets = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
	Listener = Sockets ? Sockets->CreateSocket(NAME_Stream, TEXT("Cramwich sign-in"), FNetworkProtocolTypes::IPv4) : nullptr;
	if (!Listener)
	{
		OutError = TEXT("Couldn't get ready to sign in (no network socket).");
		return false;
	}
	TSharedRef<FInternetAddr> Addr = Sockets->CreateInternetAddr(FNetworkProtocolTypes::IPv4);
	Addr->SetLoopbackAddress();
	Addr->SetPort(0);
	if (!Listener->Bind(*Addr) || !Listener->Listen(8))
	{
		CloseSockets();
		OutError = TEXT("Couldn't get ready to sign in (no free port on this computer).");
		return false;
	}
	Listener->SetNonBlocking(true);
	RedirectUri = FString::Printf(TEXT("http://127.0.0.1:%d"), Listener->GetPortNo());

	Verifier = RandomHex() + RandomHex() + RandomHex();
	State = RandomHex();
	const FString Url = FCwGoogle::MakeAuthUrl(Client, RedirectUri, State, FCwGoogle::PkceChallenge(Verifier), LoginHint);
	OnDone = MoveTemp(InOnDone);
	bBusy = true;
	bGotCode = false;
	StartedAt = FPlatformTime::Seconds();
	TWeakPtr<FCwGoogleSignIn, ESPMode::ThreadSafe> Weak = AsShared();
	TickHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Weak](float Dt)
	{
		TSharedPtr<FCwGoogleSignIn, ESPMode::ThreadSafe> Self = Weak.Pin();
		return Self.IsValid() && Self->Tick(Dt);
	}), 0.05f);
	UE_LOG(LogTemp, Display, TEXT("[Cramwich] sign-in: waiting on %s"), *RedirectUri);

	if (!Client.bOpenBrowser)
	{
		FetchForTest(Url, 0);
		return true;
	}
	FString LaunchError;
	FPlatformProcess::LaunchURL(*Url, nullptr, &LaunchError);
	if (!LaunchError.IsEmpty())
	{
		Cancel();
		OutError = TEXT("Couldn't open your web browser to sign in.");
		return false;
	}
	return true;
}

void FCwGoogleSignIn::FetchForTest(const FString& InUrl, int32 Hops)
{
	// A mock sign-in page answers with a redirect back to the listener; follow it whether or not the HTTP stack does
	Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(InUrl);
	Request->SetVerb(TEXT("GET"));
	Request->SetTimeout(30.f);
	TWeakPtr<FCwGoogleSignIn, ESPMode::ThreadSafe> Weak = AsShared();
	Request->OnProcessRequestComplete().BindLambda([Weak, Hops](FHttpRequestPtr, FHttpResponsePtr Resp, bool)
	{
		TSharedPtr<FCwGoogleSignIn, ESPMode::ThreadSafe> Self = Weak.Pin();
		if (!Self.IsValid() || !Resp.IsValid())
		{
			return;
		}
		const int32 Code = Resp->GetResponseCode();
		const FString Location = Resp->GetHeader(TEXT("Location"));
		if (Code >= 300 && Code < 400 && !Location.IsEmpty() && Hops < 3)
		{
			Self->FetchForTest(Location, Hops + 1);
		}
	});
	Request->ProcessRequest();
}

void FCwGoogleSignIn::Cancel()
{
	OnDone = nullptr;
	if (Request.IsValid())
	{
		Request->OnProcessRequestComplete().Unbind();
		Request->CancelRequest();
		Request.Reset();
	}
	if (TickHandle.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(TickHandle);
		TickHandle.Reset();
	}
	CloseSockets();
	bBusy = false;
}

void FCwGoogleSignIn::CloseSockets()
{
	ISocketSubsystem* Sockets = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
	for (FConn& C : Conns)
	{
		if (C.Socket && Sockets)
		{
			C.Socket->Close();
			Sockets->DestroySocket(C.Socket);
		}
	}
	Conns.Reset();
	if (Waiting && Sockets)
	{
		Waiting->Close();
		Sockets->DestroySocket(Waiting);
	}
	Waiting = nullptr;
	if (Listener && Sockets)
	{
		Listener->Close();
		Sockets->DestroySocket(Listener);
	}
	Listener = nullptr;
}

bool FCwGoogleSignIn::Tick(float)
{
	if (!bBusy)
	{
		TickHandle.Reset();
		return false;
	}
	const double Now = FPlatformTime::Seconds();
	if (!bGotCode && Now - StartedAt > TimeoutSeconds)
	{
		Finish(false, FCwGoogleUser(), FCwGoogleTokens(), TEXT("Signing in took too long. Press SIGN IN to try again."));
		TickHandle.Reset();
		return false;
	}
	bool bPending = false;
	while (Listener && Listener->HasPendingConnection(bPending) && bPending)
	{
		FSocket* S = Listener->Accept(TEXT("Cramwich sign-in reply"));
		if (!S)
		{
			break;
		}
		S->SetNonBlocking(true);
		Conns.Add({ S, {}, Now });
	}
	// read each connection up to the end of its request head, then answer it
	TArray<TPair<FSocket*, FString>> Ready;
	for (int32 i = Conns.Num() - 1; i >= 0; --i)
	{
		FConn& C = Conns[i];
		uint8 Buf[4096];
		int32 Read = 0;
		while (C.Data.Num() < 16384 && C.Socket->Recv(Buf, sizeof(Buf), Read) && Read > 0)
		{
			C.Data.Append(Buf, Read);
		}
		const FString Text = FString(FUTF8ToTCHAR(reinterpret_cast<const ANSICHAR*>(C.Data.GetData()), C.Data.Num()));
		if (Text.Contains(TEXT("\r\n\r\n")) || C.Data.Num() >= 16384)
		{
			Ready.Add({ C.Socket, Text });
			Conns.RemoveAt(i);
		}
		else if (Now - C.Since > 10.0)
		{
			C.Socket->Close();
			ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM)->DestroySocket(C.Socket);
			Conns.RemoveAt(i);
		}
	}
	for (const TPair<FSocket*, FString>& R : Ready)
	{
		if (bBusy)
		{
			Serve(R.Key, R.Value);
		}
		else
		{
			Reply(R.Key, 400, ReplyPage(TEXT("This sign-in is over"), TEXT("Go back to Cramwich.")));
		}
	}
	if (!bBusy)
	{
		TickHandle.Reset();
	}
	return bBusy;
}

void FCwGoogleSignIn::Serve(FSocket* Conn, const FString& Head)
{
	FString Line = Head;
	Head.Split(TEXT("\r\n"), &Line, nullptr);
	FString Path;
	TMap<FString, FString> Query;
	if (!FCwGoogle::ParseRequestLine(Line, Path, Query) || Path != TEXT("/"))
	{
		Reply(Conn, 404, ReplyPage(TEXT("Not here"), TEXT("Go back to Cramwich.")));
		return;
	}
	const FString* GotState = Query.Find(TEXT("state"));
	if (bGotCode || !GotState || *GotState != State)
	{
		// an old tab, or a request that isn't Google sending the player back
		Reply(Conn, 400, ReplyPage(TEXT("This sign-in page is out of date"), TEXT("Go back to Cramwich and press SIGN IN again.")));
		return;
	}
	if (const FString* Err = Query.Find(TEXT("error")))
	{
		Reply(Conn, 200, ReplyPage(TEXT("Sign-in didn't finish"), TEXT("You can close this tab and go back to Cramwich.")));
		Finish(false, FCwGoogleUser(), FCwGoogleTokens(), *Err == TEXT("access_denied")
			? FString(TEXT("Sign-in was cancelled in the browser."))
			: FString::Printf(TEXT("Google stopped the sign-in (%s)."), **Err));
		return;
	}
	const FString* Code = Query.Find(TEXT("code"));
	if (!Code || Code->IsEmpty())
	{
		Reply(Conn, 400, ReplyPage(TEXT("Sign-in didn't finish"), TEXT("Go back to Cramwich and press SIGN IN again.")));
		return;
	}
	// the browser waits on this connection until the code has become tokens, then hears how it went
	bGotCode = true;
	Waiting = Conn;
	Exchange(*Code);
}

void FCwGoogleSignIn::Exchange(const FString& Code)
{
	Request = PostForm(Client.TokenUrl, Form({
		{ TEXT("code"), Code },
		{ TEXT("client_id"), Client.ClientId },
		{ TEXT("client_secret"), Client.ClientSecret },
		{ TEXT("redirect_uri"), RedirectUri },
		{ TEXT("grant_type"), TEXT("authorization_code") },
		{ TEXT("code_verifier"), Verifier },
	}));
	TWeakPtr<FCwGoogleSignIn, ESPMode::ThreadSafe> Weak = AsShared();
	Request->OnProcessRequestComplete().BindLambda([Weak](FHttpRequestPtr, FHttpResponsePtr Resp, bool bConnected)
	{
		TSharedPtr<FCwGoogleSignIn, ESPMode::ThreadSafe> Self = Weak.Pin();
		if (!Self.IsValid() || !Self->bBusy)
		{
			return;
		}
		Self->Request.Reset();
		const int32 Code = Resp.IsValid() ? Resp->GetResponseCode() : 0;
		if (!bConnected || Code == 0)
		{
			Self->Finish(false, FCwGoogleUser(), FCwGoogleTokens(), TEXT("Couldn't reach Google to finish signing in. Check your internet connection and try again."));
			return;
		}
		FCwGoogleTokens T;
		FString Error, Description;
		if (!FCwGoogle::ParseTokenReply(Resp->GetContentAsString(), T, Error, Description))
		{
			UE_LOG(LogTemp, Warning, TEXT("[Cramwich] sign-in: the token exchange failed, HTTP %d %s %s"), Code, *Error, *Description);
			Self->Finish(false, FCwGoogleUser(), FCwGoogleTokens(), FString::Printf(TEXT("Google didn't finish the sign-in (%s)."),
				*(Description.IsEmpty() ? Error : Description)));
			return;
		}
		FCwGoogleUser User;
		if (!FCwGoogle::CanUseGemini(T.Scope))
		{
			FCwGoogle::Revoke(Self->Client, T.RefreshToken.IsEmpty() ? T.AccessToken : T.RefreshToken);
			Self->Finish(false, User, FCwGoogleTokens(), TEXT("Google didn't give Cramwich permission to use Gemini. Press SIGN IN and allow everything it asks for."));
			return;
		}
		if (!FCwGoogle::ParseIdToken(T.IdToken, User))
		{
			Self->Finish(false, User, FCwGoogleTokens(), TEXT("Google didn't say which account signed in. Press SIGN IN to try again."));
			return;
		}
		if (T.RefreshToken.IsEmpty())
		{
			Self->Finish(false, User, FCwGoogleTokens(), TEXT("Google didn't give a lasting sign-in. Press SIGN IN to try again."));
			return;
		}
		Self->Finish(true, User, T, FString());
	});
	Request->ProcessRequest();
}

void FCwGoogleSignIn::Finish(bool bOk, const FCwGoogleUser& User, const FCwGoogleTokens& Tokens, const FString& Error)
{
	// the browser tab that brought the code back is still waiting to hear how it went
	if (Waiting)
	{
		FSocket* S = Waiting;
		Waiting = nullptr;
		Reply(S, 200, bOk
			? ReplyPage(TEXT("You're signed in"), TEXT("You can close this tab and go back to Cramwich."))
			: ReplyPage(TEXT("Sign-in didn't finish"), TEXT("Go back to Cramwich to see why.")));
	}
	CloseSockets();
	bBusy = false;
	FOnDone Done = MoveTemp(OnDone);
	OnDone = nullptr;
	UE_LOG(LogTemp, Display, TEXT("[Cramwich] sign-in finished: ok=%d %s"), bOk ? 1 : 0, *Error);
	if (Done)
	{
		Done(bOk, User, Tokens, Error);
	}
}
