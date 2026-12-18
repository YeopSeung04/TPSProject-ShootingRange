#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "GameFramework/SaveGame.h"
#include "TrainingInputSettings.generated.h"

// 키 재설정이 가능한 동작 (PUBG의 "키 설정"에 해당)
UENUM()
enum class ETrainingAction : uint8
{
	Holster, // X: 무기 해제
	Slot1,   // 1: 왼쪽 어깨 무기
	Slot2,   // 2: 오른쪽 어깨 무기
	Reload,  // R
	Pause,   // P
	Help,    // H
	Start,   // Enter
	LeanLeft,  // Q (누르는 동안)
	LeanRight, // E (누르는 동안)
	Crouch,    // C (토글)
	Prone,     // Z (토글)
	View,      // V (1인칭/3인칭)
	Swap,      // T (카메라 어깨 전환)
	Sprint,    // 왼쪽 Shift (누르고 있는 동안 + 앞으로 이동 = 달리기)
	Inventory, // Tab: 무기 슬롯 창
	Pickup,    // F: 줍기
	FireMode,  // B: 단발/연발 전환 (AR)
	Combat,    // G: 교전 맵 입장/복귀
	Count
};

// 저장용 (감도 + 키)
UCLASS()
class TPSPROJECT_API UTrainingInputSave : public USaveGame
{
	GENERATED_BODY()
public:
	UPROPERTY() float General = 50.f;
	UPROPERTY() float Aim = 50.f;
	UPROPERTY() float Scope = 50.f;
	UPROPERTY() float Vertical = 1.f;
	UPROPERTY() TArray<FKey> Keys;
};

// 전역 입력 설정. PUBG 구조: 일반 / 조준(견착) / 스코프 감도(기본 50) + 수직 감도 배율(기본 1.0)
struct TPSPROJECT_API FTrainingInput
{
	static float General;
	static float Aim;
	static float Scope;
	static float Vertical;
	static TArray<FKey> Keys;
	static int32 KeysVersion; // 키가 바뀌면 증가 → 각 액터가 입력을 다시 바인딩

	static void EnsureLoaded();
	static void Save();
	static void ResetDefaults();

	static FKey GetKey(ETrainingAction A);
	// 다른 동작이 이미 쓰는 키면 서로 맞바꾼다
	static void SetKey(ETrainingAction A, const FKey& NewKey);

	static FString ActionLabel(ETrainingAction A);
	static FString KeyLabel(ETrainingAction A);

	// 감도(0~100, 기본 50) → 배율. 50 = 1.0, 25칸마다 2배 (정확한 PUBG 환산식은 아님)
	static float SensMultiplier(float Sens) { return FMath::Pow(2.f, (Sens - 50.f) / 25.f); }

private:
	static bool bLoaded;
	static FKey DefaultKey(ETrainingAction A);
};
