#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "WeaponData.generated.h"

class USoundBase;

/**
 * Tuning shared by every instance of a weapon type. Create one data asset per weapon and assign it on the weapon Blueprint.
 */
UCLASS(BlueprintType)
class TWILIGHTREMNANTS_API UWeaponData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat")
	float Damage = 30.f;

	/** Half-size of the box swept along the blade to find what it hit. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat")
	FVector BoxTraceExtent = FVector(5.f);

	/** Weapon.TwoHanded makes the character hold it with both hands. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat")
	FGameplayTagContainer WeaponTags;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Audio")
	TObjectPtr<USoundBase> EquipSound;
};
