// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "EnemyFSM.generated.h"

UENUM(BlueprintType)
enum class EEnemyState : uint8
{
	Idle UMETA(DisplayName = "Idle State"), // 블루프린트에서는 "Idle State"로 보임.
	Move,
	Attack,
	Damage,
	Die
};

UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class TPSPROJECT_API UEnemyFSM : public UActorComponent
{
	GENERATED_BODY()

public:
	// Sets default values for this component's properties
	UEnemyFSM();

protected:
	// Called when the game starts
	virtual void BeginPlay() override;

public:
	// Called every frame
	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
	                           FActorComponentTickFunction* ThisTickFunction) override;
	
	UPROPERTY(EditAnywhere)
	int32 MaxHP = 3;
	int32 HP = MaxHP;

	EEnemyState CurrentState = EEnemyState::Idle;
	float IdleDelay = 1.0f;
	float CurrentTime = 0.0f;
	UPROPERTY(EditAnywhere, Category = FSM)
	float AttackRange = 200.0f;
	UPROPERTY(EditAnywhere, Category = FSM)
	float AttackDelay = 2.0f;	
	
	UPROPERTY()
	AActor* Target;
	UPROPERTY()
	class AEnemy* Me;
	UPROPERTY()
	class AAIController* AI;
	
	void IdleState();
	void MoveState();
	void AttackState();
	void DamageState();
	void Die();
	
	void OnDamageProcess();
};
