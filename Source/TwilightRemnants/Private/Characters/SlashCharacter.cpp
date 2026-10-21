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

ASlashCharacter::ASlashCharacter()
{
	PrimaryActorTick.bCanEverTick = false;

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
	if (JumpAction) EnhancedInput->BindAction(JumpAction, ETriggerEvent::Started, this, &ASlashCharacter::Jump);
	if (EquipAction) EnhancedInput->BindAction(EquipAction, ETriggerEvent::Started, this, &ASlashCharacter::EKeyPressed);
	if (AttackAction) EnhancedInput->BindAction(AttackAction, ETriggerEvent::Started, this, &ASlashCharacter::Attack);
	if (DodgeAction) EnhancedInput->BindAction(DodgeAction, ETriggerEvent::Started, this, &ASlashCharacter::Dodge);
	if (SprintAction)
	{
		EnhancedInput->BindAction(SprintAction, ETriggerEvent::Started, this, &ASlashCharacter::StartSprint);
		EnhancedInput->BindAction(SprintAction, ETriggerEvent::Completed, this, &ASlashCharacter::StopSprint);
	}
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
void ASlashCharacter::Dodge()
{
	if (IsOccupied() || !HasEnoughStamina()) return;
	PlayDodgeMontage();
	ActionState = EActionState::EAS_Dodge;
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
	GetCharacterMovement()->MaxWalkSpeed = SprintSpeed;

	constexpr float DrainInterval = 0.1f;
	GetWorldTimerManager().SetTimer(SprintStaminaTimer, this, &ASlashCharacter::DrainSprintStamina, DrainInterval, true);
}

void ASlashCharacter::StopSprint()
{
	GetWorldTimerManager().ClearTimer(SprintStaminaTimer);
	if (!bIsSprinting) return;

	bIsSprinting = false;
	GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;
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
	}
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