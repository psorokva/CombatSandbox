#include "HealthComponent.h"
#include "EnemyCharacter.h"

UHealthComponent::UHealthComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
}

void UHealthComponent::BeginPlay()
{
    Super::BeginPlay();

    CurrentHealth = MaxHealth;
}

const UAbilityDataAsset* UHealthComponent::GetAbilityData() const
{
    const AEnemyCharacter* EnemyCharacter = Cast<AEnemyCharacter>(GetOwner());

    if (!EnemyCharacter)
    {
        return nullptr;
    }

    return EnemyCharacter->GetPrimaryAbility();
}

void UHealthComponent::ApplyDamage(float DamageAmount)
{
    if (DamageAmount <= 0.0f || IsDead())
    {
        return;
    }

    CurrentHealth = FMath::Max(
        0.0f,
        CurrentHealth - DamageAmount
    );

    UE_LOG(
        LogTemp,
        Warning,
        TEXT("%s health: %.1f / %.1f"),
        *GetNameSafe(GetOwner()),
        CurrentHealth,
        MaxHealth
    );

    if (IsDead())
    {
        UE_LOG(
            LogTemp,
            Warning,
            TEXT("%s has died"),
            *GetNameSafe(GetOwner())
        );
    }

}

bool UHealthComponent::CanBeHealed() const
{
    return !IsDead() && CurrentHealth < MaxHealth;
}

void UHealthComponent::ApplyHealing(float HealAmount)
{
    UE_LOG(LogTemp, Warning, TEXT("Heal Amount: %f"), HealAmount);

    if (!CanBeHealed() || HealAmount <= 0.f)
        return;

    CurrentHealth = FMath::Min(CurrentHealth + HealAmount, MaxHealth);

    UE_LOG(LogTemp, Warning, TEXT("Current Health: %f"), CurrentHealth);

    bCanHeal = false;

    GetWorld()->GetTimerManager().SetTimer(
        HealCooldownTimerHandle,
        this,
        &UHealthComponent::ResetHealCooldown,
        GetAbilityData()->HealCooldown,
        false
    );
}

float UHealthComponent::GetHealthPercentage() const
{
    return MaxHealth > 0.f ? CurrentHealth / MaxHealth : 0.f;
}

void UHealthComponent::ResetHealCooldown()
{
    bCanHeal = true;
}