// Fill out your copyright notice in the Description page of Project Settings.
#include "EnemyCharacter.h"
#include "EnemyAIController.h"
#include "CombatComponent.h"
#include "HealthComponent.h"
#include "Kismet/GameplayStatics.h"

// Sets default values
AEnemyCharacter::AEnemyCharacter()
{
    AIControllerClass = AEnemyAIController::StaticClass();
    AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	CombatComponent = CreateDefaultSubobject<UCombatComponent>(
		TEXT("CombatComponent")
	);
    HealthComponent = CreateDefaultSubobject<UHealthComponent>(
        TEXT("HealthComponent")
    );
}

float AEnemyCharacter::TakeDamage(
    float DamageAmount,
    const FDamageEvent& DamageEvent,
    AController* EventInstigator,
    AActor* DamageCauser)
{
    const float ActualDamage = Super::TakeDamage(
        DamageAmount,
        DamageEvent,
        EventInstigator,
        DamageCauser
    );

    if (HealthComponent)
    {
        HealthComponent->ApplyDamage(ActualDamage);
        if (HealthComponent->IsDead())
        {
            Die();
        }
    }

    return ActualDamage;
}

APawn* AEnemyCharacter::ChooseHealTarget()
{
    if (!HealthComponent)
        return nullptr;

    TArray<AActor*> FoundActors;
    TArray<AEnemyCharacter*> Allies;

    // TODO Populate Allies with valid characters
    UGameplayStatics::GetAllActorsOfClass(
        GetWorld(),
        AEnemyCharacter::StaticClass(),
        FoundActors
    );

    for (AActor* Actor : FoundActors)
    {
        AEnemyCharacter* Ally = Cast<AEnemyCharacter>(Actor);

        if (!IsValid(Ally))
            continue;

        Allies.Add(Ally);
    }
    //UE_LOG(LogTemp, Warning, TEXT("Total Allies Found: %d"), Allies.Num());

    const float SelfHealth = HealthComponent->GetHealthPercentage();

    // Priority 1: Heal self if below 30%
    if (SelfHealth < 0.3f)
    {
        return this;
    }

    // Priority 2: Heal tank if below 50%
    AEnemyCharacter* Tank = nullptr;

    for (AEnemyCharacter* Ally : Allies)
    {
        if (!IsValid(Ally) || !Ally->IsTank())
            continue;

        if (!Tank ||
            Ally->HealthComponent->GetHealthPercentage() < Tank->HealthComponent->GetHealthPercentage())
        {
            Tank = Ally;
        }
    }

    if (Tank && Tank->HealthComponent->GetHealthPercentage() < 0.5f)
    {
        return Tank;
    }

    // Priority 3: Heal lowest-health ally below 30%
    AEnemyCharacter* LowestHealthAlly =
        FindLowestHealthAlly(Allies, true);

    if (LowestHealthAlly && 
        LowestHealthAlly->HealthComponent->GetHealthPercentage()<0.3f)
    {
        return LowestHealthAlly;
    }

    //Priority 4: Heal lowest-health ally until everyone is full
    return FindLowestHealthAlly(Allies);

}

AEnemyCharacter* AEnemyCharacter::FindLowestHealthAlly(
    const TArray<AEnemyCharacter*>& Allies,
    bool bExcludeSelf
) const
{
    AEnemyCharacter* LowestHealthAlly = nullptr;

    float LowestHealthPercentage = 1.f;

    for (AEnemyCharacter* Ally : Allies)
    {
        if (!IsValid(Ally) || !Ally->HealthComponent ||
            Ally->HealthComponent->IsDead())
            continue;

        if (!Ally->HealthComponent->CanBeHealed())
            continue;

        if (bExcludeSelf && Ally == this)
            continue;

        const float HealthPercentage = Ally->HealthComponent->GetHealthPercentage();

        if (HealthPercentage < LowestHealthPercentage)
        {
            LowestHealthPercentage = HealthPercentage;
            LowestHealthAlly = Ally;
        }
    }

    return LowestHealthAlly;
}


// Called when the game starts or when spawned
void AEnemyCharacter::BeginPlay()
{
	Super::BeginPlay();
	
}

// Called every frame
void AEnemyCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

}

// Called to bind functionality to input
void AEnemyCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

}

bool AEnemyCharacter::IsDead() const
{
    return HealthComponent && HealthComponent->IsDead();
}

void AEnemyCharacter::Die()
{
    if (IsDead() == false || bDeathHandled)
    {
        return;
    }

    bDeathHandled = true;
    UE_LOG(LogTemp, Warning, TEXT("%s died"), *GetName());

    if (AEnemyAIController* EnemyController = Cast<AEnemyAIController>(GetController()))
    {
        EnemyController->HandleEnemyDeath();
    }
}

