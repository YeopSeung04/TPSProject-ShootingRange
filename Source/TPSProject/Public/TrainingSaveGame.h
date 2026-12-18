#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "TrainingSaveGame.generated.h"

// 난이도별 최고 점수 저장 (Easy, Normal, Hard 순서)
UCLASS()
class TPSPROJECT_API UTrainingSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY()
	TArray<int32> BestScores = { 0, 0, 0 };

	static const FString SlotName;
};
