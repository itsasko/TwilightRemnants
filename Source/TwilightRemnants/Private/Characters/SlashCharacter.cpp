#include "Characters/SlashCharacter.h"
#include "GameFramework/SpringArmComponent.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GroomComponent.h"
#include "Components/AttributeComponent.h"
#include "Items/Item.h"
#include "Items/Weapons/Weapon.h"
#include "Animation/AnimMontage.h"
#include "HUD/SlashHUD.h"
#include "HUD/SlashOverlay.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputActionValue.h"
#include "TwilightRemnantsLog.h"
#include "TwilightRemnantsTags.h"
#include "Characters/SocketNames.h"
#include "Enemies/Enemy.h"
#include "Kismet/KismetSystemLibrary.h"

namespace
{
	/** Angle between two directions in degrees; safe when rounding pushes the dot product past +-1. */
	float AngleBetweenDegrees(const FVector& DirectionA, const FVector& DirectionB)
	{
		const float Dot = FMath::Clamp(FVector::DotProduct(DirectionA, DirectionB), -1.f, 1.f);
		return FMath::RadiansToDegrees(FMath::Acos(Dot));
	}
}

ASlashCharacter::ASlashCharacter()
{
	// Ticks to steer the camera while locked on and to turn toward the target during attacks
	PrimaryActorTick.bCanEverTick = true;

	GetCharacterMovement()->bOrientRotationToMovement = true;
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;
	GetCharacterMovement()->RotationRate = FRotator(0.f, 400.f, 0.f);

	GetMesh()->SetCollisionObjectType(ECollisionChannel::ECC_WorldDynamic);
	GetMesh()->SetCollisionResponseToAllChannels(ECollisionResponse::ECR_Ignore);
	GetMesh()->SetCollisionResponseToChannel(ECollisionChannel::ECC_Visibility, ECollisionResponse::ECR_Block);
	GetMesh()->SetCollisionResponseToChannel(ECollisionChannel::ECC_WorldDynamic, ECollisionResponse::ECR_Overlap);
	GetMesh()->SetGenerateOverlapEvents(true);

	SpringArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("SpringArm"));
	SpringArm->SetupAttachment(GetRootComponent());
	SpringArm->TargetArmLength = 300.f;

	ViewCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("ViewCamera"));
	ViewCamera->SetupAttachment(SpringArm);

	Hair = CreateDefaultSubobject<UGroomComponent>(TEXT("Hair"));
	Hair->SetupAttachment(GetMesh());
	Hair->AttachmentName = FString("head");
}

void ASlashCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	UpdateMovementSpeed(DeltaTime);
	UpdateLockOnCamera(DeltaTime);
	UpdateAttackFacing(DeltaTime);
}

void ASlashCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if (EnhancedInput == nullptr)
	{
		UE_LOG(LogTwilightRemnants, Error, TEXT("%s needs an EnhancedInputComponent; check DefaultInputComponentClass in DefaultInput.ini"), *GetName());
		return;
	}

	if (MoveAction) EnhancedInput->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ASlashCharacter::Move);
	if (LookAction) EnhancedInput->BindAction(LookAction, ETriggerEvent::Triggered, this, &ASlashCharacter::Look);
	if (JumpAction) EnhancedInput->BindAction(JumpAction, ETriggerEvent::Started, this, &ASlashCharacter::JumpOrDodge);
	if (EquipAction) EnhancedInput->BindAction(EquipAction, ETriggerEvent::Started, this, &ASlashCharacter::EKeyPressed);
	if (AttackAction) EnhancedInput->BindAction(AttackAction, ETriggerEvent::Started, this, &ASlashCharacter::Attack);
	if (DodgeAction) EnhancedInput->BindAction(DodgeAction, ETriggerEvent::Started, this, &ASlashCharacter::Dodge);
	if (SprintAction)
	{
		EnhancedInput->BindAction(SprintAction, ETriggerEvent::Started, this, &ASlashCharacter::StartSprint);
		EnhancedInput->BindAction(SprintAction, ETriggerEvent::Completed, this, &ASlashCharacter::StopSprint);
	}
	if (LockOnAction) EnhancedInput->BindAction(LockOnAction, ETriggerEvent::Started, this, &ASlashCharacter::ToggleLockOn);
}

void ASlashCharacter::NotifyControllerChanged()
{
	Super::NotifyControllerChanged();
	AddDefaultMappingContext();
}

void ASlashCharacter::AddDefaultMappingContext()
{
	const APlayerController* PlayerController = Cast<APlayerController>(GetController());
	if (PlayerController == nullptr || DefaultMappingContext == nullptr) return;

	if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PlayerController->GetLocalPlayer()))
	{
		Subsystem->AddMappingContext(DefaultMappingContext, 0);
	}
}

void ASlashCharacter::Jump()
{
	if (IsUnoccupied())
	{
		Super::Jump();
	}
}

void ASlashCharacter::OnHit(const FVector& ImpactPoint, AActor* Hitter)
{
	if (ActionState == EActionState::EAS_Dead) return;

	Super::OnHit(ImpactPoint, Hitter);
	SetWeaponCollisionEnabled(ECollisionEnabled::NoCollision);
	if (IsAlive())
	{
		ActionState = EActionState::EAS_HitReaction;
		// A hit can interrupt a dodge before DodgeEnd fires, so restore lock-on strafing here
		UpdateRotationMode();

		UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance();
		if (AnimInstance && GetHitReactMontage())
		{
			FOnMontageEnded EndDelegate;
			EndDelegate.BindLambda([this](UAnimMontage* Montage, bool bInterrupted)
				{
					if (ActionState == EActionState::EAS_HitReaction)
					{
						ActionState = EActionState::EAS_Unoccupied;
					}
				});
			AnimInstance->Montage_SetEndDelegate(EndDelegate, GetHitReactMontage());
		}
	}
}

void ASlashCharacter::SetOverlappingItem(AItem* Item)
{
	OverlappingItem = Item;
}

void ASlashCharacter::PickupItem(AItem* Item)
{
	if (Item)
	{
		Item->ApplyPickup(Attributes);
	}
}

void ASlashCharacter::BeginPlay()
{
	Super::BeginPlay();
	GameplayTags.AddTag(TwilightRemnantsTags::Target_Engageable);
	WalkSpeed = GetCharacterMovement()->MaxWalkSpeed;
	TargetWalkSpeed = WalkSpeed;
	InitializeSlashOverlay();
}

void ASlashCharacter::Move(const FInputActionValue& Value)
{
	if (ActionState != EActionState::EAS_Unoccupied) return;

	// X = right, Y = forward
	const FVector2D MovementVector = Value.Get<FVector2D>();
	if (Controller && !MovementVector.IsZero())
	{
		const FRotator YawRotation(0.f, GetControlRotation().Yaw, 0.f);
		const FRotationMatrix YawMatrix(YawRotation);
		AddMovementInput(YawMatrix.GetUnitAxis(EAxis::X), MovementVector.Y);
		AddMovementInput(YawMatrix.GetUnitAxis(EAxis::Y), MovementVector.X);
	}
}

void ASlashCharacter::Look(const FInputActionValue& Value)
{
	// The camera follows the locked target instead
	if (bLockedOn) return;

	const FVector2D LookAxisVector = Value.Get<FVector2D>();
	AddControllerYawInput(LookAxisVector.X);
	AddControllerPitchInput(LookAxisVector.Y);
}

void ASlashCharacter::EKeyPressed()
{
	if (!IsUnoccupied()) return;

	AWeapon* OverlappingWeapon = Cast<AWeapon>(OverlappingItem);
	if (OverlappingWeapon)
	{
		if (EquippedWeapon)
		{
			EquippedWeapon->Destroy();
		}
		EquipWeapon(OverlappingWeapon);
	}
	else 
	{
		if (CanDisarm())
		{
			Disarm();
		}
		else if (CanArm())
		{
			Arm();
		}
	}
}

void ASlashCharacter::Attack()
{
	Super::Attack();
	if (CanAttack())
	{
		// Without lock-on, turn toward the closest enemy in front so swings connect
		if (!bLockedOn)
		{
			AttackAssistTarget = nullptr;
			const FVector Facing = (GetLastMovementInputVector().IsNearlyZero() ? GetActorForwardVector() : GetLastMovementInputVector()).GetSafeNormal2D();
			float BestDistance = AttackAssistRadius;
			TArray<AActor*> Candidates;
			const TArray<TEnumAsByte<EObjectTypeQuery>> ObjectTypes = { UEngineTypes::ConvertToObjectType(ECollisionChannel::ECC_Pawn) };
			UKismetSystemLibrary::SphereOverlapActors(this, GetActorLocation(), AttackAssistRadius, ObjectTypes, nullptr, { this }, Candidates);
			for (AActor* Candidate : Candidates)
			{
				if (!IsValidLockOnTarget(Candidate, AttackAssistRadius)) continue;
				const FVector ToCandidate = (Candidate->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
				const float AngleDegrees = AngleBetweenDegrees(Facing, ToCandidate);
				const float Distance = FVector::Dist2D(Candidate->GetActorLocation(), GetActorLocation());
				if (AngleDegrees <= AttackAssistMaxAngle && Distance < BestDistance && HasLineOfSight(GetActorLocation(), Candidate))
				{
					BestDistance = Distance;
					AttackAssistTarget = Candidate;
				}
			}
			// Motion warping lunges toward CombatTarget, so only hand it over when the target is close
			CombatTarget = (AttackAssistTarget.IsValid() && BestDistance <= AttackAssistLungeDistance) ? AttackAssistTarget.Get() : nullptr;
		}

		if (CharacterState == ECharacterState::ECS_EquippedTwoHandedWeapon)
		{
			PlayTwoHandedAttackMontage();
		}
		else
		{
			PlayAttackMontage();
		}
		ActionState = EActionState::EAS_Attacking;
	}
}
void ASlashCharacter::JumpOrDodge()
{
	if (CanDodge() && IsInCombat())
	{
		Dodge();
	}
	else
	{
		Jump();
	}
}

bool ASlashCharacter::IsInCombat() const
{
	if (bLockedOn) return true;

	// Any living enemy nearby that is after the player
	TArray<AActor*> Nearby;
	const TArray<TEnumAsByte<EObjectTypeQuery>> ObjectTypes = { UEngineTypes::ConvertToObjectType(ECollisionChannel::ECC_Pawn) };
	UKismetSystemLibrary::SphereOverlapActors(this, GetActorLocation(), CombatAwarenessRadius, ObjectTypes, AEnemy::StaticClass(), { const_cast<ASlashCharacter*>(this) }, Nearby);
	for (const AActor* Actor : Nearby)
	{
		const AEnemy* Enemy = Cast<AEnemy>(Actor);
		if (Enemy && Enemy->GetCombatTarget() == this && !TwilightRemnantsTags::ActorHasTag(Enemy, TwilightRemnantsTags::State_Dead))
		{
			return true;
		}
	}
	return false;
}

void ASlashCharacter::UpdateAttackFacing(float DeltaTime)
{
	if (bLockedOn || ActionState != EActionState::EAS_Attacking) return;

	const AActor* Target = AttackAssistTarget.Get();
	if (!IsValidLockOnTarget(Target, AttackAssistRadius * 1.5f)) return;

	FRotator Desired = (Target->GetActorLocation() - GetActorLocation()).Rotation();
	Desired.Pitch = 0.f;
	Desired.Roll = 0.f;
	SetActorRotation(FMath::RInterpTo(GetActorRotation(), Desired, DeltaTime, AttackTurnSpeed));
}

bool ASlashCharacter::CanDodge() const
{
	return !IsOccupied() && HasEnoughStamina() && !GetCharacterMovement()->IsFalling();
}

void ASlashCharacter::Dodge()
{
	if (!CanDodge()) return;

	// Roll toward the direction the player is steering
	const FVector InputDirection = GetLastMovementInputVector().GetSafeNormal2D();
	if (!InputDirection.IsNearlyZero())
	{
		SetActorRotation(InputDirection.Rotation());
	}

	PlayDodgeMontage();
	ActionState = EActionState::EAS_Dodge;
	UpdateRotationMode();
	if (Attributes)
	{
		Attributes->UseStamina(Attributes->GetDodgeCost());
	}
}

void ASlashCharacter::StartSprint()
{
	if (bIsSprinting || ActionState == EActionState::EAS_Dead) return;
	if (Attributes == nullptr || Attributes->GetStamina() <= 0.f) return;

	bIsSprinting = true;
	TargetWalkSpeed = SprintSpeed;
	UpdateRotationMode();

	constexpr float DrainInterval = 0.1f;
	GetWorldTimerManager().SetTimer(SprintStaminaTimer, this, &ASlashCharacter::DrainSprintStamina, DrainInterval, true);
}

void ASlashCharacter::StopSprint()
{
	GetWorldTimerManager().ClearTimer(SprintStaminaTimer);
	if (!bIsSprinting) return;

	bIsSprinting = false;
	TargetWalkSpeed = WalkSpeed;
	UpdateRotationMode();
	UpdateSprintAnimation();
}

void ASlashCharacter::DrainSprintStamina()
{
	if (Attributes == nullptr) return;

	// Only pay for sprinting while actually running on the ground
	const bool bMoving = GetVelocity().SizeSquared2D() > FMath::Square(10.f) && !GetCharacterMovement()->IsFalling();
	if (bMoving)
	{
		const float Interval = GetWorldTimerManager().GetTimerRate(SprintStaminaTimer);
		Attributes->UseStamina(SprintStaminaPerSecond * Interval);
	}
	if (Attributes->GetStamina() <= 0.f)
	{
		StopSprint();
		return;
	}
	UpdateSprintAnimation();
}

void ASlashCharacter::UpdateMovementSpeed(float DeltaTime)
{
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	if (!FMath::IsNearlyEqual(Movement->MaxWalkSpeed, TargetWalkSpeed))
	{
		const float Rate = TargetWalkSpeed > Movement->MaxWalkSpeed ? SprintAcceleration : SprintDeceleration;
		Movement->MaxWalkSpeed = FMath::FInterpConstantTo(Movement->MaxWalkSpeed, TargetWalkSpeed, DeltaTime, Rate);
	}

	// Keep the sprint loop's stride in step with the actual speed while it ramps up or down
	UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance();
	if (AnimInstance == nullptr || SprintSpeed <= 0.f) return;
	for (UAnimMontage* Montage : { SprintMontage.Get(), ArmedSprintMontage.Get() })
	{
		if (Montage && AnimInstance->Montage_IsPlaying(Montage))
		{
			const float SpeedFraction = FMath::Clamp(GetVelocity().Size2D() / SprintSpeed, 0.75f, 1.f);
			AnimInstance->Montage_SetPlayRate(Montage, SprintMontagePlayRate * SpeedFraction);
		}
	}
}

void ASlashCharacter::UpdateSprintAnimation()
{
	UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance();
	if (AnimInstance == nullptr) return;

	const bool bArmed = CharacterState != ECharacterState::ECS_Unequipped;
	UAnimMontage* Wanted = (bArmed && ArmedSprintMontage) ? ArmedSprintMontage.Get() : SprintMontage.Get();

	const bool bMovingOnGround = GetVelocity().SizeSquared2D() > FMath::Square(10.f) && !GetCharacterMovement()->IsFalling();
	const bool bWantSprintAnim = Wanted && bIsSprinting && bMovingOnGround && ActionState == EActionState::EAS_Unoccupied;

	// Stop whichever sprint loop no longer fits (sprint ended, or the weapon was drawn or sheathed)
	for (UAnimMontage* Montage : { SprintMontage.Get(), ArmedSprintMontage.Get() })
	{
		if (Montage && AnimInstance->Montage_IsPlaying(Montage) && (!bWantSprintAnim || Montage != Wanted))
		{
			AnimInstance->Montage_Stop(Montage->BlendOut.GetBlendTime(), Montage);
		}
	}

	if (bWantSprintAnim && !AnimInstance->Montage_IsPlaying(Wanted))
	{
		// Never cut off an attack, dodge or equip; try again on the next update
		if (AnimInstance->IsAnyMontagePlaying()) return;

		AnimInstance->Montage_Play(Wanted, SprintMontagePlayRate);
		const FName Section = Wanted->GetSectionName(0);
		AnimInstance->Montage_SetNextSection(Section, Section, Wanted);
	}
}

void ASlashCharacter::ToggleLockOn()
{
	if (bLockedOn)
	{
		ClearLockOn();
		return;
	}
	if (ActionState == EActionState::EAS_Dead) return;

	if (AActor* Target = FindLockOnTarget())
	{
		LockOnTo(Target);
	}
}

void ASlashCharacter::LockOnTo(AActor* Target)
{
	AEnemy* PreviousEnemy = Cast<AEnemy>(LockedTarget.Get());
	if (PreviousEnemy && PreviousEnemy != Target)
	{
		PreviousEnemy->SetLockedOn(false);
	}

	LockedTarget = Target;
	bLockedOn = true;
	CombatTarget = Target; // attack motion warping aims at the locked target
	if (AEnemy* Enemy = Cast<AEnemy>(Target))
	{
		Enemy->SetLockedOn(true);
	}
	UpdateRotationMode();
	OnLockOnTargetChanged(Target);
}

void ASlashCharacter::ClearLockOn()
{
	if (!bLockedOn) return;

	if (AEnemy* Enemy = Cast<AEnemy>(LockedTarget.Get()))
	{
		Enemy->SetLockedOn(false);
	}
	LockedTarget.Reset();
	bLockedOn = false;
	CombatTarget = nullptr;
	UpdateRotationMode();
	OnLockOnTargetChanged(nullptr);
}

bool ASlashCharacter::IsValidLockOnTarget(const AActor* Target, float MaxDistance) const
{
	if (!IsValid(Target) || Target == this) return false;
	if (!TwilightRemnantsTags::ActorHasTag(Target, TwilightRemnantsTags::Faction_Enemy)) return false;
	if (TwilightRemnantsTags::ActorHasTag(Target, TwilightRemnantsTags::State_Dead)) return false;
	return FVector::DistSquared(Target->GetActorLocation(), GetActorLocation()) <= FMath::Square(MaxDistance);
}

bool ASlashCharacter::HasLineOfSight(const FVector& From, const AActor* Target) const
{
	FCollisionQueryParams Params(SCENE_QUERY_STAT(TargetLineOfSight), false, this);
	Params.AddIgnoredActor(Target);
	FHitResult Hit;
	return !GetWorld()->LineTraceSingleByChannel(Hit, From, Target->GetActorLocation(), ECollisionChannel::ECC_Visibility, Params);
}

AActor* ASlashCharacter::FindLockOnTarget(const AActor* Ignore) const
{
	TArray<AActor*> Candidates;
	const TArray<TEnumAsByte<EObjectTypeQuery>> ObjectTypes = { UEngineTypes::ConvertToObjectType(ECollisionChannel::ECC_Pawn) };
	const TArray<AActor*> ActorsToIgnore = { const_cast<ASlashCharacter*>(this) };
	UKismetSystemLibrary::SphereOverlapActors(this, GetActorLocation(), LockOnRadius, ObjectTypes, nullptr, ActorsToIgnore, Candidates);

	const FVector ViewLocation = ViewCamera->GetComponentLocation();
	const FVector ViewForward = GetControlRotation().Vector();

	AActor* BestTarget = nullptr;
	float BestScore = TNumericLimits<float>::Max();
	for (AActor* Candidate : Candidates)
	{
		if (Candidate == Ignore || !IsValidLockOnTarget(Candidate, LockOnRadius)) continue;

		const FVector ToCandidate = Candidate->GetActorLocation() - ViewLocation;
		const float AngleDegrees = AngleBetweenDegrees(ViewForward, ToCandidate.GetSafeNormal());
		if (AngleDegrees > LockOnMaxAngle) continue;

		// Skip targets hidden behind walls
		if (!HasLineOfSight(ViewLocation, Candidate)) continue;

		// Prefer what's closest to the screen center, then what's closest to the player
		const float DistanceFraction = FVector::Dist(Candidate->GetActorLocation(), GetActorLocation()) / LockOnRadius;
		const float Score = AngleDegrees + 20.f * DistanceFraction;
		if (Score < BestScore)
		{
			BestScore = Score;
			BestTarget = Candidate;
		}
	}
	return BestTarget;
}

void ASlashCharacter::UpdateLockOnCamera(float DeltaTime)
{
	if (!bLockedOn) return;

	AActor* Target = LockedTarget.Get();
	if (!IsValidLockOnTarget(Target, LockOnBreakDistance))
	{
		// Target died or got away: move on to the next enemy in view, if any
		AActor* NextTarget = (ActionState != EActionState::EAS_Dead) ? FindLockOnTarget(Target) : nullptr;
		if (NextTarget)
		{
			LockOnTo(NextTarget);
		}
		else
		{
			ClearLockOn();
		}
		return;
	}

	if (Controller)
	{
		FRotator Desired = (Target->GetActorLocation() - GetActorLocation()).Rotation();
		Desired.Pitch = LockOnCameraPitch;
		Desired.Roll = 0.f;
		Controller->SetControlRotation(FMath::RInterpTo(Controller->GetControlRotation(), Desired, DeltaTime, LockOnCameraSpeed));
	}
}

void ASlashCharacter::UpdateRotationMode()
{
	// Face the locked target (strafe) unless sprinting or rolling, which keep their own direction
	const bool bFaceTarget = bLockedOn && !bIsSprinting && ActionState != EActionState::EAS_Dodge;
	GetCharacterMovement()->bOrientRotationToMovement = !bFaceTarget;
	GetCharacterMovement()->bUseControllerDesiredRotation = bFaceTarget;
}

void ASlashCharacter::EquipWeapon(AWeapon* Weapon)
{
	if (Weapon->IsTwoHanded())
	{
		Weapon->Equip(GetMesh(), SocketNames::RightHand, this, this, SocketNames::LeftHand);
		CharacterState = ECharacterState::ECS_EquippedTwoHandedWeapon;
	}
	else
	{
		Weapon->Equip(GetMesh(), SocketNames::RightHand, this, this);
		CharacterState = ECharacterState::ECS_EquippedOneHandedWeapon;
	}
	OverlappingItem = nullptr;
	EquippedWeapon = Weapon;
}

void ASlashCharacter::AttackEnd()
{
	ActionState = EActionState::EAS_Unoccupied;
}

void ASlashCharacter::DodgeEnd()
{
	Super::DodgeEnd();
	ActionState = EActionState::EAS_Unoccupied;
	UpdateRotationMode();
}

bool ASlashCharacter::CanAttack() const
{
	return ActionState == EActionState::EAS_Unoccupied && CharacterState != ECharacterState::ECS_Unequipped;
}

bool ASlashCharacter::CanDisarm() const
{
	return ActionState == EActionState::EAS_Unoccupied 
		&& CharacterState != ECharacterState::ECS_Unequipped;
}

bool ASlashCharacter::CanArm() const
{
	return ActionState == EActionState::EAS_Unoccupied
		&& CharacterState == ECharacterState::ECS_Unequipped
		&& EquippedWeapon;
}

void ASlashCharacter::Disarm()
{
	PlayEquipMontage(FName("Unequip"));
	CharacterState = ECharacterState::ECS_Unequipped;
	ActionState = EActionState::EAS_EquippingWeapon;
}

void ASlashCharacter::Arm()
{
	PlayEquipMontage(FName("Equip"));
	if (EquippedWeapon->IsTwoHanded())
	{
		CharacterState = ECharacterState::ECS_EquippedTwoHandedWeapon;
	}
	else CharacterState = ECharacterState::ECS_EquippedOneHandedWeapon;
	ActionState = EActionState::EAS_EquippingWeapon;
}

void ASlashCharacter::AttachWeaponToBack()
{
	if (EquippedWeapon)
	{
		EquippedWeapon->AttachMeshToSocket(GetMesh(), SocketNames::Spine);
	}
}

void ASlashCharacter::AttachWeaponToHand()
{
	if (EquippedWeapon)
	{
		EquippedWeapon->AttachMeshToSocket(GetMesh(), SocketNames::RightHand);
	}
}

void ASlashCharacter::PlayEquipMontage(FName SectionName)
{
	UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance();
	if (AnimInstance && EquipMontage)
	{
		AnimInstance->Montage_Play(EquipMontage);
		AnimInstance->Montage_JumpToSection(SectionName, EquipMontage);
	}
}

void ASlashCharacter::Die_Implementation()
{
	Super::Die_Implementation();
	StopSprint();
	ClearLockOn();

	ActionState = EActionState::EAS_Dead;
	DisableMeshCollision();
}

bool ASlashCharacter::HasEnoughStamina() const
{
	return Attributes && Attributes->GetStamina() >= Attributes->GetDodgeCost();
}

bool ASlashCharacter::IsOccupied() const
{
	return ActionState != EActionState::EAS_Unoccupied;
}

void ASlashCharacter::FinishEquipping()
{
	ActionState = EActionState::EAS_Unoccupied;
}

void ASlashCharacter::HitReactEnd()
{
	ActionState = EActionState::EAS_Unoccupied;
}

void ASlashCharacter::InitializeSlashOverlay()
{
	APlayerController* PlayerController = Cast<APlayerController>(GetController());
	if (PlayerController)
	{
		ASlashHUD* SlashHUD = Cast<ASlashHUD>(PlayerController->GetHUD());
		if (SlashHUD)
		{
			SlashOverlay = SlashHUD->GetSlashOverlay();
			if (SlashOverlay && Attributes)
			{
				SlashOverlay->SetHealthBarPercent(Attributes->GetHealthPercent());
				SlashOverlay->SetStaminaBarPercent(Attributes->GetStaminaPercent());
				SlashOverlay->SetGold(Attributes->GetGold());
				SlashOverlay->SetSouls(Attributes->GetSouls());

				Attributes->OnHealthChanged.AddUObject(SlashOverlay.Get(), &USlashOverlay::SetHealthBarPercent);
				Attributes->OnStaminaChanged.AddUObject(SlashOverlay.Get(), &USlashOverlay::SetStaminaBarPercent);
				Attributes->OnGoldChanged.AddUObject(SlashOverlay.Get(), &USlashOverlay::SetGold);
				Attributes->OnSoulsChanged.AddUObject(SlashOverlay.Get(), &USlashOverlay::SetSouls);
			}
		}
	}
}

bool ASlashCharacter::IsUnoccupied() const
{
	return ActionState == EActionState::EAS_Unoccupied;
}