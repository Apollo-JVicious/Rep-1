#include "CrimsonZeroCharacter.h"

#include "Animation/AnimSequence.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "CrimsonCollectibleActor.h"
#include "CrimsonDoorPortalActor.h"
#include "CrimsonEnemyActor.h"
#include "CrimsonLoreActor.h"
#include "CrimsonRhythmCombatComponent.h"
#include "CrimsonZeroPlayerController.h"
#include "DitherOcclusionComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "GameFramework/SpringArmComponent.h"
#include "HairPhysicsComponent.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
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
	FollowCamera->FieldOfView = 90.0f;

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
	WeaponAttachmentMesh->SetupAttachment(GetMesh(), FName("spine_03"));
	WeaponAttachmentMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	WeaponAttachmentMesh->SetAbsolute(false, false, true);
	WeaponAttachmentMesh->SetWorldScale3D(FVector(1.0f));

	WeaponGlowLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("WeaponGlowLight"));
	WeaponGlowLight->SetupAttachment(WeaponAttachmentMesh);
	WeaponGlowLight->SetMobility(EComponentMobility::Movable);
	WeaponGlowLight->SetIntensityUnits(ELightUnits::Lumens);
	WeaponGlowLight->SetIntensity(0.0f);
	WeaponGlowLight->SetAttenuationRadius(360.0f);
}

void ACrimsonZeroCharacter::BeginPlay()
{
	Super::BeginPlay();

	CurrentHealth = MaxHealth;
	CurrentResonance = 50.0f;
	bIsDefeated = false;
	UpdateMovementSpeed();
	ApplyHeroProfile(CurrentHero);
}

void ACrimsonZeroCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		UGameplayStatics::SetGlobalTimeDilation(World, 1.0f);
	}
	CustomTimeDilation = 1.0f;
	for (const TWeakObjectPtr<ACrimsonEnemyActor>& WeakEnemy : HitStopEnemies)
	{
		if (ACrimsonEnemyActor* Enemy = WeakEnemy.Get())
		{
			Enemy->CustomTimeDilation = 1.0f;
		}
	}
	HitStopEnemies.Empty();

	Super::EndPlay(EndPlayReason);
}

void ACrimsonZeroCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	const float UnscaledWorldDelta = GetWorld() ? GetWorld()->GetDeltaSeconds() : DeltaTime;

	// Defensive Void-Fall Recovery
	if (!bIsDefeated && GetActorLocation().Z < -1200.0f)
	{
		UE_LOG(LogTemp, Warning, TEXT("CrimsonZeroCharacter fell below Z=-1200 (%s); recovering to Sanctuary interior."), *GetName());
		const FString CurrentMap = UGameplayStatics::GetCurrentLevelName(this, true);
		const bool bIsAriaMap = CurrentMap.Contains(TEXT("Aria"), ESearchCase::IgnoreCase);
		const FVector SafeLoc = bIsAriaMap ? FVector(0.0f, -30.0f, 118.0f) : FVector(0.0f, -30.0f, 102.0f);
		GetCharacterMovement()->StopMovementImmediately();
		SetActorLocation(SafeLoc, false, nullptr, ETeleportType::TeleportPhysics);
		SetActorRotation(FRotator(0.0f, 90.0f, 0.0f));
	}

	// Hit-stop micro-freeze recovery (uses real world delta so 0.08x dilation doesn't stall timer)
	if (HitStopRemaining > 0.0f)
	{
		HitStopRemaining = FMath::Max(0.0f, HitStopRemaining - UnscaledWorldDelta);
		if (HitStopRemaining <= 0.0f)
		{
			CustomTimeDilation = 1.0f;
			for (const TWeakObjectPtr<ACrimsonEnemyActor>& WeakEnemy : HitStopEnemies)
			{
				if (ACrimsonEnemyActor* Enemy = WeakEnemy.Get())
				{
					Enemy->CustomTimeDilation = 1.0f;
				}
			}
			HitStopEnemies.Empty();
		}
	}

	// Defeat & Sanctuary Respawn timer
	if (bIsDefeated)
	{
		RespawnTimerRemaining = FMath::Max(0.0f, RespawnTimerRemaining - UnscaledWorldDelta);
		if (RespawnTimerRemaining <= 0.0f)
		{
			bIsDefeated = false;
			CurrentHealth = MaxHealth;
			CurrentResonance = 50.0f;
			DeactivateCrimsonAwakening();

			for (TActorIterator<ACrimsonEnemyActor> It(GetWorld()); It; ++It)
			{
				It->ResetEnemy();
			}

			if (ACrimsonZeroPlayerController* PC = Cast<ACrimsonZeroPlayerController>(GetController()))
			{
				PC->NotifyWaveReset();
				PC->CZ_TeleportInterior();
			}
		}
		return;
	}

	// Camera punch smooth decay
	if (CameraPunchRemaining > 0.0f)
	{
		CameraPunchRemaining = FMath::Max(0.0f, CameraPunchRemaining - UnscaledWorldDelta);
	}
	const float TargetFOV = (CameraPunchRemaining > 0.0f) ? 96.0f : 90.0f;
	const float TargetArm = (CameraPunchRemaining > 0.0f) ? 222.0f : 240.0f;
	FollowCamera->FieldOfView = FMath::FInterpTo(FollowCamera->FieldOfView, TargetFOV, UnscaledWorldDelta, 14.0f);
	CameraBoom->TargetArmLength = FMath::FInterpTo(CameraBoom->TargetArmLength, TargetArm, UnscaledWorldDelta, 14.0f);

	// Weapon glow light flare decay (or persistent crimson glow during Aria's Awakening)
	if (WeaponGlowFlareRemaining > 0.0f)
	{
		WeaponGlowFlareRemaining = FMath::Max(0.0f, WeaponGlowFlareRemaining - UnscaledWorldDelta);
		if (WeaponGlowFlareRemaining <= 0.0f)
		{
			if (bCrimsonAwakeningActive)
			{
				WeaponGlowLight->SetLightColor(FLinearColor(1.0f, 0.14f, 0.08f));
				WeaponGlowLight->SetIntensity(1200.0f);
			}
			else
			{
				WeaponGlowLight->SetIntensity(0.0f);
			}
		}
	}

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

	if (AutoWalkRemaining > 0.0f)
	{
		AutoWalkRemaining = FMath::Max(0.0f, AutoWalkRemaining - DeltaTime);
		AddMovementInput(GetActorForwardVector(), 1.0f);
	}

	// Aria Crimson Awakening drain
	if (bCrimsonAwakeningActive)
	{
		CurrentResonance = FMath::Max(0.0f, CurrentResonance - 9.0f * DeltaTime);
		if (CurrentResonance <= 0.0f)
		{
			DeactivateCrimsonAwakening();
		}
	}

	// Zero's 0.5s Telegraph Sight Focus Highlight
	bool bShouldTelegraphSight = false;
	bool bAnyEngaged = false;
	const FVector Origin = GetActorLocation();
	for (TActorIterator<ACrimsonEnemyActor> It(GetWorld()); It; ++It)
	{
		ACrimsonEnemyActor* Enemy = *It;
		if (Enemy->IsDefeated())
		{
			continue;
		}
		if (Enemy->IsEngaged())
		{
			bAnyEngaged = true;
		}
		if (CurrentHero == ECrimsonHeroId::Zero && Enemy->IsTelegraphing())
		{
			if (FVector::Dist2D(Origin, Enemy->GetActorLocation()) <= 700.0f)
			{
				bShouldTelegraphSight = true;
			}
		}
	}

	if (bShouldTelegraphSight != bTelegraphSightActive)
	{
		bTelegraphSightActive = bShouldTelegraphSight;
		UGameplayStatics::SetGlobalTimeDilation(GetWorld(), bTelegraphSightActive ? 0.72f : 1.0f);
	}

	TimeSinceLastCombat += DeltaTime;
	if (TimeSinceLastCombat >= 4.0f && !bAnyEngaged && !bCrimsonAwakeningActive)
	{
		AddResources(4.0f * DeltaTime, 6.0f * DeltaTime);
	}

	if (WeaponSwingTimer > 0.0f)
	{
		WeaponSwingTimer = FMath::Max(0.0f, WeaponSwingTimer - DeltaTime);
		const float Alpha = 1.0f - (WeaponSwingTimer / FMath::Max(0.01f, WeaponSwingDuration));
		const float Arc = FMath::Sin(Alpha * PI);
		const float PitchDeg = bHeavySwing ? (-75.0f * Arc) : (-50.0f * Arc);
		const float YawDeg = bHeavySwing ? (120.0f * (Alpha - 0.5f)) : (85.0f * (Alpha - 0.5f));
		WeaponAttachmentMesh->SetRelativeRotation(BaseWeaponDrawnRotation + FRotator(PitchDeg, YawDeg, 0.0f));
		if (WeaponSwingTimer <= 0.0f)
		{
			WeaponAttachmentMesh->SetRelativeRotation(BaseWeaponDrawnRotation);
		}
	}
	else if (bWeaponDrawn && TimeSinceLastCombat >= 4.5f && !bCrimsonAwakeningActive)
	{
		UpdateWeaponSocketTransform(false);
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
	PlayerInputComponent->BindAction(TEXT("Awaken"), IE_Pressed, this, &ACrimsonZeroCharacter::HandleAwaken);
	PlayerInputComponent->BindAction(TEXT("SwitchWorld"), IE_Pressed, this, &ACrimsonZeroCharacter::HandleSwitchWorld);
	PlayerInputComponent->BindAction(TEXT("ReturnTitle"), IE_Pressed, this, &ACrimsonZeroCharacter::HandleReturnTitle);
}

void ACrimsonZeroCharacter::ApplyHeroProfile(ECrimsonHeroId Hero)
{
	CurrentHero = Hero;
	CurrentAnimState = ELocomotionAnimState::Idle;
	bCrimsonAwakeningActive = false;
	UpdateMovementSpeed();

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
	}
	UpdateWeaponSocketTransform(false);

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
	if (bIsDefeated || DashRemaining > 0.0f || Amount <= 0.0f)
	{
		return;
	}

	TimeSinceLastCombat = 0.0f;
	CurrentHealth = FMath::Max(0.0f, CurrentHealth - Amount);

	if (CurrentHealth <= 0.0f)
	{
		bIsDefeated = true;
		RespawnTimerRemaining = 1.8f;
		bTelegraphSightActive = false;
		UGameplayStatics::SetGlobalTimeDilation(GetWorld(), 1.0f);
	}
}

void ACrimsonZeroCharacter::AddResources(float HP, float Resonance)
{
	CurrentHealth = FMath::Clamp(CurrentHealth + HP, 0.0f, MaxHealth);
	CurrentResonance = FMath::Clamp(CurrentResonance + Resonance, 0.0f, MaxResonance);

	// Auto-activate Crimson Awakening for Aria if Resonance hits 100 in combat
	if (CurrentHero == ECrimsonHeroId::Aria && !bCrimsonAwakeningActive && CurrentResonance >= 100.0f && TimeSinceLastCombat < 4.0f)
	{
		ActivateCrimsonAwakening();
	}
}

void ACrimsonZeroCharacter::PerformLightStrike()
{
	if (bIsDefeated)
	{
		return;
	}

	TimeSinceLastCombat = 0.0f;
	UpdateWeaponSocketTransform(true);
	WeaponSwingDuration = 0.28f;
	WeaponSwingTimer = WeaponSwingDuration;
	bHeavySwing = false;

	FBeatTimingResult TimingResult;
	if (RhythmCombatComponent)
	{
		TimingResult = RhythmCombatComponent->EvaluateBeatHit(RhythmCombatComponent->GetActiveFrequency());
		RhythmCombatComponent->TriggerManaCancellationPulse(0.65f, 0.35f);
	}

	++TotalStrikes;
	float BaseDamage = 22.0f;
	FString Popup = TEXT("GOOD! +60");
	switch (TimingResult.Grade)
	{
	case EMusicBeatGrade::Perfect:
		++PerfectStrikes;
		BaseDamage = 35.0f;
		Popup = TEXT("PERFECT! +120");
		TriggerCameraPunch(0.16f);
		FlareWeaponGlow(FLinearColor(1.0f, 0.78f, 0.22f), 1600.0f, 0.22f);
		break;
	case EMusicBeatGrade::Good:
		BaseDamage = 22.0f;
		Popup = TEXT("GOOD! +60");
		FlareWeaponGlow(FLinearColor(0.95f, 0.65f, 0.25f), 900.0f, 0.16f);
		break;
	default:
		BaseDamage = 12.0f;
		Popup = TEXT("OFF-BEAT");
		break;
	}

	const float Damage = bCrimsonAwakeningActive ? (BaseDamage * 1.5f) : BaseDamage;

	if (ACrimsonZeroPlayerController* PC = Cast<ACrimsonZeroPlayerController>(GetController()))
	{
		PC->ShowHitGradePopup(Popup);
	}

	LaunchCharacter(GetActorForwardVector() * 280.0f, false, false);

	bool bHitAny = false;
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
				HitStopEnemies.Add(Enemy);
				bHitAny = true;

				if (UNiagaraSystem* HitSparks = Cast<UNiagaraSystem>(StaticLoadObject(UNiagaraSystem::StaticClass(), nullptr, TEXT("/Game/VFX/NS_Hit_Sparks"))))
				{
					UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, HitSparks, Enemy->GetActorLocation());
				}
			}
		}
	}

	if (bHitAny)
	{
		TriggerHitStop(0.045f);
	}

	if (USoundBase* SlashSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/SFX/Combat/SFX_Combat_Slash_01")))
	{
		UGameplayStatics::PlaySoundAtLocation(this, SlashSound, GetActorLocation());
	}
}

void ACrimsonZeroCharacter::PerformHeavyCleave()
{
	if (bIsDefeated)
	{
		return;
	}

	// Check for Zero's Mana-Cancellation Counter against any telegraphing enemy within 460 cm
	const FVector Origin = GetActorLocation();
	bool bCounterWindow = false;
	for (TActorIterator<ACrimsonEnemyActor> It(GetWorld()); It; ++It)
	{
		ACrimsonEnemyActor* Enemy = *It;
		if (!Enemy->IsDefeated() && Enemy->IsTelegraphing() && FVector::Dist2D(Origin, Enemy->GetActorLocation()) <= 460.0f)
		{
			bCounterWindow = true;
			break;
		}
	}

	if (bCounterWindow)
	{
		TimeSinceLastCombat = 0.0f;
		UpdateWeaponSocketTransform(true);
		HeavyAttackCooldown = 0.8f;
		WeaponSwingDuration = 0.36f;
		WeaponSwingTimer = WeaponSwingDuration;
		bHeavySwing = true;

		if (RhythmCombatComponent)
		{
			RhythmCombatComponent->TriggerManaCancellationPulse(1.0f, 0.8f);
			RhythmCombatComponent->AddStylePoints(250.0f);
		}

		if (ACrimsonZeroPlayerController* PC = Cast<ACrimsonZeroPlayerController>(GetController()))
		{
			PC->ShowHitGradePopup(TEXT("PERFECT COUNTER! +250"));
		}

		LaunchCharacter(GetActorForwardVector() * 380.0f, false, false);
		TriggerCameraPunch(0.22f);
		FlareWeaponGlow(FLinearColor(0.20f, 0.88f, 1.0f), 2400.0f, 0.38f);

		for (TActorIterator<ACrimsonEnemyActor> It(GetWorld()); It; ++It)
		{
			ACrimsonEnemyActor* Enemy = *It;
			if (Enemy->IsDefeated())
			{
				continue;
			}
			const FVector ToEnemy = Enemy->GetActorLocation() - Origin;
			if (ToEnemy.Size2D() <= 460.0f)
			{
				Enemy->ApplyHit(95.0f, ToEnemy, true, 1.4f);
				HitStopEnemies.Add(Enemy);
			}
		}

		TriggerHitStop(0.055f);

		if (UNiagaraSystem* CleaveVFX = Cast<UNiagaraSystem>(StaticLoadObject(UNiagaraSystem::StaticClass(), nullptr, TEXT("/Game/VFX/NS_Cleave_Shockwave"))))
		{
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, CleaveVFX, GetActorLocation());
		}

		if (USoundBase* ParrySound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/SFX/Abilities/SFX_Ability_CounterParry_01")))
		{
			UGameplayStatics::PlaySoundAtLocation(this, ParrySound, GetActorLocation());
		}
		else if (USoundBase* CleaveSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/SFX/Combat/SFX_Combat_Cleave_01")))
		{
			UGameplayStatics::PlaySoundAtLocation(this, CleaveSound, GetActorLocation());
		}
		return;
	}

	if (HeavyAttackCooldown > 0.0f || CurrentResonance < 25.0f)
	{
		return;
	}

	TimeSinceLastCombat = 0.0f;
	UpdateWeaponSocketTransform(true);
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

	LaunchCharacter(GetActorForwardVector() * 380.0f, false, false);
	TriggerCameraPunch(0.20f);
	FlareWeaponGlow(FLinearColor(0.95f, 0.16f, 0.24f), 2000.0f, 0.32f);

	const float Damage = bCrimsonAwakeningActive ? 90.0f : 60.0f;
	bool bHitAny = false;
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
			Enemy->ApplyHit(Damage, ToEnemy, true);
			HitStopEnemies.Add(Enemy);
			bHitAny = true;
		}
	}

	if (bHitAny)
	{
		TriggerHitStop(0.045f);
	}

	if (UNiagaraSystem* CleaveVFX = Cast<UNiagaraSystem>(StaticLoadObject(UNiagaraSystem::StaticClass(), nullptr, TEXT("/Game/VFX/NS_Cleave_Shockwave"))))
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, CleaveVFX, GetActorLocation());
	}

	if (USoundBase* CleaveSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/SFX/Combat/SFX_Combat_Cleave_01")))
	{
		UGameplayStatics::PlaySoundAtLocation(this, CleaveSound, GetActorLocation());
	}
}

void ACrimsonZeroCharacter::PerformRhythmDash()
{
	if (bIsDefeated || DashCooldown > 0.0f)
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

void ACrimsonZeroCharacter::ActivateCrimsonAwakening()
{
	if (bIsDefeated || CurrentHero != ECrimsonHeroId::Aria || bCrimsonAwakeningActive || CurrentResonance < 60.0f)
	{
		return;
	}

	bCrimsonAwakeningActive = true;
	TimeSinceLastCombat = 0.0f;
	UpdateMovementSpeed();

	if (UStaticMesh* AwakenedSword = Cast<UStaticMesh>(StaticLoadObject(UStaticMesh::StaticClass(), nullptr, TEXT("/Game/Weapons/SM_Crimson_Sword_Awakened"))))
	{
		WeaponAttachmentMesh->SetStaticMesh(AwakenedSword);
	}
	UpdateWeaponSocketTransform(true);

	WeaponGlowLight->SetLightColor(FLinearColor(1.0f, 0.14f, 0.08f));
	WeaponGlowLight->SetIntensity(1200.0f);
	TriggerCameraPunch(0.24f);

	if (ACrimsonZeroPlayerController* PC = Cast<ACrimsonZeroPlayerController>(GetController()))
	{
		PC->ShowHitGradePopup(TEXT("CRIMSON AWAKENING!"));
	}

	if (USoundBase* CleaveSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/SFX/Combat/SFX_Combat_Cleave_01")))
	{
		UGameplayStatics::PlaySoundAtLocation(this, CleaveSound, GetActorLocation());
	}
}

void ACrimsonZeroCharacter::DeactivateCrimsonAwakening()
{
	if (!bCrimsonAwakeningActive)
	{
		return;
	}

	bCrimsonAwakeningActive = false;
	UpdateMovementSpeed();
	WeaponGlowLight->SetIntensity(0.0f);

	if (CurrentHero == ECrimsonHeroId::Aria)
	{
		if (UStaticMesh* StandardSword = Cast<UStaticMesh>(StaticLoadObject(UStaticMesh::StaticClass(), nullptr, TEXT("/Game/Weapons/SM_Crimson_Sword_Standard"))))
		{
			WeaponAttachmentMesh->SetStaticMesh(StandardSword);
		}
		UpdateWeaponSocketTransform(bWeaponDrawn);
	}
}

void ACrimsonZeroCharacter::DrawWeaponForCombat()
{
	if (bIsDefeated)
	{
		return;
	}
	TimeSinceLastCombat = 0.0f;
	UpdateWeaponSocketTransform(true);
}

void ACrimsonZeroCharacter::UpdateWeaponSocketTransform(bool bDrawn)
{
	bWeaponDrawn = bDrawn;
	if (!WeaponAttachmentMesh)
	{
		return;
	}

	const FAttachmentTransformRules KeepWorldScaleRules(
		EAttachmentRule::SnapToTarget,
		EAttachmentRule::SnapToTarget,
		EAttachmentRule::KeepWorld,
		true);

	WeaponAttachmentMesh->SetAbsolute(false, false, true);

	const FName SocketName = bDrawn ? FName("hand_r") : FName("spine_03");
	WeaponAttachmentMesh->AttachToComponent(GetMesh(), KeepWorldScaleRules, SocketName);
	WeaponAttachmentMesh->SetWorldScale3D(FVector(1.0f));

	const FVector SockScale = GetMesh()->GetSocketTransform(SocketName, RTS_World).GetScale3D();
	const FVector InvScale(
		FMath::IsNearlyZero(SockScale.X) ? 1.0f : (1.0f / SockScale.X),
		FMath::IsNearlyZero(SockScale.Y) ? 1.0f : (1.0f / SockScale.Y),
		FMath::IsNearlyZero(SockScale.Z) ? 1.0f : (1.0f / SockScale.Z));

	if (bDrawn)
	{
		if (CurrentHero == ECrimsonHeroId::Zero)
		{
			BaseWeaponDrawnRotation = FRotator(-70.0f, 15.0f, 0.0f);
			// Grip SM_Zero_BoStaff at its brass center wrap (~92 cm from bottom tip)
			const FVector DesiredCm = -BaseWeaponDrawnRotation.RotateVector(FVector(0.0f, 0.0f, 92.0f));
			BaseWeaponDrawnLocation = DesiredCm * InvScale;
		}
		else
		{
			BaseWeaponDrawnRotation = FRotator(-80.0f, 10.0f, 0.0f);
			const FVector DesiredCm = -BaseWeaponDrawnRotation.RotateVector(FVector(0.0f, 0.0f, 12.0f));
			BaseWeaponDrawnLocation = DesiredCm * InvScale;
		}

		WeaponAttachmentMesh->SetRelativeLocation(BaseWeaponDrawnLocation);
		WeaponAttachmentMesh->SetRelativeRotation(BaseWeaponDrawnRotation);
	}
	else
	{
		if (CurrentHero == ECrimsonHeroId::Zero)
		{
			// Centered diagonally across upper back behind hoodie
			const FRotator StowedRot(-90.0f, 0.0f, 35.0f);
			const FVector DesiredCm = FVector(-14.0f, -16.0f, 0.0f) - StowedRot.RotateVector(FVector(0.0f, 0.0f, 92.0f));
			WeaponAttachmentMesh->SetRelativeLocation(DesiredCm * InvScale);
			WeaponAttachmentMesh->SetRelativeRotation(StowedRot);
		}
		else
		{
			// Sword strapped diagonally across Aria's back with hilt above right shoulder
			const FRotator StowedRot(-90.0f, 0.0f, 32.0f);
			const FVector DesiredCm = FVector(-14.0f, -15.0f, 0.0f) - StowedRot.RotateVector(FVector(0.0f, 0.0f, 50.0f));
			WeaponAttachmentMesh->SetRelativeLocation(DesiredCm * InvScale);
			WeaponAttachmentMesh->SetRelativeRotation(StowedRot);
		}
	}
}

int32 ACrimsonZeroCharacter::GetPerfectHitPercentage() const
{
	if (TotalStrikes <= 0)
	{
		return 100;
	}
	return FMath::RoundToInt((static_cast<float>(PerfectStrikes) / static_cast<float>(TotalStrikes)) * 100.0f);
}

void ACrimsonZeroCharacter::SetNearbyDoor(ACrimsonDoorPortalActor* Door)
{
	NearbyDoor = Door;
}

void ACrimsonZeroCharacter::SetNearbyShrine(ACrimsonCollectibleActor* Shrine)
{
	NearbyShrine = Shrine;
}

void ACrimsonZeroCharacter::SetNearbyLore(ACrimsonLoreActor* Lore)
{
	NearbyLore = Lore;
}

void ACrimsonZeroCharacter::StartAutoWalk(float DurationSeconds)
{
	AutoWalkRemaining = FMath::Max(0.0f, DurationSeconds);
}

void ACrimsonZeroCharacter::TriggerHitStop(float DurationSeconds)
{
	HitStopRemaining = DurationSeconds;
	CustomTimeDilation = 0.08f;
	for (const TWeakObjectPtr<ACrimsonEnemyActor>& WeakEnemy : HitStopEnemies)
	{
		if (ACrimsonEnemyActor* Enemy = WeakEnemy.Get())
		{
			Enemy->CustomTimeDilation = 0.08f;
		}
	}
}

void ACrimsonZeroCharacter::TriggerCameraPunch(float DurationSeconds)
{
	CameraPunchRemaining = DurationSeconds;
}

void ACrimsonZeroCharacter::FlareWeaponGlow(const FLinearColor& Color, float Lumens, float DurationSeconds)
{
	WeaponGlowLight->SetLightColor(Color);
	WeaponGlowLight->SetIntensity(Lumens);
	WeaponGlowFlareRemaining = DurationSeconds;
}

void ACrimsonZeroCharacter::UpdateMovementSpeed()
{
	const float BaseSpeed = bIsSprinting ? SprintMaxSpeed : WalkMaxSpeed;
	GetCharacterMovement()->MaxWalkSpeed = bCrimsonAwakeningActive ? (BaseSpeed * 1.22f) : BaseSpeed;
}

void ACrimsonZeroCharacter::MoveForward(float Value)
{
	if (!bIsDefeated && Controller && !FMath::IsNearlyZero(Value))
	{
		const FRotator YawRot(0.0f, Controller->GetControlRotation().Yaw, 0.0f);
		const FVector ForwardDir = FRotationMatrix(YawRot).GetUnitAxis(EAxis::X);
		AddMovementInput(ForwardDir, Value);
	}
}

void ACrimsonZeroCharacter::MoveRight(float Value)
{
	if (!bIsDefeated && Controller && !FMath::IsNearlyZero(Value))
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
	bIsSprinting = true;
	UpdateMovementSpeed();
}

void ACrimsonZeroCharacter::StopSprint()
{
	bIsSprinting = false;
	UpdateMovementSpeed();
}

void ACrimsonZeroCharacter::HandleInteract()
{
	if (bIsDefeated)
	{
		return;
	}

	if (ACrimsonZeroPlayerController* PC = Cast<ACrimsonZeroPlayerController>(GetController()))
	{
		if (PC->IsLoreOverlayOpen())
		{
			PC->CloseLoreOverlay();
			return;
		}
	}

	if (ACrimsonLoreActor* Lore = NearbyLore.Get())
	{
		Lore->Interact(this);
		return;
	}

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

void ACrimsonZeroCharacter::HandleAwaken()
{
	ActivateCrimsonAwakening();
}

void ACrimsonZeroCharacter::HandleSwitchWorld()
{
	UGameplayStatics::SetGlobalTimeDilation(GetWorld(), 1.0f);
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
	UGameplayStatics::SetGlobalTimeDilation(GetWorld(), 1.0f);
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
