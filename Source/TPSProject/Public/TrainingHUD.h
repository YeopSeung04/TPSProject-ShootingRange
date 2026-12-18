#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "TrainingHUD.generated.h"

// UMG 에셋 없이 코드만으로 그리는 훈련장 HUD
UCLASS()
class TPSPROJECT_API ATrainingHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

private:
	// 그림자 + 정렬 지원 텍스트. Align: 0=왼쪽, 1=가운데, 2=오른쪽 (X 기준)
	void Text(const FString& Str, float X, float Y, const FLinearColor& Color, float Scale, int32 Align = 0);
	void Panel(float X, float Y, float W, float H, const FLinearColor& Color);
	// 배경 + 1px 청록 테두리 (Figma 패널 스타일)
	void Card(float X, float Y, float W, float H);
	// 평행사변형(기울어진 판). Skew=윗변이 오른쪽으로 밀리는 픽셀 (발로란트/오버워치 스타일)
	void Para(float X, float Y, float W, float H, float Skew, const FLinearColor& Color);
	void ParaOutline(float X, float Y, float W, float H, float Skew, const FLinearColor& Color, float Thick = 1.5f);

	UPROPERTY()
	TObjectPtr<UFont> HudFont;
	// 숫자/영문용 Barlow Condensed (Content/Training/Fonts, OFL). 한글은 HudFont 사용
	UPROPERTY()
	TObjectPtr<UFont> NumFont;
	bool bTriedNumFont = false;
	void EnsureNumFont();
	UFont* PickFont(const FString& Str) const;
	float UI = 1.f; // 해상도 비례 배율
};
