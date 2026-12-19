#include "CrimsonCollectibleActor.h"

#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "CrimsonEnemyActor.h"
#include "CrimsonRhythmCombatComponent.h"
#include "CrimsonZeroCharacter.h"
#include "CrimsonZeroPlayerController.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

ACrimsonCollectibleActor::ACrimsonCollectibleActor()
{
	PrimaryActorTick.bCanEverTick = true;

	RootScene = CreateDefaultSubobject<USceneComponent>(TEXT("RootScene"));
	SetRootComponent(RootScene);

	VisualMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("VisualMesh"));
	VisualMesh->SetupAttachment(RootScene);
	VisualMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	VisualMesh->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);

	PickupTrigger = CreateDefaultSubobject<USphereComponent>(TEXT("PickupTrigger"));
	PickupTrigger->SetupAttachment(RootScene);
	PickupTrigger->SetSphereRadius(110.0f);
	PickupTrigger->SetCollisionProfileName(TEXT("Trigger"));

	GlowLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("GlowLight"));
	GlowLight->SetupAttachment(RootScene);
	GlowLight->SetMobility(EComponentMobility::Movable);
	GlowLight->SetIntensityUnits(ELightUnits::Lumens);
	GlowLight->SetIntensity(750.0f);
	GlowLight->SetLightColor(FLinearColor(0.25f, 0.85f, 1.0f));
	GlowLight->SetAttenuationRadius(450.0f);
}

void ACrimsonCollectibleActor::BeginPlay()
{
	Super::BeginPlay();

	BaseVisualLocation = VisualMesh->GetRelativeLocation();
	PickupTrigger->OnComponentBeginOverlap.AddDynamic(this, &ACrimsonCollectibleActor::HandleBeginOverlap);
	PickupTrigger->OnComponentEndOverlap.AddDynamic(this, &ACrimsonCollectibleActor::HandleEndOverlap);
}

void ACrimsonCollectibleActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (bCollected && !bIsTrialShrine)
	{
		return;
	}

	BobTime += DeltaTime;
	if (!bIsTrialShrine)
	{
		VisualMesh->AddLocalRotation(FRotator(0.0f, 90.0f * DeltaTime, 0.0f));
		const float BobZ = FMath::Sin(BobTime * 2.8f) * 12.0f;
		VisualMesh->SetRelativeLocation(BaseVisualLocation + FVector(0.0f, 0.0f, BobZ));
	}
}

void ACrimsonCollectibleActor::ActivateShrine(ACrimsonZeroCharacter* Activator)
{
	if (!bIsTrialShrine || !Activator)
	{
		return;
	}

	Activator->AddResources(Activator->MaxHealth, Activator->MaxResonance);

	if (ACrimsonZeroPlayerController* PC = Cast<ACrimsonZeroPlayerController>(Activator->GetController()))
	{
		PC->StartThreeWaveTrial();
		PC->ShowHitGradePopup(TEXT("3-WAVE TRIAL STARTED!"));
	}
	else
	{
		for (TActorIterator<ACrimsonEnemyActor> It(GetWorld()); It; ++It)
		{
			It->ResetEnemy();
		}
	}

	if (USoundBase* ChimeSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/SFX/Abilities/SFX_Ability_ShardPickup_01")))
	{
		UGameplayStatics::PlaySoundAtLocation(this, ChimeSound, GetActorLocation());
	}
	else if (USoundBase* FallbackSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/SFX/Environment/SFX_Env_DoorOpen_01")))
	{
		UGameplayStatics::PlaySoundAtLocation(this, FallbackSound, GetActorLocation());
	}
}

void ACrimsonCollectibleActor::HandleBeginOverlap(
	UPrimitiveComponent* OverlappedComp,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex,
	bool bFromSweep,
	const FHitResult& SweepResult)
{
	ACrimsonZeroCharacter* Hero = Cast<ACrimsonZeroCharacter>(OtherActor);
	if (!Hero)
	{
		return;
	}

	if (bIsTrialShrine)
	{
		Hero->SetNearbyShrine(this);
		if (ACrimsonZeroPlayerController* PC = Cast<ACrimsonZeroPlayerController>(Hero->GetController()))
		{
			PC->SetActiveDoorPrompt(ShrinePrompt);
		}
		return;
	}

	if (bCollected)
	{
		return;
	}

	bCollected = true;
	Hero->AddResources(15.0f, 25.0f);
	if (Hero->RhythmCombatComponent)
	{
		Hero->RhythmCombatComponent->AddStylePoints(100.0f);
	}

	if (ACrimsonZeroPlayerController* PC = Cast<ACrimsonZeroPlayerController>(Hero->GetController()))
	{
		PC->NotifyShardCollected();
		PC->ShowHitGradePopup(TEXT("SHARD +100 STYLE"));
	}

	if (USoundBase* PickupSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/SFX/Abilities/SFX_Ability_ShardPickup_01")))
	{
		UGameplayStatics::PlaySoundAtLocation(this, PickupSound, GetActorLocation());
	}
	else if (USoundBase* FallbackSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/SFX/Environment/SFX_Env_DoorOpen_01")))
	{
		UGameplayStatics::PlaySoundAtLocation(this, FallbackSound, GetActorLocation());
	}

	VisualMesh->SetVisibility(false);
	GlowLight->SetVisibility(false);
	PickupTrigger->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void ACrimsonCollectibleActor::HandleEndOverlap(
	UPrimitiveComponent* OverlappedComp,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex)
{
	if (!bIsTrialShrine)
	{
		return;
	}

	if (ACrimsonZeroCharacter* Hero = Cast<ACrimsonZeroCharacter>(OtherActor))
	{
		if (Hero->GetNearbyShrine() == this)
		{
			Hero->SetNearbyShrine(nullptr);
			if (ACrimsonZeroPlayerController* PC = Cast<ACrimsonZeroPlayerController>(Hero->GetController()))
			{
				PC->SetActiveDoorPrompt(FText::GetEmpty());
			}
		}
	}
}
