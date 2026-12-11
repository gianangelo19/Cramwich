#include "CramwichGameMode.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/AudioComponent.h"
#include "CramwichCharacter.h"
#include "CramwichCombat.h"
#include "CramwichEnemy.h"
#include "CramwichGameInstance.h"
#include "CramwichHUD.h"
#include "CramwichLunchbox.h"
#include "GameFramework/WorldSettings.h"
#include "CramwichPlayerController.h"
#include "SCramwichScreen.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerStart.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Framework/Application/SlateApplication.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "HAL/FileManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "Sound/SoundBase.h"
#include "UnrealClient.h"
#include "UObject/UObjectIterator.h"
#include "Components/PrimitiveComponent.h"
#include "ShaderCompiler.h"
#include "AssetCompilingManager.h"

ACramwichGameMode::ACramwichGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;
	DefaultPawnClass = ACramwichCharacter::StaticClass();
	PlayerControllerClass = ACramwichPlayerController::StaticClass();
	HUDClass = ACramwichHUD::StaticClass();
}

void ACramwichGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);
	bAutoStart = UGameplayStatics::HasOption(Options, TEXT("autostart"));
	bTestMode = FParse::Param(FCommandLine::Get(), TEXT("cramwichtest"));
	bTourMode = FParse::Param(FCommandLine::Get(), TEXT("cramwichtour"));
	bTestMode |= bTourMode;
	bQuizTest = FParse::Param(FCommandLine::Get(), TEXT("cramwichquiztest")) && !bTestMode;
	bAccountTest = FParse::Param(FCommandLine::Get(), TEXT("cramwichaccounttest")) && !bTestMode && !bQuizTest;
	QuizRng.Initialize((int32)(FPlatformTime::Cycles() & 0x7fffffff));
}

ACramwichCharacter* ACramwichGameMode::GetPlayer() const
{
	return Cast<ACramwichCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
}

float ACramwichGameMode::RealTime() const
{
	return GetWorld() ? GetWorld()->GetRealTimeSeconds() : 0.f;
}

int32 ACramwichGameMode::GetAliveEnemies() const
{
	return Combat ? Combat->GetEnemies().Num() : 0;
}

void ACramwichGameMode::BeginPlay()
{
	Super::BeginPlay();
	// the engine's yellow on-screen notes ("Preparing textures...", light warnings) would sit on top of the logo
	if (GEngine)
	{
		GEngine->Exec(GetWorld(), TEXT("DisableAllScreenMessages"));
	}
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Combat = GetWorld()->SpawnActor<ACramwichCombat>(ACramwichCombat::StaticClass(), FTransform::Identity, SP);
	ReadMarkers();
	if (!bTourMode)
	{
		// a run starts with no lunchboxes out: one turns up halfway through each stage (the tour shows the level as built)
		for (const TWeakObjectPtr<ACramwichLunchbox>& LB : Lunchboxes)
		{
			if (LB.IsValid()) LB->Stow();
		}
	}
	if (bTestMode)
	{
		static const TCHAR* Tables[] = { TEXT("level-up"), TEXT("lunchbox prize"), TEXT("lunchbox other") };
		for (int32 T = 0; T < 3; ++T)
		{
			float W[5];
			RarityWeights(T, W);
			const float Sum = W[0] + W[1] + W[2] + W[3] + W[4];
			UE_LOG(LogTemp, Display, TEXT("[Cramwich] rarity odds, %s: common %.1f%%, uncommon %.1f%%, rare %.1f%%, epic %.2f%%, legendary %.2f%%"),
				Tables[T], 100.f * W[0] / Sum, 100.f * W[1] / Sum, 100.f * W[2] / Sum, 100.f * W[3] / Sum, 100.f * W[4] / Sum);
		}
	}

	MenuCamera = GetWorld()->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FTransform::Identity, SP);
	if (MenuCamera)
	{
		MenuCamera->GetCameraComponent()->SetFieldOfView(70.f);
		MenuCamera->GetCameraComponent()->bConstrainAspectRatio = false;
	}
	ApplyRetroSettings();
	if (UCramwichGameInstance* GI = UCramwichGameInstance::Get(this))
	{
		if (UCramwichSave* S = GI->GetSave())
		{
			SetMusicVolume(S->MusicVolume);
		}
	}
	SetState(ECramwichState::Title);
	PlayMusic(TEXT("MUS_Menu"));
	if (bAutoStart && !bTestMode)
	{
		StartRun();
	}
}

void ACramwichGameMode::ReadMarkers()
{
	TArray<FVector> Pads;
	TArray<FVector> Corners;
	for (TActorIterator<ATargetPoint> It(GetWorld()); It; ++It)
	{
		const TArray<FName>& MarkerTags = It->Tags;
		if (MarkerTags.Num() < 2)
		{
			continue;
		}
		const FString Name = MarkerTags[0].ToString();
		const FString Prefix = MarkerTags[1].ToString();
		float R = 150.f;
		for (const FName& T : MarkerTags)
		{
			FString S = T.ToString();
			if (S.StartsWith(TEXT("R=")))
			{
				R = FCString::Atof(*S.Mid(2));
			}
		}
		const FVector L = It->GetActorLocation();
		if (Prefix == TEXT("SPAWN"))
		{
			SpawnMarkers.Add(L);
		}
		else if (Prefix == TEXT("BOUNCE"))
		{
			FCwBounce B;
			B.Pos = L;
			B.Radius = FMath::Max(R, 110.f);
			B.Target = L;
			B.Apex = 500.f;
			Bounces.Add(B);
		}
		else if (Prefix == TEXT("ZONE"))
		{
			Zones.Add({ L, R, Name.Contains(TEXT("Slow")) });
		}
		else if (Prefix == TEXT("NPC"))
		{
			DeliPos = L;
		}
		else if (Prefix == TEXT("ARENA"))
		{
			Corners.Add(L);
		}
	}
	if (Corners.Num() >= 2)
	{
		// Blender's Y is flipped on import, so take the corners per axis rather than by name
		ArenaMin = FVector2D(FMath::Min(Corners[0].X, Corners[1].X), FMath::Min(Corners[0].Y, Corners[1].Y));
		ArenaMax = FVector2D(FMath::Max(Corners[0].X, Corners[1].X), FMath::Max(Corners[0].Y, Corners[1].Y));
	}
	ArenaCenter = FVector((ArenaMin + ArenaMax) * 0.5f, 0.f);
	for (TActorIterator<ACramwichLunchbox> It(GetWorld()); It; ++It)
	{
		Lunchboxes.Add(*It);
	}
	if (TActorIterator<APlayerStart> It(GetWorld()); It)
	{
		StartLoc = It->GetActorLocation();
	}

	// each jello pad throws you up to the lunchbox nearest to it: find a floor spot beside the box
	FCollisionQueryParams Q(SCENE_QUERY_STAT(CwBounce), false);
	for (FCwBounce& B : Bounces)
	{
		ACramwichLunchbox* Best = nullptr;
		float BestD = 1e9f;
		for (const TWeakObjectPtr<ACramwichLunchbox>& LB : Lunchboxes)
		{
			if (LB.IsValid() && LB->GetActorLocation().Z > B.Pos.Z + 150.f)
			{
				const float D = FVector::Dist2D(LB->GetActorLocation(), B.Pos);
				if (D < BestD)
				{
					BestD = D;
					Best = LB.Get();
				}
			}
		}
		if (!Best)
		{
			continue;
		}
		const FVector LB = Best->GetActorLocation();
		Q.ClearIgnoredSourceObjects();
		Q.AddIgnoredActor(Best);
		const FVector ToPad = (B.Pos - LB).GetSafeNormal2D();
		FVector Pick = LB + FVector(0, 0, 160.f); // fallback: the lid
		float PickScore = -1e9f;
		for (float Rad : { 150.f, 220.f, 110.f })
		{
			for (int32 i = 0; i < 12; ++i)
			{
				const FVector Dir = ToPad.RotateAngleAxis(30.f * i, FVector::UpVector);
				const FVector P = LB + Dir * Rad;
				FHitResult H;
				if (GetWorld()->LineTraceSingleByChannel(H, P + FVector(0, 0, 400), P - FVector(0, 0, 150), ECC_Visibility, Q)
					&& FMath::Abs(H.ImpactPoint.Z - LB.Z) < 40.f && H.ImpactNormal.Z > 0.8f)
				{
					const float Score = FVector::DotProduct(Dir, ToPad) - Rad * 0.002f;
					if (Score > PickScore)
					{
						PickScore = Score;
						Pick = H.ImpactPoint + FVector(0, 0, 60.f);
					}
				}
			}
		}
		B.Target = Pick;
		B.Apex = FMath::Max(Pick.Z, B.Pos.Z) + 420.f;
	}
	for (const TWeakObjectPtr<ACramwichLunchbox>& LB : Lunchboxes)
	{
		if (LB.IsValid())
		{
			LunchboxPerches.Add(LB->GetActorTransform());
		}
	}
	UE_LOG(LogTemp, Display, TEXT("[Cramwich] markers: %d spawns, %d pads, %d zones, %d lunchboxes, deli %s"),
		SpawnMarkers.Num(), Bounces.Num(), Zones.Num(), Lunchboxes.Num(), *DeliPos.ToString());
}

// ------------------------------------------------------------------------------------------------ flow

void ACramwichGameMode::SetState(ECramwichState S)
{
	State = S;
	StateTime = 0.f;
	const bool bPause = S == ECramwichState::LevelUp || S == ECramwichState::Shop || S == ECramwichState::Paused || S == ECramwichState::Question;
	UGameplayStatics::SetGamePaused(this, bPause);
	if (ACramwichPlayerController* PC = Cast<ACramwichPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
	{
		PC->SetMenuMode(S != ECramwichState::Playing);
		if (ACramwichHUD* HUD = Cast<ACramwichHUD>(PC->GetHUD()))
		{
			HUD->OnStateChanged();
		}
	}
	if (S == ECramwichState::LevelUp || S == ECramwichState::Shop)
	{
		OfferShownAt = RealTime();
	}
}

void ACramwichGameMode::StartRun()
{
	if (State != ECramwichState::Title)
	{
		return;
	}
	ACramwichCharacter* P = GetPlayer();
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (PC && P)
	{
		PC->SetViewTargetWithBlend(P, 1.1f, VTBlend_EaseInOut, 2.f);
		FRotator R = P->GetActorRotation();
		R.Pitch = -16.f;
		PC->SetControlRotation(R);
	}
	RunTime = 0.f;
	SpawnBudget = 4.f;
	SetState(ECramwichState::Playing);
	PlayMusic(TEXT("MUS_Run"));
	Notify(TEXT("SURVIVE THE FRIDGE!"), FLinearColor(1.f, 0.85f, 0.3f), true, TEXT("Grab crumbs  ·  Stack fillings  ·  Beat the Club"), 3.5f);
	if (UCramwichGameInstance* GI = UCramwichGameInstance::Get(this))
	{
		GI->PlaySfx(TEXT("SFX_Select"), 0.8f, 0.f, 0.f);
		if (UCramwichRecords* R = GI->GetRecords())
		{
			R->Runs++;
		}
	}
	if (bTestMode && P)
	{
		P->bAutoPilot = true;
	}
}

void ACramwichGameMode::TogglePause()
{
	if (State == ECramwichState::Playing)
	{
		StateBeforePause = State;
		SetState(ECramwichState::Paused);
		if (UCramwichGameInstance* GI = UCramwichGameInstance::Get(this)) GI->PlaySfx(TEXT("SFX_Select"), 0.6f);
	}
	else if (State == ECramwichState::Paused)
	{
		SetState(ECramwichState::Playing);
		if (UCramwichGameInstance* GI = UCramwichGameInstance::Get(this)) GI->PlaySfx(TEXT("SFX_Select"), 0.6f);
	}
}

void ACramwichGameMode::ReturnToTitle()
{
	UGameplayStatics::SetGamePaused(this, false);
	if (UCramwichGameInstance* GI = UCramwichGameInstance::Get(this)) GI->SaveSettings();
	UGameplayStatics::OpenLevel(this, FName(*UGameplayStatics::GetCurrentLevelName(this)), true);
}

void ACramwichGameMode::Restart()
{
	UGameplayStatics::SetGamePaused(this, false);
	if (UCramwichGameInstance* GI = UCramwichGameInstance::Get(this)) GI->SaveSettings();
	UGameplayStatics::OpenLevel(this, FName(*UGameplayStatics::GetCurrentLevelName(this)), true, TEXT("autostart"));
}

void ACramwichGameMode::QuitGame()
{
	if (UCramwichGameInstance* GI = UCramwichGameInstance::Get(this)) GI->SaveSettings();
	UKismetSystemLibrary::QuitGame(this, UGameplayStatics::GetPlayerController(this, 0), EQuitPreference::Quit, false);
}

void ACramwichGameMode::OnPlayerDied()
{
	DeathTime = 0.f;
	bDeathHandled = false;
	if (Music)
	{
		Music->FadeOut(1.5f, 0.f);
	}
	CurrentMusic.Empty();
}

// ------------------------------------------------------------------------------------------------ tick

void ACramwichGameMode::Tick(float Dt)
{
	Super::Tick(Dt);
	const float RealDt = FMath::Min(FApp::GetDeltaTime(), 0.1);
	StateTime += RealDt;
	for (int32 i = Notices.Num() - 1; i >= 0; --i)
	{
		Notices[i].Age += RealDt;
		if (Notices[i].Age > Notices[i].Life)
		{
			Notices.RemoveAt(i);
		}
	}
	ACramwichCharacter* P = GetPlayer();
	if (bTourMode)
	{
		TickTour(RealDt);
	}
	else if (bTestMode)
	{
		TickTest(RealDt);
	}
	else if (bQuizTest)
	{
		TickQuizTest(RealDt);
	}
	else if (bAccountTest)
	{
		TickAccountTest(RealDt);
	}
	switch (State)
	{
	case ECramwichState::Title:
		TitleTime += RealDt;
		UpdateMenuCamera(RealDt);
		break;
	case ECramwichState::Playing:
		RunTime += Dt;
		if (!bTourMode)
		{
			TickSpawning(Dt);
		}
		TickWorld(Dt);
		if (P && !P->IsDead() && P->PendingLevelUps > 0)
		{
			RequestLevelUp();
		}
		if (P && P->IsDead())
		{
			DeathTime += Dt;
			if (DeathTime > 1.8f && !bDeathHandled)
			{
				bDeathHandled = true;
				bNewBest = false;
				if (UCramwichGameInstance* GI = UCramwichGameInstance::Get(this))
				{
					if (UCramwichRecords* R = GI->GetRecords())
					{
						if (RunTime > R->BestTime)
						{
							R->BestTime = RunTime;
							bNewBest = true;
							R->BestRecipe.Reset();
							for (EFilling F : P->StackOrder)
							{
								R->BestRecipe.Add(Cramwich::FillingInfo(F).Name);
							}
						}
						R->BestKills = FMath::Max(R->BestKills, Combat ? Combat->Kills : 0);
						R->BestLevel = FMath::Max(R->BestLevel, P->Level);
						GI->SaveSettings();
					}
					GI->PlaySfx(TEXT("SFX_GameOver"), 0.9f, 0.f, 0.f);
				}
				SetState(ECramwichState::GameOver);
			}
		}
		if (FpsFrames >= 0)
		{
			FpsTime += RealDt;
			FpsFrames++;
		}
		break;
	default:
		break;
	}
}

void ACramwichGameMode::UpdateMenuCamera(float Dt)
{
	ACramwichCharacter* P = GetPlayer();
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (!MenuCamera || !P || !PC)
	{
		return;
	}
	MenuOrbit += Dt * 7.f;
	const FVector Focus = P->GetActorLocation() + FVector(0, 0, 20.f);
	const float Yaw = P->GetActorRotation().Yaw + 35.f + 18.f * FMath::Sin(FMath::DegreesToRadians(MenuOrbit));
	const FVector Off = FRotator(0, Yaw, 0).Vector() * 430.f + FVector(0, 0, 95.f + 20.f * FMath::Sin(FMath::DegreesToRadians(MenuOrbit * 0.7f)));
	const FVector CamPos = Focus + Off;
	// frame the sandwich on the right third so the logo and menu have room on the left
	const FRotator Look = (Focus - CamPos).Rotation() + FRotator(0, -14.f, 0);
	MenuCamera->SetActorLocationAndRotation(CamPos, Look);
	if (PC->GetViewTarget() != MenuCamera)
	{
		PC->SetViewTarget(MenuCamera);
	}
}

void ACramwichGameMode::TickWorld(float Dt)
{
	ACramwichCharacter* P = GetPlayer();
	if (!P)
	{
		return;
	}
	const FVector PL = P->GetActorLocation();
	const FVector Feet = PL - FVector(0, 0, 46.f);
	UCharacterMovementComponent* M = P->GetCharacterMovement();

	// zones
	float ZoneSpeed = 1.f;
	bool bSlip = false;
	if (!M->IsFalling())
	{
		for (const FCwZone& Z : Zones)
		{
			if (FVector::Dist2D(Z.Pos, Feet) < Z.Radius && FMath::Abs(Feet.Z - Z.Pos.Z) < 80.f)
			{
				if (Z.bSlow) ZoneSpeed = 0.55f;
				else bSlip = true;
			}
		}
	}
	P->SetGroundZone(ZoneSpeed, bSlip);

	// jello bounce pads
	if (BounceFlight > 0.f)
	{
		BounceFlight -= Dt;
		if (BounceFlight <= 0.f || (!M->IsFalling() && BounceFlight < 0.5f))
		{
			M->AirControl = 0.85f;
			BounceFlight = 0.f;
		}
	}
	for (FCwBounce& B : Bounces)
	{
		B.Cooldown -= Dt;
		if (B.Cooldown <= 0.f && !P->IsDead() && FVector::Dist2D(B.Pos, Feet) < B.Radius && Feet.Z < B.Pos.Z + 140.f && Feet.Z > B.Pos.Z - 120.f)
		{
			const float G = FMath::Abs(GetWorld()->GetGravityZ()) * M->GravityScale;
			const float Apex = FMath::Max(B.Apex, Feet.Z + 200.f);
			const float Vz = FMath::Sqrt(2.f * G * (Apex - Feet.Z));
			const float TUp = Vz / G;
			const float TDown = FMath::Sqrt(2.f * FMath::Max(1.f, Apex - (B.Target.Z - 46.f)) / G);
			FVector H = B.Target - Feet;
			H.Z = 0.f;
			const FVector V = H / (TUp + TDown) + FVector(0, 0, Vz);
			P->LaunchCharacter(V, true, true);
			M->AirControl = 0.08f;
			BounceFlight = TUp + TDown + 0.2f;
			B.Cooldown = 1.0f;
			if (Combat)
			{
				Combat->Ring(B.Pos + FVector(0, 0, 20.f), 60.f, 260.f, 0.4f, FLinearColor(1.f, 0.5f, 0.6f));
				Combat->Burst(B.Pos + FVector(0, 0, 40.f), FLinearColor(1.f, 0.4f, 0.5f), 12, 500.f, 0.7f, false, 0.8f);
			}
			if (UCramwichGameInstance* GI = UCramwichGameInstance::Get(this)) GI->PlaySfx(TEXT("SFX_Bounce"), 0.8f);
		}
	}

	// prompts for things you can use
	Prompt.Empty();
	for (const TWeakObjectPtr<ACramwichLunchbox>& LB : Lunchboxes)
	{
		if (LB.IsValid() && LB->IsReady() && FVector::Dist2D(LB->GetActorLocation(), Feet) < 260.f && FMath::Abs(LB->GetActorLocation().Z - Feet.Z) < 170.f)
		{
			Prompt = TEXT("[E] OPEN THE LUNCHBOX");
		}
	}
	if (!DeliPos.IsZero() && FVector::Dist2D(DeliPos, Feet) < 330.f && FMath::Abs(DeliPos.Z - Feet.Z) < 200.f)
	{
		Prompt = TEXT("[E] SHOP AT THE DELI COUNTER");
	}
}

void ACramwichGameMode::Interact()
{
	if (State != ECramwichState::Playing)
	{
		return;
	}
	ACramwichCharacter* P = GetPlayer();
	if (!P || P->IsDead())
	{
		return;
	}
	const FVector Feet = P->GetActorLocation() - FVector(0, 0, 46.f);
	for (const TWeakObjectPtr<ACramwichLunchbox>& LB : Lunchboxes)
	{
		if (LB.IsValid() && LB->IsReady() && FVector::Dist2D(LB->GetActorLocation(), Feet) < 260.f && FMath::Abs(LB->GetActorLocation().Z - Feet.Z) < 170.f)
		{
			OpenLunchbox(LB.Get());
			return;
		}
	}
	if (!DeliPos.IsZero() && FVector::Dist2D(DeliPos, Feet) < 330.f && FMath::Abs(DeliPos.Z - Feet.Z) < 200.f)
	{
		OpenShop();
	}
}

// ------------------------------------------------------------------------------------------------ spawning

bool ACramwichGameMode::FindSpawnPoint(const FVector& Around, float MinR, float MaxR, FVector& Out) const
{
	FCollisionQueryParams Q(SCENE_QUERY_STAT(CwSpawn), false);
	if (APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0))
	{
		Q.AddIgnoredActor(Pawn);
	}
	for (int32 Try = 0; Try < 10; ++Try)
	{
		const float A = FMath::FRandRange(0.f, 2.f * PI);
		const float R = FMath::FRandRange(MinR, MaxR);
		FVector P = Around + FVector(FMath::Cos(A), FMath::Sin(A), 0.f) * R;
		P.X = FMath::Clamp(P.X, ArenaMin.X + 150.f, ArenaMax.X - 150.f);
		P.Y = FMath::Clamp(P.Y, ArenaMin.Y + 150.f, ArenaMax.Y - 150.f);
		FHitResult H;
		const FVector Top(P.X, P.Y, 1900.f);
		if (GetWorld()->LineTraceSingleByChannel(H, Top, FVector(P.X, P.Y, -300.f), ECC_Visibility, Q))
		{
			// the floor (its frost hills and mesas count) or a low surface the crowd can reach:
			// not inside or on top of big props
			const bool bGround = H.GetActor() && H.GetActor()->ActorHasTag(TEXT("Ground"));
			if (H.ImpactNormal.Z > 0.7f && H.ImpactPoint.Z < (bGround ? 450.f : 260.f))
			{
				Out = H.ImpactPoint + FVector(0, 0, 2.f);
				return true;
			}
		}
	}
	return false;
}

// ------------------------------------------------------------------------------------------------ lunchboxes

bool ACramwichGameMode::FindLunchboxSpot(const ACramwichLunchbox* Box, const TArray<FVector>& Taken, FVector& OutLoc, float& OutYaw) const
{
	UWorld* W = GetWorld();
	FCollisionQueryParams Q(SCENE_QUERY_STAT(CwLunchboxSpot), false);
	Q.AddIgnoredActor(Box);
	const APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
	if (Pawn)
	{
		Q.AddIgnoredActor(Pawn);
	}
	FCollisionObjectQueryParams Solid;
	Solid.AddObjectTypesToQuery(ECC_WorldStatic);
	Solid.AddObjectTypesToQuery(ECC_WorldDynamic);
	const bool bRunning = State != ECramwichState::Title;
	for (int32 Try = 0; Try < 120; ++Try)
	{
		const float Spacing = Try < 60 ? 2200.f : 1400.f;
		FVector P;
		float Yaw;
		// now and then one of the level's climb-up perches, otherwise anywhere flat on the fridge floor
		const bool bPerch = LunchboxPerches.Num() > 0 && FMath::FRand() < 0.2f;
		if (bPerch)
		{
			const FTransform& T = LunchboxPerches[FMath::RandRange(0, LunchboxPerches.Num() - 1)];
			P = T.GetLocation();
			Yaw = T.Rotator().Yaw;
		}
		else
		{
			const FVector2D XY(FMath::FRandRange(ArenaMin.X + 500.f, ArenaMax.X - 500.f), FMath::FRandRange(ArenaMin.Y + 500.f, ArenaMax.Y - 500.f));
			FHitResult H;
			if (!W->LineTraceSingleByChannel(H, FVector(XY, 1900.f), FVector(XY, -300.f), ECC_Visibility, Q))
			{
				continue;
			}
			// the same reach rule as the crowd's spawns: the floor and its hills, or a low prop
			const bool bGround = H.GetActor() && H.GetActor()->ActorHasTag(TEXT("Ground"));
			if (H.ImpactNormal.Z < 0.92f || H.ImpactPoint.Z > (bGround ? 450.f : 260.f))
			{
				continue;
			}
			P = H.ImpactPoint + FVector(0, 0, 1.f);
			// open side towards the middle of the fridge, give or take (the lid's hinge is on local -Y)
			const FVector2D ToMid = FVector2D(ArenaCenter) - FVector2D(P);
			Yaw = FMath::RadiansToDegrees(FMath::Atan2(ToMid.Y, ToMid.X)) - 90.f + FMath::FRandRange(-40.f, 40.f);
			const FQuat Rot(FVector::UpVector, FMath::DegreesToRadians(Yaw));
			// flat under all four corners
			bool bFlat = true;
			for (const FVector2D& C : { FVector2D(92.f, 58.f), FVector2D(-92.f, 58.f), FVector2D(92.f, -58.f), FVector2D(-92.f, -58.f) })
			{
				const FVector CP = P + Rot.RotateVector(FVector(C, 0.f));
				FHitResult HC;
				if (!W->LineTraceSingleByChannel(HC, CP + FVector(0, 0, 200.f), CP - FVector(0, 0, 120.f), ECC_Visibility, Q)
					|| FMath::Abs(HC.ImpactPoint.Z - P.Z) > 18.f || HC.ImpactNormal.Z < 0.85f)
				{
					bFlat = false;
					break;
				}
			}
			// and nothing in the way of the box or the lid
			if (!bFlat || W->OverlapAnyTestByObjectType(P + FVector(0, 0, 105.f), Rot, Solid, FCollisionShape::MakeBox(FVector(105.f, 75.f, 72.f)), Q))
			{
				continue;
			}
			bool bClear = true;
			for (const FCwZone& Z : Zones)
			{
				bClear &= FVector::Dist2D(P, Z.Pos) > Z.Radius + 200.f;
			}
			for (const FCwBounce& B : Bounces)
			{
				bClear &= FVector::Dist2D(P, B.Pos) > B.Radius + 200.f && FVector::Dist2D(P, B.Target) > 300.f;
			}
			if (!bClear)
			{
				continue;
			}
		}
		// spread out, not handed out at the start, and a refill turns up somewhere worth running to
		if (FVector::Dist2D(P, StartLoc) < 1200.f || (!DeliPos.IsZero() && FVector::Dist2D(P, DeliPos) < 900.f)
			|| (bRunning && Pawn && FVector::Dist2D(P, Pawn->GetActorLocation()) < 1500.f))
		{
			continue;
		}
		bool bApart = true;
		for (const FVector& T : Taken)
		{
			bApart &= FVector::Dist2D(P, T) > Spacing;
		}
		if (bApart)
		{
			OutLoc = P;
			OutYaw = Yaw;
			return true;
		}
	}
	return false;
}

void ACramwichGameMode::SpawnStageLunchbox()
{
	// one out at a time: a box nobody has opened yet stays where it is and counts as this stage's
	ACramwichLunchbox* Free = nullptr;
	for (const TWeakObjectPtr<ACramwichLunchbox>& LB : Lunchboxes)
	{
		if (!LB.IsValid())
		{
			continue;
		}
		if (LB->IsReady())
		{
			UE_LOG(LogTemp, Display, TEXT("[Cramwich] stage lunchbox: one is still waiting at %s"), *LB->GetActorLocation().ToString());
			return;
		}
		if (!Free && LB->IsGone())
		{
			Free = LB.Get();
		}
	}
	if (Free)
	{
		RespawnLunchbox(Free, true);
		UE_LOG(LogTemp, Display, TEXT("[Cramwich] stage lunchbox out at %s, t=%.0f"), *Free->GetActorLocation().ToString(), RunTime);
	}
}

void ACramwichGameMode::RespawnLunchbox(ACramwichLunchbox* Box, bool bAnnounce)
{
	if (!Box)
	{
		return;
	}
	TArray<FVector> Taken;
	for (const TWeakObjectPtr<ACramwichLunchbox>& LB : Lunchboxes)
	{
		if (LB.IsValid() && LB.Get() != Box && !LB->IsGone())
		{
			Taken.Add(LB->GetActorLocation());
		}
	}
	FVector L = Box->GetActorLocation();
	float Yaw = Box->GetActorRotation().Yaw;
	FindLunchboxSpot(Box, Taken, L, Yaw); // if nothing fits, it comes back where it was
	Box->Reappear(L, Yaw);
	if (bAnnounce)
	{
		Notify(TEXT("A LUNCHBOX APPEARED"), FLinearColor(1.f, 0.8f, 0.3f), true, TEXT("Follow the gold beacon"), 3.f);
	}
}

ACramwichEnemy* ACramwichGameMode::SpawnEnemy(EEnemyKind Kind, const FVector& At, bool bElite)
{
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FRotator Rot(0, FMath::FRandRange(0.f, 360.f), 0);
	ACramwichEnemy* E = GetWorld()->SpawnActor<ACramwichEnemy>(ACramwichEnemy::StaticClass(), At, Rot, SP);
	if (E)
	{
		const float HPScale = (1.f + RunTime / 80.f) * (1.f + 0.35f * BossesBeaten);
		const float DmgScale = 1.f + RunTime / 260.f;
		E->Init(Kind, HPScale, DmgScale, bElite);
		if (ACramwichCharacter* P = GetPlayer())
		{
			E->SetActorRotation(FRotator(0, (P->GetActorLocation() - At).Rotation().Yaw, 0));
		}
	}
	return E;
}

void ACramwichGameMode::TickSpawning(float Dt)
{
	ACramwichCharacter* P = GetPlayer();
	if (!P || P->IsDead() || !Combat)
	{
		return;
	}
	const FVector PL = P->GetActorLocation();
	const float T = RunTime;
	const int32 Cap = FMath::Min(220, 45 + FMath::FloorToInt(T / 2.4f));
	SpawnBudget += Dt * (1.0f + T / 32.f) * (Boss.IsValid() ? 0.5f : 1.f);
	int32 Alive = Combat->GetEnemies().Num();
	int32 Guard = 0;
	while (SpawnBudget >= 1.f && Alive < Cap && Guard++ < 8)
	{
		SpawnBudget -= 1.f;
		// what comes out of the fridge gets nastier with time
		const float R = FMath::FRand();
		EEnemyKind K = EEnemyKind::Gherkin;
		const float PPickle = FMath::Clamp(0.25f + T / 300.f, 0.25f, 0.5f);
		const float PSoda = T > 50.f ? FMath::Clamp((T - 50.f) / 600.f, 0.05f, 0.2f) : 0.f;
		const float PToast = T > 90.f ? FMath::Clamp((T - 90.f) / 700.f, 0.05f, 0.16f) : 0.f;
		if (R < PSoda) K = EEnemyKind::SodaCan;
		else if (R < PSoda + PToast) K = EEnemyKind::BurntToast;
		else if (R < PSoda + PToast + PPickle) K = EEnemyKind::Pickle;
		FVector At;
		bool bOk = false;
		// sometimes out of the pickle jar / soda pack / under the crisper, if that's near
		if (SpawnMarkers.Num() > 0 && FMath::FRand() < 0.3f)
		{
			const FVector M = SpawnMarkers[FMath::RandRange(0, SpawnMarkers.Num() - 1)];
			const float D = FVector::Dist2D(M, PL);
			if (D > 900.f && D < 3800.f)
			{
				At = M + FVector(FMath::FRandRange(-150.f, 150.f), FMath::FRandRange(-150.f, 150.f), 0.f);
				bOk = FindSpawnPoint(At, 0.f, 60.f, At);
			}
		}
		if (!bOk)
		{
			bOk = FindSpawnPoint(PL, 1300.f, 2300.f, At);
		}
		if (bOk && SpawnEnemy(K, At, false))
		{
			++Alive;
		}
	}

	if (T >= NextEliteTime)
	{
		NextEliteTime += FMath::Max(25.f, 50.f - T / 20.f);
		FVector At;
		if (FindSpawnPoint(PL, 1300.f, 2000.f, At))
		{
			SpawnEnemy(T > 120.f && FMath::RandBool() ? EEnemyKind::SodaCan : EEnemyKind::Pickle, At, true);
			Notify(TEXT("ELITE INCOMING"), FLinearColor(0.9f, 0.3f, 1.f), false, TEXT("It drops a pile of tips"), 2.5f);
			if (UCramwichGameInstance* GI = UCramwichGameInstance::Get(this)) GI->PlaySfx(TEXT("SFX_Warning"), 0.7f);
		}
	}
	if (T >= NextSwarmTime)
	{
		NextSwarmTime += 75.f;
		const int32 N = 18 + FMath::FloorToInt(T / 12.f);
		for (int32 i = 0; i < N; ++i)
		{
			FVector At;
			const FVector Ring = PL + FVector(1, 0, 0).RotateAngleAxis(360.f * i / N, FVector::UpVector) * 1500.f;
			if (FindSpawnPoint(Ring, 0.f, 200.f, At))
			{
				SpawnEnemy(EEnemyKind::Gherkin, At, false);
			}
		}
		Notify(TEXT("PICKLE PARTY!"), FLinearColor(0.5f, 1.f, 0.3f), true, TEXT("They're coming from everywhere"), 2.8f);
		if (UCramwichGameInstance* GI = UCramwichGameInstance::Get(this)) GI->PlaySfx(TEXT("SFX_Warning"), 0.9f);
	}
	if (T >= NextBossTime && !Boss.IsValid())
	{
		NextBossTime += 180.f;
		FVector At;
		if (FindSpawnPoint(PL, 1400.f, 1900.f, At))
		{
			Boss = SpawnEnemy(EEnemyKind::ClubSandwich, At, false);
			Notify(TEXT("THE CLUB HAS ARRIVED"), FLinearColor(1.f, 0.3f, 0.2f), true, TEXT("A triple-decker with a grudge"), 3.5f);
			if (UCramwichGameInstance* GI = UCramwichGameInstance::Get(this)) GI->PlaySfx(TEXT("SFX_Boss"), 1.f, 0.f, 0.f);
			PlayMusic(TEXT("MUS_Boss"));
			P->AddShake(10.f);
		}
	}
	// one lunchbox a stage, halfway between bosses
	if (T >= NextLunchboxTime)
	{
		NextLunchboxTime += 180.f;
		SpawnStageLunchbox();
	}
}

void ACramwichGameMode::OnEnemyKilled(ACramwichEnemy* E)
{
	if (!E || !Combat)
	{
		return;
	}
	ACramwichCharacter* P = GetPlayer();
	const float Luck = P ? P->Stats.Luck : 0.f;
	const FVector L = E->GetActorLocation() + FVector(0, 0, 20.f);
	Combat->DropCrumbs(L, E->XPValue);
	if (E->bBoss)
	{
		++BossesBeaten;
		for (int32 i = 0; i < 12; ++i)
		{
			Combat->DropPickup(EPickupKind::Tip, L + FVector(FMath::FRandRange(-120.f, 120.f), FMath::FRandRange(-120.f, 120.f), 40.f), 3.f);
		}
		Combat->DropPickup(EPickupKind::Magnet, L, 1.f);
		Combat->DropPickup(EPickupKind::Jam, L + FVector(80, 0, 0), 1.f);
		Combat->Ring(L, 80.f, 900.f, 0.8f, FLinearColor(1.f, 0.85f, 0.3f));
		Notify(TEXT("THE CLUB IS TOAST!"), FLinearColor(1.f, 0.85f, 0.25f), true, TEXT("Boss defeated  ·  The fridge gets meaner"), 3.5f);
		PlayMusic(TEXT("MUS_Run"));
		if (P) P->AddShake(12.f);
		return;
	}
	if (E->bElite)
	{
		for (int32 i = 0; i < 4; ++i)
		{
			Combat->DropPickup(EPickupKind::Tip, L + FVector(FMath::FRandRange(-60.f, 60.f), FMath::FRandRange(-60.f, 60.f), 30.f), 1.f);
		}
		if (FMath::FRand() < 0.35f) Combat->DropPickup(EPickupKind::Jam, L, 1.f);
		return;
	}
	const float R = FMath::FRand();
	if (R < 0.045f + Luck * 0.05f)
	{
		Combat->DropPickup(EPickupKind::Tip, L, 1.f);
	}
	else if (R < 0.055f + Luck * 0.05f)
	{
		Combat->DropPickup(EPickupKind::Jam, L, 1.f);
	}
	else if (R < 0.058f + Luck * 0.05f && Combat->CountPickups(EPickupKind::Magnet) == 0)
	{
		Combat->DropPickup(EPickupKind::Magnet, L, 1.f);
	}
}

// ------------------------------------------------------------------------------------------------ cards

void ACramwichGameMode::RarityWeights(int32 Table, float OutW[5]) const
{
	// common, uncommon, rare, epic, legendary: a rough percent chance for each, before luck and time
	static const float LevelUp[5] = { 80.f, 15.f, 4.f, 0.9f, 0.1f };
	static const float Prize[5] = { 0.f, 0.f, 84.f, 14.f, 2.f };
	static const float Other[5] = { 50.f, 34.f, 13.f, 2.6f, 0.4f };
	const float* Base = Table == 1 ? Prize : (Table == 2 ? Other : LevelUp);
	const ACramwichCharacter* P = GetPlayer();
	const float Luck = P ? P->Stats.Luck : 0.f;
	// Gold Caps and a long run tilt the odds, but a 15-minute run only reaches x1.75
	const float Boost = (1.f + Luck * 1.5f) * (1.f + FMath::Min(RunTime / 1200.f, 0.75f));
	for (int32 i = 0; i < 5; ++i)
	{
		const bool bBoosted = Table == 1 ? i >= 3 : i >= 1;
		OutW[i] = Base[i] * (bBoosted ? Boost : 1.f);
	}
}

ERarity ACramwichGameMode::RollRarity(int32 Table) const
{
	float W[5];
	RarityWeights(Table, W);
	float Sum = 0.f;
	for (float X : W) Sum += X;
	float R = FMath::FRand() * Sum;
	for (int32 i = 0; i < 5; ++i)
	{
		R -= W[i];
		if (W[i] > 0.f && R <= 0.f) return (ERarity)i;
	}
	return Table == 1 ? ERarity::Rare : ERarity::Common;
}

void ACramwichGameMode::GenerateOffers(bool bLunchbox)
{
	Offers.Reset();
	bLunchboxOffer = bLunchbox;
	ACramwichCharacter* P = GetPlayer();
	if (!P)
	{
		return;
	}
	struct FCand { FUpgradeOffer O; float W; };
	TArray<FCand> Pool;
	int32 OwnedFillings = 0;
	for (int32 F = 0; F < (int32)EFilling::MAX; ++F)
	{
		OwnedFillings += P->FillingLevel[F] > 0;
	}
	if (P->ToothpickLevel < Cramwich::ToothpickInfo().MaxLevel)
	{
		FUpgradeOffer O; O.Kind = EUpgradeKind::Toothpick; O.CurrentLevel = P->ToothpickLevel;
		Pool.Add({ O, 1.1f });
	}
	for (int32 F = 0; F < (int32)EFilling::MAX; ++F)
	{
		const int32 Lv = P->FillingLevel[F];
		if (Lv >= Cramwich::FillingInfo((EFilling)F).MaxLevel) continue;
		if (Lv == 0 && OwnedFillings >= 4) continue; // four fillings per sandwich
		FUpgradeOffer O; O.Kind = EUpgradeKind::Filling; O.Index = F; O.CurrentLevel = Lv;
		Pool.Add({ O, Lv > 0 ? 1.7f : 1.3f });
	}
	for (int32 C = 0; C < (int32)ECondiment::MAX; ++C)
	{
		const int32 Lv = P->CondimentLevel[C];
		if (Lv >= Cramwich::CondimentInfo((ECondiment)C).MaxLevel) continue;
		FUpgradeOffer O; O.Kind = EUpgradeKind::Condiment; O.Index = C; O.CurrentLevel = Lv;
		Pool.Add({ O, 0.55f });
	}
	const int32 Want = FMath::Min(3, Pool.Num());
	// early on, make sure a filling is on the table so the sandwich starts stacking
	if (OwnedFillings < 2)
	{
		TArray<int32> FillIdx;
		for (int32 i = 0; i < Pool.Num(); ++i)
		{
			if (Pool[i].O.Kind == EUpgradeKind::Filling) FillIdx.Add(i);
		}
		if (FillIdx.Num() > 0)
		{
			const int32 Pick = FillIdx[FMath::RandRange(0, FillIdx.Num() - 1)];
			Offers.Add(Pool[Pick].O);
			Pool.RemoveAt(Pick);
		}
	}
	while (Offers.Num() < Want && Pool.Num() > 0)
	{
		float Sum = 0.f;
		for (const FCand& C : Pool) Sum += C.W;
		float R = FMath::FRand() * Sum;
		int32 Pick = 0;
		for (int32 i = 0; i < Pool.Num(); ++i)
		{
			R -= Pool[i].W;
			if (R <= 0.f) { Pick = i; break; }
		}
		Offers.Add(Pool[Pick].O);
		Pool.RemoveAt(Pick);
	}
	// a lunchbox guarantees one card rare or better, in a random slot; everything else rolls the usual odds
	const int32 PrizeSlot = bLunchbox && Offers.Num() > 0 ? FMath::RandRange(0, Offers.Num() - 1) : -1;
	for (int32 i = 0; i < Offers.Num(); ++i)
	{
		Offers[i].Rarity = RollRarity(i == PrizeSlot ? 1 : (bLunchbox ? 2 : 0));
	}
	OfferShownAt = RealTime();
}

void ACramwichGameMode::RequestLevelUp()
{
	ACramwichCharacter* P = GetPlayer();
	if (!P || P->PendingLevelUps <= 0)
	{
		return;
	}
	P->PendingLevelUps--;
	GenerateOffers(false);
	if (Offers.Num() == 0)
	{
		P->Heal(25.f);
		return;
	}
	if (Combat)
	{
		Combat->Ring(P->GetActorLocation() - FVector(0, 0, 40.f), 40.f, 400.f, 0.5f, FLinearColor(0.4f, 0.9f, 1.f));
	}
	if (UCramwichGameInstance* GI = UCramwichGameInstance::Get(this)) GI->PlaySfx(TEXT("SFX_LevelUp"), 0.8f, 0.f, 0.f);
	SetState(ECramwichState::LevelUp);
}

void ACramwichGameMode::OpenLunchbox(ACramwichLunchbox* Box)
{
	if (Box)
	{
		Box->Open();
	}
	GenerateOffers(true);
	if (Offers.Num() > 0)
	{
		SetState(ECramwichState::LevelUp);
	}
}

void ACramwichGameMode::ChooseOffer(int32 Index)
{
	if (State != ECramwichState::LevelUp || !Offers.IsValidIndex(Index) || RealTime() - OfferShownAt < 0.3f)
	{
		return;
	}
	if (!GetPlayer())
	{
		return;
	}
	const FUpgradeOffer O = Offers[Index];
	if (StartQuiz(O))
	{
		return;
	}
	// no question of this format to ask (an empty bank): the card is simply granted
	GrantOffer(O);
	ContinueAfterOffer();
}

void ACramwichGameMode::GrantOffer(const FUpgradeOffer& O)
{
	ACramwichCharacter* P = GetPlayer();
	if (!P)
	{
		return;
	}
	P->ApplyOffer(O);
	if (UCramwichGameInstance* GI = UCramwichGameInstance::Get(this)) GI->PlaySfx(TEXT("SFX_Select"), 0.8f, 0.f, 0.f);
	const int32 NewLv = O.CurrentLevel + 1;
	Notify(FString::Printf(TEXT("%s  LV %d"), *Cramwich::OfferName(O), NewLv), Cramwich::RarityColor(O.Rarity), false,
		O.Kind == EUpgradeKind::Filling ? TEXT("+1 layer") : TEXT(""), 2.f);
}

void ACramwichGameMode::ContinueAfterOffer()
{
	ACramwichCharacter* P = GetPlayer();
	if (P && P->PendingLevelUps > 0)
	{
		P->PendingLevelUps--;
		GenerateOffers(false);
		SetState(ECramwichState::LevelUp);
		if (UCramwichGameInstance* GI = UCramwichGameInstance::Get(this)) GI->PlaySfx(TEXT("SFX_LevelUp"), 0.6f, 0.f, 0.f);
	}
	else
	{
		SetState(ECramwichState::Playing);
	}
}

// ------------------------------------------------------------------------------------------------ questions

bool ACramwichGameMode::StartQuiz(const FUpgradeOffer& O)
{
	UCramwichGameInstance* GI = UCramwichGameInstance::Get(this);
	if (!GI)
	{
		return false;
	}
	const EQuizFormat F = Cramwich::FormatForRarity(O.Rarity);
	if (!GI->GetBank().Draw(F, RecentTopics, QuizRng, Quiz))
	{
		UE_LOG(LogTemp, Display, TEXT("[Cramwich] no %s question in the bank: card granted without one"), *Cramwich::FormatKey(F));
		return false;
	}
	GI->SaveBank(); // keeps how often each question was asked
	QuizAnswer.Reset(Quiz);
	QuizOffer = O;
	bQuizAnswered = false;
	bQuizCorrect = false;
	RecentTopics.Add(Quiz.Topic);
	while (RecentTopics.Num() > 3)
	{
		RecentTopics.RemoveAt(0);
	}
	SetState(ECramwichState::Question);
	QuizShownAt = RealTime();
	GI->PlaySfx(TEXT("SFX_Chest"), 0.5f, 0.f, 0.f);
	UE_LOG(LogTemp, Display, TEXT("[Cramwich] question %s (%s, %s) for %s"), *Quiz.Id, *Cramwich::FormatKey(F), *Quiz.Topic, *Cramwich::OfferName(O));
	return true;
}

bool ACramwichGameMode::CanSubmitQuiz() const
{
	return State == ECramwichState::Question && !bQuizAnswered && Cramwich::IsAnswerComplete(Quiz, QuizAnswer);
}

void ACramwichGameMode::SubmitQuiz()
{
	if (!CanSubmitQuiz() || RealTime() - QuizShownAt < 0.3f)
	{
		return;
	}
	bQuizAnswered = true;
	bQuizCorrect = Cramwich::IsAnswerCorrect(Quiz, QuizAnswer);
	QuizAnsweredAt = RealTime();
	QuizAnswer.ActiveTerm = QuizAnswer.ActiveMatch = -1;
	if (UCramwichGameInstance* GI = UCramwichGameInstance::Get(this))
	{
		GI->PlaySfx(bQuizCorrect ? TEXT("SFX_LevelUp") : TEXT("SFX_Warning"), 0.8f, 0.f, 0.f);
	}
	UE_LOG(LogTemp, Display, TEXT("[Cramwich] question %s answered: %s"), *Quiz.Id, bQuizCorrect ? TEXT("right") : TEXT("wrong"));
}

void ACramwichGameMode::FinishQuiz()
{
	if (State != ECramwichState::Question || !bQuizAnswered || RealTime() - QuizAnsweredAt < 0.35f)
	{
		return;
	}
	if (bQuizCorrect)
	{
		GrantOffer(QuizOffer);
	}
	else
	{
		Notify(TEXT("NO TOPPING THIS TIME"), FLinearColor(0.96f, 0.36f, 0.3f), false, TEXT(""), 2.f);
	}
	ContinueAfterOffer();
}

void ACramwichGameMode::Reroll()
{
	ACramwichCharacter* P = GetPlayer();
	if (State != ECramwichState::LevelUp || !P || P->Rerolls <= 0)
	{
		return;
	}
	P->Rerolls--;
	GenerateOffers(bLunchboxOffer);
	if (UCramwichGameInstance* GI = UCramwichGameInstance::Get(this)) GI->PlaySfx(TEXT("SFX_Hover"), 0.8f, 0.f, 0.f);
}

void ACramwichGameMode::SkipOffer()
{
	ACramwichCharacter* P = GetPlayer();
	if (State != ECramwichState::LevelUp || !P || RealTime() - OfferShownAt < 0.3f)
	{
		return;
	}
	// skipping is worth a little: a bite of bread and a couple of tips
	P->Heal(P->Stats.MaxHP * 0.15f);
	P->Tips += 3;
	ContinueAfterOffer();
}

// ------------------------------------------------------------------------------------------------ deli counter

void ACramwichGameMode::BuildShop()
{
	if (ShopItems.Num() > 0)
	{
		return;
	}
	ShopItems = {
		{ TEXT("FRESH BREAD"), TEXT("Toast"), TEXT("Heals 50% of your HP."), 8 },
		{ TEXT("SHARPENED PICK"), TEXT("Toothpick"), TEXT("+15% toothpick damage"), 12 },
		{ TEXT("BIGGER TIP JAR"), TEXT("TipCoin"), TEXT("+1 tip per cap"), 15 },
		{ TEXT("FRIDGE MAGNET"), TEXT("Magnet"), TEXT("Pulls in every crumb."), 6 },
		{ TEXT("FRESH DEAL"), TEXT("Cookie"), TEXT("+1 card reroll"), 5 },
		{ TEXT("MYSTERY LUNCHBOX"), TEXT("Lunchbox"), TEXT("One rare+ card inside."), 25 },
	};
}

void ACramwichGameMode::OpenShop()
{
	BuildShop();
	SetState(ECramwichState::Shop);
	if (UCramwichGameInstance* GI = UCramwichGameInstance::Get(this)) GI->PlaySfx(TEXT("SFX_Buy"), 0.6f, 0.f, 0.f);
}

void ACramwichGameMode::CloseShop()
{
	if (State == ECramwichState::Shop)
	{
		SetState(ECramwichState::Playing);
	}
}

void ACramwichGameMode::Buy(int32 Index)
{
	ACramwichCharacter* P = GetPlayer();
	if (State != ECramwichState::Shop || !P || !ShopItems.IsValidIndex(Index) || RealTime() - OfferShownAt < 0.25f)
	{
		return;
	}
	FCwShopItem& It = ShopItems[Index];
	UCramwichGameInstance* GI = UCramwichGameInstance::Get(this);
	if (P->Tips < It.Price)
	{
		if (GI) GI->PlaySfx(TEXT("SFX_Hurt"), 0.4f, 0.f, 0.f);
		return;
	}
	P->Tips -= It.Price;
	It.Bought++;
	if (GI) GI->PlaySfx(TEXT("SFX_Buy"), 0.9f, 0.f, 0.f);
	switch (Index)
	{
	case 0: P->Heal(P->Stats.MaxHP * 0.5f); It.Price += 4; break;
	case 1: P->ShopDamageBonus += 0.15f; It.Price += 8; break;
	case 2: P->Stats.TipBonus += 1; It.Price += 12; break;
	case 3: if (Combat) Combat->MagnetizeAll(); break;
	case 4: P->Rerolls += 1; It.Price += 3; break;
	case 5:
		It.Price += 15;
		GenerateOffers(true);
		SetState(ECramwichState::LevelUp);
		return;
	default: break;
	}
}

// ------------------------------------------------------------------------------------------------ messages, music, filter

void ACramwichGameMode::Notify(const FString& Text, const FLinearColor& Color, bool bBig, const FString& Sub, float Life)
{
	FCwNotice N;
	N.Text = Text;
	N.Sub = Sub;
	N.Color = Color;
	N.bBig = bBig;
	N.Life = Life;
	if (bBig)
	{
		Notices.RemoveAll([](const FCwNotice& X) { return X.bBig; });
	}
	Notices.Add(N);
	while (Notices.Num() > 6)
	{
		Notices.RemoveAt(0);
	}
}

void ACramwichGameMode::PlayMusic(const FString& Name)
{
	if (CurrentMusic == Name)
	{
		return;
	}
	CurrentMusic = Name;
	if (Music)
	{
		Music->FadeOut(0.8f, 0.f);
		Music = nullptr;
	}
	UCramwichGameInstance* GI = UCramwichGameInstance::Get(this);
	USoundBase* S = GI ? GI->Load<USoundBase>(Cramwich::SoundPath(Name)) : nullptr;
	if (!S)
	{
		return;
	}
	const float Vol = (GI && GI->GetSave()) ? GI->GetSave()->MusicVolume : 0.6f;
	Music = UGameplayStatics::CreateSound2D(this, S, FMath::Max(Vol, 0.001f), 1.f, 0.f, nullptr, false, true);
	if (Music)
	{
		Music->bIsUISound = true; // keeps playing under the pause menu
		Music->FadeIn(0.8f, FMath::Max(Vol, 0.001f));
	}
}

void ACramwichGameMode::SetMusicVolume(float V)
{
	if (Music)
	{
		Music->SetVolumeMultiplier(FMath::Max(V, 0.001f));
	}
}

void ACramwichGameMode::ApplyRetroSettings()
{
	UCramwichGameInstance* GI = UCramwichGameInstance::Get(this);
	UCramwichSave* S = GI ? GI->GetSave() : nullptr;
	APostProcessVolume* PPV = nullptr;
	for (TActorIterator<APostProcessVolume> It(GetWorld()); It; ++It)
	{
		if (It->bUnbound)
		{
			PPV = *It;
			break;
		}
	}
	if (!PPV)
	{
		PPV = GetWorld()->SpawnActor<APostProcessVolume>();
		PPV->bUnbound = true;
	}
	if (!RetroMID)
	{
		UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Cramwich/Materials/M_PP_Retro.M_PP_Retro"));
		if (!Base)
		{
			return;
		}
		RetroMID = UMaterialInstanceDynamic::Create(Base, this);
		PPV->Settings.WeightedBlendables.Array.Add(FWeightedBlendable(1.f, RetroMID));
	}
	const int32 Mode = S ? S->RetroMode : 0;
	const float Lines = S ? (float)S->PixelLines : 270.f;
	for (FWeightedBlendable& B : PPV->Settings.WeightedBlendables.Array)
	{
		if (B.Object == RetroMID)
		{
			B.Weight = Mode == 2 ? 0.f : 1.f;
		}
	}
	if (Mode == 0)
	{
		RetroMID->SetScalarParameterValue(TEXT("PixelLines"), Lines);
		RetroMID->SetScalarParameterValue(TEXT("Levels"), 28.f);
		RetroMID->SetScalarParameterValue(TEXT("Dither"), 0.55f);
		RetroMID->SetScalarParameterValue(TEXT("Scanline"), 0.10f);
		RetroMID->SetScalarParameterValue(TEXT("Aberration"), 0.7f);
		RetroMID->SetScalarParameterValue(TEXT("Vignette"), 0.38f);
	}
	else
	{
		// lite: keep the outlines and colour, drop the chunky pixels and CRT lines
		RetroMID->SetScalarParameterValue(TEXT("PixelLines"), 0.f);
		RetroMID->SetScalarParameterValue(TEXT("Levels"), 64.f);
		RetroMID->SetScalarParameterValue(TEXT("Dither"), 0.15f);
		RetroMID->SetScalarParameterValue(TEXT("Scanline"), 0.f);
		RetroMID->SetScalarParameterValue(TEXT("Aberration"), 0.2f);
		RetroMID->SetScalarParameterValue(TEXT("Vignette"), 0.3f);
	}
}

// ------------------------------------------------------------------------------------------------ test autopilot (-cramwichtest)

void ACramwichGameMode::TestPanel(int32 InPanel)
{
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		if (ACramwichHUD* HUD = Cast<ACramwichHUD>(PC->GetHUD()))
		{
			HUD->ShowPanelForTest(InPanel);
		}
	}
}

void ACramwichGameMode::TestShot(const FString& Name)
{
	const FString Dir = FPaths::ProjectSavedDir() / TEXT("Screenshots/Cramwich");
	FScreenshotRequest::RequestScreenshot(Dir / Name + TEXT(".png"), true, false);
	UE_LOG(LogTemp, Display, TEXT("[Cramwich] screenshot %s  state=%d  t=%.1f  enemies=%d  fps=%.1f"), *Name, (int32)State, RunTime,
		GetAliveEnemies(), FpsTime > 0.0 ? FpsFrames / FpsTime : 0.0);
}

int32 ACramwichGameMode::GetPendingCompiles() const
{
#if WITH_EDITOR
	return (GShaderCompilingManager ? GShaderCompilingManager->GetNumRemainingJobs() : 0) + FAssetCompilingManager::Get().GetNumRemainingAssets();
#else
	return 0;
#endif
}

void ACramwichGameMode::TickTour(float Dt)
{
	if (GetPendingCompiles() > 0)
	{
		return;
	}
	const float Prev = TestTime;
	TestTime += Dt;
	auto At = [&](float T) { return Prev < T && TestTime >= T; };
	// stand point -> look-at point, in the level's Blender metres (Unreal: x*100, -y*100)
	struct FStop { const TCHAR* Name; FVector2D Stand, Look; float Pitch; };
	static const FStop Stops[] = {
		{ TEXT("tour_01_plaza"), { -2.f, -14.f }, { 8.f, 12.f }, -14.f },
		{ TEXT("tour_02_cake_hill"), { 30.f, 17.f }, { 44.f, 31.f }, -10.f },
		{ TEXT("tour_03_glacier"), { 33.f, -20.f }, { 50.f, -31.f }, -10.f },
		{ TEXT("tour_04_glacier_top"), { 50.f, -33.f }, { 30.f, -5.f }, -14.f },
		{ TEXT("tour_05_juice"), { 24.f, -9.f }, { 37.f, 2.f }, -10.f },
		{ TEXT("tour_06_lasagna"), { -5.f, 6.f }, { -14.f, 18.f }, -12.f },
		{ TEXT("tour_07_tupperware"), { -21.f, -1.f }, { -36.f, -5.f }, -12.f },
		{ TEXT("tour_08_mushrooms"), { -10.f, -25.f }, { -22.f, -34.f }, -10.f },
		{ TEXT("tour_09_bluff"), { -38.f, -27.f }, { -53.f, -38.f }, -10.f },
		{ TEXT("tour_10_snowbanks"), { 4.f, -12.f }, { 0.f, -32.f }, -12.f },
		{ TEXT("tour_11_crisper"), { -30.f, 22.f }, { -45.f, 37.f }, -10.f },
		{ TEXT("tour_12_milk"), { 6.f, 17.f }, { 18.5f, 29.5f }, -10.f },
	};
	const int32 NumStops = UE_ARRAY_COUNT(Stops);
	ACramwichCharacter* P = GetPlayer();
	if (At(2.f))
	{
		StartRun();
	}
	if (P && State == ECramwichState::Playing)
	{
		P->bAutoPilot = false;
		P->HP = P->Stats.MaxHP;
	}
	for (int32 i = 0; i < NumStops; ++i)
	{
		const float T0 = 7.f + i * 3.f;
		if (At(T0) && P)
		{
			const FStop& S = Stops[i];
			const FVector Stand(S.Stand.X * 100.f, -S.Stand.Y * 100.f, 0.f);
			const FVector Look(S.Look.X * 100.f, -S.Look.Y * 100.f, 0.f);
			FHitResult Hit;
			FCollisionQueryParams Q(TEXT("Tour"), false, P);
			float Z = 100.f;
			if (GetWorld()->LineTraceSingleByChannel(Hit, Stand + FVector(0, 0, 1500.f), Stand - FVector(0, 0, 200.f), ECC_Visibility, Q))
			{
				Z = Hit.ImpactPoint.Z;
			}
			P->GetCharacterMovement()->StopMovementImmediately();
			P->SetActorLocation(FVector(Stand.X, Stand.Y, Z + P->GetSimpleCollisionHalfHeight() + 5.f), false, nullptr, ETeleportType::TeleportPhysics);
			const float Yaw = (Look - Stand).Rotation().Yaw;
			P->SetActorRotation(FRotator(0, Yaw, 0));
			if (AController* C = P->GetController())
			{
				C->SetControlRotation(FRotator(S.Pitch, Yaw, 0));
			}
		}
		if (At(T0 + 2.4f))
		{
			TestShot(Stops[i].Name);
		}
	}
	if (At(7.f + NumStops * 3.f))
	{
		UE_LOG(LogTemp, Display, TEXT("[Cramwich] tour done"));
		FPlatformMisc::RequestExit(false);
	}
}

// ------------------------------------------------------------------------------------------------ question self-test (-cramwichquiztest)

void ACramwichGameMode::TickQuizTest(float Dt)
{
	// Opens the Reviewer panel, then asks one question of each format from the saved bank and answers it through the
	// interface the way a player would: true/false with the arrow keys and Enter, A-D with a click, matching and
	// enumeration with clicks and CHECK, identification by typing and Enter. True/false, matching and identification
	// are answered right; A-D and enumeration wrong.
	if (GetPendingCompiles() > 0)
	{
		return;
	}
	const float Prev = TestTime;
	TestTime += Dt;
	auto At = [&](float T) { return Prev < T && TestTime >= T; };
	ACramwichCharacter* P = GetPlayer();
	if (P && TestTime > 3.5f)
	{
		// nothing may interrupt the script: no death, no level-up of its own
		P->HP = P->Stats.MaxHP;
		P->XP = 0.f;
		P->PendingLevelUps = 0;
	}
	ACramwichHUD* HUD = nullptr;
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		HUD = Cast<ACramwichHUD>(PC->GetHUD());
	}
	// no key or sign-in (the self-tests keep to their own profiles): the title is at step 1, the key panel offers GET KEY
	// and PASTE KEY (and SIGN IN when it is set up), and the Reviewer only points back to the key. Pasting keys and
	// signing in are -cramwichaccounttest's job.
	UCramwichGameInstance* QGI = UCramwichGameInstance::Get(this);
	if (At(1.2f)) TestShot(TEXT("q0_title"));
	if (At(1.5f)) TestPanel(4);
	if (At(1.9f) && QGI && HUD)
	{
		UE_LOG(LogTemp, Display, TEXT("[Cramwich] quiztest key panel: step=%d canupload=%d setup=%d getkey=%d pastekey=%d signin=%d next=%d"),
			QGI->GetSetupStep(), QGI->CanMakeQuestions() ? 1 : 0, QGI->IsSignInSetUp() ? 1 : 0, HUD->TestHasItem((uint8)ECwItem::RevGetKey) ? 1 : 0,
			HUD->TestHasItem((uint8)ECwItem::RevPasteKey) ? 1 : 0, HUD->TestHasItem((uint8)ECwItem::RevSignIn) ? 1 : 0,
			HUD->TestHasItem((uint8)ECwItem::KeyNext) ? 1 : 0);
		TestShot(TEXT("q0_key"));
	}
	if (At(2.f)) TestPanel(3);
	if (At(2.5f) && QGI && HUD)
	{
		UE_LOG(LogTemp, Display, TEXT("[Cramwich] quiztest reviewer panel: key=%d upload=%d play=%d"),
			HUD->TestHasItem((uint8)ECwItem::Key) ? 1 : 0, HUD->TestHasItem((uint8)ECwItem::RevUpload) ? 1 : 0,
			HUD->TestHasItem((uint8)ECwItem::RevPlay) ? 1 : 0);
	}
	if (At(3.f)) TestShot(TEXT("q0_reviewer"));
	if (At(3.2f)) TestPanel(0);
	if (At(3.5f)) StartRun();

	static const TCHAR* Keys[] = { TEXT("tf"), TEXT("mc"), TEXT("match"), TEXT("enum"), TEXT("ident") };
	static int32 LevelBefore = 0;
	const int32 Ketchup = (int32)ECondiment::Ketchup;
	for (int32 F = 0; F < 5; ++F)
	{
		const float B = 5.f + F * 4.f;
		const bool bWantRight = F % 2 == 0;
		const EQuizFormat Fmt = (EQuizFormat)F;
		if (At(B))
		{
			FUpgradeOffer O;
			O.Kind = EUpgradeKind::Condiment;
			O.Index = (uint8)Ketchup;
			O.Rarity = (ERarity)F;
			O.CurrentLevel = P ? P->CondimentLevel[Ketchup] : 0;
			if (State != ECramwichState::Playing || !StartQuiz(O))
			{
				UE_LOG(LogTemp, Warning, TEXT("[Cramwich] quiztest %s skipped: no question asked (state=%d)"), Keys[F], (int32)State);
			}
		}
		if (State != ECramwichState::Question || Quiz.Format != Fmt)
		{
			continue;
		}
		if (At(B + 1.f)) TestShot(FString::Printf(TEXT("q%da_%s"), F + 1, Keys[F]));
		auto Click = [&](ECwItem Item)
		{
			if (!HUD || !HUD->TestClickItem((uint8)Item))
			{
				UE_LOG(LogTemp, Warning, TEXT("[Cramwich] quiztest %s: item %d is not on screen"), Keys[F], (int32)Item);
			}
		};
		if (Fmt == EQuizFormat::Matching && At(B + 1.3f))
		{
			Click(ECwItem::QTerm0); // waits for its meaning: the shot below shows it picked out
		}
		if (Fmt == EQuizFormat::Matching && At(B + 1.6f)) TestShot(FString::Printf(TEXT("q%da2_%s_picking"), F + 1, Keys[F]));
		if (Fmt == EQuizFormat::Matching && At(B + 1.8f))
		{
			// both orders: term then meaning, and (for the second pair) meaning then term
			for (int32 t = 0; t < Quiz.Terms.Num() && t < 4; ++t)
			{
				const ECwItem Term = (ECwItem)((int32)ECwItem::QTerm0 + t);
				const ECwItem Meaning = (ECwItem)((int32)ECwItem::QMatch0 + Quiz.MatchKey[t]);
				if (t == 1)
				{
					Click(Meaning);
					Click(Term);
				}
				else
				{
					if (t > 0) Click(Term);
					Click(Meaning);
				}
			}
			UE_LOG(LogTemp, Display, TEXT("[Cramwich] quiztest match linked by clicks: complete=%d right=%d"),
				Cramwich::IsAnswerComplete(Quiz, QuizAnswer) ? 1 : 0, Cramwich::IsAnswerCorrect(Quiz, QuizAnswer) ? 1 : 0);
		}
		if (Fmt != EQuizFormat::Matching && At(B + 1.3f))
		{
			if (Fmt == EQuizFormat::TrueFalse)
			{
				// the first arrow press shows the cursor on TRUE; Right moves it to FALSE
				if (HUD)
				{
					HUD->TestKey(EKeys::Down);
					const bool bTrue = bWantRight == Quiz.bAnswerTrue;
					if (!bTrue) HUD->TestKey(EKeys::Right);
				}
			}
			else if (Fmt == EQuizFormat::Enumeration)
			{
				FCwAnswer Plan;
				Plan.Reset(Quiz);
				Cramwich::FillAnswer(Quiz, Plan, bWantRight);
				for (int32 k = 0; k < Plan.Picked.Num(); ++k)
				{
					if (Plan.Picked[k]) Click((ECwItem)((int32)ECwItem::QAns0 + k));
				}
				UE_LOG(LogTemp, Display, TEXT("[Cramwich] quiztest enum ticked by clicks: complete=%d right=%d"),
					Cramwich::IsAnswerComplete(Quiz, QuizAnswer) ? 1 : 0, Cramwich::IsAnswerCorrect(Quiz, QuizAnswer) ? 1 : 0);
			}
			else if (Fmt == EQuizFormat::Identification)
			{
				// typed the way a player types it: a click on the box, a slip, a backspace, then the answer
				const bool bClicked = HUD && HUD->TestClickItem((uint8)ECwItem::QInput);
				if (HUD)
				{
					HUD->TestType(TEXT("x"));
					HUD->TestKey(EKeys::BackSpace);
					HUD->TestType(bWantRight ? Quiz.Answer : FString(TEXT("not it")));
				}
				UE_LOG(LogTemp, Display, TEXT("[Cramwich] quiztest ident typed '%s' (answer '%s', clicked=%d, focus=%d)"), *QuizAnswer.Typed, *Quiz.Answer,
					bClicked ? 1 : 0, HUD && HUD->EnsureQuizFocus() ? 1 : 0);
			}
			else
			{
				Cramwich::FillAnswer(Quiz, QuizAnswer, bWantRight);
			}
		}
		if (At(B + 2.f)) TestShot(FString::Printf(TEXT("q%db_%s_filled"), F + 1, Keys[F]));
		if (At(B + 2.2f))
		{
			LevelBefore = P ? P->CondimentLevel[Ketchup] : 0;
			FString How = TEXT("nothing");
			if (HUD)
			{
				if (Fmt == EQuizFormat::Identification)
				{
					HUD->TestKey(EKeys::Enter);
					How = TEXT("Enter");
				}
				else if (Fmt == EQuizFormat::TrueFalse)
				{
					HUD->TestKey(EKeys::Enter);
					How = TEXT("Enter on the cursor");
				}
				else if (Fmt == EQuizFormat::MultipleChoice)
				{
					How = HUD->TestClickItem((uint8)((int32)ECwItem::QAns0 + QuizAnswer.Choice)) ? TEXT("a click on the answer") : TEXT("a missed click");
				}
				else
				{
					How = HUD->TestClickItem((uint8)ECwItem::QCheck) ? TEXT("a click on CHECK") : TEXT("a missed click");
				}
			}
			UE_LOG(LogTemp, Display, TEXT("[Cramwich] quiztest %s submitted by %s: answered=%d"), Keys[F], *How, bQuizAnswered ? 1 : 0);
			if (!bQuizAnswered)
			{
				SubmitQuiz(); // keeps the script going; the line above shows the interface path failed
			}
		}
		if (At(B + 3.f)) TestShot(FString::Printf(TEXT("q%dc_%s_result"), F + 1, Keys[F]));
		if (At(B + 3.6f))
		{
			const bool bCorrect = bQuizCorrect;
			const bool bClicked = HUD && HUD->TestClickItem((uint8)ECwItem::QContinue);
			const bool bLeft = State != ECramwichState::Question;
			if (!bLeft)
			{
				FinishQuiz();
			}
			const int32 LevelAfter = P ? P->CondimentLevel[Ketchup] : 0;
			UE_LOG(LogTemp, Display, TEXT("[Cramwich] quiztest %s correct=%d granted=%d continue_by_click=%d"), Keys[F], bCorrect ? 1 : 0,
				LevelAfter > LevelBefore ? 1 : 0, bClicked && bLeft ? 1 : 0);
		}
	}
	if (At(26.f))
	{
		UE_LOG(LogTemp, Display, TEXT("[Cramwich] quiztest done"));
		FPlatformMisc::RequestExit(false);
	}
}

// ------------------------------------------------------------------------------------------------ account self-test (-cramwichaccounttest)

void ACramwichGameMode::TickAccountTest(float Dt)
{
	// With -cramwichaiini=<settings pointing at a mock Google server>: signs in to mock accounts in turn and checks that
	// each keeps its own questions and best runs, that uploads go through the sign-in (and refresh it when it is nearly
	// spent), that a sign-in refused in the browser and one Google has ended are told apart. Then the same for pasted
	// keys: text that isn't a key, a key Google refuses, and two good keys with a profile each. Then quits.
	if (GetPendingCompiles() > 0)
	{
		return;
	}
	TestTime += Dt;
	AccountStepTime += Dt;
	UCramwichGameInstance* GI = UCramwichGameInstance::Get(this);
	if (!GI)
	{
		return;
	}
	ACramwichHUD* HUD = nullptr;
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		HUD = Cast<ACramwichHUD>(PC->GetHUD());
	}
	const auto Next = [this]() { ++AccountStep; AccountStepTime = 0.f; };
	const auto Report = [GI, HUD](const TCHAR* What)
	{
		const FCwQuizBank& B = GI->GetBank();
		const auto Has = [HUD](ECwItem Item) { return HUD && HUD->TestHasItem((uint8)Item) ? 1 : 0; };
		UE_LOG(LogTemp, Display, TEXT("[Cramwich] accounttest %s: step=%d state=%d profile=%s email=%s key=%s keystate=%d runs=%d sample=%d questions=%d title='%s' again=%d buttons(get,paste,in,out,remove,next,key,upload,play)=%d%d%d%d%d%d%d%d%d signinerror='%s' reviewererror='%s' keymessage='%s'"),
			What, GI->GetSetupStep(), (int32)GI->GetSignInState(), *GI->GetProfileId(), *GI->GetAccountEmail(), GI->HasPlayerKey() ? *GI->GetMaskedKey() : TEXT("-"),
			(int32)GI->GetKeyState(), GI->GetRecords() ? GI->GetRecords()->Runs : -1, B.bSample ? 1 : 0, B.Questions.Num(), *B.Title,
			GI->NeedsSignInAgain() ? 1 : 0, Has(ECwItem::RevGetKey), Has(ECwItem::RevPasteKey), Has(ECwItem::RevSignIn), Has(ECwItem::RevSignOut),
			Has(ECwItem::RevRemoveKey), Has(ECwItem::KeyNext), Has(ECwItem::Key), Has(ECwItem::RevUpload), Has(ECwItem::RevPlay),
			*GI->GetSignInError(), *GI->GetReviewerError(), *GI->GetKeyMessage());
	};
	// waits for the sign-in (or an upload) to finish; a step that never does fails the test
	const auto Waiting = [this, GI](bool bUpload)
	{
		const bool bBusy = bUpload ? GI->IsMakingQuestions() : GI->GetSignInState() == ECwSignIn::SigningIn;
		if (bBusy && AccountStepTime > 60.f)
		{
			UE_LOG(LogTemp, Warning, TEXT("[Cramwich] accounttest step %d timed out"), AccountStep);
			FPlatformMisc::RequestExit(false);
		}
		return bBusy || AccountStepTime < 0.3f;
	};
	const FString Notes = FPaths::ProjectContentDir() / TEXT("Cramwich/Quiz/SampleReviewer.txt");
	// waits for a pasted key's check with Google
	const auto CheckingKey = [this, GI]()
	{
		const bool bBusy = GI->GetKeyState() == ECwKeyState::Checking;
		if (bBusy && AccountStepTime > 30.f)
		{
			UE_LOG(LogTemp, Warning, TEXT("[Cramwich] accounttest step %d timed out"), AccountStep);
			FPlatformMisc::RequestExit(false);
		}
		return bBusy || AccountStepTime < 0.3f;
	};
	// made-up keys in the shape of AI Studio's: the mock accepts "AQ.good..." and refuses the rest
	const FString KeyA = TEXT("AQ.goodA") + FString::ChrN(45, TEXT('a'));
	const FString KeyB = TEXT("AQ.goodB") + FString::ChrN(45, TEXT('b'));
	const FString BadKey = TEXT("AQ.badkey") + FString::ChrN(44, TEXT('x'));

	// each screenshot is taken a moment after the step before it, so it shows that state and not the next one
	const auto After = [this](float Seconds) { return AccountStepTime > Seconds; };
	switch (AccountStep)
	{
	case 0:
		if (After(1.5f))
		{
			// a clean start: no profiles left from an earlier run (only ever the self-tests' own folder)
			const FString Root = UCramwichGameInstance::ProfilesRoot();
			if (Root.Contains(TEXT("/Test/Profiles")))
			{
				IFileManager::Get().DeleteDirectory(*Root, false, true);
			}
			GI->SignOut();
			TestPanel(4);
			Next();
		}
		break;
	case 1:
		if (After(1.f)) { Report(TEXT("guest")); TestShot(TEXT("a0_signed_out")); Next(); }
		break;
	case 2:
		if (After(0.4f))
		{
			GI->SignIn(TEXT("alpha@example.test"));
			Report(TEXT("signing in"));
			TestShot(TEXT("a1_signing_in")); // this frame: Google's page is "open"
			Next();
		}
		break;
	case 3:
		if (!Waiting(false))
		{
			Report(TEXT("alpha signed in"));
			if (UCramwichRecords* R = GI->GetRecords())
			{
				R->Runs = 7;
				GI->SaveSettings();
			}
			TestShot(TEXT("a2_alpha_signed_in"));
			Next();
		}
		break;
	case 4:
		if (After(0.4f)) { TestPanel(3); GI->StartReviewer(Notes); Next(); }
		break;
	case 5:
		if (!Waiting(true)) { Report(TEXT("alpha uploaded")); TestShot(TEXT("a3_alpha_questions")); Next(); }
		break;
	case 6:
		if (After(0.4f))
		{
			TestPanel(4);
			GI->SignOut();
			Report(TEXT("signed out"));
			GI->SignIn(TEXT("beta@example.test"));
			Next();
		}
		break;
	case 7:
		if (!Waiting(false))
		{
			// beta's sign-in comes with an access token that is nearly spent: the upload refreshes it first
			Report(TEXT("beta signed in"));
			GI->StartReviewer(Notes);
			Next();
		}
		break;
	case 8:
		if (!Waiting(true))
		{
			Report(TEXT("beta uploaded"));
			GI->SignOut();
			GI->SignIn(TEXT("alpha@example.test"));
			Next();
		}
		break;
	case 9:
		if (!Waiting(false)) { Report(TEXT("alpha again")); TestShot(TEXT("a4_alpha_again")); Next(); }
		break;
	case 10:
		if (After(0.4f)) { TestPanel(0); Next(); }
		break;
	case 11:
		if (After(1.2f)) { TestShot(TEXT("a5_title_signed_in")); Next(); }
		break;
	case 12:
		if (After(0.4f))
		{
			TestPanel(4);
			GI->SignOut();
			GI->SignIn(TEXT("deny@example.test"));
			Next();
		}
		break;
	case 13:
		if (!Waiting(false)) { Report(TEXT("denied")); TestShot(TEXT("a6_denied")); Next(); }
		break;
	case 14:
		if (After(0.4f)) { GI->SignIn(TEXT("expire@example.test")); Next(); }
		break;
	case 15:
		if (!Waiting(false))
		{
			// the mock ends this account's sign-in at the first refresh
			Report(TEXT("expire signed in"));
			GI->StartReviewer(Notes);
			Next();
		}
		break;
	case 16:
		if (!Waiting(true)) { Report(TEXT("expired")); TestShot(TEXT("a7_sign_in_again")); Next(); }
		break;
	case 17:
		if (After(0.4f)) { TestPanel(0); Next(); }
		break;
	case 18:
		if (After(1.2f)) { TestShot(TEXT("a8_title_signed_out_by_google")); Next(); }
		break;
	// ---- a new player's way to a first run, with a pasted key: the title at step 1 (PLAY locked), the key panel (text
	// that isn't a key, a key Google refuses, a key that works), the title at step 2, the Reviewer, the title ready to
	// play. Then each key keeps its own questions and runs.
	case 19:
		if (After(0.4f))
		{
			TestPanel(0); GI->SignOut();
			Next();
		}
		break;
	case 20:
		if (After(1.2f))
		{
			Report(TEXT("title step 1"));
			TestShot(TEXT("k0_title_step1"));
			Next();
		}
		break;
	case 21:
		if (After(0.3f))
		{
			const bool bClicked = HUD && HUD->TestClickItem((uint8)ECwItem::Play);
			UE_LOG(LogTemp, Display, TEXT("[Cramwich] accounttest pressed the locked PLAY: clicked=%d"), bClicked ? 1 : 0);
			Next();
		}
		break;
	case 22:
		if (After(0.25f))
		{
			UE_LOG(LogTemp, Display, TEXT("[Cramwich] accounttest after the locked PLAY: still on the title=%d"), State == ECramwichState::Title ? 1 : 0);
			TestShot(TEXT("k1_locked_play"));
			Next();
		}
		break;
	case 23:
		if (After(0.3f))
		{
			TestPanel(4);
			Next();
		}
		break;
	case 24:
		if (After(0.6f))
		{
			Report(TEXT("key panel")); TestShot(TEXT("k2_key_panel"));
			Next();
		}
		break;
	case 25:
		if (After(0.3f))
		{
			GI->PasteApiKeyText(TEXT("Copy the key from Google AI Studio"));
			Next();
		}
		break;
	case 26:
		if (After(0.4f))
		{
			Report(TEXT("not a key")); TestShot(TEXT("k3_not_a_key"));
			Next();
		}
		break;
	case 27:
		if (After(0.3f))
		{
			GI->PasteApiKeyText(BadKey);
			Next();
		}
		break;
	case 28:
		if (!CheckingKey())
		{
			Report(TEXT("bad key")); TestShot(TEXT("k4_bad_key"));
			Next();
		}
		break;
	case 29:
		if (After(0.4f))
		{
			GI->PasteApiKeyText(KeyA);
			Next();
		}
		break;
	case 30:
		if (!CheckingKey())
		{
			Report(TEXT("key A"));
			Next();
		}
		break;
	case 31:
		if (After(0.15f))
		{
			TestShot(TEXT("k5_key_saved_moment"));
			Next();
		}
		break;
	case 32:
		if (After(1.3f))
		{
			TestShot(TEXT("k6_key_saved"));
			if (UCramwichRecords* R = GI->GetRecords())
			{
				R->Runs = 5;
				GI->SaveSettings();
			}
			Next();
		}
		break;
	case 33:
		if (After(0.3f))
		{
			TestPanel(0);
			Next();
		}
		break;
	case 34:
		if (After(1.2f))
		{
			Report(TEXT("title step 2")); TestShot(TEXT("k7_title_step2"));
			Next();
		}
		break;
	case 35:
		if (After(0.3f))
		{
			TestPanel(3);
			Next();
		}
		break;
	case 36:
		if (After(0.6f))
		{
			Report(TEXT("reviewer step 2")); TestShot(TEXT("k8_reviewer_step2"));
			Next();
		}
		break;
	case 37:
		if (After(0.3f))
		{
			GI->StartReviewer(Notes);
			Next();
		}
		break;
	case 38:
		if (!Waiting(true))
		{
			Report(TEXT("key A uploaded"));
			Next();
		}
		break;
	case 39:
		if (After(0.5f))
		{
			TestShot(TEXT("k9_questions_ready"));
			Next();
		}
		break;
	case 40:
		if (After(0.3f))
		{
			TestPanel(0);
			Next();
		}
		break;
	case 41:
		if (After(1.2f))
		{
			Report(TEXT("title ready")); TestShot(TEXT("k10_title_ready"));
			Next();
		}
		break;
	case 42:
		if (After(0.3f))
		{
			GI->RemoveApiKey();
			Report(TEXT("key removed"));
			GI->PasteApiKeyText(KeyB);
			Next();
		}
		break;
	case 43:
		if (!CheckingKey())
		{
			Report(TEXT("key B"));
			Next();
		}
		break;
	case 44:
		if (After(0.4f))
		{
			GI->RemoveApiKey(); GI->PasteApiKeyText(KeyA);
			Next();
		}
		break;
	case 45:
		if (!CheckingKey())
		{
			Report(TEXT("key A again"));
			Next();
		}
		break;
	case 46:
		if (After(0.4f))
		{
			GI->RemoveApiKey();
			Report(TEXT("end"));
			UE_LOG(LogTemp, Display, TEXT("[Cramwich] accounttest done"));
			FPlatformMisc::RequestExit(false);
			Next();
		}
		break;
	default:
		break;
	}
}

void ACramwichGameMode::TickTest(float Dt)
{
	// hold the script until every shader and texture is compiled, so screenshots show real materials
	if (const int32 Pending = GetPendingCompiles(); Pending > 0)
	{
		static double LastLog = 0.0;
		if (FPlatformTime::Seconds() - LastLog > 10.0)
		{
			LastLog = FPlatformTime::Seconds();
			UE_LOG(LogTemp, Display, TEXT("[Cramwich] test waiting for %d shader/asset jobs"), Pending);
		}
		return;
	}
	const float Prev = TestTime;
	TestTime += Dt;
	auto At = [&](float T) { return Prev < T && TestTime >= T; };
	ACramwichCharacter* P = GetPlayer();
	if (P && State == ECramwichState::Playing && !P->IsDead() && TestTime < 37.f)
	{
		P->HP = FMath::Max(P->HP, P->Stats.MaxHP * 0.6f); // the bot can't die before the death shot
	}
	// level-ups from kills would freeze the script on the card screen: take the first card, except while the
	// card screen is the thing being photographed
	const bool bWantCards = (TestTime >= 21.7f && TestTime < 23.5f) || (TestTime >= 16.f && TestTime < 18.f);
	// and keep the run screenshots free of a card screen that just popped up
	const bool bQuietShot = (TestTime > 18.5f && TestTime < 21.65f) || (TestTime > 29.f && TestTime < 31.5f);
	if (P && bQuietShot)
	{
		P->XP = 0.f;
		P->PendingLevelUps = 0;
	}
	if (State == ECramwichState::LevelUp && !bWantCards && (bQuietShot || RealTime() - OfferShownAt > 0.3f))
	{
		ChooseOffer(0);
	}
	if (State == ECramwichState::Question)
	{
		if (!bQuizAnswered && RealTime() - QuizShownAt > 0.35f)
		{
			Cramwich::FillAnswer(Quiz, QuizAnswer, true);
			SubmitQuiz();
		}
		else if (bQuizAnswered && RealTime() - QuizAnsweredAt > 0.4f)
		{
			FinishQuiz();
		}
	}
	if (TestTime > 9.5f && TestTime < 14.f)
	{
		// look for anything with a broken transform (the renderer warns about these)
		static int32 Reported = 0;
		for (TObjectIterator<UPrimitiveComponent> It; It && Reported < 6; ++It)
		{
			UPrimitiveComponent* Prim = *It;
			if (!Prim || Prim->GetWorld() != GetWorld() || !Prim->IsRegistered())
			{
				continue;
			}
			const FTransform& Xf = Prim->GetComponentTransform();
			const FVector L = Xf.GetLocation();
			const bool bBad = Xf.ContainsNaN() || L.GetAbsMax() > 1.0e6 || Xf.GetScale3D().GetAbsMin() < 1.0e-5 || Xf.GetScale3D().GetAbsMax() > 1000.0;
			if (bBad)
			{
				++Reported;
				UE_LOG(LogTemp, Warning, TEXT("[Cramwich] bad transform: %s.%s loc=%s scale=%s"), *GetNameSafe(Prim->GetOwner()), *Prim->GetName(),
					*L.ToString(), *Xf.GetScale3D().ToString());
			}
		}
	}
	if (At(3.f)) TestShot(TEXT("01_title"));
	if (At(3.2f)) TestPanel(2);
	if (At(4.2f)) TestShot(TEXT("01b_howto"));
	if (At(4.4f)) TestPanel(1);
	if (At(5.4f)) TestShot(TEXT("01c_settings"));
	if (At(5.6f)) TestPanel(0);
	if (At(6.f)) StartRun();
	if (At(9.f))
	{
		FpsTime = 0.0;
		FpsFrames = 0;
		TestShot(TEXT("02_run"));
		int32 Out = 0;
		for (const TWeakObjectPtr<ACramwichLunchbox>& LB : Lunchboxes) Out += LB.IsValid() && !LB->IsGone();
		UE_LOG(LogTemp, Display, TEXT("[Cramwich] test: %d lunchboxes out at the start (want 0), next at t=%.0f"), Out, NextLunchboxTime);
	}
	if (At(10.f) && P)
	{
		// a starter build so the stack and every weapon show up
		const EFilling Build[] = { EFilling::Lettuce, EFilling::Tomato, EFilling::Pickle, EFilling::Ham, EFilling::Lettuce, EFilling::Tomato,
			EFilling::Pickle, EFilling::Ham };
		for (EFilling F : Build)
		{
			FUpgradeOffer O; O.Kind = EUpgradeKind::Filling; O.Index = (uint8)F; O.CurrentLevel = P->FillingLevel[(int32)F]; O.Rarity = ERarity::Rare;
			P->ApplyOffer(O);
		}
		// and a few condiments, so their tiles show up
		for (ECondiment Cd : { ECondiment::Ketchup, ECondiment::Ketchup, ECondiment::GoldCap, ECondiment::IceCube })
		{
			FUpgradeOffer O; O.Kind = EUpgradeKind::Condiment; O.Index = (uint8)Cd; O.CurrentLevel = P->CondimentLevel[(int32)Cd]; O.Rarity = ERarity::Common;
			P->ApplyOffer(O);
		}
		P->PendingLevelUps = 0;
		RunTime = 100.f; // skip ahead so the crowd is a real crowd
		NextEliteTime = 101.f;
	}
	// walk up to the nearest lunchbox, photograph the prompt, open it and photograph its cards
	static TWeakObjectPtr<ACramwichLunchbox> TestBox;
	if (At(14.f) && P)
	{
		float Best = 1e12f;
		for (const TWeakObjectPtr<ACramwichLunchbox>& LB : Lunchboxes)
		{
			if (LB.IsValid() && LB->IsReady() && FVector::DistSquared(LB->GetActorLocation(), P->GetActorLocation()) < Best)
			{
				Best = FVector::DistSquared(LB->GetActorLocation(), P->GetActorLocation());
				TestBox = LB;
			}
		}
		if (TestBox.IsValid())
		{
			P->bAutoPilot = false;
			const FVector Front = TestBox->GetActorRotation().RotateVector(FVector(0.f, 170.f, 0.f));
			P->SetActorLocation(TestBox->GetActorLocation() + Front + FVector(0, 0, 60.f), false, nullptr, ETeleportType::TeleportPhysics);
			P->GetCharacterMovement()->StopMovementImmediately();
			if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
			{
				PC->SetControlRotation(FRotator(-18.f, (-Front).Rotation().Yaw, 0.f));
			}
		}
	}
	if (At(15.2f)) TestShot(TEXT("03a_lunchbox"));
	if (At(16.f))
	{
		Interact();
		if (State != ECramwichState::LevelUp && TestBox.IsValid())
		{
			UE_LOG(LogTemp, Warning, TEXT("[Cramwich] test: out of reach of the lunchbox, opening it directly"));
			OpenLunchbox(TestBox.Get());
		}
	}
	if (At(17.f)) TestShot(TEXT("03b_lunchbox_cards"));
	if (At(18.f)) { ChooseOffer(0); if (P) P->bAutoPilot = true; }
	if (At(19.4f))
	{
		// the next stage's box: it comes out, and a second call while it waits brings out nothing
		SpawnStageLunchbox();
		SpawnStageLunchbox();
		int32 Out = 0;
		for (const TWeakObjectPtr<ACramwichLunchbox>& LB : Lunchboxes) Out += LB.IsValid() && LB->IsReady();
		UE_LOG(LogTemp, Display, TEXT("[Cramwich] test: %d lunchbox out after two stage calls (want 1)"), Out);
		Notify(TEXT("ELITE INCOMING"), FLinearColor(0.9f, 0.3f, 1.f), false, TEXT("It drops a pile of tips"), 2.5f);
	}
	if (At(20.f)) TestShot(TEXT("03_stack_combat"));
	// a slash caught mid-swing: Toast on open floor at the start, a close crowd in front of the camera, and time
	// slowed so the 0.15 s swing lasts long enough to photograph (the test clock runs on real time)
	if (At(20.1f) && P)
	{
		P->bAutoPilot = false;
		P->SetMoveInput(FVector2D::ZeroVector);
		const float Yaw = (ArenaCenter - StartLoc).Rotation().Yaw;
		P->SetActorLocationAndRotation(StartLoc + FVector(0, 0, 10.f), FRotator(0.f, Yaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
		P->GetCharacterMovement()->StopMovementImmediately();
		if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
		{
			PC->SetControlRotation(FRotator(-20.f, Yaw, 0.f));
		}
		if (Combat)
		{
			for (ACramwichEnemy* E : TArray<ACramwichEnemy*>(Combat->GetEnemies()))
			{
				if (IsValid(E) && FVector::Dist2D(E->GetActorLocation(), StartLoc) < 900.f) E->Destroy();
			}
		}
	}
	if (At(20.45f) && P)
	{
		UGameplayStatics::SetGlobalTimeDilation(this, 0.15f);
		const FRotator CamYaw(0.f, P->GetControlRotation().Yaw, 0.f);
		for (int32 i = 0; i < 5; ++i)
		{
			FVector At2;
			const FVector Want = P->GetActorLocation() + CamYaw.RotateVector(FVector(185.f, -160.f + 80.f * i, 0.f));
			if (FindSpawnPoint(Want, 0.f, 40.f, At2)) SpawnEnemy(EEnemyKind::Gherkin, At2, false);
		}
		P->DebugSlashNow();
	}
	// photograph the swing by how far along it is, not by the clock (it starts a beat after the crowd lands)
	static bool bSlashShot = false;
	if (TestTime > 20.45f && TestTime < 21.6f && !bSlashShot && Combat && Combat->GetSwingAge() >= 0.45f && Combat->GetSwingAge() < 1.f)
	{
		TestShot(TEXT("03c_slash"));
		UE_LOG(LogTemp, Display, TEXT("[Cramwich] test: swing at %.2f of its arc"), Combat->GetSwingAge());
		bSlashShot = true;
	}
	if (At(21.6f) && P)
	{
		UGameplayStatics::SetGlobalTimeDilation(this, 1.f);
		P->bAutoPilot = true;
	}
	if (At(21.7f) && P) { P->PendingLevelUps = 1; }
	if (At(22.5f)) TestShot(TEXT("04_levelup"));
	if (At(23.5f)) ChooseOffer(0);
	if (At(24.f)) { NextBossTime = RunTime; }
	if (At(30.4f) && P && Boss.IsValid())
	{
		// bring the boss into frame for the shot
		const FVector Fwd = P->GetControlRotation().Vector().GetSafeNormal2D();
		Boss->SetActorLocation(P->GetActorLocation() + Fwd * 700.f + FVector(0, 0, 80.f));
	}
	if (At(31.f)) TestShot(TEXT("05_boss"));
	if (At(32.f)) { BuildShop(); if (P) P->Tips += 40; OpenShop(); }
	if (At(33.5f)) TestShot(TEXT("06_shop"));
	if (At(34.f)) CloseShop();
	if (At(34.5f)) TogglePause();
	if (At(35.5f)) TestShot(TEXT("07_pause"));
	if (At(36.f)) TogglePause();
	if (At(37.f) && P)
	{
		UE_LOG(LogTemp, Display, TEXT("[Cramwich] play fps avg %.1f over %.1fs, enemies %d, kills %d, level %d, layers %d"),
			FpsTime > 0.0 ? FpsFrames / FpsTime : 0.0, FpsTime, GetAliveEnemies(), Combat ? Combat->Kills : 0, P->Level, P->NumLayers());
		P->bAutoPilot = false;
		P->DebugKill();
	}
	if (At(41.5f)) TestShot(TEXT("08_gameover"));
	if (At(43.f))
	{
		UE_LOG(LogTemp, Display, TEXT("[Cramwich] test done"));
		FPlatformMisc::RequestExit(false);
	}
}
