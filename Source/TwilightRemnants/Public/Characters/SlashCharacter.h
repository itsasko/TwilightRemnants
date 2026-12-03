// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "BaseCharacter.h"
#include "CharacterTypes.h"
#include "Interfaces/PickupInterface.h"
#include "SlashCharacter.generated.h"

class USpringArmComponent;
class UCameraComponent;
class UGroomComponent;
class AItem;
class UAnimMontage;
class USlashOverlay;
class UInputMappingContext;
class UInputAction;
struct FInputActionValue;

UCLASS()
class TWILIGHTREMNANTS_API ASlashCharacter : public ABaseCharacter, public IPickupInterface
{
	GENERATED_BODY()

public:
	ASlashCharacter();
	virtual void Tick(float DeltaTime) override;
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;
	virtual void Jump() override;
	virtual void NotifyControllerChanged() override;

	virtual void SetOverlappingItem(AItem* Item) override;
	virtual void PickupItem(AItem* Item) override;

	/** Start sprinting (what holding Shift does). Speed eases up to SprintSpeed; stamina drains while moving. */
	UFUNCTION(BlueprintCallable, Category = "Movement|Sprint")
	void StartSprint();

	/** Stop sprinting; speed eases back down to the walk speed. */
	UFUNCTION(BlueprintCallable, Category = "Movement|Sprint")
	void StopSprint();
protected:
	// Callbacks for input functions
	virtual void BeginPlay() override;
	virtual void OnHit(const FVector& ImpactPoint, AActor* Hitter) override;
	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);
	void EKeyPressed();
	virtual void Attack() override;
	void Dodge();
	/** True when standing on the ground, free to act and with enough stamina for a roll. */
	bool CanDodge() const;
	/** Space: dodge while fighting (if a dodge is possible), jump otherwise. */
	void JumpOrDodge();
	bool IsInCombat() const;
	/** Turn toward the attack-assist target while an attack plays (when not locked on). */
	void UpdateAttackFacing(float DeltaTime);
	void DrainSprintStamina();
	void UpdateSprintAnimation();
	/** Moves the movement speed cap toward TargetWalkSpeed at the sprint acceleration or deceleration. */
	void UpdateMovementSpeed(float DeltaTime);

	// Target lock-on
	void ToggleLockOn();
	void LockOnTo(AActor* Target);
	void ClearLockOn();
	AActor* FindLockOnTarget(const AActor* Ignore = nullptr) const;
	bool IsValidLockOnTarget(const AActor* Target, float MaxDistance) const;
	/** True when nothing blocks the Visibility channel between From and Target. */
	bool HasLineOfSight(const FVector& From, const AActor* Target) const;
	void UpdateLockOnCamera(float DeltaTime);
	void UpdateRotationMode();

	/** Called when the locked target changes (nullptr when unlocked), for UI or effects in Blueprint. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Combat|Lock On")
	void OnLockOnTargetChanged(AActor* NewTarget);

	// Combat
	void EquipWeapon(AWeapon* Weapon);
	virtual void AttackEnd() override;
	virtual void DodgeEnd() override;
	virtual bool CanAttack() const override;
	bool CanDisarm() const;
	bool CanArm() const;
	void Disarm();
	void Arm();
	void PlayEquipMontage(FName SectionName);
	virtual void Die_Implementation() override;
	bool HasEnoughStamina() const;
	bool IsOccupied() const;
private:
	void InitializeSlashOverlay();
	bool IsUnoccupied() const;

	void AddDefaultMappingContext();

	// Enhanced Input
	UPROPERTY(EditDefaultsOnly, Category = Input)
	TObjectPtr<UInputMappingContext> DefaultMappingContext;

	UPROPERTY(EditDefaultsOnly, Category = Input)
	TObjectPtr<UInputAction> MoveAction;

	UPROPERTY(EditDefaultsOnly, Category = Input)
	TObjectPtr<UInputAction> LookAction;

	UPROPERTY(EditDefaultsOnly, Category = Input)
	TObjectPtr<UInputAction> JumpAction;

	UPROPERTY(EditDefaultsOnly, Category = Input)
	TObjectPtr<UInputAction> EquipAction;

	UPROPERTY(EditDefaultsOnly, Category = Input)
	TObjectPtr<UInputAction> AttackAction;

	UPROPERTY(EditDefaultsOnly, Category = Input)
	TObjectPtr<UInputAction> DodgeAction;

	UPROPERTY(EditDefaultsOnly, Category = Input)
	TObjectPtr<UInputAction> SprintAction;

	UPROPERTY(EditDefaultsOnly, Category = Input)
	TObjectPtr<UInputAction> LockOnAction;

	// Sprint (hold Shift)
	UPROPERTY(EditDefaultsOnly, Category = "Movement|Sprint")
	float SprintSpeed = 900.f;

	/** Stamina spent per second while sprinting and moving. Stamina still regenerates, so the net drain is lower. */
	UPROPERTY(EditDefaultsOnly, Category = "Movement|Sprint")
	float SprintStaminaPerSecond = 10.f;

	/** Looping run played through DefaultSlot while sprinting on the ground with nothing else going on. */
	UPROPERTY(EditDefaultsOnly, Category = "Movement|Sprint")
	TObjectPtr<UAnimMontage> SprintMontage;

	/** Used instead of SprintMontage while a weapon is in hand. */
	UPROPERTY(EditDefaultsOnly, Category = "Movement|Sprint")
	TObjectPtr<UAnimMontage> ArmedSprintMontage;

	UPROPERTY(EditDefaultsOnly, Category = "Movement|Sprint")
	float SprintMontagePlayRate = 1.f;

	/** How fast the speed cap rises to SprintSpeed, in cm/s per second (900 = walk to sprint in about 0.3 s). */
	UPROPERTY(EditDefaultsOnly, Category = "Movement|Sprint", meta = (ClampMin = "1"))
	float SprintAcceleration = 900.f;

	/** How fast the speed cap falls back to the walk speed, in cm/s per second. */
	UPROPERTY(EditDefaultsOnly, Category = "Movement|Sprint", meta = (ClampMin = "1"))
	float SprintDeceleration = 1200.f;

	float WalkSpeed = 0.f;
	/** Speed cap the movement component is easing toward (WalkSpeed or SprintSpeed). */
	float TargetWalkSpeed = 0.f;
	bool bIsSprinting = false;
	FTimerHandle SprintStaminaTimer;

	// Target lock-on (Middle Mouse / Tab)
	/** Enemies farther than this can't be locked onto. */
	UPROPERTY(EditDefaultsOnly, Category = "Combat|Lock On")
	float LockOnRadius = 1500.f;

	/** The lock breaks when the target gets farther than this. */
	UPROPERTY(EditDefaultsOnly, Category = "Combat|Lock On")
	float LockOnBreakDistance = 2000.f;

	/** Only enemies within this angle of the camera's forward direction are candidates. */
	UPROPERTY(EditDefaultsOnly, Category = "Combat|Lock On")
	float LockOnMaxAngle = 60.f;

	/** How quickly the camera turns toward the target. */
	UPROPERTY(EditDefaultsOnly, Category = "Combat|Lock On")
	float LockOnCameraSpeed = 8.f;

	/** Camera pitch while locked on, in degrees (negative looks down at the target). */
	UPROPERTY(EditDefaultsOnly, Category = "Combat|Lock On")
	float LockOnCameraPitch = -15.f;

	TWeakObjectPtr<AActor> LockedTarget;

	// Attack assist: without lock-on, attacks turn toward the nearest enemy in front
	/** Enemies within this distance are picked as the attack-assist target. */
	UPROPERTY(EditDefaultsOnly, Category = "Combat|Attack Assist")
	float AttackAssistRadius = 500.f;

	/** Only enemies within this angle of where the player is facing or steering are picked. */
	UPROPERTY(EditDefaultsOnly, Category = "Combat|Attack Assist")
	float AttackAssistMaxAngle = 90.f;

	/**
	 * The attack only lunges (motion-warps) toward the assist target when it is this close;
	 * farther targets within AttackAssistRadius just turn the character.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Combat|Attack Assist")
	float AttackAssistLungeDistance = 250.f;

	/** How quickly the character turns toward the target during an attack. */
	UPROPERTY(EditDefaultsOnly, Category = "Combat|Attack Assist")
	float AttackTurnSpeed = 12.f;

	/** Space dodges instead of jumping when an enemy engaging the player is within this distance. */
	UPROPERTY(EditDefaultsOnly, Category = "Combat")
	float CombatAwarenessRadius = 1500.f;

	TWeakObjectPtr<AActor> AttackAssistTarget;
	bool bLockedOn = false;

	// Character Components
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USpringArmComponent> SpringArm;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UCameraComponent> ViewCamera;

	UPROPERTY(VisibleAnywhere, Category = Hair)
	TObjectPtr<UGroomComponent> Hair;

	UPROPERTY(VisibleInstanceOnly)
	TObjectPtr<AItem> OverlappingItem;

	UPROPERTY(EditDefaultsOnly, Category = Montages)
	TObjectPtr<UAnimMontage> EquipMontage;

	UFUNCTION(BlueprintCallable)
	void AttachWeaponToBack();

	UFUNCTION(BlueprintCallable)
	void AttachWeaponToHand();

	UFUNCTION(BlueprintCallable)
	void FinishEquipping();

	UFUNCTION(BlueprintCallable)
	void HitReactEnd();

	ECharacterState CharacterState = ECharacterState::ECS_Unequipped;

	UPROPERTY(BlueprintReadWrite, meta = (AllowPrivateAccess = "true"))
	EActionState ActionState = EActionState::EAS_Unoccupied;

	UPROPERTY()
	TObjectPtr<USlashOverlay> SlashOverlay;

public:
	FORCEINLINE ECharacterState GetCharacterState() const { return CharacterState; }
	FORCEINLINE EActionState GetActionState() const { return ActionState; }

	UFUNCTION(BlueprintPure, Category = "Movement|Sprint")
	bool IsSprinting() const { return bIsSprinting; }

	UFUNCTION(BlueprintPure, Category = "Combat|Lock On")
	AActor* GetLockedTarget() const { return LockedTarget.Get(); }
};
