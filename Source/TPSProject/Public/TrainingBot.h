#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TrainingBot.generated.h"

DECLARE_DELEGATE_TwoParams(FOnBotKilled, class ATrainingBot* /*Bot*/, bool /*bHeadshot*/);
DECLARE_DELEGATE_TwoParams(FOnBotShot, class ATrainingBot* /*Bot*/, float /*Damage*/);

// 플레이어를 쫓아와 사격하는 AI 봇. 에셋 없이 기본 도형으로 만든다.
// 동작: 접근 → 적정 거리에서 좌우 이동(스트레이프) → 조준선 표시(예고, 0.5초) → 사격(확률 명중)
UCLASS()
class TPSPROJECT_API ATrainingBot : public AActor
{
	GENERATED_BODY()

public:
	ATrainingBot();
	virtual void Tick(float DeltaTime) override;
	virtual float TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent,
	                         AController* EventInstigator, AActor* DamageCauser) override;

	// 난이도: 0 쉬움 / 1 보통 / 2 어려움
	void Setup(int32 Difficulty);
	void Deactivate();
	// 0 일반 / 1 돌격병 / 2 중장갑 (Setup 뒤에 호출)
	void SetVariant(int32 V);
	int32 GetVariant() const { return Variant; }

	FOnBotKilled OnKilled;
	FOnBotShot OnShotPlayer;   // 플레이어에게 명중했을 때

	UPROPERTY(EditAnywhere, Category = Bot) int32 MaxHP = 3;
	UPROPERTY(EditAnywhere, Category = Bot) float MoveSpeed = 260.f;
	UPROPERTY(EditAnywhere, Category = Bot) float PreferredDistance = 1600.f;
	UPROPERTY(EditAnywhere, Category = Bot) float FireInterval = 1.6f;
	UPROPERTY(EditAnywhere, Category = Bot) float TelegraphTime = 0.5f;
	UPROPERTY(EditAnywhere, Category = Bot) float Accuracy = 0.45f;
	UPROPERTY(EditAnywhere, Category = Bot) float Damage = 8.f;

	bool IsAlive() const { return bAlive; }
	int32 GetHP() const { return HP; }
	int32 GetMaxHP() const { return MaxHP; }
	bool HasLineOfSight(const AActor* Player) const;

protected:
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Head;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Gun;
	UPROPERTY(VisibleAnywhere) TObjectPtr<class USkeletalMeshComponent> Mesh;
	UPROPERTY() TObjectPtr<class UAnimSequence> AnimIdle;
	UPROPERTY() TObjectPtr<class UAnimSequence> AnimFwd;
	UPROPERTY() TObjectPtr<class UAnimSequence> AnimBwd;
	UPROPERTY() TObjectPtr<class UAnimSequence> AnimLeft;
	UPROPERTY() TObjectPtr<class UAnimSequence> AnimRight;
	UPROPERTY() TObjectPtr<class UAnimSequence> CurAnim;
	UPROPERTY() TArray<TObjectPtr<class UAnimSequence>> HitAnims;
	float HitReactT = 0.f;
	UPROPERTY() TObjectPtr<class UPointLightComponent> MuzzleLight;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> BodyMat;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> HeadMat;

	virtual void BeginPlay() override;

	int32 HP = 3;
	int32 Variant = 0;
	float ScaleMul = 1.f;
	FLinearColor BodyCol = FLinearColor(0.85f, 0.08f, 0.08f);
	FLinearColor HeadCol = FLinearColor(0.28f, 0.04f, 0.04f);
	bool bAlive = true;
	bool bActive = true;
	float StrafeDir = 1.f;
	float StrafeTimer = 0.f;
	float FireTimer = 1.f;
	float Telegraph = 0.f;       // >0 이면 조준선 예고 중
	float FlashTime = 0.f;
	FVector TelegraphTarget = FVector::ZeroVector;
	float ShotLineTime = 0.f;
	FVector ShotFrom = FVector::ZeroVector, ShotTo = FVector::ZeroVector;
	bool bShotHit = false;

	void Fire();

	// ---- 프로시저럴 애니메이션 ----
	float SpawnT = 0.f;          // 등장: 0→1 (스케일이 커지며 튀어나옴)
	float DeathT = -1.f;         // 사망: >=0 이면 쓰러지는 중
	float RecoilT = 0.f;         // 발사 반동 (0.15 → 0)
	float HitT = 0.f;            // 피격 경련 (0.18 → 0)
	float AimAlpha = 0.f;        // 조준 자세 (총이 몸 중앙/위로)
	float BobPhase = 0.f;
	float RollLean = 0.f;        // 좌우 이동 기울임
	float PitchLean = 0.f;       // 전후 이동 기울임
	float DeathBaseZ = 0.f;
	FVector GunRestLoc = FVector(55.f, 28.f, 25.f);
	void AnimateBody(float DeltaTime, const FVector& MoveDir, float MoveSpeedNow);
};
