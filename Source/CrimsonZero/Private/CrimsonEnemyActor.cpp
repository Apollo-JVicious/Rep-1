#include "CrimsonEnemyActor.h"

#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "CrimsonRhythmCombatComponent.h"
#include "CrimsonZeroCharacter.h"
#include "CrimsonZeroPlayerController.h"
#include "Kismet/GameplayStatics.h"

ACrimsonEnemyActor::ACrimsonEnemyActor()
{
	PrimaryActorTick.bCanEverTick = true;

	RootScene = CreateDefaultSubobject<USceneComponent>(TEXT("RootScene"));
	SetRootComponent(RootScene);

	BodyMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BodyMesh"));
	BodyMesh->SetupAttachment(RootScene);
	BodyMesh->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	BodyMesh->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);

	TelegraphRingMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TelegraphRingMesh"));
	TelegraphRingMesh->SetupAttachment(RootScene);
	TelegraphRingMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	TelegraphRingMesh->SetVisibility(false);

	AuraLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("AuraLight"));
	AuraLight->SetupAttachment(RootScene);
	AuraLight->SetMobility(EComponentMobility::Movable);
	AuraLight->SetIntensityUnits(ELightUnits::Lumens);
	AuraLight->SetIntensity(850.0f);
	AuraLight->SetLightColor(FLinearColor(0.85f, 0.16f, 0.28f));
	AuraLight->SetAttenuationRadius(600.0f);
}

void ACrimsonEnemyActor::BeginPlay()
{
	Super::BeginPlay();

	SpawnLocation = GetActorLocation();
	SpawnRotation = GetActorRotation();
	BaseBodyRelativeLocation = BodyMesh->GetRelativeLocation();
	BaseMoveSpeedCmS = MoveSpeedCmS;
	CurrentHealth = MaxHealth;
	SetState(ECrimsonEnemyState::Idle);
}

void ACrimsonEnemyActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!bWaveActive || CurrentState == ECrimsonEnemyState::Defeated)
	{
		return;
	}

	HoverTime += DeltaTime;
	if (AttackCooldown > 0.0f)
	{
		AttackCooldown = FMath::Max(0.0f, AttackCooldown - DeltaTime);
	}

	if (!KnockbackVelocity.IsNearlyZero(1.0f))
	{
		AddActorWorldOffset(KnockbackVelocity * DeltaTime, true);
		KnockbackVelocity = FMath::VInterpTo(KnockbackVelocity, FVector::ZeroVector, DeltaTime, 10.0f);
	}

	ACrimsonZeroCharacter* PlayerHero = Cast<ACrimsonZeroCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	const FVector ToPlayer = PlayerHero ? (PlayerHero->GetActorLocation() - GetActorLocation()) : FVector::ZeroVector;
	const float Dist2D = ToPlayer.Size2D();

	switch (CurrentState)
	{
	case ECrimsonEnemyState::Idle:
	{
		const float BobZ = FMath::Sin(HoverTime * 2.2f) * 10.0f;
		BodyMesh->SetRelativeLocation(BaseBodyRelativeLocation + FVector(0.0f, 0.0f, BobZ));
		if (PlayerHero && Dist2D <= AggroRadiusCm)
		{
			SetState(ECrimsonEnemyState::Chase);
		}
		break;
	}

	case ECrimsonEnemyState::Chase:
	{
		if (!PlayerHero || Dist2D > AggroRadiusCm * 1.45f)
		{
			SetState(ECrimsonEnemyState::Idle);
			break;
		}

		const FVector Dir2D = FVector(ToPlayer.X, ToPlayer.Y, 0.0f).GetSafeNormal();
		if (!Dir2D.IsNearlyZero())
		{
			const FRotator TargetRot = Dir2D.Rotation();
			SetActorRotation(FMath::RInterpTo(GetActorRotation(), TargetRot, DeltaTime, 6.0f));
			if (Dist2D > AttackRangeCm * 0.85f)
			{
				AddActorWorldOffset(Dir2D * MoveSpeedCmS * DeltaTime, true);
			}
		}

		if (Dist2D <= AttackRangeCm && AttackCooldown <= 0.0f)
		{
			SetState(ECrimsonEnemyState::Telegraph);
		}
		break;
	}

	case ECrimsonEnemyState::Telegraph:
	{
		StateTimer += DeltaTime;
		const float Alpha = FMath::Clamp(StateTimer / 0.65f, 0.0f, 1.0f);
		const float RingScale = FMath::Lerp(0.4f, 1.45f, Alpha);
		TelegraphRingMesh->SetRelativeScale3D(FVector(RingScale, RingScale, 1.0f));
		AuraLight->SetIntensity(FMath::Lerp(1200.0f, 3600.0f, Alpha));

		if (StateTimer >= 0.65f)
		{
			SetState(ECrimsonEnemyState::Attack);
		}
		break;
	}

	case ECrimsonEnemyState::Attack:
	{
		if (PlayerHero && Dist2D <= AttackRangeCm * 1.25f)
		{
			PlayerHero->TakeCombatDamage(AttackDamage);
		}
		AttackCooldown = 1.1f;
		SetState(ECrimsonEnemyState::Chase);
		break;
	}

	case ECrimsonEnemyState::Staggered:
	{
		StateTimer += DeltaTime;
		if (StateTimer >= StaggerDurationCurrent)
		{
			SetState(ECrimsonEnemyState::Chase);
		}
		break;
	}

	default:
		break;
	}
}

void ACrimsonEnemyActor::ApplyHit(float Damage, const FVector& KnockbackDir, bool bStagger, float StaggerDuration)
{
	if (CurrentState == ECrimsonEnemyState::Defeated)
	{
		return;
	}

	CurrentHealth = FMath::Max(0.0f, CurrentHealth - Damage);
	const FVector FlatKnock = FVector(KnockbackDir.X, KnockbackDir.Y, 0.0f).GetSafeNormal();
	KnockbackVelocity = FlatKnock * (bStagger ? 480.0f : 260.0f);

	if (CurrentHealth <= 0.0f)
	{
		SetState(ECrimsonEnemyState::Defeated);

		if (ACrimsonZeroCharacter* PlayerHero = Cast<ACrimsonZeroCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0)))
		{
			PlayerHero->AddResources(0.0f, bIsBoss ? 45.0f : 20.0f);
			if (PlayerHero->RhythmCombatComponent)
			{
				PlayerHero->RhythmCombatComponent->AddStylePoints(bIsBoss ? 350.0f : 150.0f);
			}
			if (ACrimsonZeroPlayerController* PC = Cast<ACrimsonZeroPlayerController>(PlayerHero->GetController()))
			{
				PC->NotifyEnemyDefeated(EnemyName, bIsBoss);
			}
		}
		return;
	}

	if (bStagger || CurrentState == ECrimsonEnemyState::Idle)
	{
		StaggerDurationCurrent = FMath::Max(0.1f, StaggerDuration);
		SetState(bStagger ? ECrimsonEnemyState::Staggered : ECrimsonEnemyState::Chase);
	}
}

void ACrimsonEnemyActor::ForceTelegraph()
{
	if (CurrentState == ECrimsonEnemyState::Defeated)
	{
		return;
	}
	SetState(ECrimsonEnemyState::Telegraph);
}

void ACrimsonEnemyActor::ResetEnemy()
{
	bWaveActive = true;
	MoveSpeedCmS = BaseMoveSpeedCmS;
	SetActorLocation(SpawnLocation, false, nullptr, ETeleportType::TeleportPhysics);
	SetActorRotation(SpawnRotation);
	CurrentHealth = MaxHealth;
	KnockbackVelocity = FVector::ZeroVector;
	AttackCooldown = 0.0f;

	BodyMesh->SetVisibility(true);
	BodyMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	AuraLight->SetVisibility(true);
	SetState(ECrimsonEnemyState::Idle);
}

void ACrimsonEnemyActor::SetWaveActive(bool bActive, float SpeedMultiplier)
{
	if (bActive)
	{
		ResetEnemy();
		MoveSpeedCmS = BaseMoveSpeedCmS * SpeedMultiplier;
	}
	else
	{
		bWaveActive = false;
		BodyMesh->SetVisibility(false);
		BodyMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		TelegraphRingMesh->SetVisibility(false);
		AuraLight->SetVisibility(false);
	}
}

void ACrimsonEnemyActor::SetState(ECrimsonEnemyState NewState)
{
	CurrentState = NewState;
	StateTimer = 0.0f;

	const bool bShowRing = (NewState == ECrimsonEnemyState::Telegraph);
	TelegraphRingMesh->SetVisibility(bShowRing);
	if (bShowRing)
	{
		TelegraphRingMesh->SetRelativeScale3D(FVector(0.4f, 0.4f, 1.0f));
	}

	switch (NewState)
	{
	case ECrimsonEnemyState::Idle:
		AuraLight->SetIntensity(850.0f);
		break;
	case ECrimsonEnemyState::Chase:
		AuraLight->SetIntensity(1200.0f);
		break;
	case ECrimsonEnemyState::Staggered:
		AuraLight->SetIntensity(450.0f);
		break;
	case ECrimsonEnemyState::Defeated:
		BodyMesh->SetVisibility(false);
		BodyMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		TelegraphRingMesh->SetVisibility(false);
		AuraLight->SetVisibility(false);
		break;
	default:
		break;
	}
}
