#include "CrimsonDoorPortalActor.h"

#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "CrimsonZeroCharacter.h"
#include "CrimsonZeroPlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

ACrimsonDoorPortalActor::ACrimsonDoorPortalActor()
{
	PrimaryActorTick.bCanEverTick = true;

	RootScene = CreateDefaultSubobject<USceneComponent>(TEXT("RootScene"));
	SetRootComponent(RootScene);

	DoorFrameMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DoorFrameMesh"));
	DoorFrameMesh->SetupAttachment(RootScene);

	DoorHinge = CreateDefaultSubobject<USceneComponent>(TEXT("DoorHinge"));
	DoorHinge->SetupAttachment(DoorFrameMesh);

	DoorLeafMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DoorLeafMesh"));
	DoorLeafMesh->SetupAttachment(DoorHinge);

	InteractTrigger = CreateDefaultSubobject<UBoxComponent>(TEXT("InteractTrigger"));
	InteractTrigger->SetupAttachment(DoorFrameMesh);
	InteractTrigger->SetBoxExtent(FVector(130.0f, 130.0f, 120.0f));
	InteractTrigger->SetCollisionProfileName(TEXT("Trigger"));

	ExteriorThresholdTrigger = CreateDefaultSubobject<UBoxComponent>(TEXT("ExteriorThresholdTrigger"));
	ExteriorThresholdTrigger->SetupAttachment(DoorFrameMesh);
	ExteriorThresholdTrigger->SetBoxExtent(FVector(180.0f, 180.0f, 120.0f));
	ExteriorThresholdTrigger->SetRelativeLocation(FVector(220.0f, 0.0f, 100.0f));
	ExteriorThresholdTrigger->SetCollisionProfileName(TEXT("Trigger"));
}

void ACrimsonDoorPortalActor::BeginPlay()
{
	Super::BeginPlay();

	InteractTrigger->OnComponentBeginOverlap.AddDynamic(this, &ACrimsonDoorPortalActor::HandleInteractBeginOverlap);
	InteractTrigger->OnComponentEndOverlap.AddDynamic(this, &ACrimsonDoorPortalActor::HandleInteractEndOverlap);
	ExteriorThresholdTrigger->OnComponentBeginOverlap.AddDynamic(this, &ACrimsonDoorPortalActor::HandleExteriorThresholdBeginOverlap);

	CurrentHingeAngle = bIsOpen ? OpenAngleDeg : 0.0f;
	DoorHinge->SetRelativeRotation(FRotator(0.0f, CurrentHingeAngle, 0.0f));
}

void ACrimsonDoorPortalActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	const float TargetAngle = bIsOpen ? OpenAngleDeg : 0.0f;
	if (!FMath::IsNearlyEqual(CurrentHingeAngle, TargetAngle, 0.05f))
	{
		CurrentHingeAngle = FMath::FInterpTo(CurrentHingeAngle, TargetAngle, DeltaTime, SwingInterpSpeed);
		DoorHinge->SetRelativeRotation(FRotator(0.0f, CurrentHingeAngle, 0.0f));
	}
}

void ACrimsonDoorPortalActor::ToggleDoor()
{
	SetDoorOpen(!bIsOpen);
}

void ACrimsonDoorPortalActor::SetDoorOpen(bool bOpen)
{
	if (bIsOpen == bOpen)
	{
		return;
	}

	bIsOpen = bOpen;

	if (USoundBase* DoorSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/SFX/Environment/SFX_Env_DoorOpen_01")))
	{
		UGameplayStatics::PlaySoundAtLocation(this, DoorSound, GetActorLocation());
	}
}

void ACrimsonDoorPortalActor::HandleInteractBeginOverlap(
	UPrimitiveComponent* OverlappedComp,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex,
	bool bFromSweep,
	const FHitResult& SweepResult)
{
	if (ACrimsonZeroCharacter* Hero = Cast<ACrimsonZeroCharacter>(OtherActor))
	{
		Hero->SetNearbyDoor(this);
		if (ACrimsonZeroPlayerController* PC = Cast<ACrimsonZeroPlayerController>(Hero->GetController()))
		{
			PC->SetActiveDoorPrompt(PromptText);
		}
	}
}

void ACrimsonDoorPortalActor::HandleInteractEndOverlap(
	UPrimitiveComponent* OverlappedComp,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex)
{
	if (ACrimsonZeroCharacter* Hero = Cast<ACrimsonZeroCharacter>(OtherActor))
	{
		if (Hero->GetNearbyDoor() == this)
		{
			Hero->SetNearbyDoor(nullptr);
			if (ACrimsonZeroPlayerController* PC = Cast<ACrimsonZeroPlayerController>(Hero->GetController()))
			{
				PC->SetActiveDoorPrompt(FText::GetEmpty());
			}
		}
	}
}

void ACrimsonDoorPortalActor::HandleExteriorThresholdBeginOverlap(
	UPrimitiveComponent* OverlappedComp,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex,
	bool bFromSweep,
	const FHitResult& SweepResult)
{
	if (bExteriorThresholdTriggered)
	{
		return;
	}

	if (ACrimsonZeroCharacter* Hero = Cast<ACrimsonZeroCharacter>(OtherActor))
	{
		bExteriorThresholdTriggered = true;
		if (ACrimsonZeroPlayerController* PC = Cast<ACrimsonZeroPlayerController>(Hero->GetController()))
		{
			PC->NotifyExteriorZoneEntered(ExteriorZoneBanner, ExteriorMusicTrackHint);
		}
	}
}
