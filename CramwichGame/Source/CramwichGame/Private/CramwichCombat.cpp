#include "CramwichCombat.h"
#include "CramwichCharacter.h"
#include "CramwichEnemy.h"
#include "CramwichGameInstance.h"
#include "CramwichGameMode.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	const FString MeshDir = TEXT("/Game/Cramwich/Props/Meshes/");
	FString PropMesh(const TCHAR* Name) { return MeshDir + Name + TEXT(".") + Name; }
	int64 CellKey(int32 X, int32 Y) { return (int64(X) << 32) ^ (int64(uint32(Y))); }
	const float Gravity = 2400.f;
}

ACramwichCombat::ACramwichCombat()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

UInstancedStaticMeshComponent* ACramwichCombat::MakeISM(const TCHAR* Name, const FString& MeshPath, UMaterialInterface* Override,
	bool bShadow, int32 Stencil)
{
	UInstancedStaticMeshComponent* C = NewObject<UInstancedStaticMeshComponent>(this, Name);
	C->SetupAttachment(RootComponent);
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetCastShadow(bShadow);
	C->NumCustomDataFloats = 4;
	C->SetMobility(EComponentMobility::Movable);
	if (UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, *MeshPath))
	{
		C->SetStaticMesh(M);
	}
	if (Override)
	{
		for (int32 i = 0; i < FMath::Max(1, C->GetNumMaterials()); ++i)
		{
			C->SetMaterial(i, Override);
		}
	}
	if (Stencil > 0)
	{
		C->SetRenderCustomDepth(true);
		C->SetCustomDepthStencilValue(Stencil);
	}
	C->RegisterComponent();
	return C;
}

static ACramwichCombat* GCombatInitHack = nullptr;

ACramwichCharacter* ACramwichCombat::Player() const
{
	return Cast<ACramwichCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
}

void ACramwichCombat::Sync(UInstancedStaticMeshComponent* ISM, const TArray<FTransform>& Xf, const TArray<FLinearColor>* Colors)
{
	if (!ISM)
	{
		return;
	}
	const int32 N = Xf.Num();
	if (ISM->GetInstanceCount() != N)
	{
		ISM->ClearInstances();
		if (N > 0)
		{
			ISM->AddInstances(Xf, false, false, false);
			if (!Colors)
			{
				// new instances start with zeroed custom data, and the pixel material multiplies its colour by it:
				// without a colour list they would draw black
				static const float White[4] = { 1.f, 1.f, 1.f, 1.f };
				for (int32 i = 0; i < N; ++i)
				{
					ISM->SetCustomData(i, MakeArrayView(White, 4), i == N - 1);
				}
			}
		}
	}
	else if (N > 0)
	{
		ISM->BatchUpdateInstancesTransforms(0, Xf, false, Colors == nullptr, true);
	}
	if (Colors && N > 0)
	{
		for (int32 i = 0; i < N; ++i)
		{
			const FLinearColor& C = (*Colors)[i];
			const float D[4] = { C.R, C.G, C.B, C.A };
			ISM->SetCustomData(i, MakeArrayView(D, 4), i == N - 1);
		}
	}
}

// ------------------------------------------------------------------ enemies

void ACramwichCombat::RegisterEnemy(ACramwichEnemy* E) { Enemies.AddUnique(E); }
void ACramwichCombat::UnregisterEnemy(ACramwichEnemy* E) { Enemies.Remove(E); }

void ACramwichCombat::RebuildGrid()
{
	for (auto& KV : Grid)
	{
		KV.Value.Reset();
	}
	for (ACramwichEnemy* E : Enemies)
	{
		if (!IsValid(E) || !E->IsAlive())
		{
			continue;
		}
		const FVector L = E->GetActorLocation();
		Grid.FindOrAdd(CellKey(FMath::FloorToInt(L.X / CellSize), FMath::FloorToInt(L.Y / CellSize))).Add(E);
	}
}

void ACramwichCombat::QueryEnemies(const FVector& C, float R, TArray<ACramwichEnemy*>& Out) const
{
	Out.Reset();
	const int32 X0 = FMath::FloorToInt((C.X - R - 150.f) / CellSize), X1 = FMath::FloorToInt((C.X + R + 150.f) / CellSize);
	const int32 Y0 = FMath::FloorToInt((C.Y - R - 150.f) / CellSize), Y1 = FMath::FloorToInt((C.Y + R + 150.f) / CellSize);
	for (int32 X = X0; X <= X1; ++X)
	{
		for (int32 Y = Y0; Y <= Y1; ++Y)
		{
			if (const TArray<ACramwichEnemy*>* Cell = Grid.Find(CellKey(X, Y)))
			{
				for (ACramwichEnemy* E : *Cell)
				{
					if (!IsValid(E) || !E->IsAlive())
					{
						continue;
					}
					const FVector EC = E->GetCenter();
					const float RR = R + E->GetRadius();
					if (FVector::DistSquared2D(EC, C) <= RR * RR && FMath::Abs(EC.Z - C.Z) < R + E->GetHeight())
					{
						Out.Add(E);
					}
				}
			}
		}
	}
}

void ACramwichCombat::NeighborsFor(const ACramwichEnemy* Self, float R, TArray<ACramwichEnemy*>& Out) const
{
	Out.Reset();
	const FVector C = Self->GetActorLocation();
	const int32 CX = FMath::FloorToInt(C.X / CellSize), CY = FMath::FloorToInt(C.Y / CellSize);
	for (int32 X = CX - 1; X <= CX + 1; ++X)
	{
		for (int32 Y = CY - 1; Y <= CY + 1; ++Y)
		{
			if (const TArray<ACramwichEnemy*>* Cell = Grid.Find(CellKey(X, Y)))
			{
				for (ACramwichEnemy* E : *Cell)
				{
					if (E != Self && IsValid(E) && FVector::DistSquared2D(E->GetActorLocation(), C) < FMath::Square(R + E->GetRadius()))
					{
						Out.Add(E);
						if (Out.Num() >= 8)
						{
							return;
						}
					}
				}
			}
		}
	}
}

ACramwichEnemy* ACramwichCombat::NearestEnemy(const FVector& From, float MaxRange, const TArray<ACramwichEnemy*>* Exclude) const
{
	ACramwichEnemy* Best = nullptr;
	float BestD = MaxRange * MaxRange;
	for (ACramwichEnemy* E : Enemies)
	{
		if (!IsValid(E) || !E->IsAlive() || (Exclude && Exclude->Contains(E)))
		{
			continue;
		}
		const float D = FVector::DistSquared(E->GetCenter(), From);
		if (D < BestD)
		{
			BestD = D;
			Best = E;
		}
	}
	return Best;
}

void ACramwichCombat::DamageEnemy(ACramwichEnemy* E, float Amount, EDamageSource Source, const FVector& KnockDir, float Knock)
{
	if (!IsValid(E) || !E->IsAlive())
	{
		return;
	}
	ACramwichCharacter* P = Player();
	bool bCrit = false;
	if (P)
	{
		Amount *= P->Stats.DamageMult;
		if (FMath::FRand() < P->Stats.CritChance)
		{
			Amount *= P->Stats.CritMult;
			bCrit = true;
		}
	}
	Amount = FMath::Max(1.f, Amount);
	DamageBySource[(int32)Source] += FMath::Min(Amount, E->HP);
	AddDamageNumber(E->GetCenter() + FVector(0, 0, E->GetHeight() * 0.5f), Amount, bCrit);
	if (UCramwichGameInstance* GI = UCramwichGameInstance::Get(this))
	{
		GI->PlaySfx(TEXT("SFX_Hit"), 0.35f, 0.15f, 0.04f);
	}
	if (E->TakeHit(Amount, KnockDir, Knock))
	{
		++Kills;
		if (ACramwichGameMode* GM = GetWorld()->GetAuthGameMode<ACramwichGameMode>())
		{
			GM->OnEnemyKilled(E);
		}
	}
}

void ACramwichCombat::DamageArea(const FVector& Center, float Radius, float Amount, EDamageSource Source, float Knock)
{
	TArray<ACramwichEnemy*> Hits;
	QueryEnemies(Center, Radius, Hits);
	for (ACramwichEnemy* E : Hits)
	{
		const FVector Dir = (E->GetActorLocation() - Center).GetSafeNormal2D();
		DamageEnemy(E, Amount, Source, Dir, Knock);
	}
}

// ------------------------------------------------------------------ toothpick swings

namespace
{
	// where the blade is along its arc: out of the wind-up fast, easing into the follow-through
	float SwingEase(float T)
	{
		T = FMath::Clamp(T, 0.f, 1.f);
		return 1.f - FMath::Square(1.f - T);
	}
	const float SwingFade = 0.2f; // the crescent lingers this long after the blade stops, thinning out
}

void ACramwichCombat::Slash(float Yaw, float Arc, float Reach, float Damage, float Sign, float Delay)
{
	FCwSwing S;
	S.Yaw = Yaw;
	S.Arc = FMath::Min(Arc, 360.f);
	S.Reach = Reach;
	S.Damage = Damage;
	S.Sign = Sign >= 0.f ? 1.f : -1.f;
	S.Delay = Delay;
	S.Dur = S.Arc >= 359.f ? 0.28f : 0.16f;
	Swings.Add(S);
}

void ACramwichCombat::TickSwings(float Dt)
{
	ACramwichCharacter* P = Player();
	if (!P || P->IsDead())
	{
		Swings.Reset();
		return;
	}
	const FVector C = P->GetActorLocation();
	TArray<ACramwichEnemy*> Near;
	for (int32 i = Swings.Num() - 1; i >= 0; --i)
	{
		FCwSwing& S = Swings[i];
		if (S.Delay > 0.f)
		{
			S.Delay -= Dt;
			if (S.Delay > 0.f)
			{
				continue;
			}
		}
		if (!S.bStarted)
		{
			S.bStarted = true;
			if (UCramwichGameInstance* GI = UCramwichGameInstance::Get(this))
			{
				GI->PlaySfx(TEXT("SFX_Slash"), 0.55f, 0.1f, 0.02f);
			}
		}
		const bool bCutting = S.Age < S.Dur;
		S.Age += Dt;
		if (S.Age >= S.Dur + SwingFade)
		{
			Swings.RemoveAt(i);
			continue;
		}
		if (!bCutting)
		{
			continue;
		}
		// everything the blade has swept past so far, within reach and roughly level with Toast
		const float Start = S.Yaw - S.Sign * S.Arc * 0.5f;
		const float Swept = S.Arc * SwingEase(S.Age / S.Dur);
		QueryEnemies(C, S.Reach + 120.f, Near);
		for (ACramwichEnemy* E : Near)
		{
			if (S.Hit.Contains(E))
			{
				continue;
			}
			const FVector Rel = E->GetActorLocation() - C;
			const float Dist = Rel.Size2D();
			if (Dist - E->GetRadius() > S.Reach || FMath::Abs(E->GetCenter().Z - C.Z) > 110.f + E->GetHeight() * 0.5f)
			{
				continue;
			}
			const float EYaw = FMath::RadiansToDegrees(FMath::Atan2(Rel.Y, Rel.X));
			const float Along = FMath::Fmod(S.Sign * (EYaw - Start) + 720.f, 360.f);
			const float Give = FMath::RadiansToDegrees(E->GetRadius() / FMath::Max(Dist, 1.f)); // wide enemies poke into the arc
			const bool bCut = Along <= Swept + Give || (S.Arc < 359.f && Along >= 360.f - Give) || Dist < E->GetRadius() + 60.f;
			if (!bCut)
			{
				continue;
			}
			S.Hit.Add(E);
			Burst(E->GetCenter(), FLinearColor(1.f, 0.9f, 0.65f), 4, 320.f, 0.55f, true, 0.5f);
			if (!S.bLanded)
			{
				S.bLanded = true;
				P->AddShake(2.f);
			}
			DamageEnemy(E, S.Damage, EDamageSource::Toothpick, Rel.GetSafeNormal2D(), 330.f);
		}
	}
}

// ------------------------------------------------------------------ projectiles

void ACramwichCombat::FirePickle(const FVector& From, const FVector& Dir, float Damage, float Range, float Speed)
{
	FCwProjectile P;
	P.Kind = EProjKind::PickleChip;
	P.Pos = P.Origin = From;
	P.Vel = Dir.GetSafeNormal2D() * Speed;
	P.Damage = Damage;
	P.Pierce = 999;
	P.Range = Range;
	P.Life = 6.f;
	P.Radius = 70.f;
	P.Source = EDamageSource::Pickle;
	Projectiles.Add(P);
}

void ACramwichCombat::LobTomato(const FVector& From, const FVector& Target, float Damage, float AoE, float PuddleTime)
{
	FCwProjectile P;
	P.Kind = EProjKind::Tomato;
	P.Pos = P.Origin = From;
	P.Target = Target;
	const float T = 0.75f;
	const FVector D = Target - From;
	P.Vel = FVector(D.X / T, D.Y / T, (D.Z + 0.5f * Gravity * T * T) / T);
	P.Damage = Damage;
	P.AoE = AoE;
	P.Range = PuddleTime;
	P.Life = 3.f;
	P.Radius = 30.f;
	P.Source = EDamageSource::Tomato;
	Projectiles.Add(P);
}

void ACramwichCombat::FireEnemyPick(const FVector& From, const FVector& Dir, float Damage, float Speed)
{
	FCwProjectile P;
	P.Kind = EProjKind::EnemyPick;
	P.Pos = P.Origin = From;
	P.Vel = Dir.GetSafeNormal() * Speed;
	P.Damage = Damage;
	P.Life = 3.5f;
	P.Radius = 40.f;
	Projectiles.Add(P);
}

void ACramwichCombat::Explode(const FCwProjectile& P)
{
	if (P.Kind == EProjKind::Tomato)
	{
		DamageArea(P.Pos, P.AoE, P.Damage, EDamageSource::Tomato, 250.f);
		Burst(P.Pos + FVector(0, 0, 20), FLinearColor(0.9f, 0.1f, 0.05f), 14, 500.f, 1.2f);
		Ring(P.Pos + FVector(0, 0, 10), P.AoE * 0.3f, P.AoE, 0.35f, FLinearColor(1.f, 0.25f, 0.1f));
		FCwPuddle Pd;
		Pd.Pos = P.Pos;
		Pd.Radius = P.AoE * 0.85f;
		Pd.Life = P.Range;
		Pd.Dps = P.Damage * 0.4f;
		Pd.Tick = 0.f;
		Pd.Yaw = FMath::FRand() * 360.f;
		Puddles.Add(Pd);
		if (UCramwichGameInstance* GI = UCramwichGameInstance::Get(this))
		{
			GI->PlaySfx(TEXT("SFX_Splat"), 0.6f);
		}
	}
}

void ACramwichCombat::TickProjectiles(float Dt)
{
	ACramwichCharacter* P = Player();
	const FVector PlayerPos = P ? P->GetAimPoint() : FVector::ZeroVector;
	TArray<ACramwichEnemy*> Hits;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(CwProj), false);
	if (P)
	{
		Q.AddIgnoredActor(P);
	}
	for (int32 i = Projectiles.Num() - 1; i >= 0; --i)
	{
		FCwProjectile& Pr = Projectiles[i];
		Pr.Age += Dt;
		bool bDead = Pr.Age > Pr.Life;
		const FVector OldPos = Pr.Pos;
		switch (Pr.Kind)
		{
		case EProjKind::PickleChip:
		{
			Pr.Spin += Dt * 1080.f;
			const float Speed = Pr.Vel.Size();
			if (!Pr.bReturning && FVector::Dist2D(Pr.Pos, Pr.Origin) > Pr.Range)
			{
				Pr.bReturning = true;
				Pr.Hit.Reset();
			}
			if (Pr.bReturning)
			{
				const FVector To = (PlayerPos - Pr.Pos);
				Pr.Vel = FMath::VInterpTo(Pr.Vel, To.GetSafeNormal() * Speed, Dt, 6.f).GetSafeNormal() * Speed;
				if (To.Size() < 90.f)
				{
					bDead = true;
				}
			}
			else
			{
				// curve sideways a little like a real boomerang
				Pr.Vel = Pr.Vel.RotateAngleAxis(70.f * Dt, FVector::UpVector);
			}
			Pr.Pos += Pr.Vel * Dt;
			break;
		}
		case EProjKind::Tomato:
			Pr.Vel.Z -= Gravity * Dt;
			Pr.Pos += Pr.Vel * Dt;
			Pr.Spin += Dt * 400.f;
			if (Pr.Vel.Z < 0 && Pr.Pos.Z <= Pr.Target.Z + 5.f)
			{
				Pr.Pos.Z = Pr.Target.Z + 5.f;
				Explode(Pr);
				bDead = true;
			}
			break;
		default:
			Pr.Pos += Pr.Vel * Dt;
			break;
		}

		// walls stop straight projectiles
		if (!bDead && (Pr.Kind == EProjKind::Toothpick || Pr.Kind == EProjKind::EnemyPick))
		{
			FHitResult H;
			if (GetWorld()->LineTraceSingleByChannel(H, OldPos, Pr.Pos, ECC_WorldStatic, Q))
			{
				Burst(H.ImpactPoint, FLinearColor(0.95f, 0.85f, 0.6f), 3, 200.f, 0.6f);
				bDead = true;
			}
		}

		if (!bDead && Pr.Kind == EProjKind::EnemyPick)
		{
			if (P && !P->IsDead() && FVector::DistSquared(Pr.Pos, PlayerPos) < FMath::Square(Pr.Radius + 40.f))
			{
				P->ApplyDamage(Pr.Damage, Pr.Pos - Pr.Vel.GetSafeNormal() * 100.f);
				bDead = true;
			}
		}
		else if (!bDead && Pr.Kind != EProjKind::Tomato)
		{
			QueryEnemies(Pr.Pos, Pr.Radius, Hits);
			for (ACramwichEnemy* E : Hits)
			{
				if (Pr.Hit.Contains(E))
				{
					continue;
				}
				Pr.Hit.Add(E);
				DamageEnemy(E, Pr.Damage, Pr.Source, Pr.Vel.GetSafeNormal2D(), Pr.Kind == EProjKind::PickleChip ? 220.f : 140.f);
				if (--Pr.Pierce <= 0)
				{
					bDead = true;
					break;
				}
			}
		}
		if (bDead)
		{
			Projectiles.RemoveAtSwap(i);
		}
	}
}

// ------------------------------------------------------------------ effects

void ACramwichCombat::Burst(const FVector& At, const FLinearColor& Color, int32 Count, float Speed, float Size, bool bGlow, float GravityMult)
{
	if (Particles.Num() > 900)
	{
		return;
	}
	for (int32 i = 0; i < Count; ++i)
	{
		FCwParticle Pt;
		Pt.Pos = At;
		const FVector D = FMath::VRand();
		Pt.Vel = FVector(D.X, D.Y, FMath::Abs(D.Z) + 0.4f) * Speed * FMath::FRandRange(0.4f, 1.f);
		Pt.Rot = FRotator(FMath::FRand() * 360.f, FMath::FRand() * 360.f, 0.f);
		Pt.Spin = FRotator(FMath::FRandRange(-500.f, 500.f), FMath::FRandRange(-500.f, 500.f), 0.f);
		Pt.Color = Color * FMath::FRandRange(0.75f, 1.15f);
		Pt.Color.A = 1.f;
		Pt.MaxLife = Pt.Life = FMath::FRandRange(0.4f, 0.8f);
		Pt.Size = Size * FMath::FRandRange(0.6f, 1.3f);
		Pt.Gravity = GravityMult;
		Pt.bGlow = bGlow;
		Particles.Add(Pt);
	}
}

void ACramwichCombat::Ring(const FVector& At, float R0, float R1, float Life, const FLinearColor& Color)
{
	Rings.Add({ At, R0, R1, Life, Life, Color });
}

void ACramwichCombat::AddDamageNumber(const FVector& At, float Value, bool bCrit, bool bPlayer)
{
	if (DamageNumbers.Num() > 120)
	{
		DamageNumbers.RemoveAt(0);
	}
	DamageNumbers.Add({ At, Value, 0.f, bCrit, bPlayer, FVector2D(FMath::FRandRange(-30.f, 30.f), 0.f) });
}

void ACramwichCombat::TickParticles(float Dt)
{
	for (int32 i = Particles.Num() - 1; i >= 0; --i)
	{
		FCwParticle& Pt = Particles[i];
		Pt.Life -= Dt;
		if (Pt.Life <= 0.f)
		{
			Particles.RemoveAtSwap(i);
			continue;
		}
		Pt.Vel.Z -= Gravity * Pt.Gravity * Dt;
		Pt.Vel *= 1.f - 1.5f * Dt;
		Pt.Pos += Pt.Vel * Dt;
		Pt.Rot += Pt.Spin * Dt;
	}
	for (int32 i = Rings.Num() - 1; i >= 0; --i)
	{
		Rings[i].Life -= Dt;
		if (Rings[i].Life <= 0.f)
		{
			Rings.RemoveAtSwap(i);
		}
	}
	for (int32 i = DamageNumbers.Num() - 1; i >= 0; --i)
	{
		DamageNumbers[i].Age += Dt;
		if (DamageNumbers[i].Age > 0.9f)
		{
			DamageNumbers.RemoveAt(i);
		}
	}
}

void ACramwichCombat::TickPuddles(float Dt)
{
	TArray<ACramwichEnemy*> Hits;
	for (int32 i = Puddles.Num() - 1; i >= 0; --i)
	{
		FCwPuddle& Pd = Puddles[i];
		Pd.Life -= Dt;
		if (Pd.Life <= 0.f)
		{
			Puddles.RemoveAtSwap(i);
			continue;
		}
		Pd.Tick -= Dt;
		if (Pd.Tick <= 0.f)
		{
			Pd.Tick = 0.4f;
			QueryEnemies(Pd.Pos, Pd.Radius, Hits);
			for (ACramwichEnemy* E : Hits)
			{
				E->ApplySlow(0.45f, 0.6f);
				DamageEnemy(E, Pd.Dps * 0.4f, EDamageSource::Tomato);
			}
		}
	}
}

// ------------------------------------------------------------------ pickups

void ACramwichCombat::DropPickup(EPickupKind Kind, const FVector& At, float Value)
{
	FCwPickup Pk;
	Pk.Kind = Kind;
	Pk.Pos = At + FVector(0, 0, 30);
	const FVector D = FMath::VRand();
	Pk.Vel = FVector(D.X * 220.f, D.Y * 220.f, FMath::FRandRange(350.f, 600.f));
	Pk.Value = Value;
	Pk.Age = 0.f;
	Pk.Phase = FMath::FRand() * 6.28f;
	Pk.bMagnet = false;
	Pk.bGrounded = false;
	// merge crumbs when the floor gets too busy (keeps the instance count sane)
	if (Kind <= EPickupKind::Crouton && Pickups.Num() > 380)
	{
		float BestD = 1e12f;
		int32 Best = INDEX_NONE;
		for (int32 i = 0; i < Pickups.Num(); ++i)
		{
			if (Pickups[i].Kind <= EPickupKind::Crouton)
			{
				const float Dd = FVector::DistSquared(Pickups[i].Pos, At);
				if (Dd < BestD)
				{
					BestD = Dd;
					Best = i;
				}
			}
		}
		if (Best != INDEX_NONE)
		{
			Pickups[Best].Value += Value;
			if (Pickups[Best].Value >= 15.f)
			{
				Pickups[Best].Kind = EPickupKind::Crouton;
			}
			else if (Pickups[Best].Value >= 4.f)
			{
				Pickups[Best].Kind = EPickupKind::Toasted;
			}
			return;
		}
	}
	Pickups.Add(Pk);
}

void ACramwichCombat::DropCrumbs(const FVector& At, float XPValue)
{
	float Left = XPValue;
	while (Left >= 15.f)
	{
		DropPickup(EPickupKind::Crouton, At, 15.f);
		Left -= 15.f;
	}
	while (Left >= 4.f)
	{
		DropPickup(EPickupKind::Toasted, At, 4.f);
		Left -= 4.f;
	}
	while (Left > 0.01f)
	{
		DropPickup(EPickupKind::Crumb, At, FMath::Min(1.f, Left));
		Left -= 1.f;
	}
}

void ACramwichCombat::MagnetizeAll()
{
	for (FCwPickup& Pk : Pickups)
	{
		if (Pk.Kind <= EPickupKind::Tip)
		{
			Pk.bMagnet = true;
		}
	}
}

int32 ACramwichCombat::CountPickups(EPickupKind Kind) const
{
	int32 N = 0;
	for (const FCwPickup& Pk : Pickups)
	{
		N += Pk.Kind == Kind;
	}
	return N;
}

void ACramwichCombat::TickPickups(float Dt)
{
	ACramwichCharacter* P = Player();
	if (!P)
	{
		return;
	}
	UCramwichGameInstance* GI = UCramwichGameInstance::Get(this);
	const FVector PP = P->GetActorLocation();
	const float R = P->Stats.PickupRadius;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(CwPickup), false);
	Q.AddIgnoredActor(P);
	for (int32 i = Pickups.Num() - 1; i >= 0; --i)
	{
		FCwPickup& Pk = Pickups[i];
		Pk.Age += Dt;
		const float D = FVector::Dist(Pk.Pos, PP);
		if (!Pk.bMagnet && Pk.Age > 0.35f && D < R && !P->IsDead())
		{
			Pk.bMagnet = true;
		}
		if (Pk.bMagnet && !P->IsDead())
		{
			const FVector To = (PP + FVector(0, 0, 30) - Pk.Pos);
			const float Speed = 900.f + Pk.Age * 200.f + (R - FMath::Min(D, R)) * 2.f;
			Pk.Vel = FMath::VInterpTo(Pk.Vel, To.GetSafeNormal() * FMath::Max(Speed, 1400.f), Dt, 10.f);
			Pk.Pos += Pk.Vel * Dt;
			if (To.Size() < 70.f)
			{
				switch (Pk.Kind)
				{
				case EPickupKind::Crumb:
				case EPickupKind::Toasted:
				case EPickupKind::Crouton:
					P->GainXP(Pk.Value);
					if (GI) GI->PlaySfx(TEXT("SFX_Crumb"), 0.35f, 0.12f, 0.025f);
					break;
				case EPickupKind::Tip:
					P->AddTips(FMath::RoundToInt(Pk.Value));
					if (GI) GI->PlaySfx(TEXT("SFX_Coin"), 0.5f);
					break;
				case EPickupKind::Jam:
					P->Heal(P->Stats.MaxHP * 0.3f);
					if (GI) GI->PlaySfx(TEXT("SFX_Heal"), 0.6f);
					Burst(PP + FVector(0, 0, 50), FLinearColor(1.f, 0.2f, 0.3f), 10, 300.f, 0.8f, true, -0.2f);
					break;
				case EPickupKind::Magnet:
					MagnetizeAll();
					if (GI) GI->PlaySfx(TEXT("SFX_Magnet"), 0.6f);
					if (ACramwichGameMode* GM = GetWorld()->GetAuthGameMode<ACramwichGameMode>())
					{
						GM->Notify(TEXT("FRIDGE MAGNET!"), FLinearColor(1.f, 0.3f, 0.3f));
					}
					break;
				}
				Pickups.RemoveAtSwap(i);
			}
			continue;
		}
		if (!Pk.bGrounded)
		{
			Pk.Vel.Z -= Gravity * Dt;
			const FVector Next = Pk.Pos + Pk.Vel * Dt;
			FHitResult H;
			if (GetWorld()->LineTraceSingleByChannel(H, Pk.Pos + FVector(0, 0, 10), Next - FVector(0, 0, 12), ECC_WorldStatic, Q))
			{
				Pk.Pos = H.ImpactPoint + FVector(0, 0, 12);
				if (Pk.Vel.Z < -250.f)
				{
					Pk.Vel = FVector(Pk.Vel.X * 0.5f, Pk.Vel.Y * 0.5f, -Pk.Vel.Z * 0.35f);
				}
				else
				{
					Pk.Vel = FVector::ZeroVector;
					Pk.bGrounded = true;
				}
			}
			else
			{
				Pk.Pos = Next;
				if (Pk.Pos.Z < -500.f)
				{
					Pk.Pos.Z = 20.f;
					Pk.bGrounded = true;
				}
			}
		}
	}
}

// ------------------------------------------------------------------ frame

void ACramwichCombat::ClearAll()
{
	Swings.Reset();
	Projectiles.Reset();
	Particles.Reset();
	Rings.Reset();
	Puddles.Reset();
	Pickups.Reset();
	DamageNumbers.Reset();
	Orbiters.Reset();
	Render();
}

void ACramwichCombat::Tick(float Dt)
{
	Super::Tick(Dt);
	Clock += Dt;
	if (!IsmToothpick)
	{
		UMaterialInterface* FX = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Cramwich/Materials/M_FXAdd.M_FXAdd"));
		UMaterialInterface* Pixel = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Cramwich/Materials/M_Pixel.M_Pixel"));
		IsmToothpick = MakeISM(TEXT("Toothpicks"), PropMesh(TEXT("SM_Toothpick")), nullptr, true);
		IsmEnemyPick = MakeISM(TEXT("EnemyPicks"), PropMesh(TEXT("SM_Toothpick")), nullptr, true, 4);
		IsmSlash = MakeISM(TEXT("Slashes"), PropMesh(TEXT("SM_Cube")), Pixel, false);
		if (IsmSlash)
		{
			// lit like everything else, but bright enough to read as a flash of light
			for (int32 m = 0; m < IsmSlash->GetNumMaterials(); ++m)
			{
				if (UMaterialInstanceDynamic* MID = IsmSlash->CreateDynamicMaterialInstance(m))
				{
					MID->SetScalarParameterValue(TEXT("Emissive"), 0.7f);
				}
			}
		}
		if (IsmEnemyPick)
		{
			for (int32 m = 0; m < IsmEnemyPick->GetNumMaterials(); ++m)
			{
				UMaterialInstanceDynamic* MID = IsmEnemyPick->CreateDynamicMaterialInstance(m);
				if (MID)
				{
					MID->SetVectorParameterValue(TEXT("Tint"), FLinearColor(0.35f, 0.12f, 0.08f));
				}
			}
		}
		IsmChip = MakeISM(TEXT("PickleChips"), PropMesh(TEXT("SM_Projectile_PickleChip")), nullptr, true);
		IsmTomato = MakeISM(TEXT("Tomatoes"), PropMesh(TEXT("SM_TomatoSlice")), nullptr, true);
		IsmDebris = MakeISM(TEXT("Debris"), PropMesh(TEXT("SM_Cube")), Pixel, false);
		IsmSpark = MakeISM(TEXT("Sparks"), PropMesh(TEXT("SM_Cube")), FX, false);
		IsmRing = MakeISM(TEXT("Rings"), PropMesh(TEXT("SM_Ring")), FX, false);
		IsmSplat = MakeISM(TEXT("Splats"), PropMesh(TEXT("SM_Splat")), nullptr, false);
		IsmCrumb = MakeISM(TEXT("Crumbs"), PropMesh(TEXT("SM_Crumb")), nullptr, true, 3);
		IsmCrouton = MakeISM(TEXT("Croutons"), PropMesh(TEXT("SM_Crouton")), nullptr, true, 3);
		IsmTip = MakeISM(TEXT("Tips"), PropMesh(TEXT("SM_TipCoin")), nullptr, true, 3);
		IsmJam = MakeISM(TEXT("Jams"), PropMesh(TEXT("SM_JamPacket")), nullptr, true, 3);
		IsmMagnet = MakeISM(TEXT("Magnets"), PropMesh(TEXT("SM_Magnet")), nullptr, true, 3);
		IsmLeaf = MakeISM(TEXT("Leaves"), TEXT("/Game/Cramwich/Fillings/SM_Filling_Lettuce.SM_Filling_Lettuce"), nullptr, true, 1);
	}
	RebuildGrid();
	ACramwichGameMode* GM = GetWorld()->GetAuthGameMode<ACramwichGameMode>();
	if (GM && GM->IsPlaying())
	{
		TickSwings(Dt);
		TickProjectiles(Dt);
		TickPuddles(Dt);
		TickPickups(Dt);
	}
	TickParticles(Dt);
	Render();
}

void ACramwichCombat::Render()
{
	if (!IsmToothpick)
	{
		return;
	}
	TArray<FTransform> A, B, C, D;
	TArray<FLinearColor> CA, CB;
	// projectiles
	for (const FCwProjectile& P : Projectiles)
	{
		switch (P.Kind)
		{
		case EProjKind::Toothpick:
			A.Add(FTransform(P.Vel.Rotation(), P.Pos, FVector(1.f)));
			break;
		case EProjKind::EnemyPick:
			B.Add(FTransform(P.Vel.Rotation(), P.Pos, FVector(1.3f)));
			break;
		case EProjKind::PickleChip:
			C.Add(FTransform(FRotator(0, P.Spin, 0), P.Pos, FVector(2.2f)));
			break;
		case EProjKind::Tomato:
			D.Add(FTransform(FRotator(P.Spin, P.Spin * 0.5f, 0), P.Pos, FVector(1.6f)));
			break;
		}
	}
	// toothpick swings: the blade, scaled up to its reach, sweeping round Toast (the mesh points along +X, frill at the back)
	const ACramwichCharacter* Pl = Player();
	const FVector SwingC = Pl ? Pl->GetActorLocation() + FVector(0, 0, -8.f) : FVector::ZeroVector;
	for (const FCwSwing& S : Swings)
	{
		if (Pl && S.bStarted && S.Age < S.Dur)
		{
			const FRotator R(0.f, S.Yaw - S.Sign * S.Arc * 0.5f + S.Sign * S.Arc * SwingEase(S.Age / S.Dur), 0.f);
			A.Add(FTransform(R, SwingC + R.Vector() * S.Reach * 0.52f, FVector(S.Reach * 0.98f / 56.f, 3.2f, 3.2f)));
		}
	}
	Sync(IsmToothpick, A);

	// the swing's crescent: solid, bright segments trailing the blade, round on the outside and thinning towards
	// the tail, then thinning away (solid rather than additive, so it reads on the white frost; the cube is 10 cm, X radial)
	{
		TArray<FTransform> SX;
		TArray<FLinearColor> SC;
		for (const FCwSwing& S : Swings)
		{
			if (!Pl || !S.bStarted)
			{
				continue;
			}
			const float Fade = S.Age <= S.Dur ? 1.f : FMath::Max(0.f, 1.f - (S.Age - S.Dur) / SwingFade);
			const float Start = S.Yaw - S.Sign * S.Arc * 0.5f;
			const float Swept = S.Arc * SwingEase(S.Age / S.Dur);
			const float Span = FMath::Min(Swept, S.Arc >= 359.f ? 220.f : 140.f);
			const int32 N = FMath::Max(1, FMath::CeilToInt(Span / 5.f));
			const float Step = FMath::DegreesToRadians(Span / N);
			for (int32 k = 0; k < N; ++k)
			{
				const float U = (k + 0.5f) / N; // 0 at the blade, 1 at the tail
				const float Thick = S.Reach * 0.26f * FMath::Sqrt(1.f - U) * Fade;
				if (Thick < 2.f)
				{
					continue;
				}
				const FRotator R(0.f, Start + S.Sign * (Swept - Span * U), 0.f);
				const FVector Out = R.Vector();
				const float RMid = S.Reach * 0.96f - Thick * 0.5f;
				SX.Add(FTransform(R, SwingC + Out * RMid, FVector(Thick * 0.1f, Step * RMid * 0.13f, 1.f)));
				SC.Add(FLinearColor(1.f, 0.55f, 0.08f, 1.f));
				// a pale cutting edge on the outside
				const float Edge = FMath::Min(Thick, S.Reach * 0.05f);
				SX.Add(FTransform(R, SwingC + Out * (S.Reach * 0.96f - Edge * 0.5f) + FVector(0, 0, 2.f),
					FVector(Edge * 0.1f, Step * S.Reach * 0.96f * 0.13f, 1.3f)));
				SC.Add(FLinearColor(1.f, 0.9f, 0.55f, 1.f));
			}
		}
		Sync(IsmSlash, SX, &SC);
	}
	Sync(IsmEnemyPick, B);
	Sync(IsmChip, C);
	Sync(IsmTomato, D);

	// particles
	A.Reset(); B.Reset(); CA.Reset(); CB.Reset();
	for (const FCwParticle& Pt : Particles)
	{
		const float S = Pt.Size * FMath::Clamp(Pt.Life / (Pt.MaxLife * 0.5f), 0.f, 1.f);
		const FTransform X(Pt.Rot, Pt.Pos, FVector(S));
		if (Pt.bGlow)
		{
			B.Add(X);
			FLinearColor Cc = Pt.Color;
			Cc.A = FMath::Clamp(Pt.Life / Pt.MaxLife, 0.f, 1.f);
			CB.Add(Cc);
		}
		else
		{
			A.Add(X);
			CA.Add(Pt.Color);
		}
	}
	Sync(IsmDebris, A, &CA);
	Sync(IsmSpark, B, &CB);

	// rings
	A.Reset(); CA.Reset();
	for (const FCwRing& R : Rings)
	{
		const float T = 1.f - R.Life / R.MaxLife;
		const float Rad = FMath::Lerp(R.R0, R.R1, 1.f - FMath::Square(1.f - T)) / 100.f;
		A.Add(FTransform(FRotator::ZeroRotator, R.Pos, FVector(Rad, Rad, 1.f + T)));
		FLinearColor Cc = R.Color;
		Cc.A = 1.f - T;
		CA.Add(Cc);
	}
	Sync(IsmRing, A, &CA);

	// puddles
	A.Reset();
	for (const FCwPuddle& Pd : Puddles)
	{
		const float S = Pd.Radius / 100.f * FMath::Clamp(Pd.Life * 2.f, 0.f, 1.f);
		A.Add(FTransform(FRotator(0, Pd.Yaw, 0), Pd.Pos + FVector(0, 0, 2), FVector(S, S, 1.f)));
	}
	Sync(IsmSplat, A);

	// pickups
	TArray<FTransform> Crumb, Crouton, Tip, Jam, Mag;
	TArray<FLinearColor> CrumbCol;
	for (const FCwPickup& Pk : Pickups)
	{
		const float Bob = Pk.bGrounded ? 8.f + 6.f * FMath::Sin(Clock * 3.f + Pk.Phase) : 0.f;
		const FRotator Rot(0, Clock * 90.f + Pk.Phase * 57.f, 0);
		const FVector Pos = Pk.Pos + FVector(0, 0, Bob);
		switch (Pk.Kind)
		{
		case EPickupKind::Crumb:
			Crumb.Add(FTransform(Rot, Pos, FVector(1.0f)));
			CrumbCol.Add(FLinearColor(1.f, 1.f, 1.f, 1.f));
			break;
		case EPickupKind::Toasted:
			Crumb.Add(FTransform(Rot, Pos, FVector(1.45f)));
			CrumbCol.Add(FLinearColor(0.75f, 1.25f, 0.55f, 1.f));
			break;
		case EPickupKind::Crouton:
			Crouton.Add(FTransform(Rot, Pos + FVector(0, 0, 8), FVector(1.15f)));
			break;
		case EPickupKind::Tip:
			Tip.Add(FTransform(FRotator(0, Clock * 240.f + Pk.Phase * 57.f, 0), Pos + FVector(0, 0, 14), FVector(1.15f)));
			break;
		case EPickupKind::Jam:
			Jam.Add(FTransform(Rot, Pos + FVector(0, 0, 12), FVector(1.4f)));
			break;
		case EPickupKind::Magnet:
			Mag.Add(FTransform(Rot, Pos + FVector(0, 0, 22), FVector(1.8f)));
			break;
		}
	}
	Sync(IsmCrumb, Crumb, &CrumbCol);
	Sync(IsmCrouton, Crouton);
	Sync(IsmTip, Tip);
	Sync(IsmJam, Jam);
	Sync(IsmMagnet, Mag);

	A.Reset();
	for (const FCwOrbiter& O : Orbiters)
	{
		A.Add(FTransform(FRotator(0, O.Yaw, 0), O.Pos, FVector(O.Scale)));
	}
	Sync(IsmLeaf, A);
}
