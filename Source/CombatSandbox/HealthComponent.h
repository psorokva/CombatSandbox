#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "HealthComponent.generated.h"

class UAbilityDataAsset;

UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class COMBATSANDBOX_API UHealthComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UHealthComponent();

	void ApplyDamage(float DamageAmount);

	bool CanBeHealed() const;
	void ApplyHealing(float HealAmount);

	float GetCurrentHealth() const { return CurrentHealth; }
	float GetMaxHealth() const { return MaxHealth; }
	float GetHealthPercentage() const;

	bool IsDead() const { return CurrentHealth <= 0.0f; }

protected:
	virtual void BeginPlay() override;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Health",
		meta = (ClampMin = "1.0"))
	float MaxHealth = 100.0f;


	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Health",
		meta = (ClampMin = "1.0"))
	float CurrentHealth = 100.0f;

private:
	bool bCanHeal = true;

	FTimerHandle HealCooldownTimerHandle;

	void ResetHealCooldown();

	const UAbilityDataAsset* GetAbilityData() const;
};