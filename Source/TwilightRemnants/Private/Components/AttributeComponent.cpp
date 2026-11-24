#include "Components/AttributeComponent.h"

UAttributeComponent::UAttributeComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	// Ticks only while stamina is below max (see UseStamina / RegenerateStamina)
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UAttributeComponent::BeginPlay()
{
	Super::BeginPlay();
	Health = MaxHealth;
	Stamina = MaxStamina;
}

void UAttributeComponent::ReceiveDamage(float Damage)
{
	Health = FMath::Clamp(Health - Damage, 0.f, MaxHealth);
	OnHealthChanged.Broadcast(GetHealthPercent());
}

void UAttributeComponent::UseStamina(float StaminaCost)
{
	Stamina = FMath::Clamp(Stamina - StaminaCost, 0.f, MaxStamina);
	OnStaminaChanged.Broadcast(GetStaminaPercent());
	if (Stamina < MaxStamina)
	{
		SetComponentTickEnabled(true);
	}
}

void UAttributeComponent::AddSouls(int32 NumberOfSouls)
{
	Souls += NumberOfSouls;
	OnSoulsChanged.Broadcast(Souls);
}

void UAttributeComponent::AddGold(int32 AmountOfGold)
{
	Gold += AmountOfGold;
	OnGoldChanged.Broadcast(Gold);
}

void UAttributeComponent::AddHealth(float HealthToAdd)
{
	Health = FMath::Clamp(Health + HealthToAdd, 0.f, MaxHealth);
	OnHealthChanged.Broadcast(GetHealthPercent());
}

void UAttributeComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	RegenerateStamina(DeltaTime);
}

void UAttributeComponent::RegenerateStamina(float DeltaTime)
{
	if (Stamina >= MaxStamina)
	{
		SetComponentTickEnabled(false);
		return;
	}
	Stamina = FMath::Clamp(Stamina + StaminaRegenRate * DeltaTime, 0.f, MaxStamina);
	OnStaminaChanged.Broadcast(GetStaminaPercent());
}
