#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Components/AttributeComponent.h"
#include "TwilightRemnantsTags.h"
#include "UObject/Package.h"
#include "UObject/UnrealType.h"

namespace AttributeComponentSpecHelpers
{
	// The attributes are private tuning values, so tests set them through reflection like the editor does
	template<typename TProperty, typename TValue>
	void SetAttribute(UAttributeComponent* Component, const TCHAR* Name, TValue Value)
	{
		TProperty* Property = FindFProperty<TProperty>(UAttributeComponent::StaticClass(), Name);
		check(Property);
		Property->SetPropertyValue_InContainer(Component, Value);
	}

	UAttributeComponent* MakeComponent(float Health, float MaxHealth, float Stamina, float MaxStamina)
	{
		UAttributeComponent* Component = NewObject<UAttributeComponent>(GetTransientPackage());
		SetAttribute<FFloatProperty>(Component, TEXT("Health"), Health);
		SetAttribute<FFloatProperty>(Component, TEXT("MaxHealth"), MaxHealth);
		SetAttribute<FFloatProperty>(Component, TEXT("Stamina"), Stamina);
		SetAttribute<FFloatProperty>(Component, TEXT("MaxStamina"), MaxStamina);
		SetAttribute<FFloatProperty>(Component, TEXT("StaminaRegenRate"), 10.f);
		return Component;
	}
}

BEGIN_DEFINE_SPEC(FAttributeComponentSpec, "TwilightRemnants.Attributes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
	UAttributeComponent* Attributes = nullptr;
END_DEFINE_SPEC(FAttributeComponentSpec)

void FAttributeComponentSpec::Define()
{
	using namespace AttributeComponentSpecHelpers;

	BeforeEach([this]()
	{
		Attributes = MakeComponent(100.f, 100.f, 50.f, 100.f);
	});

	Describe("Health", [this]()
	{
		It("reduces health by the damage taken", [this]()
		{
			Attributes->ReceiveDamage(30.f);
			TestEqual(TEXT("Health percent"), Attributes->GetHealthPercent(), 0.7f);
			TestTrue(TEXT("Still alive"), Attributes->IsAlive());
		});

		It("clamps at zero and reports death", [this]()
		{
			Attributes->ReceiveDamage(250.f);
			TestEqual(TEXT("Health percent"), Attributes->GetHealthPercent(), 0.f);
			TestFalse(TEXT("Dead"), Attributes->IsAlive());
		});

		It("never heals above max health", [this]()
		{
			Attributes->ReceiveDamage(10.f);
			Attributes->AddHealth(50.f);
			TestEqual(TEXT("Health percent"), Attributes->GetHealthPercent(), 1.f);
		});

		It("broadcasts the new percent when health changes", [this]()
		{
			float Reported = -1.f;
			Attributes->OnHealthChanged.AddLambda([&Reported](float Percent) { Reported = Percent; });
			Attributes->ReceiveDamage(25.f);
			TestEqual(TEXT("Broadcast percent"), Reported, 0.75f);
		});

		It("returns zero percent instead of dividing by a zero max", [this]()
		{
			UAttributeComponent* Empty = MakeComponent(0.f, 0.f, 0.f, 0.f);
			TestEqual(TEXT("Health percent"), Empty->GetHealthPercent(), 0.f);
			TestEqual(TEXT("Stamina percent"), Empty->GetStaminaPercent(), 0.f);
		});
	});

	Describe("Stamina", [this]()
	{
		It("spends stamina and clamps at zero", [this]()
		{
			Attributes->UseStamina(20.f);
			TestEqual(TEXT("Stamina"), Attributes->GetStamina(), 30.f);
			Attributes->UseStamina(500.f);
			TestEqual(TEXT("Stamina"), Attributes->GetStamina(), 0.f);
		});

		It("regenerates at the regen rate", [this]()
		{
			Attributes->RegenerateStamina(0.5f);
			TestEqual(TEXT("Stamina"), Attributes->GetStamina(), 55.f);
		});

		It("stops regenerating at max and stops broadcasting", [this]()
		{
			int32 Broadcasts = 0;
			Attributes->OnStaminaChanged.AddLambda([&Broadcasts](float) { ++Broadcasts; });
			Attributes->RegenerateStamina(100.f);
			TestEqual(TEXT("Stamina capped"), Attributes->GetStamina(), 100.f);
			Attributes->RegenerateStamina(1.f);
			TestEqual(TEXT("Broadcast only while regenerating"), Broadcasts, 1);
		});
	});

	Describe("Currency", [this]()
	{
		It("accumulates gold and souls and broadcasts totals", [this]()
		{
			int32 ReportedGold = 0;
			Attributes->OnGoldChanged.AddLambda([&ReportedGold](int32 Gold) { ReportedGold = Gold; });
			Attributes->AddGold(5);
			Attributes->AddGold(7);
			Attributes->AddSouls(3);
			TestEqual(TEXT("Gold"), Attributes->GetGold(), 12);
			TestEqual(TEXT("Broadcast gold"), ReportedGold, 12);
			TestEqual(TEXT("Souls"), Attributes->GetSouls(), 3);
		});
	});

	Describe("Gameplay tags", [this]()
	{
		It("treats a null actor as having no tags", [this]()
		{
			TestFalse(TEXT("Null actor"), TwilightRemnantsTags::ActorHasTag(nullptr, TwilightRemnantsTags::State_Dead));
		});
	});
}

#endif // WITH_AUTOMATION_TESTS
