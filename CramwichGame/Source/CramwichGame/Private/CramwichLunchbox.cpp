#include "CramwichLunchbox.h"
#include "CramwichCombat.h"
#include "CramwichGameInstance.h"
#include "CramwichGameMode.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	const FVector HingeCm(0.f, -55.f, 78.f); // from the Blender export: back edge of the lid
	const float OpenAngle = 108.f;
}

ACramwichLunchbox::ACramwichLunchbox()
{
	PrimaryActorTick.bCanEverTick = true;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
	Root->SetMobility(EComponentMobility::Movable);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> BodyMesh(TEXT("/Game/Cramwich/Level/Meshes/SM_Lunchbox_Body.SM_Lunchbox_Body"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> LidMesh(TEXT("/Game/Cramwich/Level/Meshes/SM_Lunchbox_Lid.SM_Lunchbox_Lid"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> GlowMesh(TEXT("/Game/Cramwich/Level/Meshes/SM_Lunchbox_Glow.SM_Lunchbox_Glow"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Game/Cramwich/Props/Meshes/SM_Cube.SM_Cube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> FxMat(TEXT("/Game/Cramwich/Materials/M_FXAdd.M_FXAdd"));

	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(Root);
	Body->SetStaticMesh(BodyMesh.Object);
	Body->SetCollisionProfileName(TEXT("BlockAll"));
	Body->SetRenderCustomDepth(true);
	Body->SetCustomDepthStencilValue(3);

	Hinge = CreateDefaultSubobject<USceneComponent>(TEXT("Hinge"));
	Hinge->SetupAttachment(Root);
	Hinge->SetRelativeLocation(HingeCm);

	Lid = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Lid"));
	Lid->SetupAttachment(Hinge);
	Lid->SetStaticMesh(LidMesh.Object);
	Lid->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Lid->SetRenderCustomDepth(true);
	Lid->SetCustomDepthStencilValue(3);

	Glow = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Glow"));
	Glow->SetupAttachment(Root);
	Glow->SetStaticMesh(GlowMesh.Object);
	Glow->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Glow->SetCastShadow(false);

	Beacon = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Beacon"));
	Beacon->SetupAttachment(Root);
	Beacon->SetStaticMesh(CubeMesh.Object);
	Beacon->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Beacon->SetCastShadow(false);
	Beacon->SetRelativeLocation(FVector(0, 0, 900.f));
	Beacon->SetRelativeScale3D(FVector(3.f, 3.f, 160.f));
	if (FxMat.Object)
	{
		Beacon->SetMaterial(0, FxMat.Object);
	}

	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
	Light->SetupAttachment(Root);
	Light->SetRelativeLocation(FVector(0, 0, 130.f));
	Light->SetIntensity(9000.f);
	Light->SetAttenuationRadius(520.f);
	Light->SetLightColor(FLinearColor(1.f, 0.78f, 0.35f));
	Light->SetCastShadows(false);
	Light->SetMobility(EComponentMobility::Movable);
}

void ACramwichLunchbox::Open()
{
	if (!bReady)
	{
		return;
	}
	bReady = false;
	RefillLeft = RefillTime;
	if (UCramwichGameInstance* GI = UCramwichGameInstance::Get(this))
	{
		GI->PlaySfx(TEXT("SFX_Chest"), 0.9f, 0.f, 0.f);
	}
	if (ACramwichGameMode* GM = GetWorld()->GetAuthGameMode<ACramwichGameMode>())
	{
		if (GM->Combat)
		{
			const FVector C = GetActorLocation() + FVector(0, 0, 110.f);
			GM->Combat->Burst(C, FLinearColor(1.f, 0.85f, 0.3f), 30, 700.f, 0.9f, true, 0.6f);
			GM->Combat->Ring(GetActorLocation() + FVector(0, 0, 10.f), 60.f, 420.f, 0.5f, FLinearColor(1.f, 0.8f, 0.3f));
		}
	}
}

void ACramwichLunchbox::ResetBox()
{
	bReady = true;
	RefillLeft = 0.f;
}

void ACramwichLunchbox::Tick(float Dt)
{
	Super::Tick(Dt);
	Clock += Dt;
	ACramwichGameMode* GM = GetWorld()->GetAuthGameMode<ACramwichGameMode>();
	if (!bReady && GM && GM->IsPlaying())
	{
		RefillLeft -= Dt;
		if (RefillLeft <= 0.f)
		{
			ResetBox();
			GM->Notify(TEXT("A LUNCHBOX REFILLED"), FLinearColor(1.f, 0.8f, 0.3f), false, TEXT(""), 2.f);
		}
	}
	// lid springs open when used, and shuts with a snap when it refills
	const float Target = bReady ? 0.f : OpenAngle;
	LidAngle = FMath::FInterpTo(LidAngle, Target, Dt, bReady ? 14.f : 7.f);
	const float Rattle = bReady ? FMath::Max(0.f, FMath::Sin(Clock * 9.f)) * FMath::Max(0.f, FMath::Sin(Clock * 0.9f) - 0.6f) * 12.f : 0.f;
	Hinge->SetRelativeRotation(FRotator(0.f, 0.f, -(LidAngle + Rattle)));

	Glow->SetVisibility(bReady);
	Beacon->SetVisibility(bReady);
	const float Pulse = 0.75f + 0.25f * FMath::Sin(Clock * 3.f);
	Light->SetIntensity(bReady ? 9000.f * Pulse : 0.f);
	if (bReady)
	{
		Beacon->SetCustomPrimitiveDataFloat(0, 1.f);
		Beacon->SetRelativeScale3D(FVector(3.f * Pulse, 3.f * Pulse, 160.f));
		Beacon->SetScalarParameterValueOnMaterials(TEXT("Intensity"), 0.35f * Pulse);
		Beacon->SetVectorParameterValueOnMaterials(TEXT("Color"), FVector(1.f, 0.75f, 0.25f));
	}
}
