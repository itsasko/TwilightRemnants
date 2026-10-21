// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Items/Item.h"
#include "GameplayTagAssetInterface.h"
#include "GameplayTagContainer.h"
#include "Weapon.generated.h"


class USoundBase;
class UBoxComponent;
class UWeaponData;

/**
 * 
 */
UCLASS()
class TWILIGHTREMNANTS_API AWeapon : public AItem, public IGameplayTagAssetInterface
{
	GENERATED_BODY()
public:
	AWeapon();

	// <IGameplayTagAssetInterface>
	virtual void GetOwnedGameplayTags(FGameplayTagContainer& TagContainer) const override;

	bool IsTwoHanded() const;
	void Equip(USceneComponent* InParent, FName InSocketName, AActor* NewOwner, APawn* NewInstigator, FName InSecondarySocketName = NAME_None);
	void DeactivateEmbers();
	void DisableSphereCollision();
	void PlayEquipSound();
	void AttachMeshToSocket(USceneComponent* InParent, const FName& InSocketName);

	/** Actors already hit during the current swing. Cleared when the weapon box is toggled. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<AActor>> IgnoredActors;
protected:
	virtual void BeginPlay() override;

	UFUNCTION()
	void OnBoxOverlap(
		UPrimitiveComponent* OverlappedComponent,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex,
		bool bFromSweep,
		const FHitResult& SweepResult
	);

	bool ActorIsSameType(const AActor* OtherActor) const;

	void ExecuteGetHit(const FHitResult& BoxHit);

	UFUNCTION(BlueprintImplementableEvent)
	void CreateFields(const FVector& FieldLocation);
private:

	void BoxTrace(FHitResult& BoxHit);

	/** The assigned data asset, or the UWeaponData defaults if none is set. */
	const UWeaponData& GetWeaponData() const;

	UPROPERTY(EditDefaultsOnly, Category = "Weapon Properties")
	TObjectPtr<UWeaponData> WeaponData;

	bool bShowBoxDebug = false;

	UPROPERTY(VisibleAnywhere, Category = "Weapon Properties")
	TObjectPtr<UBoxComponent> WeaponBox;

	UPROPERTY(VisibleAnywhere, Category = "Weapon Properties")
	TObjectPtr<USceneComponent> SecondaryGripPoint;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USceneComponent> BoxTraceStart;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USceneComponent> BoxTraceEnd;
public:
	FORCEINLINE UBoxComponent* GetWeaponBox() const { return WeaponBox; }
};
