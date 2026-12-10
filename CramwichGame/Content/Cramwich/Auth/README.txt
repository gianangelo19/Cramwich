Google sign-in for Cramwich
===========================

Put GoogleClient.json in this folder: the client file of a "Desktop app" OAuth client
from your Google Cloud project (Google Auth Platform > Clients > Create client >
Desktop app > Download JSON, then rename the download to GoogleClient.json).

Players then press SIGN IN in the Reviewer, choose their Google account in the browser,
and Gemini makes their questions on your project's free tier. The steps to set up the
project are in the README at the top of the repository ("Setting up Google sign-in").

The file is ignored by git, so it never reaches the public repository. Packaged builds
copy this folder beside the game (DirectoriesToAlwaysStageAsNonUFS in Config/DefaultGame.ini),
so a build made with the file in place signs in for everyone who plays it.
