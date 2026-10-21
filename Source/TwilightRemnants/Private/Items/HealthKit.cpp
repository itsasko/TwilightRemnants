#include "Items/HealthKit.h"
#include "Components/AttributeComponent.h"
#include "NiagaraFunctionLibrary.h"

void AHealthKit::ApplyPickup(UAttributeComponent* Attributes)
{
	if (Attributes)
	{
		Attributes->AddHealth(Health);
	}
}

void AHealthKit::OnSphereOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (TryPickup(OtherActor))
	{
		SpawnPickupSystem();
		SpawnPickupSound();
		Destroy();
	}
}
