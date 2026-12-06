#include "CramwichEnemy.h"
#include "CramwichAnimInstance.h"
#include "CramwichCharacter.h"
#include "CramwichCombat.h"
#include "CramwichGameInstance.h"
#include "CramwichGameMode.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	const float Gravity = 2400.f;
	FCollisionObjectQueryParams StaticOnly() { return FCollisionObjectQueryParams(ECC_WorldStatic); }
}

ACramwichEnemy::ACramwichEnemy()
{
	PrimaryActorTick.bCanEverTick = true;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
	Mesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Root);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetGenerateOverlapEvents(false);
	Mesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
	Mesh->bEnableUpdateRateOptimizations = true;
	Mesh->SetRelativeRotation(FRotator(0, -90, 0));
}

void ACramwichEnemy::Init(EEnemyKind InKind, float HPScale, float DamageScale, bool bInElite)
{
	Kind = InKind;
	bElite = bInElite;
	FString Char = TEXT("Pickle");
	float BaseHP = 16.f;
	switch (Kind)
	{
	case EEnemyKind::Gherkin:
		Char = TEXT("Pickle"); Scale = 0.62f; BaseHP = 6.f; Speed = 560.f; Damage = 4.f; Radius = 24.f; Height = 62.f; XPValue = 1.f;
		DisplayName = TEXT("GHERKIN");
		break;
	case EEnemyKind::Pickle:
		Char = TEXT("Pickle"); Scale = 1.f; BaseHP = 16.f; Speed = 470.f; Damage = 7.f; Radius = 36.f; Height = 100.f; XPValue = 2.f;
		DisplayName = TEXT("PICKLE");
		break;
	case EEnemyKind::SodaCan:
		Char = TEXT("SodaCan"); Scale = 1.f; BaseHP = 80.f; Speed = 250.f; Damage = 16.f; Radius = 75.f; Height = 200.f; XPValue = 6.f;
		DisplayName = TEXT("SODA CAN");
		break;
	case EEnemyKind::BurntToast:
		Char = TEXT("Toast"); Scale = 1.15f; BaseHP = 26.f; Speed = 340.f; Damage = 6.f; Radius = 36.f; Height = 98.f; XPValue = 4.f;
		DisplayName = TEXT("BURNT TOAST");
		break;
	case EEnemyKind::ClubSandwich:
		Char = TEXT("ClubSandwich"); Scale = 2.1f; BaseHP = 1400.f; Speed = 310.f; Damage = 22.f; Radius = 110.f; Height = 300.f; XPValue = 140.f;
		DisplayName = TEXT("THE CLUB");
		bBoss = true;
		break;
	}
	if (bElite)
	{
		Scale *= 1.35f;
		BaseHP *= 6.f;
		Damage *= 1.5f;
		Radius *= 1.3f;
		Height *= 1.35f;
		XPValue *= 5.f;
		Speed *= 1.05f;
		DisplayName = TEXT("ELITE ") + DisplayName;
	}
	MaxHP = HP = BaseHP * HPScale;
	Damage *= DamageScale;

	const FString MeshPath = FString::Printf(TEXT("/Game/Cramwich/Characters/%s/SK_%s.SK_%s"), *Char, *Char, *Char);
	if (USkeletalMesh* SK = LoadObject<USkeletalMesh>(nullptr, *MeshPath))
	{
		Mesh->SetSkeletalMesh(SK);
	}
	Mesh->SetAnimInstanceClass(UCramwichAnimInstance::StaticClass());
	Anim = Cast<UCramwichAnimInstance>(Mesh->GetAnimInstance());
	if (Anim)
	{
		Anim->SetupClips(Char);
	}
	Mesh->SetRelativeScale3D(FVector(0.01f));
	Mesh->SetRenderCustomDepth(true);
	Mesh->SetCustomDepthStencilValue((bElite || bBoss) ? 4 : 2);
	Mesh->SetCastShadow(Kind != EEnemyKind::Gherkin);

	if (UMaterialInterface* OM = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Cramwich/Materials/M_Overlay.M_Overlay")))
	{
		Overlay = UMaterialInstanceDynamic::Create(OM, this);
		if (Kind == EEnemyKind::BurntToast)
		{
			// burnt: a permanent dark char instead of a hit flash colour
			Overlay->SetVectorParameterValue(TEXT("RimColor"), FLinearColor(1.f, 0.35f, 0.05f));
			RimBase = 0.6f;
		}
		if (bElite)
		{
			Overlay->SetVectorParameterValue(TEXT("RimColor"), FLinearColor(1.f, 0.2f, 0.9f));
			RimBase = 1.6f;
		}
		if (bBoss)
		{
			Overlay->SetVectorParameterValue(TEXT("RimColor"), FLinearColor(1.f, 0.15f, 0.1f));
			RimBase = 1.0f;
		}
		Overlay->SetScalarParameterValue(TEXT("Rim"), RimBase);
		Mesh->SetOverlayMaterial(Overlay);
	}
	if (Kind == EEnemyKind::BurntToast)
	{
		for (int32 i = 0; i < Mesh->GetNumMaterials(); ++i)
		{
			if (UMaterialInstanceDynamic* MID = Mesh->CreateDynamicMaterialInstance(i))
			{
				MID->SetVectorParameterValue(TEXT("Tint"), FLinearColor(0.32f, 0.2f, 0.16f));
			}
		}
	}

	if (ACramwichGameMode* GM = GetWorld()->GetAuthGameMode<ACramwichGameMode>())
	{
		if (GM->Combat)
		{
			GM->Combat->RegisterEnemy(this);
			GM->Combat->Burst(GetActorLocation() + FVector(0, 0, 30), FLinearColor(0.85f, 0.95f, 1.f), bBoss ? 40 : 6, 350.f, bBoss ? 2.f : 0.8f);
		}
	}
	ThinkFrame = FMath::Rand() % 4;
	GroundZ = GetActorLocation().Z;
}

void ACramwichEnemy::EndPlay(const EEndPlayReason::Type Reason)
{
	if (UWorld* W = GetWorld())
	{
		if (ACramwichGameMode* GM = W->GetAuthGameMode<ACramwichGameMode>())
		{
			if (GM->Combat)
			{
				GM->Combat->UnregisterEnemy(this);
			}
		}
	}
	Super::EndPlay(Reason);
}

void ACramwichEnemy::ApplySlow(float Fraction, float Seconds)
{
	SlowFrac = FMath::Max(SlowFrac, Fraction);
	SlowTime = FMath::Max(SlowTime, Seconds);
}

bool ACramwichEnemy::TakeHit(float Amount, const FVector& KnockDir, float Knock)
{
	if (bDead)
	{
		return false;
	}
	HP -= Amount;
	Flash = 1.f;
	const float KnockScale = bBoss ? 0.05f : (Kind == EEnemyKind::SodaCan ? 0.35f : 1.f) / (bElite ? 2.5f : 1.f);
	Knockback += KnockDir * Knock * KnockScale;
	if (HP <= 0.f)
	{
		Die();
		return true;
	}
	if (Anim && !bBoss && Amount > MaxHP * 0.15f && !Anim->IsPlayingOneShot())
	{
		Anim->PlayOneShot(ECramwichClip::Hit, 1.4f);
	}
	return false;
}

void ACramwichEnemy::Die()
{
	bDead = true;
	DeadTime = 0.f;
	if (Anim)
	{
		Anim->PlayOneShot(ECramwichClip::Death, bBoss ? 0.7f : 1.3f);
	}
	Mesh->SetRenderCustomDepth(false);
	if (ACramwichGameMode* GM = GetWorld()->GetAuthGameMode<ACramwichGameMode>())
	{
		if (GM->Combat)
		{
			GM->Combat->UnregisterEnemy(this);
			FLinearColor C = FLinearColor(0.35f, 0.7f, 0.2f);
			if (Kind == EEnemyKind::SodaCan) C = FLinearColor(0.3f, 0.45f, 0.9f);
			if (Kind == EEnemyKind::BurntToast) C = FLinearColor(0.25f, 0.15f, 0.1f);
			if (Kind == EEnemyKind::ClubSandwich) C = FLinearColor(0.9f, 0.7f, 0.4f);
			GM->Combat->Burst(GetCenter(), C, bBoss ? 60 : (bElite ? 24 : 10), bBoss ? 900.f : 520.f, Scale * 0.9f);
			GM->Combat->Burst(GetCenter(), FLinearColor(1.f, 0.9f, 0.5f), bElite || bBoss ? 16 : 4, 400.f, 0.6f, true, 0.3f);
		}
	}
	if (UCramwichGameInstance* GI = UCramwichGameInstance::Get(this))
	{
		GI->PlaySfx(TEXT("SFX_EnemyDie"), bBoss ? 1.f : 0.45f, 0.15f, 0.05f);
	}
}

void ACramwichEnemy::Tick(float Dt)
{
	Super::Tick(Dt);
	ACramwichGameMode* GM = GetWorld()->GetAuthGameMode<ACramwichGameMode>();
	const bool bPlaying = GM && GM->IsPlaying();
	SpawnTime += Dt;
	const float Pop = FMath::Clamp(SpawnTime / 0.3f, 0.f, 1.f);
	const float PopScale = Pop < 1.f ? FMath::Sin(Pop * PI * 0.5f) * (1.f + 0.15f * FMath::Sin(Pop * PI)) : 1.f;

	if (bDead)
	{
		DeadTime += Dt;
		if (DeadTime > 0.9f)
		{
			AddActorWorldOffset(FVector(0, 0, -140.f * Dt));
		}
		if (DeadTime > 1.9f)
		{
			Destroy();
		}
		return;
	}
	if (Flash > 0.f || RimBase > 0.f)
	{
		Flash = FMath::Max(0.f, Flash - Dt * 7.f);
		if (Overlay)
		{
			Overlay->SetScalarParameterValue(TEXT("Flash"), Flash * 0.85f);
		}
	}
	Mesh->SetRelativeScale3D(FVector(Scale * FMath::Max(PopScale, 0.01f)));
	if (!bPlaying)
	{
		if (Anim) Anim->SetLocomotion(0.f, Speed);
		return;
	}
	Think(Dt);
	Move(Dt);
}

void ACramwichEnemy::Think(float Dt)
{
	ACramwichCharacter* P = Cast<ACramwichCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!P || P->IsDead())
	{
		return;
	}
	AttackCooldown -= Dt;
	const FVector PL = P->GetActorLocation();
	const FVector L = GetActorLocation();
	const float D2 = FVector::Dist2D(PL, L);
	const float DZ = FMath::Abs(PL.Z - 45.f - L.Z);
	const float Reach = Radius + 45.f + (bBoss ? 60.f : 15.f);

	if (AttackWindup >= 0.f)
	{
		AttackWindup -= Dt;
		if (AttackWindup < 0.f && D2 < Reach * 1.35f && DZ < Height + 60.f)
		{
			P->ApplyDamage(Damage, L);
		}
	}
	else if (D2 < Reach && DZ < Height + 40.f && AttackCooldown <= 0.f)
	{
		AttackCooldown = bBoss ? 1.4f : 1.1f;
		AttackWindup = bBoss ? 0.45f : 0.22f;
		if (Anim) Anim->PlayOneShot(ECramwichClip::Attack, bBoss ? 1.f : 1.5f);
	}

	ACramwichCombat* Combat = GetWorld()->GetAuthGameMode<ACramwichGameMode>()->Combat;
	if (Kind == EEnemyKind::BurntToast && Combat)
	{
		RangedCooldown -= Dt;
		if (RangedCooldown <= 0.f && D2 < 1600.f)
		{
			RangedCooldown = FMath::FRandRange(2.2f, 3.2f);
			const FVector From = GetCenter() + FVector(0, 0, 30);
			const FVector Aim = P->GetAimPoint() + P->GetVelocity() * 0.25f;
			Combat->FireEnemyPick(From, Aim - From, Damage * 1.4f, 1300.f);
			if (Anim) Anim->PlayOneShot(ECramwichClip::Attack, 1.6f);
			if (UCramwichGameInstance* GI = UCramwichGameInstance::Get(this)) GI->PlaySfx(TEXT("SFX_Throw"), 0.3f);
		}
	}
	if (bBoss && Combat)
	{
		BossTimer -= Dt;
		if (DashTime > 0.f)
		{
			DashTime -= Dt;
		}
		else if (BossTimer <= 0.f)
		{
			if (FMath::RandBool())
			{
				// charge
				DashDir = (PL - L).GetSafeNormal2D();
				DashTime = 0.9f;
				Combat->Ring(L + FVector(0, 0, 10), 50.f, 400.f, 0.4f, FLinearColor(1.f, 0.3f, 0.1f));
				if (UCramwichGameInstance* GI = UCramwichGameInstance::Get(this)) GI->PlaySfx(TEXT("SFX_Dash"), 0.8f);
			}
			else
			{
				// toothpick volley in a ring
				const int32 N = 14;
				for (int32 i = 0; i < N; ++i)
				{
					const FVector Dir = FVector(1, 0, 0).RotateAngleAxis(360.f * i / N + BossTimer * 10.f, FVector::UpVector);
					Combat->FireEnemyPick(GetCenter(), Dir, Damage * 0.6f, 900.f);
				}
				if (Anim) Anim->PlayOneShot(ECramwichClip::Attack, 0.9f);
				if (UCramwichGameInstance* GI = UCramwichGameInstance::Get(this)) GI->PlaySfx(TEXT("SFX_Boomerang"), 0.8f);
			}
			BossTimer = FMath::FRandRange(3.5f, 5.5f);
		}
	}
}

void ACramwichEnemy::Move(float Dt)
{
	ACramwichCharacter* P = Cast<ACramwichCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	ACramwichCombat* Combat = GetWorld()->GetAuthGameMode<ACramwichGameMode>()->Combat;
	const FVector L = GetActorLocation();
	FVector Desired = FVector::ZeroVector;
	float MoveSpeed = Speed * (SlowTime > 0.f ? 1.f - SlowFrac : 1.f);
	SlowTime -= Dt;
	if (SlowTime <= 0.f)
	{
		SlowFrac = 0.f;
	}
	if (P && !P->IsDead())
	{
		const FVector To = P->GetActorLocation() - L;
		const float D = To.Size2D();
		FVector Dir = To.GetSafeNormal2D();
		if (Kind == EEnemyKind::BurntToast)
		{
			if (D < 650.f) Dir = -Dir;
			else if (D < 1000.f) Dir = FVector::CrossProduct(Dir, FVector::UpVector) * ((GetUniqueID() & 1) ? 1.f : -1.f);
		}
		Desired = Dir * MoveSpeed;
		if (bBoss && DashTime > 0.f)
		{
			Desired = DashDir * Speed * 3.4f;
		}
	}
	// keep out of each other's way
	if (Combat && (ThinkFrame++ & 1) == 0)
	{
		TArray<ACramwichEnemy*> Near;
		Combat->NeighborsFor(this, Radius * 1.6f, Near);
		FVector Sep = FVector::ZeroVector;
		for (ACramwichEnemy* O : Near)
		{
			FVector Away = L - O->GetActorLocation();
			Away.Z = 0.f;
			const float Dd = FMath::Max(Away.Size(), 1.f);
			const float Overlap = (Radius + O->GetRadius()) * 1.15f - Dd;
			if (Overlap > 0.f)
			{
				Sep += Away / Dd * Overlap * 6.f;
			}
		}
		Desired += Sep.GetClampedToMaxSize(MoveSpeed * 1.2f);
	}
	Vel = FMath::VInterpTo(Vel, Desired, Dt, 7.f);
	Knockback *= FMath::Exp(-6.f * Dt);
	FVector Delta = (Vel + Knockback) * Dt;
	Delta.Z = 0.f;

	// horizontal sweep against the level, sliding along walls
	const float SR = FMath::Max(Radius * 0.7f, 18.f);
	const FVector Center = L + FVector(0, 0, SR + 28.f);
	FCollisionQueryParams Q(SCENE_QUERY_STAT(CwEnemy), false, this);
	if (!Delta.IsNearlyZero())
	{
		FHitResult H;
		if (GetWorld()->SweepSingleByObjectType(H, Center, Center + Delta, FQuat::Identity, StaticOnly(), FCollisionShape::MakeSphere(SR), Q))
		{
			const FVector N = FVector(H.ImpactNormal.X, H.ImpactNormal.Y, 0.f).GetSafeNormal();
			const FVector Done = Delta * H.Time;
			FVector Rest = Delta - Done;
			Rest = Rest - N * FVector::DotProduct(Rest, N);
			FHitResult H2;
			if (GetWorld()->SweepSingleByObjectType(H2, Center + Done, Center + Done + Rest, FQuat::Identity, StaticOnly(), FCollisionShape::MakeSphere(SR), Q))
			{
				Rest *= H2.Time;
			}
			Delta = Done + Rest;
			StuckTime += Dt;
		}
		else
		{
			StuckTime = FMath::Max(0.f, StuckTime - Dt);
		}
	}
	// hop over obstacles or up toward a sandwich standing on a shelf
	const bool bPlayerAbove = P && P->GetActorLocation().Z - 45.f > L.Z + 120.f && FVector::Dist2D(P->GetActorLocation(), L) < 900.f;
	if (bGrounded && (StuckTime > 0.35f || (bPlayerAbove && FMath::FRand() < Dt * 0.6f)))
	{
		VelZ = (Kind == EEnemyKind::Gherkin || Kind == EEnemyKind::Pickle) ? 1250.f : 900.f;
		bGrounded = false;
		StuckTime = 0.f;
	}
	VelZ -= Gravity * Dt;
	FVector NewL = L + Delta + FVector(0, 0, VelZ * Dt);

	// ground
	FHitResult G;
	const FVector GStart(NewL.X, NewL.Y, FMath::Max(L.Z, NewL.Z) + 55.f);
	const FVector GEnd(NewL.X, NewL.Y, NewL.Z - (bGrounded ? 60.f : 5.f));
	if (GetWorld()->LineTraceSingleByObjectType(G, GStart, GEnd, StaticOnly(), Q) && VelZ <= 0.f)
	{
		NewL.Z = G.ImpactPoint.Z;
		VelZ = 0.f;
		bGrounded = true;
	}
	else
	{
		bGrounded = false;
	}
	if (NewL.Z < -800.f)
	{
		NewL.Z = 50.f; // fell out of the world: put it back on the floor
		VelZ = 0.f;
	}
	SetActorLocation(NewL);
	const FVector Face = (P && FVector::Dist2D(P->GetActorLocation(), L) < 400.f) ? (P->GetActorLocation() - L) : Vel;
	if (Face.SizeSquared2D() > 100.f)
	{
		const FRotator Want(0.f, Face.Rotation().Yaw, 0.f);
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), Want, Dt, 10.f));
	}
	if (Anim)
	{
		Anim->SetLocomotion(Vel.Size2D() + (bGrounded ? 0.f : 200.f), Speed / Scale * 0.9f);
	}
}
