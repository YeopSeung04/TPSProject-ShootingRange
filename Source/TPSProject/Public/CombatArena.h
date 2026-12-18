#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CombatArena.generated.h"

// 교전 맵: 외벽 + 건물 2채 + 엄폐물(상자/바리케이드)로 이루어진 90m x 90m 전장.
// 에셋 없이 기본 큐브로 코드에서 생성한다. 플레이어는 서쪽(-X) 끝에서 시작하고,
// 시작 지점 옆에 AR / DMR / SR 무기가 놓여 있다.
UCLASS()
class TPSPROJECT_API ACombatArena : public AActor
{
	GENERATED_BODY()

public:
	ACombatArena();

	// 플레이어 시작 위치 / 방향 (월드)
	FVector GetPlayerStart() const;
	FRotator GetPlayerStartRot() const;
	// 플레이어에게서 멀고 시선이 가려진 봇 스폰 위치 (월드)
	FVector PickBotSpawn(const FVector& PlayerLoc) const;
	// 바닥에 무기 3종 배치 (시작/재시작 시 호출)
	void SpawnWeaponPickups();
	void ClearWeaponPickups();
	// 회복 팩: 플레이어가 가까이 가면 true (체력이 닳았을 때만 먹음). 먹으면 일정 시간 뒤 다시 생김
	void SpawnHealthPacks();
	void ClearHealthPacks();
	bool TickHealthPacks(float DeltaTime, const FVector& PlayerLoc, bool bNeedHeal);

	float GetHalfSize() const { return Half; }

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY() TObjectPtr<USceneComponent> Root;
	UPROPERTY() TObjectPtr<UStaticMesh> CubeMesh;
	UPROPERTY() TObjectPtr<UMaterialInterface> BaseMat;
	UPROPERTY() TMap<uint32, TObjectPtr<UMaterialInstanceDynamic>> Mats;
	TArray<FVector> BotSpots;   // 로컬 좌표
	TArray<TWeakObjectPtr<AActor>> Pickups;
	struct FPack { TWeakObjectPtr<class UStaticMeshComponent> Comp; TWeakObjectPtr<class UStaticMeshComponent> Cross; float Respawn = 0.f; };
	TArray<FPack> Packs;
	float PackT = 0.f;
	float Half = 4500.f;

	class UStaticMeshComponent* Box(const FVector& Center, const FVector& Size, const FLinearColor& Color);
	void Build();
};
