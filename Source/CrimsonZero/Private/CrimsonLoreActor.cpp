#include "CrimsonLoreActor.h"

#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "CrimsonZeroCharacter.h"
#include "CrimsonZeroPlayerController.h"
#include "Kismet/GameplayStatics.h"

ACrimsonLoreActor::ACrimsonLoreActor()
{
	PrimaryActorTick.bCanEverTick = false;

	RootScene = CreateDefaultSubobject<USceneComponent>(TEXT("RootScene"));
	SetRootComponent(RootScene);

	PedestalMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PedestalMesh"));
	PedestalMesh->SetupAttachment(RootScene);
	PedestalMesh->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);

	TriggerSphere = CreateDefaultSubobject<USphereComponent>(TEXT("TriggerSphere"));
	TriggerSphere->SetupAttachment(RootScene);
	TriggerSphere->SetSphereRadius(220.0f);
	TriggerSphere->SetCollisionProfileName(TEXT("Trigger"));

	BeaconLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("BeaconLight"));
	BeaconLight->SetupAttachment(RootScene);
	BeaconLight->SetMobility(EComponentMobility::Movable);
	BeaconLight->SetIntensityUnits(ELightUnits::Lumens);
	BeaconLight->SetIntensity(600.0f);
	BeaconLight->SetLightColor(FLinearColor(0.35f, 0.82f, 1.0f));
	BeaconLight->SetAttenuationRadius(520.0f);
}

void ACrimsonLoreActor::BeginPlay()
{
	Super::BeginPlay();

	TriggerSphere->OnComponentBeginOverlap.AddDynamic(this, &ACrimsonLoreActor::HandleBeginOverlap);
	TriggerSphere->OnComponentEndOverlap.AddDynamic(this, &ACrimsonLoreActor::HandleEndOverlap);
}

void ACrimsonLoreActor::Interact(ACrimsonZeroCharacter* Interactor)
{
	if (!Interactor)
	{
		return;
	}

	if (bIsFastTravelPortal && !TargetMapPath.IsEmpty())
	{
		UGameplayStatics::SetGlobalTimeDilation(GetWorld(), 1.0f);
		UGameplayStatics::OpenLevel(this, FName(*TargetMapPath));
		return;
	}

	if (ACrimsonZeroPlayerController* PC = Cast<ACrimsonZeroPlayerController>(Interactor->GetController()))
	{
		PC->OpenLoreOverlay(LoreId, LoreTitle, LoreBody);
	}
}

void ACrimsonLoreActor::HandleBeginOverlap(
	UPrimitiveComponent* OverlappedComp,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex,
	bool bFromSweep,
	const FHitResult& SweepResult)
{
	if (ACrimsonZeroCharacter* Hero = Cast<ACrimsonZeroCharacter>(OtherActor))
	{
		Hero->SetNearbyLore(this);
		if (ACrimsonZeroPlayerController* PC = Cast<ACrimsonZeroPlayerController>(Hero->GetController()))
		{
			PC->SetActiveDoorPrompt(InteractPrompt);
		}
	}
}

void ACrimsonLoreActor::HandleEndOverlap(
	UPrimitiveComponent* OverlappedComp,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex)
{
	if (ACrimsonZeroCharacter* Hero = Cast<ACrimsonZeroCharacter>(OtherActor))
	{
		if (Hero->GetNearbyLore() == this)
		{
			Hero->SetNearbyLore(nullptr);
			if (ACrimsonZeroPlayerController* PC = Cast<ACrimsonZeroPlayerController>(Hero->GetController()))
			{
				PC->SetActiveDoorPrompt(FText::GetEmpty());
			}
		}
	}
}
