#pragma once

#include "CoreMinimal.h"
#include "NativeGameplayTags.h"

namespace TwilightRemnantsTags
{
	TWILIGHTREMNANTS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Dead);
	TWILIGHTREMNANTS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Faction_Enemy);
	TWILIGHTREMNANTS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Target_Engageable);
	TWILIGHTREMNANTS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Weapon_TwoHanded);

	/** True if Actor implements IGameplayTagAssetInterface and owns Tag. */
	TWILIGHTREMNANTS_API bool ActorHasTag(const AActor* Actor, const FGameplayTag& Tag);
}
