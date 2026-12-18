#include "CrimsonZeroCharacter.h"

#include "Animation/AnimSequence.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "CrimsonCollectibleActor.h"
#include "CrimsonDoorPortalActor.h"
#include "CrimsonEnemyActor.h"
#include "CrimsonRhythmCombatComponent.h"
#include "CrimsonZeroPlayerController.h"
#include "DitherOcclusionComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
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
	HairAttachmentMesh->SetStaticMesh(nullptr);
	HairAttachmentMesh->SetVisibility(false);

	WeaponAttachmentMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WeaponAttachmentMesh"));
	WeaponAttachmentMesh->SetupAttachment(GetMesh(), FName("hand_r"));
	WeaponAttachmentMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	WeaponAttachmentMesh->SetAbsolute(false, false, true);
	WeaponAttachmentMesh->SetWorldScale3D(FVector(1.0f));
}

void ACrimsonZeroCharacter::BeginPlay()
{
	Super::BeginPlay();

	CurrentHealth = MaxHealth;
	CurrentResonance = 50.0f;
	GetCharacterMovement()->MaxWalkSpeed = WalkMaxSpeed;
	ApplyHeroProfile(CurrentHero);
}

void ACrimsonZeroCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (HeavyAttackCooldown > 0.0f)
	{
		HeavyAttackCooldown = FMath::Max(0.0f, HeavyAttackCooldown - DeltaTime);
	}
	if (DashCooldown > 0.0f)
	{
		DashCooldown = FMath::Max(0.0f, DashCooldown - DeltaTime);
	}

	if (DashRemaining > 0.0f)
	{
		DashRemaining = FMath::Max(0.0f, DashRemaining - DeltaTime);
		AddActorWorldOffset(DashDirection * 1100.0f * DeltaTime, true);
	}

	TimeSinceLastCombat += DeltaTime;
	if (TimeSinceLastCombat >= 4.0f)
	{
		bool bAnyEngaged = false;
		for (TActorIterator<ACrimsonEnemyActor> It(GetWorld()); It; ++It)
		{
			if (It->IsEngaged())
			{
				bAnyEngaged = true;
				break;
			}
		}
		if (!bAnyEngaged)
		{
			AddResources(4.0f * DeltaTime, 6.0f * DeltaTime);
		}
	}

	if (WeaponSwingTimer > 0.0f)
	{
		WeaponSwingTimer = FMath::Max(0.0f, WeaponSwingTimer - DeltaTime);
		const float Alpha = 1.0f - (WeaponSwingTimer / FMath::Max(0.01f, WeaponSwingDuration));
		const float Arc = FMath::Sin(Alpha * PI);
		const float PitchDeg = bHeavySwing ? (-75.0f * Arc) : (-50.0f * Arc);
		const float YawDeg = bHeavySwing ? (120.0f * (Alpha - 0.5f)) : (85.0f * (Alpha - 0.5f));
		WeaponAttachmentMesh->SetRelativeRotation(FRotator(PitchDeg, YawDeg, 0.0f));
		if (WeaponSwingTimer <= 0.0f)
		{
			WeaponAttachmentMesh->SetRelativeRotation(FRotator::ZeroRotator);
		}
	}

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
	PlayerInputComponent->BindAction(TEXT("HeavyAttack"), IE_Pressed, this, &ACrimsonZeroCharacter::HandleHeavyAttack);
	PlayerInputComponent->BindAction(TEXT("Dash"), IE_Pressed, this, &ACrimsonZeroCharacter::HandleDash);
	PlayerInputComponent->BindAction(TEXT("SwitchWorld"), IE_Pressed, this, &ACrimsonZeroCharacter::HandleSwitchWorld);
	PlayerInputComponent->BindAction(TEXT("ReturnTitle"), IE_Pressed, this, &ACrimsonZeroCharacter::HandleReturnTitle);
}

void ACrimsonZeroCharacter::ApplyHeroProfile(ECrimsonHeroId Hero)
{
	CurrentHero = Hero;
	CurrentAnimState = ELocomotionAnimState::Idle;

	const TCHAR* SkeletalPath = nullptr;
	const TCHAR* WalkPath = nullptr;
	const TCHAR* RunPath = nullptr;
	const TCHAR* WeaponPath = nullptr;

	if (Hero == ECrimsonHeroId::Zero)
	{
		SkeletalPath = TEXT("/Game/Characters/Zero/SK_Zero");
		WalkPath = TEXT("/Game/Characters/Zero/Anim_Zero_Walk");
		RunPath = TEXT("/Game/Characters/Zero/Anim_Zero_Run");
		WeaponPath = TEXT("/Game/Environments/Academy/SM_Zero_BoStaff");
	}
	else
	{
		SkeletalPath = TEXT("/Game/Characters/Aria/SK_Aria");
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

	bUseExternalHairMesh = false;
	if (HairAttachmentMesh)
	{
		HairAttachmentMesh->SetStaticMesh(nullptr);
		HairAttachmentMesh->SetVisibility(false);
	}

	const FAttachmentTransformRules KeepWorldScaleRules(
		EAttachmentRule::SnapToTarget,
		EAttachmentRule::SnapToTarget,
		EAttachmentRule::KeepWorld,
		true);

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

void ACrimsonZeroCharacter::TakeCombatDamage(float Amount)
{
	if (DashRemaining > 0.0f || Amount <= 0.0f)
	{
		return;
	}

	TimeSinceLastCombat = 0.0f;
	CurrentHealth = FMath::Max(1.0f, CurrentHealth - Amount);
}

void ACrimsonZeroCharacter::AddResources(float HP, float Resonance)
{
	CurrentHealth = FMath::Clamp(CurrentHealth + HP, 0.0f, MaxHealth);
	CurrentResonance = FMath::Clamp(CurrentResonance + Resonance, 0.0f, MaxResonance);
}

void ACrimsonZeroCharacter::PerformLightStrike()
{
	TimeSinceLastCombat = 0.0f;
	WeaponSwingDuration = 0.28f;
	WeaponSwingTimer = WeaponSwingDuration;
	bHeavySwing = false;

	FBeatTimingResult TimingResult;
	if (RhythmCombatComponent)
	{
		TimingResult = RhythmCombatComponent->EvaluateBeatHit(RhythmCombatComponent->GetActiveFrequency());
		RhythmCombatComponent->TriggerManaCancellationPulse(0.65f, 0.35f);
	}

	float Damage = 22.0f;
	FString Popup = TEXT("GOOD! +60");
	switch (TimingResult.Grade)
	{
	case EMusicBeatGrade::Perfect:
		Damage = 35.0f;
		Popup = TEXT("PERFECT! +120");
		break;
	case EMusicBeatGrade::Good:
		Damage = 22.0f;
		Popup = TEXT("GOOD! +60");
		break;
	default:
		Damage = 12.0f;
		Popup = TEXT("OFF-BEAT");
		break;
	}

	if (ACrimsonZeroPlayerController* PC = Cast<ACrimsonZeroPlayerController>(GetController()))
	{
		PC->ShowHitGradePopup(Popup);
	}

	const FVector Forward = GetActorForwardVector();
	const FVector Origin = GetActorLocation();
	for (TActorIterator<ACrimsonEnemyActor> It(GetWorld()); It; ++It)
	{
		ACrimsonEnemyActor* Enemy = *It;
		if (Enemy->IsDefeated())
		{
			continue;
		}
		const FVector ToEnemy = Enemy->GetActorLocation() - Origin;
		const float Dist = ToEnemy.Size2D();
		if (Dist <= 260.0f)
		{
			const float Dot = FVector::DotProduct(Forward, ToEnemy.GetSafeNormal2D());
			if (Dot >= 0.2f || Dist <= 110.0f)
			{
				Enemy->ApplyHit(Damage, ToEnemy, TimingResult.Grade == EMusicBeatGrade::Perfect);
				AddResources(0.0f, 8.0f);
			}
		}
	}

	if (USoundBase* SlashSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/SFX/Combat/SFX_Combat_Slash_01")))
	{
		UGameplayStatics::PlaySoundAtLocation(this, SlashSound, GetActorLocation());
	}
}

void ACrimsonZeroCharacter::PerformHeavyCleave()
{
	if (HeavyAttackCooldown > 0.0f || CurrentResonance < 25.0f)
	{
		return;
	}

	TimeSinceLastCombat = 0.0f;
	CurrentResonance = FMath::Max(0.0f, CurrentResonance - 25.0f);
	HeavyAttackCooldown = 2.0f;
	WeaponSwingDuration = 0.38f;
	WeaponSwingTimer = WeaponSwingDuration;
	bHeavySwing = true;

	if (RhythmCombatComponent)
	{
		RhythmCombatComponent->TriggerManaCancellationPulse(1.0f, 0.65f);
		RhythmCombatComponent->AddStylePoints(140.0f);
	}

	if (ACrimsonZeroPlayerController* PC = Cast<ACrimsonZeroPlayerController>(GetController()))
	{
		PC->ShowHitGradePopup(TEXT("CRIMSON CLEAVE!"));
	}

	const FVector Origin = GetActorLocation();
	for (TActorIterator<ACrimsonEnemyActor> It(GetWorld()); It; ++It)
	{
		ACrimsonEnemyActor* Enemy = *It;
		if (Enemy->IsDefeated())
		{
			continue;
		}
		const FVector ToEnemy = Enemy->GetActorLocation() - Origin;
		if (ToEnemy.Size2D() <= 380.0f)
		{
			Enemy->ApplyHit(60.0f, ToEnemy, true);
		}
	}

	if (USoundBase* CleaveSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/SFX/Combat/SFX_Combat_Cleave_01")))
	{
		UGameplayStatics::PlaySoundAtLocation(this, CleaveSound, GetActorLocation());
	}
}

void ACrimsonZeroCharacter::PerformRhythmDash()
{
	if (DashCooldown > 0.0f)
	{
		return;
	}

	TimeSinceLastCombat = 0.0f;
	DashCooldown = 0.65f;
	DashRemaining = 0.22f;

	FVector InputDir = GetLastMovementInputVector();
	DashDirection = InputDir.IsNearlyZero() ? GetActorForwardVector() : InputDir.GetSafeNormal2D();

	bool bPerfectDodge = false;
	const FVector Origin = GetActorLocation();
	for (TActorIterator<ACrimsonEnemyActor> It(GetWorld()); It; ++It)
	{
		ACrimsonEnemyActor* Enemy = *It;
		if (!Enemy->IsDefeated() && Enemy->IsTelegraphing())
		{
			if (FVector::Dist2D(Origin, Enemy->GetActorLocation()) <= 420.0f)
			{
				bPerfectDodge = true;
				break;
			}
		}
	}

	if (bPerfectDodge)
	{
		if (RhythmCombatComponent)
		{
			RhythmCombatComponent->AddStylePoints(150.0f);
		}
		if (ACrimsonZeroPlayerController* PC = Cast<ACrimsonZeroPlayerController>(GetController()))
		{
			PC->ShowHitGradePopup(TEXT("PERFECT DODGE!"));
		}
	}

	if (USoundBase* DashSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/SFX/Combat/SFX_Combat_Dash_01")))
	{
		UGameplayStatics::PlaySoundAtLocation(this, DashSound, GetActorLocation());
	}
}

void ACrimsonZeroCharacter::SetNearbyDoor(ACrimsonDoorPortalActor* Door)
{
	NearbyDoor = Door;
}

void ACrimsonZeroCharacter::SetNearbyShrine(ACrimsonCollectibleActor* Shrine)
{
	NearbyShrine = Shrine;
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
	if (ACrimsonCollectibleActor* Shrine = NearbyShrine.Get())
	{
		Shrine->ActivateShrine(this);
		return;
	}

	if (ACrimsonDoorPortalActor* Door = NearbyDoor.Get())
	{
		Door->ToggleDoor();
	}
}

void ACrimsonZeroCharacter::HandleAttack()
{
	PerformLightStrike();
}

void ACrimsonZeroCharacter::HandleHeavyAttack()
{
	PerformHeavyCleave();
}

void ACrimsonZeroCharacter::HandleDash()
{
	PerformRhythmDash();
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
