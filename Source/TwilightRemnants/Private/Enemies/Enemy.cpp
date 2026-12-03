#include "Enemies/Enemy.h"
#include "Enemies/EnemyAIController.h"
#include "Perception/AIPerceptionComponent.h"
#include "Perception/AISense_Sight.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/AttributeComponent.h"
#include "HUD/HealthBarComponent.h"
#include "Navigation/PathFollowingComponent.h"
#include "Components/WidgetComponent.h"
#include "Items/Weapons/Weapon.h"
#include "Items/Soul.h"
#include "TwilightRemnantsTags.h"
#include "Characters/SocketNames.h"

AEnemy::AEnemy()
{
	PrimaryActorTick.bCanEverTick = true;
	// Patrol and chase decisions don't need to run every frame
	PrimaryActorTick.TickInterval = 0.1f;

	// Off-screen enemies skip pose updates but keep playing montages, so attack notifies still fire;
	// distant ones animate at a lower rate. Attacks switch to full updates (see SetAlwaysUpdatePose).
	SetAlwaysUpdatePose(false);

	GetMesh()->SetCollisionObjectType(ECollisionChannel::ECC_WorldDynamic);
	GetMesh()->SetCollisionResponseToChannel(ECollisionChannel::ECC_Visibility, ECollisionResponse::ECR_Block);
	GetMesh()->SetCollisionResponseToChannel(ECollisionChannel::ECC_Camera, ECollisionResponse::ECR_Ignore);
	GetMesh()->SetGenerateOverlapEvents(true);

	HealthBarWidget = CreateDefaultSubobject<UHealthBarComponent>(TEXT("HealthBar"));
	HealthBarWidget->SetupAttachment(GetRootComponent());

	GetCharacterMovement()->bOrientRotationToMovement = true;
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	AIControllerClass = AEnemyAIController::StaticClass();
}

void AEnemy::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (IsDead()) return;
	if (EnemyState > EEnemyState::EES_Patrolling)
	{
		CheckCombatTarget();
	}
	else
	{
		CheckPatrolTarget();
		CheckPerceivedTargets();
	}
}

void AEnemy::Destroyed()
{
	if (EquippedWeapon)
	{
		EquippedWeapon->Destroy();
	}
	if (SecondaryEquippedWeapon)
	{
		SecondaryEquippedWeapon->Destroy();
	}
	Super::Destroyed();
}

void AEnemy::OnHit(const FVector& ImpactPoint, AActor* Hitter)
{
	if (IsDead()) return;

	// Whoever hit us becomes the target
	if (APawn* HitterPawn = Cast<APawn>(Hitter))
	{
		CombatTarget = HitterPawn;
	}

	SetWeaponCollisionEnabled(ECollisionEnabled::NoCollision);
	SetWeaponCollisionEnabled(ECollisionEnabled::NoCollision, true);
	StopAttackMontage();

	Super::OnHit(ImpactPoint, Hitter);
	if (IsDead()) return;

	ShowHealthBar();
	ClearPatrolTimer();
	ClearAttackTimer();

	// The interrupted attack montage won't fire AttackEnd, so leave the Engaged state here
	GetCharacterMovement()->bOrientRotationToMovement = true;
	if (IsInsideAttackRadius())
	{
		StartAttackTimer();
	}
	else
	{
		ChaseTarget();
	}
}

void AEnemy::BeginPlay()
{
	Super::BeginPlay();
	GameplayTags.AddTag(TwilightRemnantsTags::Faction_Enemy);
	InitializeEnemy();
}

void AEnemy::Die_Implementation()
{
	Super::Die_Implementation();

	EnemyState = EEnemyState::EES_Dead;
	SetAlwaysUpdatePose(false);
	ClearAttackTimer();
	HideHealthBar();
	DisableCapsule();
	SetLifeSpan(DeathLifeSpan);
	GetCharacterMovement()->bOrientRotationToMovement = false;
	SetWeaponCollisionEnabled(ECollisionEnabled::NoCollision);
	SetWeaponCollisionEnabled(ECollisionEnabled::NoCollision, true);
	if (EnemyController)
	{
		EnemyController->StopMovement();
	}
	SpawnSoul();
}

void AEnemy::SpawnSoul()
{
	UWorld* World = GetWorld();
	if (World && SoulClass && Attributes)
	{
		const FVector SpawnLocation = GetActorLocation() + FVector(0.f, 0.f, 50.f);
		ASoul* SpawnedSoul = World->SpawnActor<ASoul>(SoulClass, SpawnLocation, GetActorRotation());
		if (SpawnedSoul)
		{
			SpawnedSoul->SetSouls(Attributes->GetSouls());
			SpawnedSoul->SetOwner(this);
		}
	}
}

void AEnemy::Attack()
{
	Super::Attack();
	if (CombatTarget == nullptr) return;
	EnemyState = EEnemyState::EES_Engaged;
	GetCharacterMovement()->bOrientRotationToMovement = false;
	SetAlwaysUpdatePose(true);
	PlayAttackMontage();
}

bool AEnemy::CanAttack() const
{
	bool bCanAttack =
		IsInsideAttackRadius() &&
		!IsAttacking() &&
		!IsEngaged() &&
		!IsDead();
	return bCanAttack;
}

void AEnemy::AttackEnd()
{
	EnemyState = EEnemyState::EES_NoState;
	GetCharacterMovement()->bOrientRotationToMovement = true;
	SetAlwaysUpdatePose(false);
	CheckCombatTarget();
}

void AEnemy::SetAlwaysUpdatePose(bool bAlwaysUpdate)
{
	USkeletalMeshComponent* MeshComponent = GetMesh();
	MeshComponent->VisibilityBasedAnimTickOption = bAlwaysUpdate
		? EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones
		: EVisibilityBasedAnimTickOption::OnlyTickMontagesWhenNotRendered;
	MeshComponent->bEnableUpdateRateOptimizations = !bAlwaysUpdate;
}

void AEnemy::InitializeEnemy()
{
	EnemyController = Cast<AAIController>(GetController());
	if (Attributes && HealthBarWidget)
	{
		Attributes->OnHealthChanged.AddUObject(HealthBarWidget.Get(), &UHealthBarComponent::SetHealthPercent);
	}
	if (EnemyController && EnemyController->GetPerceptionComponent())
	{
		EnemyController->GetPerceptionComponent()->OnTargetPerceptionUpdated.AddUniqueDynamic(this, &AEnemy::OnTargetPerceived);
	}
	MoveToTarget(PatrolTarget);
	HideHealthBar();
	SpawnDefaultWeapon();
}

void AEnemy::CheckPatrolTarget()
{
	if (InTargetRange(PatrolTarget, PatrolRadius))
	{
		PatrolTarget = ChoosePatrolTarget();
		const float WaitTime = FMath::RandRange(PatrolWaitMin, PatrolWaitMax);
		GetWorldTimerManager().SetTimer(PatrolTimer, this, &AEnemy::PatrolTimerFinished, WaitTime);
	}
}

void AEnemy::CheckCombatTarget()
{
	if (IsOutsideCombatRadius())
	{
		ClearAttackTimer();
		LoseInterest();
		if (!IsEngaged()) StartPatrolling();
	}
	else if (IsOutsideAttackRadius() && !IsChasing())
	{
		ClearAttackTimer();
		if (!IsEngaged()) ChaseTarget();
	}
	else if (CanAttack())
	{
		StartAttackTimer();
	}
}

void AEnemy::PatrolTimerFinished()
{
	MoveToTarget(PatrolTarget);
}

void AEnemy::SetLockedOn(bool bLockedOn)
{
	if (IsDead()) return;
	if (bLockedOn)
	{
		ShowHealthBar();
	}
	else if (CombatTarget == nullptr)
	{
		// Keep the bar while the enemy is still fighting
		HideHealthBar();
	}
}

void AEnemy::HideHealthBar()
{
	if (HealthBarWidget)
	{
		HealthBarWidget->SetVisibility(false);
	}
}

void AEnemy::ShowHealthBar()
{
	if (HealthBarWidget)
	{
		HealthBarWidget->SetVisibility(true);
	}
}

void AEnemy::LoseInterest()
{
	CombatTarget = nullptr;
	HideHealthBar();
}

void AEnemy::StartPatrolling()
{
	EnemyState = EEnemyState::EES_Patrolling;
	GetCharacterMovement()->MaxWalkSpeed = PatrollingSpeed;
	MoveToTarget(PatrolTarget);
}

void AEnemy::ChaseTarget()
{
	EnemyState = EEnemyState::EES_Chasing;
	GetCharacterMovement()->MaxWalkSpeed = ChasingSpeed;
	MoveToTarget(CombatTarget);
}

bool AEnemy::IsOutsideCombatRadius() const
{
	return !InTargetRange(CombatTarget, CombatRadius);
}

bool AEnemy::IsOutsideAttackRadius() const
{
	return !InTargetRange(CombatTarget, AttackRadius);
}

bool AEnemy::IsInsideAttackRadius() const
{
	return InTargetRange(CombatTarget, AttackRadius);
}

bool AEnemy::IsChasing() const
{
	return EnemyState == EEnemyState::EES_Chasing;
}

bool AEnemy::IsAttacking() const
{
	return EnemyState == EEnemyState::EES_Attacking;
}

bool AEnemy::IsDead() const
{
	return EnemyState == EEnemyState::EES_Dead;
}

bool AEnemy::IsEngaged() const
{
	return EnemyState == EEnemyState::EES_Engaged;
}

void AEnemy::ClearPatrolTimer()
{
	GetWorldTimerManager().ClearTimer(PatrolTimer);
}

void AEnemy::StartAttackTimer()
{
	EnemyState = EEnemyState::EES_Attacking;
	const float AttackTime = FMath::RandRange(AttackMin, AttackMax);
	GetWorldTimerManager().SetTimer(AttackTimer, this, &AEnemy::Attack, AttackTime);
}

void AEnemy::ClearAttackTimer()
{
	GetWorldTimerManager().ClearTimer(AttackTimer);
}

bool AEnemy::InTargetRange(const AActor* Target, double Radius) const
{
	if (Target == nullptr) return false;
	const double DistanceToTarget = (Target->GetActorLocation() - GetActorLocation()).Size();
	return DistanceToTarget <= Radius;
}

void AEnemy::MoveToTarget(AActor* Target)
{
	if (EnemyController == nullptr || Target == nullptr || IsDead()) return;
	FAIMoveRequest MoveRequest;
	MoveRequest.SetGoalActor(Target);
	MoveRequest.SetAcceptanceRadius(AcceptanceRadius);
	EnemyController->MoveTo(MoveRequest);
}

AActor* AEnemy::ChoosePatrolTarget()
{
	TArray<AActor*> ValidTargets;
	for (AActor* Target : PatrolTargets)
	{
		if (Target != PatrolTarget)
		{
			ValidTargets.AddUnique(Target);
		}
	}

	const int32 NumOfPatrolTargets = ValidTargets.Num();
	if (NumOfPatrolTargets > 0)
	{
		const int32 TargetSelection = FMath::RandRange(0, NumOfPatrolTargets - 1);
		return ValidTargets[TargetSelection];
	}
	return nullptr;
}

void AEnemy::SpawnDefaultWeapon()
{
	UWorld* World = GetWorld();
	if (World == nullptr || WeaponClass == nullptr) return;

	AWeapon* DefaultWeapon = World->SpawnActor<AWeapon>(WeaponClass);
	if (DefaultWeapon)
	{
		DefaultWeapon->Equip(GetMesh(), SocketNames::EnemyWeapon, this, this);
		EquippedWeapon = DefaultWeapon;
	}
	if (GetMesh()->DoesSocketExist(SocketNames::EnemyWeaponSecond))
	{
		AWeapon* SecondaryWeapon = World->SpawnActor<AWeapon>(WeaponClass);
		if (SecondaryWeapon)
		{
			SecondaryWeapon->Equip(GetMesh(), SocketNames::EnemyWeaponSecond, this, this);
			SecondaryEquippedWeapon = SecondaryWeapon;
		}
	}
}

void AEnemy::PawnSeen(APawn* SeenPawn)
{
	if (SeenPawn == nullptr) return;

	const bool bShouldChaseTarget =
		EnemyState != EEnemyState::EES_Dead &&
		EnemyState != EEnemyState::EES_Chasing &&
		EnemyState < EEnemyState::EES_Attacking &&
		TwilightRemnantsTags::ActorHasTag(SeenPawn, TwilightRemnantsTags::Target_Engageable) &&
		!TwilightRemnantsTags::ActorHasTag(SeenPawn, TwilightRemnantsTags::State_Dead);

	if (bShouldChaseTarget)
	{
		CombatTarget = SeenPawn;
		ClearPatrolTimer();
		ChaseTarget();
	}
}

void AEnemy::OnTargetPerceived(AActor* Actor, FAIStimulus Stimulus)
{
	if (!Stimulus.WasSuccessfullySensed()) return;
	if (APawn* SeenPawn = Cast<APawn>(Actor))
	{
		PawnSeen(SeenPawn);
	}
}

void AEnemy::CheckPerceivedTargets()
{
	// Perception only reports changes, so re-check targets still in sight after losing interest
	if (EnemyController == nullptr || EnemyController->GetPerceptionComponent() == nullptr) return;

	TArray<AActor*> PerceivedActors;
	EnemyController->GetPerceptionComponent()->GetCurrentlyPerceivedActors(UAISense_Sight::StaticClass(), PerceivedActors);
	for (AActor* Actor : PerceivedActors)
	{
		if (APawn* SeenPawn = Cast<APawn>(Actor))
		{
			PawnSeen(SeenPawn);
		}
	}
}
