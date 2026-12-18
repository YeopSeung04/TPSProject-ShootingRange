#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TrainingTarget.generated.h"

UENUM(BlueprintType)
enum class ETargetMode : uint8
{
	Static  UMETA(DisplayName = "Static"),
	Strafe  UMETA(DisplayName = "Strafe (좌우 이동)"),
	PopUp   UMETA(DisplayName = "Pop-up (튀어나옴)")
};

DECLARE_DELEGATE_TwoParams(FOnTargetHit, class ATrainingTarget* /*Target*/, int32 /*Points*/);

// 훈련장 표적. 몸통(50점)과 머리(100점, 헤드샷)로 구성된다.
UCLASS()
class TPSPROJECT_API ATrainingTarget : public AActor
{
	GENERATED_BODY()

public:
	ATrainingTarget();

	virtual void Tick(float DeltaTime) override;
	virtual float TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent,
	                         AController* EventInstigator, AActor* DamageCauser) override;

	// 매니저가 스폰 직후 호출해 동작을 설정한다.
	void Setup(ETargetMode InMode, float InStrafeRange, float InSpeed, float InPopUpInterval);
	void Deactivate();
	// 황금 표적: 점수 3배, 크기 작음
	void MakeGolden();
	UStaticMeshComponent* GetHeadComp() const { return Head; }
	bool IsGolden() const { return bGolden; }
	// 미끼 표적: 맞히면 감점(-100), 콤보 끊김
	void MakeDecoy();
	bool IsDecoy() const { return bDecoy; }

	FOnTargetHit OnTargetHit;

	UPROPERTY(EditAnywhere, Category = Target)
	int32 BodyPoints = 50;
	UPROPERTY(EditAnywhere, Category = Target)
	int32 HeadPoints = 100;

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Head;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> BodyMat;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> HeadMat;

	ETargetMode Mode = ETargetMode::Static;
	FVector Origin;
	float StrafeRange = 300.f;
	float Speed = 1.f;
	float PopUpInterval = 2.f;
	float Elapsed = 0.f;
	bool bActive = true;
	bool bUp = true;
	float FlashTime = 0.f;
	float PunchTime = 0.f;
	bool bGolden = false;
	bool bDecoy = false;
	FLinearColor BodyColor = FLinearColor(0.9f, 0.9f, 0.9f);
	FLinearColor HeadColor = FLinearColor(0.9f, 0.1f, 0.1f);
	FVector BaseBodyScale = FVector(0.6f, 0.6f, 1.4f);

	void SetUp(bool bNewUp);
	void Flash(UStaticMeshComponent* Comp);
};
