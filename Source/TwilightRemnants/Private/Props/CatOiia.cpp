
#include "Props/CatOiia.h"
#include "GameFramework/RotatingMovementComponent.h"

ACatOiia::ACatOiia()
{
	PrimaryActorTick.bCanEverTick = false;
	CatOiiaMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CatOiiaMeshComponent"));
	RootComponent = CatOiiaMesh;

	// Spins 300 degrees per second around its own up axis
	RotatingMovement = CreateDefaultSubobject<URotatingMovementComponent>(TEXT("RotatingMovement"));
	RotatingMovement->RotationRate = FRotator(0.f, 300.f, 0.f);
	RotatingMovement->bRotationInLocalSpace = true;
}
