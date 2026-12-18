// Fill out your copyright notice in the Description page of Project Settings.


#include "EnemyAnim.h"

#include "Enemy.h"

void UEnemyAnim::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);
	
	auto EnemyActor = Cast<AEnemy>(TryGetPawnOwner());
	auto FSM = Cast<UEnemyFSM>(EnemyActor->GetComponentByClass(UEnemyFSM::StaticClass()));
	if (FSM)
	{
		CurrentState = FSM->CurrentState;
	}
}
