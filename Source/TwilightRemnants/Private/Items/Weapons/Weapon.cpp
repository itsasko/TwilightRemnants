#include "Items/Weapons/Weapon.h"
#include "Items/Weapons/WeaponData.h"
#include "Characters/SlashCharacter.h"
#include "Kismet/GameplayStatics.h"
#include "Components/SphereComponent.h"
#include "Components/BoxComponent.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Interfaces/HitInterface.h"
#include "NiagaraComponent.h"
#include "TwilightRemnantsLog.h"
#include "TwilightRemnantsTags.h"

AWeapon::AWeapon()
{
	WeaponBox = CreateDefaultSubobject<UBoxComponent>(TEXT("Weapon Box"));
	WeaponBox->SetupAttachment(GetRootComponent());
	WeaponBox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	WeaponBox->SetCollisionResponseToAllChannels(ECollisionResponse::ECR_Overlap);
	WeaponBox->SetCollisionResponseToChannel(ECollisionChannel::ECC_Pawn, ECollisionResponse::ECR_Ignore);

	SecondaryGripPoint = CreateDefaultSubobject<USceneComponent>(TEXT("SecondaryGripPoint"));
	SecondaryGripPoint->SetupAttachment(GetRootComponent());
	BoxTraceStart = CreateDefaultSubobject<USceneComponent>(TEXT("Box Trace Start"));
	BoxTraceStart->SetupAttachment(GetRootComponent());
	BoxTraceEnd = CreateDefaultSubobject<USceneComponent>(TEXT("Box Trace End"));
	BoxTraceEnd->SetupAttachment(GetRootComponent());
}

void AWeapon::Equip(USceneComponent* InParent, FName InSocketName, AActor* NewOwner, APawn* NewInstigator, FName InSecondarySocketName)
{
	ItemState = EItemState::EIS_Equipped;
	SetOwner(NewOwner);
	SetInstigator(NewInstigator);
	AttachMeshToSocket(InParent, InSocketName);
	DisableSphereCollision();
	if (!TwilightRemnantsTags::ActorHasTag(NewOwner, TwilightRemnantsTags::Faction_Enemy))
	{
		PlayEquipSound();
	}
	DeactivateEmbers();

	if (!InSecondarySocketName.IsNone() && SecondaryGripPoint)
	{
		UE_LOG(LogTwilightRemnants, Verbose, TEXT("Secondary Socket Name: %s"), *InSecondarySocketName.ToString());
		FAttachmentTransformRules Rules(EAttachmentRule::SnapToTarget, true);
		SecondaryGripPoint->AttachToComponent(InParent, Rules, InSecondarySocketName);
	}
}

const UWeaponData& AWeapon::GetWeaponData() const
{
	return WeaponData ? *WeaponData : *GetDefault<UWeaponData>();
}

void AWeapon::GetOwnedGameplayTags(FGameplayTagContainer& TagContainer) const
{
	TagContainer = GetWeaponData().WeaponTags;
}

bool AWeapon::IsTwoHanded() const
{
	return GetWeaponData().WeaponTags.HasTag(TwilightRemnantsTags::Weapon_TwoHanded);
}

void AWeapon::DeactivateEmbers()
{
	if (ItemEffect)
	{
		ItemEffect->Deactivate();
	}
}

void AWeapon::DisableSphereCollision()
{
	if (Sphere)
	{
		Sphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
}

void AWeapon::PlayEquipSound()
{
	if (USoundBase* EquipSound = GetWeaponData().EquipSound)
	{
		UGameplayStatics::PlaySoundAtLocation(
			this,
			EquipSound,
			GetActorLocation()
		);
	}
}

void AWeapon::AttachMeshToSocket(USceneComponent* InParent, const FName& InSocketName)
{
	FAttachmentTransformRules TransformRules(EAttachmentRule::SnapToTarget, true);
	ItemMesh->AttachToComponent(InParent, TransformRules, InSocketName);
}

void AWeapon::BeginPlay()
{
	Super::BeginPlay();
	WeaponBox->OnComponentBeginOverlap.AddDynamic(this, &AWeapon::OnBoxOverlap);
}

void AWeapon::OnBoxOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (ActorIsSameType(OtherActor)) return;

	FHitResult BoxHit;
	BoxTrace(BoxHit);

	if (BoxHit.GetActor() && GetInstigator())
	{
		if (ActorIsSameType(BoxHit.GetActor())) return;

		// Characters handle hit reactions and death in TakeDamage; breakables react through IHitInterface
		const FVector HitDirection = (BoxTraceEnd->GetComponentLocation() - BoxTraceStart->GetComponentLocation()).GetSafeNormal();
		UGameplayStatics::ApplyPointDamage(BoxHit.GetActor(), GetWeaponData().Damage, HitDirection, BoxHit, GetInstigator()->GetController(), this, UDamageType::StaticClass());
		ExecuteGetHit(BoxHit);
		CreateFields(BoxHit.ImpactPoint);
	}
}

bool AWeapon::ActorIsSameType(const AActor* OtherActor) const
{
	if (!OtherActor || !GetOwner()) return false;
	return TwilightRemnantsTags::ActorHasTag(GetOwner(), TwilightRemnantsTags::Faction_Enemy)
		&& TwilightRemnantsTags::ActorHasTag(OtherActor, TwilightRemnantsTags::Faction_Enemy);
}

void AWeapon::ExecuteGetHit(const FHitResult& BoxHit)
{
	AActor* HitActor = BoxHit.GetActor();
	if (HitActor && HitActor->Implements<UHitInterface>())
	{
		IHitInterface::Execute_GetHit(HitActor, BoxHit.ImpactPoint, GetOwner());
	}
}

void AWeapon::BoxTrace(FHitResult& BoxHit)
{
	const FVector Start = BoxTraceStart->GetComponentLocation();
	const FVector End = BoxTraceEnd->GetComponentLocation();

	TArray<AActor*> ActorsToIgnore;
	ActorsToIgnore.Add(this);

	if (GetOwner())
	{
		ActorsToIgnore.AddUnique(GetOwner());
	}

	for (AActor* Actor : IgnoredActors)
	{
		ActorsToIgnore.AddUnique(Actor);
	}

	UKismetSystemLibrary::BoxTraceSingle(
		this,
		Start,
		End,
		GetWeaponData().BoxTraceExtent,
		BoxTraceStart->GetComponentRotation(),
		ETraceTypeQuery::TraceTypeQuery1,
		false,
		ActorsToIgnore,
		bShowBoxDebug ? EDrawDebugTrace::ForDuration : EDrawDebugTrace::None,
		BoxHit,
		true
	);
	if (BoxHit.GetActor())
	{
		IgnoredActors.AddUnique(BoxHit.GetActor());
	}
}
