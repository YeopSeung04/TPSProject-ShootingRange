// Fill out your copyright notice in the Description page of Project Settings.


#include "EnemyFSM.h"

#include "AIController.h"
#include "Enemy.h"
#include "TPSPlayer.h"
#include "Kismet/GameplayStatics.h"

// Sets default values for this component's properties
UEnemyFSM::UEnemyFSM()
{
	// Set this component to be initialized when the game starts, and to be ticked every frame.  You can turn these features
	// off to improve performance if you don't need them.
	PrimaryComponentTick.bCanEverTick = true;

	// ...
}


// Called when the game starts
void UEnemyFSM::BeginPlay()
{
	Super::BeginPlay();

	Me = Cast<AEnemy>(GetOwner());
	AI = Cast<AAIController>(Me->GetController());
	
	Target = UGameplayStatics::GetActorOfClass(GetWorld(), ATPSPlayer::StaticClass());
}


// Called every frame
void UEnemyFSM::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	
	FString log = UEnum::GetValueAsString(CurrentState);
	GEngine->AddOnScreenDebugMessage(
		0,
		1,
		FColor::Green,
		log
	);
	CurrentTime += DeltaTime;
	
	switch (CurrentState)
	{
	case EEnemyState::Idle:
		IdleState();
		break;
	case EEnemyState::Move:
		MoveState();
		break;
	case EEnemyState::Attack:
		AttackState();
		break;
	case EEnemyState::Damage:
		DamageState();
		break;
	case EEnemyState::Die:
		Die();
		break;
	default: ;
	}
}

void UEnemyFSM::IdleState()
{
	if (IdleDelay < CurrentTime)
	{
		CurrentTime -= IdleDelay;
		CurrentState = EEnemyState::Move;
	}
}

void UEnemyFSM::MoveState()
{
	if (!Target)
		return;
	
	FVector TargetLocation = Target->GetActorLocation();
	FVector MyLocation = Me->GetActorLocation();
	FVector Direction = TargetLocation - MyLocation;
	
	AI->MoveToLocation(TargetLocation);
	// Me->SetActorLocation(MyLocation + Direction.GetSafeNormal() * 500 * GetWorld()->GetDeltaSeconds());
	
	float Distance = Direction.Size();
	if (Distance < AttackRange)
	{
		CurrentState = EEnemyState::Attack;
		CurrentTime = AttackDelay;
		AI->StopMovement();
	}
}

void UEnemyFSM::AttackState()
{
	CurrentTime += GetWorld()->GetDeltaSeconds();
	if (AttackDelay < CurrentTime)
	{
		CurrentTime = 0.0f;
		UE_LOG(LogTemp, Warning, TEXT("Attack!"));
	}
	
	float Distance = FVector::Distance(Target->GetActorLocation(), Me->GetActorLocation());
	if (AttackRange < Distance)
	{
		CurrentState = EEnemyState::Move;
	}
}

void UEnemyFSM::DamageState()
{
	
}

void UEnemyFSM::Die()
{
	Me->Destroy();
}

void UEnemyFSM::OnDamageProcess()
{
	HP--;
	if (HP > 0)
	{
		CurrentState = EEnemyState::Damage;
	}
	else
	{
		CurrentState = EEnemyState::Die;
	}
}

