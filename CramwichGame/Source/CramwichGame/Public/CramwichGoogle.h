// Google sign-in for the Reviewer. The player signs in with their Google account in their own browser, and Gemini then
// runs on that sign-in: no key to copy. The calls count against the Google Cloud project that owns this copy's sign-in
// client, Content/Cramwich/Auth/GoogleClient.json (a "Desktop app" OAuth client downloaded from the Google Cloud console;
// see the README for setting one up).
//
// The flow is OAuth 2.0 for installed apps: the game opens Google's sign-in page with a PKCE challenge (S256), listens
// on 127.0.0.1 for the browser coming back with a code, and trades the code for tokens. Nothing here is kept between
// sessions: the game instance stores each account's refresh token in that account's profile.
#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"

class FSocket;
class IHttpRequest;

namespace CwCrypto
{
	/** SHA-256 (FIPS 180-4). */
	CRAMWICHGAME_API TArray<uint8> Sha256(const uint8* Data, int64 Num);
	/** SHA-256 of the text's UTF-8. */
	CRAMWICHGAME_API TArray<uint8> Sha256(const FString& Text);
	CRAMWICHGAME_API FString Hex(const TArray<uint8>& Bytes);
	/** Base64url without padding (RFC 4648 section 5), as PKCE and JSON web tokens write it. */
	CRAMWICHGAME_API FString Base64Url(const TArray<uint8>& Bytes);
	CRAMWICHGAME_API bool Base64UrlDecode(const FString& In, TArray<uint8>& Out);
}

/** This copy's sign-in client and Google's addresses. */
struct FCwGoogleClient
{
	FString ClientId;
	FString ClientSecret;
	FString AuthUrl = TEXT("https://accounts.google.com/o/oauth2/v2/auth");
	FString TokenUrl = TEXT("https://oauth2.googleapis.com/token");
	FString RevokeUrl = TEXT("https://oauth2.googleapis.com/revoke");
	/** openid, email and profile name the account; the other two are the ones Google's Gemini OAuth guide asks for. */
	FString Scopes = TEXT("openid email profile https://www.googleapis.com/auth/cloud-platform https://www.googleapis.com/auth/generative-language.retriever");
	/** Tests: fetch the sign-in page over HTTP instead of opening a browser (a mock server sends it straight back). */
	bool bOpenBrowser = true;
	bool IsSet() const { return !ClientId.IsEmpty() && !AuthUrl.IsEmpty() && !TokenUrl.IsEmpty(); }
};

struct FCwGoogleTokens
{
	FString AccessToken;
	FString RefreshToken;
	FString IdToken;
	/** The scopes Google granted, space separated. */
	FString Scope;
	/** In FPlatformTime::Seconds(). */
	double ExpiresAt = 0.0;
};

struct FCwGoogleUser
{
	/** Google's own id for the account ("sub"): never changes, unlike the email. */
	FString Subject;
	FString Email;
	FString Name;
};

class CRAMWICHGAME_API FCwGoogle
{
public:
	/** Content/Cramwich/Auth/GoogleClient.json, or the [Google] keys of the -cramwichaiini test settings. Unset if neither. */
	static FCwGoogleClient LoadClient();
	static FString ClientPath();
	/** Google's client file: {"installed": {"client_id", "client_secret", "auth_uri", "token_uri"}}. */
	static bool ParseClientJson(const FString& Json, FCwGoogleClient& Out, FString& OutError);
	/** The PKCE S256 challenge for a verifier: base64url(SHA-256(verifier)). */
	static FString PkceChallenge(const FString& Verifier);
	static FString MakeAuthUrl(const FCwGoogleClient& Client, const FString& RedirectUri, const FString& State, const FString& Challenge, const FString& LoginHint);
	/** The id token's claims. Its signature is not checked: it came straight from Google's token address over HTTPS. */
	static bool ParseIdToken(const FString& IdToken, FCwGoogleUser& Out);
	/** A reply from the token address. False if it holds no access token, with Google's error ("invalid_grant") and its description. */
	static bool ParseTokenReply(const FString& Json, FCwGoogleTokens& Out, FString& OutError, FString& OutDescription);
	/** "GET /?code=4%2F0A&state=ab HTTP/1.1": the path, and the query decoded. */
	static bool ParseRequestLine(const FString& Line, FString& OutPath, TMap<FString, FString>& OutQuery);
	/** Whether the granted scopes include one that reaches Gemini. */
	static bool CanUseGemini(const FString& GrantedScopes);
	/** The profile folder name for an account: a hash of its Google id, so no email ends up in a path. */
	static FString ProfileIdFor(const FString& Subject);

	/** A fresh access token. OnDone runs on the game thread. bSignedOut: Google ended this sign-in (revoked or expired). */
	static void Refresh(const FCwGoogleClient& Client, const FString& RefreshToken,
		TFunction<void(bool bOk, const FCwGoogleTokens& Tokens, bool bSignedOut, const FString& Error)> OnDone);
	/** Asks Google to forget a sign-in. Best effort: nothing waits for it. */
	static void Revoke(const FCwGoogleClient& Client, const FString& Token);
};

/** One browser sign-in, from opening Google's page to the tokens. */
class CRAMWICHGAME_API FCwGoogleSignIn : public TSharedFromThis<FCwGoogleSignIn, ESPMode::ThreadSafe>
{
public:
	using FOnDone = TFunction<void(bool bOk, const FCwGoogleUser& User, const FCwGoogleTokens& Tokens, const FString& Error)>;

	~FCwGoogleSignIn();
	/** Opens Google's sign-in page. False with OutError if it can't. OnDone runs once on the game thread, unless cancelled. */
	bool Start(const FCwGoogleClient& InClient, const FString& LoginHint, FOnDone InOnDone, FString& OutError);
	void Cancel();
	bool IsBusy() const { return bBusy; }
	/** How long it waits for the browser. */
	static constexpr double TimeoutSeconds = 300.0;

private:
	bool Tick(float Dt);
	/** One request to the listener: Google's redirect (or a browser's stray request for an icon). */
	void Serve(FSocket* Conn, const FString& Head);
	void Exchange(const FString& Code);
	void FetchForTest(const FString& InUrl, int32 Hops);
	void Finish(bool bOk, const FCwGoogleUser& User, const FCwGoogleTokens& Tokens, const FString& Error);
	void CloseSockets();

	struct FConn
	{
		FSocket* Socket = nullptr;
		TArray<uint8> Data;
		double Since = 0.0;
	};
	FCwGoogleClient Client;
	FString Verifier;
	FString State;
	FString RedirectUri;
	FSocket* Listener = nullptr;
	TArray<FConn> Conns;
	/** The browser tab that brought the code back, waiting to hear how the sign-in went. */
	FSocket* Waiting = nullptr;
	FTSTicker::FDelegateHandle TickHandle;
	double StartedAt = 0.0;
	bool bBusy = false;
	bool bGotCode = false;
	FOnDone OnDone;
	TSharedPtr<IHttpRequest, ESPMode::ThreadSafe> Request;
};
