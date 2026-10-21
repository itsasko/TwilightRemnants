#include "TwilightRemnantsTags.h"
#include "GameplayTagAssetInterface.h"

namespace TwilightRemnantsTags
{
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Dead, "State.Dead", "Character has died");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Faction_Enemy, "Faction.Enemy", "Hostile AI; enemies don't damage each other");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Target_Engageable, "Target.Engageable", "Enemies chase and attack this actor");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Weapon_TwoHanded, "Weapon.TwoHanded", "Weapon is held with both hands");

	bool ActorHasTag(const AActor* Actor, const FGameplayTag& Tag)
	{
		const IGameplayTagAssetInterface* TagInterface = Cast<IGameplayTagAssetInterface>(Actor);
		return TagInterface && TagInterface->HasMatchingGameplayTag(Tag);
	}
}
