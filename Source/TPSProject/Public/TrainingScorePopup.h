#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TrainingScorePopup.generated.h"

// 명중 위치에서 떠오르며 사라지는 점수 텍스트 ("+100", "HEADSHOT +200")
UCLASS()
class TPSPROJECT_API ATrainingScorePopup : public AActor
{
	GENERATED_BODY()

public:
	ATrainingScorePopup();
	virtual void Tick(float DeltaTime) override;

	void Init(const FString& Text, const FColor& Color);

protected:
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<class UTextRenderComponent> TextComp;

	float Age = 0.f;
	static constexpr float Lifetime = 0.9f;
};
