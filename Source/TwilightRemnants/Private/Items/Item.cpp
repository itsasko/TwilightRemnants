#include "Items/Item.h"
#include "Math/TransformVectorized.h"
#include "Components/SphereComponent.h"
#include "Interfaces/PickupInterface.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "Kismet/GameplayStatics.h"

AItem::AItem()
{
	PrimaryActorTick.bCanEverTick = true;
	ItemMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ItemMeshComponent"));
	ItemMesh->SetCollisionResponseToAllChannels(ECollisionResponse::ECR_Ignore);
	ItemMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	RootComponent = ItemMesh;

	Sphere = CreateDefaultSubobject<USphereComponent>(TEXT("Sphere"));
	Sphere->SetupAttachment(GetRootComponent());

	ItemEffect = CreateDefaultSubobject<UNiagaraComponent>(TEXT("Embers"));
	ItemEffect->SetupAttachment(GetRootComponent());
}

void AItem::BeginPlay()
{
	Super::BeginPlay();
	Sphere->OnComponentBeginOverlap.AddDynamic(this, &AItem::OnSphereOverlap);
	Sphere->OnComponentEndOverlap.AddDynamic(this, &AItem::OnSphereEndOverlap);
}

float AItem::TransformedSin()
{
	return Amplitude * FMath::Sin(RunningTime * TimeConstant);
}

void AItem::OnSphereOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	TScriptInterface<IPickupInterface> IPickupInterface = OtherActor;
	if (IPickupInterface)
	{
		IPickupInterface->SetOverlappingItem(this);
	}
}

bool AItem::TryPickup(AActor* OtherActor)
{
	TScriptInterface<IPickupInterface> Collector = OtherActor;
	if (!Collector) return false;

	Collector->PickupItem(this);
	return true;
}

void AItem::SpawnPickupSystem()
{
	if (PickupEffect)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(
			this,
			PickupEffect,
			GetActorLocation(),
			GetActorRotation()
		);
	}
}

void AItem::SpawnPickupSound()
{
	if(PickupSound)
	{
		UGameplayStatics::PlaySoundAtLocation(
			this,
			PickupSound,
			GetActorLocation()
		);
	}
}

void AItem::OnSphereEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{
	TScriptInterface<IPickupInterface> IPickupInterface = OtherActor;
	if (IPickupInterface)
	{
		IPickupInterface->SetOverlappingItem(nullptr);
	}
}

void AItem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	const float PreviousTime = RunningTime;
	RunningTime += DeltaTime;

	if (ItemState == EItemState::EIS_Hovering && TimeConstant != 0.f)
	{
		// Amplitude was tuned as a per-frame offset at 60 fps; move by the integral of that
		// motion over this frame so the bob looks the same at any frame rate.
		constexpr float TunedFrameRate = 60.f;
		const float Scale = Amplitude * TunedFrameRate / TimeConstant;
		const float Z = Scale * (FMath::Cos(PreviousTime * TimeConstant) - FMath::Cos(RunningTime * TimeConstant));
		AddActorWorldOffset(FVector(0.f, 0.f, Z), true);
	}
}

