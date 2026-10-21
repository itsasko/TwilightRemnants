#include "Items/Treasure.h"
#include "Components/AttributeComponent.h"

void ATreasure::ApplyPickup(UAttributeComponent* Attributes)
{
	if (Attributes)
	{
		Attributes->AddGold(Gold);
	}
}

void ATreasure::OnSphereOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (TryPickup(OtherActor))
	{
		SpawnPickupSound();
		Destroy();
	}
}
