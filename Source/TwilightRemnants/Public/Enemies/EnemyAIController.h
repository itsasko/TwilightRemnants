#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "EnemyAIController.generated.h"

class UAISenseConfig_Sight;

/**
 * AI controller for enemies. Owns the AI Perception component (sight) that replaces the deprecated PawnSensing.
 */
UCLASS()
class TWILIGHTREMNANTS_API AEnemyAIController : public AAIController
{
	GENERATED_BODY()

public:
	AEnemyAIController();

private:
	UPROPERTY(VisibleAnywhere, Category = "AI Perception")
	TObjectPtr<UAISenseConfig_Sight> SightConfig;
};
