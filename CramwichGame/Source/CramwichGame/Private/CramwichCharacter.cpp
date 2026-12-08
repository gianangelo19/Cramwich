#include "CramwichCharacter.h"
#include "AnimationRuntime.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "CramwichAnimInstance.h"
#include "CramwichCombat.h"
#include "CramwichEnemy.h"
#include "CramwichGameInstance.h"
#include "CramwichGameMode.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	const float CapsuleHalf = 46.f;
	const float BaseWalk = 720.f;

	const TCHAR* FillingMesh(EFilling F)
	{
		switch (F)
		{
		case EFilling::Lettuce: return TEXT("/Game/Cramwich/Fillings/SM_Filling_Lettuce.SM_Filling_Lettuce");
		case EFilling::Tomato: return TEXT("/Game/Cramwich/Fillings/SM_Filling_Tomato.SM_Filling_Tomato");
		case EFilling::Cheese: return TEXT("/Game/Cramwich/Fillings/SM_Filling_Cheese.SM_Filling_Cheese");
		case EFilling::Pickle: return TEXT("/Game/Cramwich/Fillings/SM_Filling_Pickle.SM_Filling_Pickle");
		case EFilling::Ham: return TEXT("/Game/Cramwich/Fillings/SM_Filling_Ham.SM_Filling_Ham");
		default: return TEXT("/Game/Cramwich/Fillings/SM_Filling_Butter.SM_Filling_Butter");
		}
	}
}

ACramwichCharacter::ACramwichCharacter()
{
	PrimaryActorTick.bCanEverTick = true;
	GetCapsuleComponent()->InitCapsuleSize(40.f, CapsuleHalf);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);

	bUseControllerRotationYaw = false;
	bUseControllerRotationPitch = false;
	bUseControllerRotationRoll = false;

	UCharacterMovementComponent* M = GetCharacterMovement();
	M->bOrientRotationToMovement = true;
	M->RotationRate = FRotator(0, 1080, 0);
	M->MaxWalkSpeed = BaseWalk;
	M->MaxAcceleration = 4200.f;
	M->BrakingDecelerationWalking = 3800.f;
	M->GroundFriction = 9.f;
	M->JumpZVelocity = 1020.f;
	M->GravityScale = 2.3f;
	M->AirControl = 0.85f;
	M->AirControlBoostMultiplier = 2.f;
	M->FallingLateralFriction = 1.5f;
	M->MaxStepHeight = 40.f;
	M->SetWalkableFloorAngle(52.f);
	M->bCanWalkOffLedgesWhenCrouching = true;
	M->PerchRadiusThreshold = 20.f;
	JumpMaxCount = 1;

	GetMesh()->SetRelativeLocation(FVector(0, 0, -CapsuleHalf));
	GetMesh()->SetRelativeRotation(FRotator(0, -90, 0));
	GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetMesh()->SetRenderCustomDepth(true);
	GetMesh()->SetCustomDepthStencilValue(1);
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;

	Boom = CreateDefaultSubobject<USpringArmComponent>(TEXT("Boom"));
	Boom->SetupAttachment(RootComponent);
	Boom->TargetArmLength = CameraDist;
	Boom->bUsePawnControlRotation = true;
	Boom->bEnableCameraLag = true;
	Boom->CameraLagSpeed = 14.f;
	Boom->bEnableCameraRotationLag = false;
	Boom->ProbeSize = 14.f;
	Boom->ProbeChannel = ECC_Camera;
	Boom->SocketOffset = FVector(0, 0, 80);

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(Boom, USpringArmComponent::SocketName);
	Camera->SetFieldOfView(82.f);
	Camera->bUsePawnControlRotation = false;
	Camera->PostProcessSettings.bOverride_MotionBlurAmount = true;
	Camera->PostProcessSettings.MotionBlurAmount = 0.f;

	Bubble = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Bubble"));
	Bubble->SetupAttachment(RootComponent);
	Bubble->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Bubble->SetCastShadow(false);
	Bubble->SetVisibility(false);
}

ACramwichCombat* ACramwichCharacter::Combat() const
{
	ACramwichGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<ACramwichGameMode>() : nullptr;
	return GM ? GM->Combat : nullptr;
}

void ACramwichCharacter::BeginPlay()
{
	Super::BeginPlay();
	SpawnPoint = GetActorLocation();
	USkeletalMeshComponent* SM = GetMesh();
	if (USkeletalMesh* SK = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Cramwich/Characters/Toast/SK_Toast.SK_Toast")))
	{
		SM->SetSkeletalMesh(SK);
		// the stack bone may point along its own axis (Blender bones point down local Y): undo its rest rotation
		// so fillings lie in the mesh's own space, the way they were modelled
		const FReferenceSkeleton& Ref = SK->GetRefSkeleton();
		const int32 Bone = Ref.FindBoneIndex(TEXT("stack_base"));
		if (Bone != INDEX_NONE)
		{
			const FTransform CS = FAnimationRuntime::GetComponentSpaceTransformRefPose(Ref, Bone);
			StackBaseFix = CS.GetRotation().Inverse().Rotator();
			const float BoneScale = CS.GetScale3D().GetAbsMax();
			StackBaseInvScale = BoneScale > KINDA_SMALL_NUMBER ? 1.f / BoneScale : 1.f;
			UE_LOG(LogTemp, Display, TEXT("[Cramwich] stack_base rest scale %s"), *CS.GetScale3D().ToString());
		}
		else
		{
			UE_LOG(LogTemp, Warning, TEXT("[Cramwich] SK_Toast has no stack_base bone"));
		}
	}
	SM->SetAnimInstanceClass(UCramwichAnimInstance::StaticClass());
	Anim = Cast<UCramwichAnimInstance>(SM->GetAnimInstance());
	if (Anim)
	{
		Anim->SetupClips(TEXT("Toast"));
	}
	if (UMaterialInterface* OM = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Cramwich/Materials/M_Overlay.M_Overlay")))
	{
		Overlay = UMaterialInstanceDynamic::Create(OM, this);
		Overlay->SetVectorParameterValue(TEXT("FlashColor"), FLinearColor(1.f, 0.15f, 0.1f));
		Overlay->SetVectorParameterValue(TEXT("RimColor"), FLinearColor(1.f, 0.85f, 0.3f));
		Overlay->SetScalarParameterValue(TEXT("Rim"), 0.f);
		SM->SetOverlayMaterial(Overlay);
	}
	if (UStaticMesh* BM = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Cramwich/Props/Meshes/SM_Bubble.SM_Bubble")))
	{
		Bubble->SetStaticMesh(BM);
		if (UMaterialInterface* Glass = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Cramwich/Materials/M_PixelGlass.M_PixelGlass")))
		{
			UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Glass, this);
			MID->SetVectorParameterValue(TEXT("Tint"), FLinearColor(1.f, 0.82f, 0.25f));
			MID->SetScalarParameterValue(TEXT("Opacity"), 0.22f);
			MID->SetScalarParameterValue(TEXT("Emissive"), 0.8f);
			for (int32 i = 0; i < FMath::Max(1, Bubble->GetNumMaterials()); ++i)
			{
				Bubble->SetMaterial(i, MID);
			}
		}
	}
	if (UCramwichGameInstance* GI = UCramwichGameInstance::Get(this))
	{
		if (UCramwichSave* S = GI->GetSave())
		{
			SetSensitivity(S->MouseSensitivity, S->bInvertY);
		}
	}
	RecomputeStats();
	HP = Stats.MaxHP;
}

// ------------------------------------------------------------------------------------------------ input

void ACramwichCharacter::AddLook(float Yaw, float Pitch)
{
	if (bDead)
	{
		return;
	}
	if (AController* C = GetController())
	{
		FRotator R = C->GetControlRotation();
		R.Yaw = FRotator::NormalizeAxis(R.Yaw + Yaw * Sensitivity);
		R.Pitch = FMath::Clamp(FRotator::NormalizeAxis(R.Pitch + Pitch * Sensitivity * (bInvertY ? -1.f : 1.f)), -72.f, 20.f);
		R.Roll = 0.f;
		C->SetControlRotation(R);
	}
}

void ACramwichCharacter::JumpPressed()
{
	bJumpHeld = true;
	if (bDead)
	{
		return;
	}
	if (CanJump())
	{
		const bool bAir = GetCharacterMovement()->IsFalling();
		Jump();
		SquashVel -= 7.f;
		if (UCramwichGameInstance* GI = UCramwichGameInstance::Get(this))
		{
			GI->PlaySfx(TEXT("SFX_Jump"), bAir ? 0.5f : 0.4f, 0.08f);
		}
		if (bAir && Combat())
		{
			// air jump puff
			Combat()->Ring(GetActorLocation() - FVector(0, 0, CapsuleHalf), 20.f, 120.f, 0.3f, FLinearColor(1.f, 1.f, 1.f));
		}
	}
}

void ACramwichCharacter::JumpReleased()
{
	bJumpHeld = false;
	StopJumping();
}

void ACramwichCharacter::SlidePressed()
{
	if (bDead || DashLeft > 0.f)
	{
		return;
	}
	FVector Dir = GetCharacterMovement()->GetCurrentAcceleration().GetSafeNormal2D();
	if (Dir.IsNearlyZero())
	{
		Dir = GetActorForwardVector().GetSafeNormal2D();
	}
	DashDir = Dir;
	DashActive = 0.26f;
	DashCooldown = FMath::Max(0.6f, (2.0f - 0.22f * FillingLevel[(int32)EFilling::Butter]) * Stats.CooldownMult);
	DashLeft = DashCooldown;
	DashHit.Reset();
	IFrames = FMath::Max(IFrames, 0.3f);
	SquashVel += 6.f;
	if (UCramwichGameInstance* GI = UCramwichGameInstance::Get(this))
	{
		GI->PlaySfx(TEXT("SFX_Dash"), 0.5f, 0.08f);
	}
	if (Combat())
	{
		Combat()->Burst(GetActorLocation() - FVector(0, 0, CapsuleHalf - 10), FLinearColor(1.f, 1.f, 1.f), 6, 260.f, 0.6f);
	}
}

// ------------------------------------------------------------------------------------------------ build

void ACramwichCharacter::RecomputeStats()
{
	const float* V = CondimentValue;
	const int32* L = CondimentLevel;
	FPlayerStats S;
	S.MaxHP = 100.f + V[(int32)ECondiment::Cookie] + 15.f * FillingLevel[(int32)EFilling::Ham];
	S.Regen = V[(int32)ECondiment::Grapes];
	S.Armor = FMath::Min(0.6f, V[(int32)ECondiment::IceCube]);
	S.MoveSpeedMult = 1.f + V[(int32)ECondiment::Juice] + 0.06f * FillingLevel[(int32)EFilling::Butter];
	S.DamageMult = 1.f + V[(int32)ECondiment::Ketchup];
	S.CooldownMult = 1.f / (1.f + V[(int32)ECondiment::HotSauce]);
	S.AreaMult = 1.f + V[(int32)ECondiment::Mustard];
	S.ExtraProjectiles = L[(int32)ECondiment::Milk];
	S.PickupRadius = 320.f * (1.f + V[(int32)ECondiment::Chopsticks]);
	S.XPMult = 1.f + V[(int32)ECondiment::Egg];
	S.Luck = V[(int32)ECondiment::GoldCap];
	S.CritChance = 0.05f + V[(int32)ECondiment::Cheddar];
	S.CritMult = 1.75f + 0.1f * L[(int32)ECondiment::Cheddar];
	S.ExtraJumps = L[(int32)ECondiment::Jello];
	S.ProjectileSpeedMult = 1.f + V[(int32)ECondiment::Carrot];
	S.DurationMult = 1.f + V[(int32)ECondiment::Carrot];
	S.TipBonus = Stats.TipBonus; // from the Deli Counter, kept across recomputes
	Stats = S;
	JumpMaxCount = 1 + Stats.ExtraJumps;
	HP = FMath::Min(HP, Stats.MaxHP);
	ShieldMax = HasFilling(EFilling::Cheese) ? (FillingLevel[(int32)EFilling::Cheese] >= 4 ? 2 : 1) : 0;
}

void ACramwichCharacter::ApplyOffer(const FUpgradeOffer& O)
{
	const float RM = Cramwich::RarityMult(O.Rarity);
	switch (O.Kind)
	{
	case EUpgradeKind::Toothpick:
		ToothpickLevel = FMath::Min(ToothpickLevel + 1, Cramwich::ToothpickInfo().MaxLevel);
		ToothpickBonus += 0.08f * RM;
		break;
	case EUpgradeKind::Filling:
	{
		const int32 F = O.Index;
		if (FillingLevel[F] > 0)
		{
			FillingBonus[F] += 0.15f * RM;
		}
		FillingLevel[F] = FMath::Min(FillingLevel[F] + 1, Cramwich::FillingInfo((EFilling)F).MaxLevel);
		AddLayer((EFilling)F);
		if ((EFilling)F == EFilling::Ham)
		{
			HP += 15.f;
		}
		if ((EFilling)F == EFilling::Cheese)
		{
			ShieldCharges = FMath::Max(ShieldCharges, 1.f);
		}
		break;
	}
	case EUpgradeKind::Condiment:
	{
		const ECondiment C = (ECondiment)O.Index;
		CondimentLevel[O.Index] = FMath::Min(CondimentLevel[O.Index] + 1, Cramwich::CondimentInfo(C).MaxLevel);
		const float Step = Cramwich::CondimentStep(C);
		// counts (jumps, projectiles) do not scale with rarity
		CondimentValue[O.Index] += (C == ECondiment::Jello || C == ECondiment::Milk) ? Step : Step * RM;
		if (C == ECondiment::Cookie)
		{
			HP += Step * RM;
		}
		break;
	}
	}
	RecomputeStats();
	HP = FMath::Min(HP, Stats.MaxHP);
}

void ACramwichCharacter::AddLayer(EFilling F)
{
	UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, FillingMesh(F));
	if (!M)
	{
		return;
	}
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
	C->SetStaticMesh(M);
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetRenderCustomDepth(true);
	C->SetCustomDepthStencilValue(1);
	C->SetCastShadow(true);
	const float Jitter = FMath::FRandRange(-5.f, 5.f);
	float BaseScale = 1.f;
	if (StackLayers.Num() == 0)
	{
		// the first filling sits on the bottom slice's stack bone (minus the bone's rest rotation and scale)
		C->SetupAttachment(GetMesh(), TEXT("stack_base"));
		C->SetRelativeLocation(FVector::ZeroVector);
		C->SetRelativeRotation(StackBaseFix + FRotator(0, Jitter, 0));
		BaseScale = StackBaseInvScale;
	}
	else
	{
		// every later one sits where the filling below has its Top socket. Only the socket position is used:
		// Blender empties export with a ~100x scale and a rotation of their own, which would compound up the stack
		UStaticMeshComponent* Below = StackLayers.Last();
		const UStaticMeshSocket* BelowTop = Below->GetStaticMesh() ? Below->GetStaticMesh()->FindSocket(TEXT("Top")) : nullptr;
		C->SetupAttachment(Below);
		C->SetRelativeLocation(BelowTop ? BelowTop->RelativeLocation : FVector(0, 0, LayerThick.Last()));
		C->SetRelativeRotation(FRotator(0, Jitter, 0));
	}
	// starts small and pops in (never near zero: the layers above inherit this scale)
	C->SetRelativeScale3D(FVector(BaseScale * 0.35f));
	LayerBaseScale.Add(BaseScale);
	C->RegisterComponent();
	StackLayers.Add(C);
	LayerPop.Add(0.f);
	const UStaticMeshSocket* Top = M->FindSocket(TEXT("Top"));
	LayerThick.Add(Top ? Top->RelativeLocation.Z : 3.f);
	StackOrder.Add(F);
	StackHeightTarget = 0.f;
	for (float T : LayerThick)
	{
		StackHeightTarget += T;
	}
	StackVel += 120.f;
	SquashVel += 9.f;
}

void ACramwichCharacter::GainXP(float Amount)
{
	if (bDead)
	{
		return;
	}
	XP += Amount * Stats.XPMult;
	while (XP >= XPToNext)
	{
		XP -= XPToNext;
		++Level;
		++PendingLevelUps;
		XPToNext = FMath::RoundToFloat(4.f + Level * 4.f + FMath::Pow((float)Level, 1.55f));
	}
}

void ACramwichCharacter::AddTips(int32 N)
{
	Tips += N + Stats.TipBonus;
	if (UCramwichGameInstance* GI = UCramwichGameInstance::Get(this))
	{
		GI->PlaySfx(TEXT("SFX_Coin"), 0.5f, 0.1f);
	}
}

void ACramwichCharacter::Heal(float Amount)
{
	if (bDead)
	{
		return;
	}
	HP = FMath::Min(Stats.MaxHP, HP + Amount);
	if (Combat() && Amount >= 5.f)
	{
		Combat()->Burst(GetAimPoint(), FLinearColor(0.4f, 1.f, 0.4f), 10, 260.f, 0.6f, true, -0.2f);
	}
	if (Amount >= 5.f)
	{
		if (UCramwichGameInstance* GI = UCramwichGameInstance::Get(this)) GI->PlaySfx(TEXT("SFX_Heal"), 0.6f);
	}
}

float ACramwichCharacter::GetShieldRechargeFrac() const
{
	if (ShieldMax <= 0)
	{
		return 0.f;
	}
	return ShieldCharges >= ShieldMax ? 1.f : FMath::Frac(ShieldCharges);
}

bool ACramwichCharacter::ApplyDamage(float Amount, const FVector& From)
{
	if (bDead || IFrames > 0.f)
	{
		return false;
	}
	FVector Away = GetActorLocation() - From;
	Away.Z = 0.f;
	Away = Away.GetSafeNormal();
	if (ShieldCharges >= 1.f)
	{
		ShieldCharges -= 1.f;
		IFrames = 0.7f;
		if (ACramwichCombat* C = Combat())
		{
			C->Ring(GetAimPoint(), 60.f, 260.f, 0.35f, FLinearColor(1.f, 0.85f, 0.2f));
			C->Burst(GetAimPoint(), FLinearColor(1.f, 0.85f, 0.25f), 14, 500.f, 0.7f, true, 0.5f);
			const int32 CL = FillingLevel[(int32)EFilling::Cheese];
			if (CL >= 3)
			{
				C->DamageArea(GetActorLocation(), 300.f * Stats.AreaMult, (25.f + 8.f * CL) * (1.f + FillingBonus[(int32)EFilling::Cheese]),
					EDamageSource::Cheese, 1200.f);
			}
		}
		if (UCramwichGameInstance* GI = UCramwichGameInstance::Get(this)) GI->PlaySfx(TEXT("SFX_Shield"), 0.8f);
		return false;
	}
	const float Dmg = Amount * (1.f - Stats.Armor);
	HP -= Dmg;
	HurtFlash = 1.f;
	IFrames = 0.55f;
	AddShake(7.f);
	LaunchCharacter(Away * 520.f + FVector(0, 0, 260.f), true, false);
	if (ACramwichCombat* C = Combat())
	{
		C->AddDamageNumber(GetAimPoint() + FVector(0, 0, 60), Dmg, false, true);
		C->Burst(GetAimPoint(), FLinearColor(0.9f, 0.7f, 0.4f), 6, 300.f, 0.6f);
	}
	if (UCramwichGameInstance* GI = UCramwichGameInstance::Get(this)) GI->PlaySfx(TEXT("SFX_Hurt"), 0.8f, 0.05f, 0.1f);
	if (HP <= 0.f)
	{
		HP = 0.f;
		bDead = true;
		DeathTime = 0.f;
		GetCharacterMovement()->DisableMovement();
		Bubble->SetVisibility(false);
		if (Anim) Anim->PlayOneShot(ECramwichClip::Death, 1.f);
		if (ACramwichCombat* C = Combat())
		{
			C->SetOrbiters({});
			C->Burst(GetAimPoint(), FLinearColor(0.95f, 0.75f, 0.45f), 30, 600.f, 1.f);
		}
		if (UCramwichGameInstance* GI = UCramwichGameInstance::Get(this)) GI->PlaySfx(TEXT("SFX_Death"), 1.f, 0.f, 0.f);
		if (ACramwichGameMode* GM = GetWorld()->GetAuthGameMode<ACramwichGameMode>())
		{
			GM->OnPlayerDied();
		}
	}
	else if (Anim && !Anim->IsPlayingOneShot())
	{
		Anim->PlayOneShot(ECramwichClip::Hit, 1.5f);
	}
	return true;
}

void ACramwichCharacter::ResetForMenu()
{
	for (UStaticMeshComponent* C : StackLayers)
	{
		if (C) C->DestroyComponent();
	}
	StackLayers.Reset();
	LayerPop.Reset();
	LayerThick.Reset();
	LayerBaseScale.Reset();
	StackOrder.Reset();
	StackHeight = StackHeightTarget = StackVel = 0.f;
	FMemory::Memzero(FillingLevel, sizeof(FillingLevel));
	FMemory::Memzero(FillingBonus, sizeof(FillingBonus));
	FMemory::Memzero(CondimentLevel, sizeof(CondimentLevel));
	FMemory::Memzero(CondimentValue, sizeof(CondimentValue));
	Stats = FPlayerStats();
	ToothpickLevel = 1;
	ToothpickBonus = ShopDamageBonus = 0.f;
	Level = 1;
	XP = 0.f;
	XPToNext = 8.f;
	Tips = 0;
	Rerolls = 2;
	PendingLevelUps = 0;
	ShieldCharges = 0.f;
	bDead = false;
	RecomputeStats();
	HP = Stats.MaxHP;
}

float ACramwichCharacter::GetSlashReach() const
{
	return 230.f * (ToothpickLevel >= 3 ? 1.25f : 1.f) * Stats.AreaMult;
}

float ACramwichCharacter::GetLeafRadius() const
{
	return (150.f + 12.f * FillingLevel[(int32)EFilling::Lettuce]) * Stats.AreaMult;
}

// ------------------------------------------------------------------------------------------------ tick

void ACramwichCharacter::Tick(float Dt)
{
	Super::Tick(Dt);
	ACramwichGameMode* GM = GetWorld()->GetAuthGameMode<ACramwichGameMode>();
	const bool bPlaying = GM && GM->IsPlaying();
	if (bDead)
	{
		DeathTime += Dt;
	}
	if (bPlaying && !bDead)
	{
		TickMovement(Dt);
		TickWeapons(Dt);
	}
	else if (!bDead)
	{
		GetCharacterMovement()->MaxWalkSpeed = 0.f;
	}
	TickVisuals(Dt);
}

void ACramwichCharacter::TickMovement(float Dt)
{
	UCharacterMovementComponent* M = GetCharacterMovement();
	IFrames = FMath::Max(0.f, IFrames - Dt);
	DashLeft = FMath::Max(0.f, DashLeft - Dt);

	// test bot steering: kite around the arena, away from the crowd
	if (bAutoPilot)
	{
		BotTime += Dt;
		FVector Steer = FVector::ZeroVector;
		if (ACramwichCombat* C = Combat())
		{
			TArray<ACramwichEnemy*> Near;
			// the toothpick is a melee weapon now, so the bot lets the crowd come closer before it backs off
			C->QueryEnemies(GetActorLocation(), 550.f, Near);
			for (ACramwichEnemy* E : Near)
			{
				FVector Away = GetActorLocation() - E->GetActorLocation();
				Away.Z = 0.f;
				const float D = FMath::Max(Away.Size(), 50.f);
				Steer += Away / D * (550.f / D);
			}
		}
		BotTurn += Dt * FMath::FRandRange(-1.f, 1.f) * 2.f;
		BotDir = BotDir.RotateAngleAxis(BotTurn * 40.f * Dt, FVector::UpVector);
		FVector Home = FVector(0, 400, 0) - GetActorLocation();
		Home.Z = 0.f;
		if (Home.Size() > 1800.f)
		{
			Steer += Home.GetSafeNormal() * 1.5f;
		}
		Steer += BotDir * 0.8f;
		const FVector Want = Steer.GetSafeNormal2D();
		const FRotator CamYaw(0, GetControlRotation().Yaw, 0);
		const FVector Local = CamYaw.UnrotateVector(Want);
		MoveInput = FVector2D(Local.Y, Local.X);
		// slowly turn the camera toward where we run, so screenshots look like play
		if (AController* Ctl = GetController())
		{
			FRotator R = Ctl->GetControlRotation();
			R.Yaw = FMath::FixedTurn(R.Yaw, Want.Rotation().Yaw, 35.f * Dt);
			R.Pitch = FMath::FInterpTo(FRotator::NormalizeAxis(R.Pitch), -16.f, Dt, 2.f);
			Ctl->SetControlRotation(R);
		}
		if (FMath::FRand() < Dt * 0.35f && !M->IsFalling())
		{
			JumpPressed();
			JumpReleased();
		}
		if (Steer.Size() > 3.f && DashLeft <= 0.f)
		{
			SlidePressed();
		}
	}

	// movement relative to the camera
	const FRotator Yaw(0.f, GetControlRotation().Yaw, 0.f);
	const FVector Fwd = FRotationMatrix(Yaw).GetUnitAxis(EAxis::X);
	const FVector Right = FRotationMatrix(Yaw).GetUnitAxis(EAxis::Y);
	FVector2D In = MoveInput;
	if (In.SizeSquared() > 1.f)
	{
		In.Normalize();
	}
	AddMovementInput(Fwd, In.Y);
	AddMovementInput(Right, In.X);

	M->MaxWalkSpeed = BaseWalk * Stats.MoveSpeedMult * ZoneSpeed;
	if (bZoneSlip)
	{
		M->GroundFriction = 0.6f;
		M->BrakingDecelerationWalking = 250.f;
		M->MaxAcceleration = 1500.f;
	}
	else
	{
		M->GroundFriction = 9.f;
		M->BrakingDecelerationWalking = 3800.f;
		M->MaxAcceleration = 4200.f;
	}

	// slide / dash
	if (DashActive > 0.f)
	{
		DashActive -= Dt;
		const float Spd = 1700.f * FMath::Max(1.f, Stats.MoveSpeedMult);
		M->Velocity.X = DashDir.X * Spd;
		M->Velocity.Y = DashDir.Y * Spd;
		if (DashActive <= 0.f)
		{
			M->Velocity.X *= 0.45f;
			M->Velocity.Y *= 0.45f;
		}
		const int32 BL = FillingLevel[(int32)EFilling::Butter];
		if (BL > 0)
		{
			if (ACramwichCombat* C = Combat())
			{
				TArray<ACramwichEnemy*> Near;
				C->QueryEnemies(GetActorLocation(), 130.f, Near);
				for (ACramwichEnemy* E : Near)
				{
					if (!DashHit.Contains(E))
					{
						DashHit.Add(E);
						C->DamageEnemy(E, (14.f + 7.f * BL) * (1.f + FillingBonus[(int32)EFilling::Butter]), EDamageSource::Butter, DashDir, 1500.f);
					}
				}
				if (FMath::FRand() < 0.6f)
				{
					C->Burst(GetActorLocation() - FVector(0, 0, CapsuleHalf - 6), FLinearColor(1.f, 0.92f, 0.5f), 1, 120.f, 0.6f, false, 0.2f);
				}
			}
		}
	}

	// lettuce glide: hold jump while falling
	bGliding = false;
	if (M->IsFalling())
	{
		if (!bWasFalling)
		{
			FallStartZ = GetActorLocation().Z;
		}
		FallStartZ = FMath::Max(FallStartZ, GetActorLocation().Z);
		FallSpeed = -M->Velocity.Z;
		if (bJumpHeld && HasFilling(EFilling::Lettuce) && M->Velocity.Z < -150.f && !CanJump())
		{
			M->Velocity.Z = FMath::Max(M->Velocity.Z, -170.f);
			bGliding = true;
		}
	}
	bWasFalling = M->IsFalling();

	// fell out of the fridge
	if (GetActorLocation().Z < -1200.f)
	{
		SetActorLocation(SpawnPoint + FVector(0, 0, 200));
		M->Velocity = FVector::ZeroVector;
		ApplyDamage(10.f, GetActorLocation());
	}

	// regen
	if (Stats.Regen > 0.f && HP < Stats.MaxHP)
	{
		RegenAcc += Stats.Regen * Dt;
		if (RegenAcc >= 1.f)
		{
			HP = FMath::Min(Stats.MaxHP, HP + FMath::FloorToFloat(RegenAcc));
			RegenAcc = FMath::Frac(RegenAcc);
		}
	}
}

void ACramwichCharacter::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);
	const float Fall = FallStartZ - GetActorLocation().Z;
	SquashVel += FMath::Clamp(FallSpeed / 140.f, 2.f, 14.f);
	if (HasFilling(EFilling::Ham) && Fall > 220.f && !bDead)
	{
		HamSlam(1.35f);
	}
	else if (Fall > 150.f && Combat())
	{
		Combat()->Burst(GetActorLocation() - FVector(0, 0, CapsuleHalf - 5), FLinearColor(0.9f, 0.95f, 1.f), 5, 220.f, 0.5f);
	}
	FallSpeed = 0.f;
}

void ACramwichCharacter::HamSlam(float Mult)
{
	ACramwichCombat* C = Combat();
	if (!C)
	{
		return;
	}
	const int32 HL = FillingLevel[(int32)EFilling::Ham];
	const float R = (270.f + 45.f * (HL - 1)) * Stats.AreaMult * Mult;
	const float Dmg = (16.f + 7.f * (HL - 1)) * (1.f + FillingBonus[(int32)EFilling::Ham]) * Mult;
	const FVector Feet = GetActorLocation() - FVector(0, 0, CapsuleHalf);
	C->DamageArea(Feet, R, Dmg, EDamageSource::Ham, 1300.f);
	C->Ring(Feet + FVector(0, 0, 8), 40.f, R, 0.45f, FLinearColor(1.f, 0.5f, 0.6f));
	C->Ring(Feet + FVector(0, 0, 4), 20.f, R * 0.7f, 0.3f, FLinearColor(1.f, 0.85f, 0.85f));
	C->Burst(Feet + FVector(0, 0, 20), FLinearColor(1.f, 0.6f, 0.65f), 14, 600.f, 0.8f);
	SquashVel += 10.f;
	AddShake(9.f * Mult);
	if (UCramwichGameInstance* GI = UCramwichGameInstance::Get(this)) GI->PlaySfx(TEXT("SFX_Slam"), 0.75f);
}

void ACramwichCharacter::TickWeapons(float Dt)
{
	ACramwichCombat* C = Combat();
	if (!C)
	{
		return;
	}
	const FVector Loc = GetActorLocation();
	const FVector Muzzle = Loc + FVector(0, 0, 30.f + StackHeight * 0.5f);
	const float CD = Stats.CooldownMult;
	const int32 Extra = Stats.ExtraProjectiles;
	AttackAnimCooldown -= Dt;
	UCramwichGameInstance* GI = UCramwichGameInstance::Get(this);

	// ---- toothpick: always equipped, a melee slash at whatever gets close
	ToothpickTimer -= Dt;
	if (ToothpickTimer <= 0.f)
	{
		const int32 TL = ToothpickLevel;
		const float Reach = GetSlashReach();
		// the nearest enemy within striking distance, roughly level with Toast
		ACramwichEnemy* T = nullptr;
		float Best = 1e12f;
		TArray<ACramwichEnemy*> Near;
		C->QueryEnemies(Loc, Reach + 160.f, Near);
		for (ACramwichEnemy* E : Near)
		{
			const float D = FVector::Dist2D(E->GetActorLocation(), Loc) - E->GetRadius();
			if (D < Reach + 40.f && D < Best && FMath::Abs(E->GetCenter().Z - Loc.Z) < 110.f + E->GetHeight() * 0.5f)
			{
				Best = D;
				T = E;
			}
		}
		if (T)
		{
			const int32 Count = 1 + (TL >= 2) + (TL >= 4) + Extra;
			const float Arc = TL >= 5 ? 360.f : 150.f;
			const float Dmg = 20.f * (TL >= 3 ? 1.2f : 1.f) * (1.f + ToothpickBonus + ShopDamageBonus);
			const float Cool = 0.75f * (TL >= 5 ? 0.8f : 1.f) * CD;
			const FVector To = T->GetActorLocation() - Loc;
			const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(To.Y, To.X));
			for (int32 i = 0; i < Count; ++i)
			{
				// back and forth, each swing a beat after the last
				C->Slash(Yaw, Arc, Reach, Dmg, (i % 2) ? -SlashSign : SlashSign, SlashGap * i);
			}
			SlashSign = -SlashSign;
			SlashFaceYaw = Yaw;
			SlashFaceTime = 0.22f + SlashGap * (Count - 1);
			ToothpickTimer = FMath::Max(Cool, SlashGap * Count + 0.05f);
			if (Anim && AttackAnimCooldown <= 0.f && GetVelocity().Size2D() < 80.f && !Anim->IsPlayingOneShot())
			{
				Anim->PlayOneShot(ECramwichClip::Attack, 2.4f);
				AttackAnimCooldown = 0.6f;
			}
		}
		else
		{
			ToothpickTimer = 0.05f;
		}
	}
	// face the swing while it lasts, then go back to facing where we run; the hand's own toothpick
	// hides while the big one is out
	if (SlashFaceTime > 0.f)
	{
		SlashFaceTime -= Dt;
		GetCharacterMovement()->bOrientRotationToMovement = false;
		FRotator R = GetActorRotation();
		R.Yaw = FMath::FixedTurn(R.Yaw, SlashFaceYaw, 1800.f * Dt);
		SetActorRotation(R);
	}
	else
	{
		GetCharacterMovement()->bOrientRotationToMovement = true;
	}
	if (Anim)
	{
		Anim->PropScale = C->IsSwinging() ? 0.001f : 1.f;
	}

	// ---- pickle chips: boomerangs
	if (const int32 PL = FillingLevel[(int32)EFilling::Pickle])
	{
		PickleTimer -= Dt;
		if (PickleTimer <= 0.f)
		{
			const int32 Count = 1 + PL / 2 + Extra;
			const float Range = 800.f * (1.f + 0.3f * ((PL) / 2)) * Stats.DurationMult;
			const float Dmg = 10.f * (1.f + FillingBonus[(int32)EFilling::Pickle]);
			ACramwichEnemy* T = C->NearestEnemy(Muzzle, Range * 1.3f);
			FVector Base = T ? (T->GetCenter() - Muzzle).GetSafeNormal2D() : GetActorForwardVector();
			for (int32 i = 0; i < Count; ++i)
			{
				const float Ang = Count <= 2 ? (i - (Count - 1) * 0.5f) * 30.f : 360.f * i / Count;
				C->FirePickle(Muzzle, Base.RotateAngleAxis(Ang, FVector::UpVector), Dmg, Range, 1500.f * Stats.ProjectileSpeedMult);
			}
			PickleTimer = 2.3f * CD;
			if (GI) GI->PlaySfx(TEXT("SFX_Boomerang"), 0.35f, 0.1f);
		}
	}

	// ---- tomato lob
	if (const int32 TL = FillingLevel[(int32)EFilling::Tomato])
	{
		TomatoTimer -= Dt;
		if (TomatoTimer <= 0.f)
		{
			TArray<ACramwichEnemy*> Near;
			C->QueryEnemies(Loc, 1500.f, Near);
			if (Near.Num() > 0)
			{
				const int32 Count = 1 + (TL - 1 + 1) / 2 + Extra;
				const float AoE = 190.f * (1.f + 0.25f * (TL / 2)) * Stats.AreaMult;
				const float Dmg = 24.f * (1.f + FillingBonus[(int32)EFilling::Tomato]);
				for (int32 i = 0; i < Count; ++i)
				{
					ACramwichEnemy* T = Near[FMath::RandRange(0, Near.Num() - 1)];
					const FVector Lead = T->GetActorLocation() + FVector(FMath::FRandRange(-60.f, 60.f), FMath::FRandRange(-60.f, 60.f), 0);
					C->LobTomato(Muzzle + FVector(0, 0, 30), Lead, Dmg, AoE, 3.f * Stats.DurationMult);
				}
				TomatoTimer = 2.6f * CD;
				if (GI) GI->PlaySfx(TEXT("SFX_Throw"), 0.4f, 0.1f);
			}
			else
			{
				TomatoTimer = 0.25f;
			}
		}
	}

	// ---- ham slam
	if (FillingLevel[(int32)EFilling::Ham] > 0)
	{
		HamTimer -= Dt;
		if (HamTimer <= 0.f)
		{
			TArray<ACramwichEnemy*> Near;
			C->QueryEnemies(Loc, 280.f * Stats.AreaMult, Near);
			if (Near.Num() > 0)
			{
				HamSlam(1.f);
				HamTimer = 3.6f * CD;
				if (Anim && !Anim->IsPlayingOneShot())
				{
					Anim->PlayOneShot(ECramwichClip::Attack, 1.8f);
				}
			}
			else
			{
				HamTimer = 0.2f;
			}
		}
	}

	// ---- cheese shield recharge
	if (ShieldMax > 0 && ShieldCharges < ShieldMax)
	{
		const float Recharge = FMath::Max(2.5f, (9.f - FillingLevel[(int32)EFilling::Cheese]) * CD);
		ShieldCharges = FMath::Min((float)ShieldMax, ShieldCharges + Dt / Recharge);
	}

	// ---- lettuce blades
	const int32 LL = FillingLevel[(int32)EFilling::Lettuce];
	if (LL > 0)
	{
		const int32 N = LL + 1 + Extra;
		const float R = GetLeafRadius();
		LeafAngle = FMath::Fmod(LeafAngle + Dt * 210.f / FMath::Sqrt(CD), 360.f);
		const FVector Center = Loc + FVector(0, 0, -10.f);
		TArray<FCwOrbiter> Orbs;
		TArray<FVector> Pts;
		for (int32 i = 0; i < N; ++i)
		{
			const float A = LeafAngle + 360.f * i / N;
			const FVector P = Center + FVector(FMath::Cos(FMath::DegreesToRadians(A)), FMath::Sin(FMath::DegreesToRadians(A)), 0.f) * R
				+ FVector(0, 0, FMath::Sin(FMath::DegreesToRadians(A * 2.f)) * 12.f);
			Pts.Add(P);
			Orbs.Add({ P, A + 90.f, 0.42f + 0.03f * LL });
		}
		C->SetOrbiters(Orbs);
		TArray<ACramwichEnemy*> Near;
		C->QueryEnemies(Center, R + 160.f, Near);
		const float Now = GetWorld()->GetTimeSeconds();
		const float Dmg = (7.f + 2.5f * LL) * (1.f + FillingBonus[(int32)EFilling::Lettuce]);
		for (ACramwichEnemy* E : Near)
		{
			float* Last = LeafHits.Find(E);
			if (Last && Now - *Last < 0.45f)
			{
				continue;
			}
			const FVector EC = E->GetActorLocation() + FVector(0, 0, FMath::Min(E->GetHeight() * 0.4f, 60.f));
			for (const FVector& P : Pts)
			{
				if (FVector::Dist(P, EC) < 55.f + E->GetRadius() && FMath::Abs(P.Z - EC.Z) < E->GetHeight())
				{
					LeafHits.Add(E, Now);
					C->DamageEnemy(E, Dmg, EDamageSource::Lettuce, (EC - Center).GetSafeNormal2D(), 500.f);
					break;
				}
			}
		}
		if (LeafHits.Num() > 300)
		{
			for (auto It = LeafHits.CreateIterator(); It; ++It)
			{
				if (!It.Key().IsValid() || Now - It.Value() > 1.f) It.RemoveCurrent();
			}
		}
	}
}

void ACramwichCharacter::TickVisuals(float Dt)
{
	// stack height and squash are springs: step them in small fixed slices so a long frame (loading, a hitch)
	// can never make them explode
	for (float Left = FMath::Min(Dt, 0.25f); Left > 0.f; Left -= 1.f / 120.f)
	{
		const float H = FMath::Min(Left, 1.f / 120.f);
		StackVel += (StackHeightTarget - StackHeight) * 160.f * H;
		StackVel *= FMath::Exp(-11.f * H);
		StackHeight += StackVel * H;
		SquashVel += -Squash * 260.f * H;
		SquashVel *= FMath::Exp(-9.f * H);
		Squash = FMath::Clamp(Squash + SquashVel * H, -0.35f, 0.45f);
	}
	StackHeight = FMath::Clamp(StackHeight, 0.f, StackHeightTarget * 1.6f + 20.f);
	if (Anim)
	{
		Anim->StackHeight = FMath::Max(0.f, StackHeight);
		if (!bDead)
		{
			const float Spd = GetCharacterMovement()->IsFalling() ? 0.f : GetVelocity().Size2D();
			Anim->SetLocomotion(Spd, BaseWalk * 0.9f);
		}
	}
	for (int32 i = 0; i < StackLayers.Num(); ++i)
	{
		if (LayerPop[i] < 1.f)
		{
			LayerPop[i] = FMath::Min(1.f, LayerPop[i] + Dt * 3.5f);
			const float T = LayerPop[i];
			const float S = 1.f + FMath::Sin(T * PI) * 0.35f * (1.f - T) + (T < 0.25f ? (T / 0.25f - 1.f) : 0.f);
			StackLayers[i]->SetRelativeScale3D(FVector(LayerBaseScale[i] * FMath::Max(S, 0.35f)));
		}
	}

	// squash and stretch
	const float SQ = Squash * 0.55f;
	GetMesh()->SetRelativeScale3D(FVector(1.f + SQ * 0.5f, 1.f + SQ * 0.5f, 1.f - SQ));

	// hit flash, dash glow, shield bubble
	HurtFlash = FMath::Max(0.f, HurtFlash - Dt * 4.f);
	if (Overlay)
	{
		const bool bBlink = IFrames > 0.f && HurtFlash <= 0.f && FMath::Frac(GetWorld()->GetTimeSeconds() * 12.f) < 0.5f;
		Overlay->SetScalarParameterValue(TEXT("Flash"), HurtFlash * 0.9f + (bBlink ? 0.25f : 0.f));
		Overlay->SetScalarParameterValue(TEXT("Rim"), DashActive > 0.f ? 2.f : (bGliding ? 0.8f : 0.f));
	}
	const bool bShield = ShieldCharges >= 1.f && !bDead;
	Bubble->SetVisibility(bShield);
	if (bShield)
	{
		const float T = GetWorld()->GetTimeSeconds();
		const float R = (0.95f + StackHeight * 0.006f) * (1.f + 0.03f * FMath::Sin(T * 5.f));
		Bubble->SetRelativeLocation(FVector(0, 0, -CapsuleHalf * 0.4f + StackHeight * 0.5f));
		Bubble->SetRelativeScale3D(FVector(R, R, R * 0.85f));
		Bubble->SetRelativeRotation(FRotator(0, T * 40.f, 0));
	}

	// camera: pulls back as the sandwich gets taller
	const float Want = (CameraDist + StackHeight * 2.4f);
	Boom->TargetArmLength = FMath::FInterpTo(Boom->TargetArmLength, FMath::Lerp(1500.f, Want, CameraIntro), Dt, 4.f);
	Boom->SocketOffset = FVector(0, 0, 80.f + StackHeight * 0.7f);
	Shake = FMath::Max(0.f, Shake - Dt * 30.f);
	Camera->SetRelativeLocation(Shake > 0.f ? FVector(0, FMath::FRandRange(-Shake, Shake), FMath::FRandRange(-Shake, Shake)) : FVector::ZeroVector);
}
