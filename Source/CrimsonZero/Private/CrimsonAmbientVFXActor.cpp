#include "CrimsonAmbientVFXActor.h"

#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "UObject/ConstructorHelpers.h"

ACrimsonAmbientVFXActor::ACrimsonAmbientVFXActor()
{
	PrimaryActorTick.bCanEverTick = true;

	RootScene = CreateDefaultSubobject<USceneComponent>(TEXT("RootScene"));
	SetRootComponent(RootScene);

	NiagaraComp = CreateDefaultSubobject<UNiagaraComponent>(TEXT("NiagaraComp"));
	NiagaraComp->SetupAttachment(RootScene);
	NiagaraComp->bAutoActivate = false;

	AmbientLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("AmbientLight"));
	AmbientLight->SetupAttachment(RootScene);
	AmbientLight->SetMobility(EComponentMobility::Movable);
	AmbientLight->SetIntensityUnits(ELightUnits::Lumens);
	AmbientLight->SetIntensity(0.0f);
	AmbientLight->SetAttenuationRadius(LightRadius);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMeshFinder(TEXT("/Engine/BasicShapes/Sphere"));
	UStaticMesh* SphereMesh = SphereMeshFinder.Succeeded() ? SphereMeshFinder.Object : nullptr;

	for (int32 Index = 0; Index < 3; ++Index)
	{
		const FName CompName(*FString::Printf(TEXT("MoteMesh_%d"), Index));
		UStaticMeshComponent* Mote = CreateDefaultSubobject<UStaticMeshComponent>(CompName);
		Mote->SetupAttachment(RootScene);
		Mote->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mote->SetCastShadow(false);
		Mote->SetRelativeScale3D(FVector(0.05f));
		if (SphereMesh)
		{
			Mote->SetStaticMesh(SphereMesh);
		}
		MoteMeshes.Add(Mote);
	}
}

void ACrimsonAmbientVFXActor::BeginPlay()
{
	Super::BeginPlay();

	AmbientLight->SetLightColor(MotesColor);
	AmbientLight->SetAttenuationRadius(LightRadius);
	AmbientLight->SetIntensity(FMath::Max(0.0f, LightIntensityLumens));
	AmbientLight->SetVisibility(LightIntensityLumens > 0.0f);

	bool bNiagaraLoaded = false;
	if (!NiagaraAssetPath.IsEmpty())
	{
		if (UNiagaraSystem* NS = Cast<UNiagaraSystem>(StaticLoadObject(UNiagaraSystem::StaticClass(), nullptr, *NiagaraAssetPath)))
		{
			NiagaraComp->SetAsset(NS);
			NiagaraComp->Activate(true);
			bNiagaraLoaded = true;
		}
	}

	for (UStaticMeshComponent* Mote : MoteMeshes)
	{
		if (Mote)
		{
			Mote->SetVisibility(!bNiagaraLoaded);
			if (!bNiagaraLoaded)
			{
				if (UMaterialInstanceDynamic* DMI = Mote->CreateAndSetMaterialInstanceDynamic(0))
				{
					DMI->SetVectorParameterValue(TEXT("BaseColor"), MotesColor);
					DMI->SetVectorParameterValue(TEXT("EmissiveColor"), MotesColor * 4.0f);
				}
			}
		}
	}
}

void ACrimsonAmbientVFXActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	DriftTime += DeltaTime * DriftSpeed;
	for (int32 Index = 0; Index < MoteMeshes.Num(); ++Index)
	{
		UStaticMeshComponent* Mote = MoteMeshes[Index];
		if (!Mote || !Mote->IsVisible())
		{
			continue;
		}

		const float Phase = DriftTime + static_cast<float>(Index) * (2.094395f);
		const float X = FMath::Cos(Phase) * DriftRadiusCm * 0.65f;
		const float Y = FMath::Sin(Phase * 1.15f) * DriftRadiusCm * 0.65f;
		const float Z = FMath::Fmod(DriftTime * 42.0f + static_cast<float>(Index) * 55.0f, 160.0f) + 15.0f;
		Mote->SetRelativeLocation(FVector(X, Y, Z));
	}
}
