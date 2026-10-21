// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CatOiia.generated.h"

class URotatingMovementComponent;

UCLASS()
class TWILIGHTREMNANTS_API ACatOiia : public AActor
{
	GENERATED_BODY()
	
public:	
	ACatOiia();

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> CatOiiaMesh;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<URotatingMovementComponent> RotatingMovement;
};
