// Fill out your copyright notice in the Description page of Project Settings.
#include "EnemyAIController.h"
#include "AbilityDataAsset.h"
#include "EnemyCharacter.h"
#include "CombatComponent.h"
#include "NavigationSystem.h"
#include "NavigationPath.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

AEnemyAIController::AEnemyAIController()
{
}

namespace
{
	constexpr float CandidateSearchRadius = 600.0f;
	constexpr float MinimumCandidateMovement = 100.0f;
	constexpr int32 CandidateCount = 8;
}

void AEnemyAIController::OnPossess(APawn* InPawn)
{
    Super::OnPossess(InPawn);

	EnemyCharacter = Cast<AEnemyCharacter>(InPawn);

	if (!EnemyCharacter)
	{
		UE_LOG(LogTemp, Error, TEXT("Failed to cast possessed pawn to AEnemyCharacter"));
		return;
	}

    //UE_LOG(LogTemp, Warning, TEXT("EnemyAIController possessed: %s"), *InPawn->GetName());

	GetWorld()->GetTimerManager().SetTimer(
		AITimerHandle,
		this,
		&AEnemyAIController::UpdateAIState,
		0.2f,
		true
	);
}

void AEnemyAIController::UpdateAIState()
{
	if (CurrentState == EEnemyState::Dead)
	{
		return;
	}

	if (!EnemyCharacter)
	{
		return;
	}

	APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(GetWorld(), 0);
	if (!PlayerPawn)
	{
		CurrentState = EEnemyState::Idle;
		StopMovement();
		return;
	}

	const UAbilityDataAsset* AbilityData = EnemyCharacter->GetPrimaryAbility();

	if (!AbilityData)
	{
		UE_LOG(LogTemp, Warning, TEXT("Enemy has no PrimaryAbility assigned"));
		return;
	}

	const FVector EnemyLocation = EnemyCharacter->GetActorLocation();
	const FVector PlayerLocation = PlayerPawn->GetActorLocation();

	float DistanceToPlayer = FVector::Dist(EnemyLocation, PlayerLocation);

	const float AttackRange = AbilityData->AttackRange;
	const float MinRange = AbilityData->MinRange;
	const float DetectionRange = AbilityData->DetectionRange;
	const bool IsHealer = AbilityData->bPrimarilyHealer;

	// Retreat when the player gets too close
	if (MinRange > 0.0f && DistanceToPlayer < MinRange)
	{
		if (CurrentState != EEnemyState::Retreating) // TODO: fix running into walls
		{
			CurrentState = EEnemyState::Retreating;

			FVector RetreatDestination;

			if (FindCombatDestination(PlayerPawn, ECombatMoveIntent::Retreat, RetreatDestination))
			{
				MoveToLocation(RetreatDestination, 50.0f);
				UE_LOG(LogTemp, Warning, TEXT("Enemy State: RETREATING"));
			}
			else
			{
				UE_LOG(LogTemp, Warning, TEXT("Retreat failed: no suitable destination found"));
			}
		}

		return;
	}

	// Heal if healer and other enemy's health < full
	if (IsHealer) // TODO Add DistanceToEnemy and health check?
	{
		if (CurrentState != EEnemyState::Healing)
		{
			CurrentState = EEnemyState::Healing;
			StopMovement();
			UE_LOG(LogTemp, Warning, TEXT("Enemy State: HEALING"));
		}

		APawn* HealTarget =
			EnemyCharacter->ChooseHealTarget();

		if (HealTarget)
		{
			UE_LOG(LogTemp, Warning, TEXT("HEALING Target chosen"));
			UHealthComponent* TargetHealth = HealTarget->FindComponentByClass<UHealthComponent>();

			if (TargetHealth && TargetHealth->CanBeHealed())
			{
				UE_LOG(LogTemp, Warning, TEXT("Can be healed"));
				TargetHealth->ApplyHealing(AbilityData->HealAmount);
			}
		}

		return;
	}
	
	// Attack when within the ability's range
	if (DistanceToPlayer <= AttackRange)
	{
		if (CurrentState != EEnemyState::Attacking)
		{
			CurrentState = EEnemyState::Attacking;
			StopMovement();
			UE_LOG(LogTemp, Warning, TEXT("Enemy State: ATTACKING"));
		}

		if (EnemyCharacter->CombatComponent)
		{
			EnemyCharacter->CombatComponent->Attack(PlayerPawn);
		}

		return;
	}

	// Chase while the player is detected
	if (DistanceToPlayer <= DetectionRange)
	{
		if (CurrentState != EEnemyState::Chasing)
		{
			CurrentState = EEnemyState::Chasing;

			GetWorld()->GetTimerManager().ClearTimer(AttackTimerHandle);

			UE_LOG(LogTemp, Warning, TEXT("Enemy State: CHASING"));
		}

		MoveToActor(PlayerPawn);
		return;
	}
	
	// Otherwise, return to idle
	if (CurrentState != EEnemyState::Idle)
	{
		CurrentState = EEnemyState::Idle;
		//GetWorld()->GetTimerManager().ClearTimer(AttackTimerHandle);
		StopMovement();
		UE_LOG(LogTemp, Warning, TEXT("Enemy State: IDLE"));
	}	
	
}

void AEnemyAIController::HandleEnemyDeath()
{
	GetWorld()->GetTimerManager().ClearTimer(AITimerHandle);
	GetWorld()->GetTimerManager().ClearTimer(AttackTimerHandle);
	StopMovement();
	CurrentState = EEnemyState::Dead;
	UE_LOG(LogTemp, Warning, TEXT("Enemy State: DEAD"));
}

bool AEnemyAIController::FindCombatDestination(
	AActor* PlayerPawn,
	ECombatMoveIntent Intent,
	FVector& OutDestination
) const
{
	if (!IsValid(EnemyCharacter) || !IsValid(PlayerPawn))
	{
		return false;
	}

	UNavigationSystemV1* NavSys = UNavigationSystemV1::GetCurrent(GetWorld());
	if (!NavSys)
	{
		return false;
	}

	const FVector EnemyLocation = EnemyCharacter->GetActorLocation();
	const FVector PlayerLocation = PlayerPawn->GetActorLocation();
	const float CurrentDistance = FVector::Dist2D(EnemyLocation, PlayerLocation);

	const float AttackRange = EnemyCharacter->GetPrimaryAbility()->AttackRange;
	// Initial target distance; tune for each enemy type later.
	const float DesiredDistance = AttackRange * 0.9f;

	float BestScore = TNumericLimits<float>::Max();
	bool bFoundDestination = false;

	for (int32 i = 0; i < CandidateCount; ++i)
	{
		FNavLocation Candidate;

		const bool bFoundCandidate = NavSys->GetRandomReachablePointInRadius(
			EnemyLocation,
			CandidateSearchRadius,
			Candidate
		);

		if (!bFoundCandidate)
		{
			continue;
		}

		const FVector CandidateLocation = Candidate.Location;

		// Ignore candidates that barely move the enemy.
		if (FVector::Dist2D(EnemyLocation, CandidateLocation)
			< MinimumCandidateMovement)
		{
			continue;
		}

		const float CandidateDistance = FVector::Dist2D(CandidateLocation, PlayerLocation);

		// Score how well the candidate maintains desired range.
		float Score = FMath::Abs(CandidateDistance - DesiredDistance);

		if (Intent == ECombatMoveIntent::Retreat)
		{
			// Prefer moving farther away when retreating.
			if (CandidateDistance <= CurrentDistance)
			{
				Score += 500.0f;
			}

		}
		else if (Intent == ECombatMoveIntent::Reposition)
		{
			// Prefer a lateral angle instead of moving
			// directly toward or away from the player.
			const FVector ToPlayer = (PlayerLocation - EnemyLocation).GetSafeNormal2D();
			const FVector ToCandidate = (CandidateLocation - EnemyLocation).GetSafeNormal2D();
			const float Alignment = FMath::Abs(FVector::DotProduct(ToPlayer, ToCandidate));

			Score += Alignment * 150.0f;
		}

		if (Score < BestScore)
		{
			BestScore = Score;
			OutDestination = CandidateLocation;
			bFoundDestination = true;
		}
	}

	return bFoundDestination;
}