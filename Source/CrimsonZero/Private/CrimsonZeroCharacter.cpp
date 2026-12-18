#include "CrimsonZeroCharacter.h"

#include "Animation/AnimSequence.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "CrimsonDoorPortalActor.h"
#include "CrimsonRhythmCombatComponent.h"
#include "DitherOcclusionComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "GameFramework/SpringArmComponent.h"
#include "HairPhysicsComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

ACrimsonZeroCharacter::ACrimsonZeroCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, 540.0f, 0.0f);
	GetCharacterMovement()->MaxWalkSpeed = WalkMaxSpeed;
	GetCharacterMovement()->JumpZVelocity = 520.0f;
	GetCharacterMovement()->AirControl = 0.35f;

	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	GetMesh()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 240.0f;
	CameraBoom->bUsePawnControlRotation = true;
	CameraBoom->bEnableCameraLag = true;
	CameraBoom->CameraLagSpeed = 10.0f;
	CameraBoom->bDoCollisionTest = true;
	CameraBoom->ProbeChannel = ECC_Camera;
	CameraBoom->ProbeSize = 8.0f;
	CameraBoom->SocketOffset = FVector(0.0f, 40.0f, 68.0f);

	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;

	DitherOcclusionComponent = CreateDefaultSubobject<UDitherOcclusionComponent>(TEXT("DitherOcclusionComponent"));
	DitherOcclusionComponent->bOcclusionEnabled = true;
	DitherOcclusionComponent->SweepRadiusCm = 28.0f;
	DitherOcclusionComponent->MinWallOpacity = 0.25f;

	RhythmCombatComponent = CreateDefaultSubobject<UCrimsonRhythmCombatComponent>(TEXT("RhythmCombatComponent"));
	HairPhysicsComponent = CreateDefaultSubobject<UHairPhysicsComponent>(TEXT("HairPhysicsComponent"));

	HairAttachmentMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HairAttachmentMesh"));
	HairAttachmentMesh->SetupAttachment(GetMesh(), FName("head"));
	HairAttachmentMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HairAttachmentMesh->SetAbsolute(false, false, true);
	HairAttachmentMesh->SetWorldScale3D(FVector(1.0f));
	HairAttachmentMesh->SetRelativeLocation(FVector::ZeroVector);
	HairAttachmentMesh->SetRelativeRotation(FRotator(0.0f, -90.0f, -90.0f));

	WeaponAttachmentMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WeaponAttachmentMesh"));
	WeaponAttachmentMesh->SetupAttachment(GetMesh(), FName("hand_r"));
	WeaponAttachmentMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	WeaponAttachmentMesh->SetAbsolute(false, false, true);
	WeaponAttachmentMesh->SetWorldScale3D(FVector(1.0f));
}

void ACrimsonZeroCharacter::BeginPlay()
{
	Super::BeginPlay();

	GetCharacterMovement()->MaxWalkSpeed = WalkMaxSpeed;
	ApplyHeroProfile(CurrentHero);
}

void ACrimsonZeroCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	UpdateLocomotionAnimation();
}

void ACrimsonZeroCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	check(PlayerInputComponent);

	PlayerInputComponent->BindAxis(TEXT("MoveForward"), this, &ACrimsonZeroCharacter::MoveForward);
	PlayerInputComponent->BindAxis(TEXT("MoveRight"), this, &ACrimsonZeroCharacter::MoveRight);
	PlayerInputComponent->BindAxis(TEXT("Turn"), this, &ACrimsonZeroCharacter::Turn);
	PlayerInputComponent->BindAxis(TEXT("LookUp"), this, &ACrimsonZeroCharacter::LookUp);

	PlayerInputComponent->BindAction(TEXT("Jump"), IE_Pressed, this, &ACharacter::Jump);
	PlayerInputComponent->BindAction(TEXT("Jump"), IE_Released, this, &ACharacter::StopJumping);

	PlayerInputComponent->BindAction(TEXT("Sprint"), IE_Pressed, this, &ACrimsonZeroCharacter::StartSprint);
	PlayerInputComponent->BindAction(TEXT("Sprint"), IE_Released, this, &ACrimsonZeroCharacter::StopSprint);

	PlayerInputComponent->BindAction(TEXT("Interact"), IE_Pressed, this, &ACrimsonZeroCharacter::HandleInteract);
	PlayerInputComponent->BindAction(TEXT("Attack"), IE_Pressed, this, &ACrimsonZeroCharacter::HandleAttack);
	PlayerInputComponent->BindAction(TEXT("SwitchWorld"), IE_Pressed, this, &ACrimsonZeroCharacter::HandleSwitchWorld);
	PlayerInputComponent->BindAction(TEXT("ReturnTitle"), IE_Pressed, this, &ACrimsonZeroCharacter::HandleReturnTitle);
}

void ACrimsonZeroCharacter::ApplyHeroProfile(ECrimsonHeroId Hero)
{
	CurrentHero = Hero;
	CurrentAnimState = ELocomotionAnimState::Idle;

	const TCHAR* SkeletalPath = nullptr;
	const TCHAR* HairPath = nullptr;
	const TCHAR* WalkPath = nullptr;
	const TCHAR* RunPath = nullptr;
	const TCHAR* WeaponPath = nullptr;

	if (Hero == ECrimsonHeroId::Zero)
	{
		SkeletalPath = TEXT("/Game/Characters/Zero/SK_Zero");
		HairPath = TEXT("/Game/Characters/Zero/SM_Zero_Hair_ShortFlow");
		WalkPath = TEXT("/Game/Characters/Zero/Anim_Zero_Walk");
		RunPath = TEXT("/Game/Characters/Zero/Anim_Zero_Run");
		WeaponPath = TEXT("/Game/Environments/Academy/SM_Zero_BoStaff");
	}
	else
	{
		SkeletalPath = TEXT("/Game/Characters/Aria/SK_Aria");
		HairPath = TEXT("/Game/Characters/Aria/SM_Aria_Hair_LongSilk");
		WalkPath = TEXT("/Game/Characters/Aria/Anim_Aria_Walk");
		RunPath = TEXT("/Game/Characters/Aria/Anim_Aria_Run");
		WeaponPath = TEXT("/Game/Weapons/SM_Crimson_Sword_Standard");
	}

	if (USkeletalMesh* LoadedSK = Cast<USkeletalMesh>(StaticLoadObject(USkeletalMesh::StaticClass(), nullptr, SkeletalPath)))
	{
		GetMesh()->SetSkeletalMesh(LoadedSK);
		GetMesh()->SetRelativeLocation(FVector(0.0f, 0.0f, -GetCapsuleComponent()->GetScaledCapsuleHalfHeight()));
		GetMesh()->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));
	}

	const FAttachmentTransformRules KeepWorldScaleRules(
		EAttachmentRule::SnapToTarget,
		EAttachmentRule::SnapToTarget,
		EAttachmentRule::KeepWorld,
		true);

	if (UStaticMesh* LoadedHair = Cast<UStaticMesh>(StaticLoadObject(UStaticMesh::StaticClass(), nullptr, HairPath)))
	{
		HairAttachmentMesh->SetStaticMesh(LoadedHair);
		HairAttachmentMesh->SetAbsolute(false, false, true);
		HairAttachmentMesh->AttachToComponent(GetMesh(), KeepWorldScaleRules, FName("head"));
		HairAttachmentMesh->SetWorldScale3D(FVector(1.0f));
		HairAttachmentMesh->SetRelativeLocation(FVector::ZeroVector);
		HairAttachmentMesh->SetRelativeRotation(FRotator(0.0f, -90.0f, -90.0f));
	}

	if (UStaticMesh* LoadedWeapon = Cast<UStaticMesh>(StaticLoadObject(UStaticMesh::StaticClass(), nullptr, WeaponPath)))
	{
		WeaponAttachmentMesh->SetStaticMesh(LoadedWeapon);
		WeaponAttachmentMesh->SetAbsolute(false, false, true);
		WeaponAttachmentMesh->AttachToComponent(GetMesh(), KeepWorldScaleRules, FName("hand_r"));
		WeaponAttachmentMesh->SetWorldScale3D(FVector(1.0f));
	}

	WalkAnim = Cast<UAnimSequence>(StaticLoadObject(UAnimSequence::StaticClass(), nullptr, WalkPath));
	RunAnim = Cast<UAnimSequence>(StaticLoadObject(UAnimSequence::StaticClass(), nullptr, RunPath));

	if (WalkAnim)
	{
		GetMesh()->PlayAnimation(WalkAnim, true);
		GetMesh()->SetPlayRate(0.0f);
	}
}

void ACrimsonZeroCharacter::SetNearbyDoor(ACrimsonDoorPortalActor* Door)
{
	NearbyDoor = Door;
}

void ACrimsonZeroCharacter::MoveForward(float Value)
{
	if (Controller && !FMath::IsNearlyZero(Value))
	{
		const FRotator YawRot(0.0f, Controller->GetControlRotation().Yaw, 0.0f);
		const FVector ForwardDir = FRotationMatrix(YawRot).GetUnitAxis(EAxis::X);
		AddMovementInput(ForwardDir, Value);
	}
}

void ACrimsonZeroCharacter::MoveRight(float Value)
{
	if (Controller && !FMath::IsNearlyZero(Value))
	{
		const FRotator YawRot(0.0f, Controller->GetControlRotation().Yaw, 0.0f);
		const FVector RightDir = FRotationMatrix(YawRot).GetUnitAxis(EAxis::Y);
		AddMovementInput(RightDir, Value);
	}
}

void ACrimsonZeroCharacter::Turn(float Value)
{
	AddControllerYawInput(Value);
}

void ACrimsonZeroCharacter::LookUp(float Value)
{
	AddControllerPitchInput(Value);
}

void ACrimsonZeroCharacter::StartSprint()
{
	GetCharacterMovement()->MaxWalkSpeed = SprintMaxSpeed;
}

void ACrimsonZeroCharacter::StopSprint()
{
	GetCharacterMovement()->MaxWalkSpeed = WalkMaxSpeed;
}

void ACrimsonZeroCharacter::HandleInteract()
{
	if (ACrimsonDoorPortalActor* Door = NearbyDoor.Get())
	{
		Door->ToggleDoor();
	}
}

void ACrimsonZeroCharacter::HandleAttack()
{
	if (RhythmCombatComponent)
	{
		RhythmCombatComponent->EvaluateBeatHit(RhythmCombatComponent->GetActiveFrequency());
		RhythmCombatComponent->TriggerManaCancellationPulse(0.85f, 0.45f);
	}

	if (USoundBase* SlashSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/SFX/Combat/SFX_Combat_Slash_01")))
	{
		UGameplayStatics::PlaySoundAtLocation(this, SlashSound, GetActorLocation());
	}
}

void ACrimsonZeroCharacter::HandleSwitchWorld()
{
	const FString CurrentMap = UGameplayStatics::GetCurrentLevelName(this, true);
	if (CurrentMap.Contains(TEXT("Aria"), ESearchCase::IgnoreCase))
	{
		UGameplayStatics::OpenLevel(this, FName(TEXT("/Game/Maps/L_Zero_Academy")));
	}
	else
	{
		UGameplayStatics::OpenLevel(this, FName(TEXT("/Game/Maps/L_Aria_Forest")));
	}
}

void ACrimsonZeroCharacter::HandleReturnTitle()
{
	UGameplayStatics::OpenLevel(this, FName(TEXT("/Game/Maps/L_TitleScreen")));
}

void ACrimsonZeroCharacter::UpdateLocomotionAnimation()
{
	const float Speed2D = GetVelocity().Size2D();
	ELocomotionAnimState DesiredState = ELocomotionAnimState::Idle;

	if (Speed2D >= RunAnimThresholdCmS && RunAnim)
	{
		DesiredState = ELocomotionAnimState::Run;
	}
	else if (Speed2D >= 20.0f && WalkAnim)
	{
		DesiredState = ELocomotionAnimState::Walk;
	}

	if (DesiredState == CurrentAnimState)
	{
		return;
	}

	CurrentAnimState = DesiredState;
	switch (CurrentAnimState)
	{
	case ELocomotionAnimState::Run:
		if (RunAnim)
		{
			GetMesh()->PlayAnimation(RunAnim, true);
			GetMesh()->SetPlayRate(1.0f);
		}
		break;

	case ELocomotionAnimState::Walk:
		if (WalkAnim)
		{
			GetMesh()->PlayAnimation(WalkAnim, true);
			GetMesh()->SetPlayRate(1.0f);
		}
		break;

	case ELocomotionAnimState::Idle:
	default:
		GetMesh()->SetPlayRate(0.0f);
		break;
	}
}
