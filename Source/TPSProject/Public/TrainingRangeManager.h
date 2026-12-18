#pragma once

#include "CoreMinimal.h"
#include "TrainingInputSettings.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/Actor.h"
#include "TrainingTarget.h"
#include "TrainingRangeManager.generated.h"

UENUM(BlueprintType)
enum class ERangeState : uint8
{
	Ready,
	Running,
	Finished
};

UENUM(BlueprintType)
enum class ERangeDifficulty : uint8
{
	Easy,
	Normal,
	Hard
};

// 레벨에 이 액터 하나만 배치하면 표적 스폰/점수/타이머/HUD가 자동으로 동작한다.
// Enter: 시작/재시작, R: 재장전, F1/F2/F3 또는 ↑/↓: 난이도, P: 일시정지, H: 도움말
UCLASS()
class TPSPROJECT_API ATrainingRangeManager : public AActor
{
	GENERATED_BODY()

public:
	ATrainingRangeManager();
	virtual void Tick(float DeltaTime) override;

	// 셀프 테스트: 켜면 BeginPlay 0.5초 뒤 실제 데미지 경로로 점수/콤보/탄약/재장전/난이도를 검증하고
	// 결과를 SelfTestReport에 기록한다. (PASS/FAIL 줄 단위)
	UPROPERTY(EditAnywhere, Category = Debug) bool bRunSelfTest = false;
	UPROPERTY(BlueprintReadOnly, Category = Debug) FString SelfTestReport;

	UFUNCTION(BlueprintCallable) void SetDifficulty(ERangeDifficulty NewDifficulty);
	// 위/아래 방향키: 난이도를 한 단계씩 (끝에서는 멈춤)
	UFUNCTION(BlueprintCallable) void StepDifficulty(int32 Delta);
	UFUNCTION(BlueprintPure) FString GetDifficultyName() const;
	// 종료 후 등급 (S/A/B/C)
	UFUNCTION(BlueprintPure) FString GetGrade() const;
	// P키: 훈련 중 일시정지/재개 (Running 상태에서만)
	UFUNCTION(BlueprintCallable) void TogglePause();

	// ===== 설정 메뉴 (ESC) : PUBG식 감도 + 키 설정 =====
	// 행: 0 일반 감도, 1 조준 감도, 2 스코프 감도, 3 수직 배율, 4~10 키 설정(ETrainingAction), 11 기본값 복원
	static constexpr int32 MenuRowCount = 4 + static_cast<int32>(ETrainingAction::Count) + 1;
	UPROPERTY(BlueprintReadOnly) bool bMenuOpen = false;
	// 개발용: 시작 1초 뒤 설정 메뉴를 자동으로 연다(화면 확인용). 평소에는 false
	UPROPERTY(EditAnywhere, Category = Debug) bool bDebugOpenMenu = false;
	UPROPERTY(EditAnywhere, Category = Debug) bool bDebugAutoStart = false;   // 개발용: 시작 1초 뒤 훈련 자동 시작
	UPROPERTY(BlueprintReadOnly) int32 MenuRow = 0;
	UPROPERTY(BlueprintReadOnly) bool bCapturingKey = false;
	void ToggleMenu();
	void MenuMove(int32 Delta);
	void MenuAdjust(int32 Delta);
	void MenuActivate();
	UFUNCTION(BlueprintCallable) void StartSession();
	UFUNCTION(BlueprintCallable) void ResetSession();

	// 발사 직전 호출: 발사 가능하면 탄약을 소모하고 true. 불가(재장전 중/탄약 없음)면 false.
	// 훈련이 Running이 아닐 때는 탄약 제한 없이 true(연습 사격).
	bool TryConsumeAmmo();
	// 발사(트레이스 처리) 직후 호출: 맞추지 못했으면 콤보를 끊는다.
	void ResolveShot();
	UFUNCTION(BlueprintCallable) void StartReload();

	UPROPERTY(EditAnywhere, Category = Range) float SessionDuration = 60.f;
	// 황금 표적을 맞히면 늘어나는 시간(초)
	UPROPERTY(EditAnywhere, Category = Range) float GoldenTimeBonus = 3.f;
	// 매니저 위치 기준, 전방(X) 방향으로 늘어선 표적 거리(cm)
	UPROPERTY(EditAnywhere, Category = Range) TArray<float> TargetDistances = { 1000.f, 2000.f, 3500.f };
	UPROPERTY(EditAnywhere, Category = Range) int32 TargetsPerRow = 5;
	UPROPERTY(EditAnywhere, Category = Range) float RowSpacing = 350.f;

	// H키로 도움말 토글 (훈련 시작 시 자동으로 숨김)
	UPROPERTY(BlueprintReadOnly) bool bShowHelp = true;

	UPROPERTY(BlueprintReadOnly) ERangeDifficulty Difficulty = ERangeDifficulty::Normal;
	UPROPERTY(BlueprintReadOnly) ERangeState State = ERangeState::Ready;
	UPROPERTY(BlueprintReadOnly) int32 Score = 0;
	UPROPERTY(BlueprintReadOnly) int32 Shots = 0;
	UPROPERTY(BlueprintReadOnly) int32 Hits = 0;
	UPROPERTY(BlueprintReadOnly) int32 Headshots = 0;
	UPROPERTY(BlueprintReadOnly) int32 BestScore = 0;
	UPROPERTY(BlueprintReadOnly) float TimeLeft = 0.f;

	// 이번 실행에서 끝낸 훈련의 최근 점수(최대 5개, 오래된 것부터)
	UPROPERTY(BlueprintReadOnly) TArray<int32> RecentScores;

	// 탄창/재장전
	UPROPERTY(EditAnywhere, Category = Weapon) int32 MagazineSize = 10;
	UPROPERTY(EditAnywhere, Category = Weapon) float ReloadTime = 1.5f;
	UPROPERTY(BlueprintReadOnly) int32 Ammo = 10;
	UPROPERTY(BlueprintReadOnly) bool bReloading = false;

	// 콤보: 연속 명중 3회마다 배율 +1 (최대 x4)
	UPROPERTY(BlueprintReadOnly) int32 Streak = 0;
	UPROPERTY(BlueprintReadOnly) int32 BestStreak = 0;
	UFUNCTION(BlueprintPure) int32 GetMultiplier() const { return FMath::Min(1 + Streak / 3, 4); }

	// 히트마커(HUD용)
	UPROPERTY(BlueprintReadOnly) float LastHitTime = -100.f;
	UPROPERTY(BlueprintReadOnly) bool bLastHitHead = false;
	// 킬 피드 (오른쪽 위에 최근 처치 표시)
	struct FKillEntry { FString Text; float Time = 0.f; bool bHead = false; int32 Pts = 0; };
	TArray<FKillEntry> KillFeed;
	UPROPERTY(EditAnywhere, Category = Debug) bool bDebugKillFeed = false;   // 테스트: 1초마다 봇을 하나씩 처치
	float DebugKillT = 0.f;
	UPROPERTY(EditAnywhere, Category = Debug) bool bDebugHitbox = false;   // 테스트: 봇의 머리/가슴/발을 향해 선을 쏴서 판정 결과를 DbgHit에 기록
	UPROPERTY(VisibleAnywhere, Category = Debug) FString DbgHit;
	UPROPERTY(BlueprintReadOnly) int32 LastHitPoints = 0;

	// ===== AI 봇 (플레이어를 공격) =====
	UPROPERTY(EditAnywhere, Category = Bots) bool bBotsEnabled = true;
	UPROPERTY(EditAnywhere, Category = Bots) float BotRespawnDelay = 4.f;

	// ===== 교전 맵 (G) =====
	UPROPERTY() TObjectPtr<class ACombatArena> Arena;
	bool bCombatMode = false;

	// ===== 로비: 무기 2개 선택 → 교전 맵 / 훈련장 =====
	UPROPERTY(EditAnywhere, Category = Lobby) bool bShowLobby = true;
	static bool bLobbyActive;          // 플레이어 입력(사격 등) 차단용
	bool bLobby = false;
	int32 LobbyHover = -1;             // 0~2 무기 카드, 3 교전 맵, 4 훈련장
	TArray<int32> LobbyPick = { 0, 2 };   // 선택한 무기 종류 (먼저 고른 것 = 1번 슬롯)
	void OpenLobby();
	void CloseLobby(bool bCombat);
	void OnLobbyClick();
	void OnLobbyKey() { if (!bLobby) OpenLobby(); }
	FVector LastAttackerLoc = FVector::ZeroVector;   // 마지막으로 나를 맞춘 봇 위치 (피격 방향 표시)
	float LastAttackerTime = -100.f;
	UPROPERTY(EditAnywhere, Category = Debug) bool bDebugCombat = false;   // 개발용: 시작 1초 뒤 교전 맵 입장
	UPROPERTY(EditAnywhere, Category = Combat) float CombatDuration = 240.f;
	FVector ReturnLoc = FVector::ZeroVector;
	FRotator ReturnRot = FRotator::ZeroRotator;
	void ToggleCombat();
	bool IsCombat() const { return bCombatMode; }
	void TeleportPlayer(const FVector& Loc, const FRotator& Rot);
	// 무기를 바꿀 때: 탄창 크기 / 재장전 시간 / 현재 탄수를 반영
	void ApplyWeapon(int32 Mag, float ReloadSec, int32 AmmoNow);
	UPROPERTY(EditAnywhere, Category = Bots) int32 BotKillScore = 200;
	UPROPERTY(BlueprintReadOnly) float PlayerHP = 100.f;
	UPROPERTY(EditAnywhere, Category = Bots) float MaxPlayerHP = 100.f;
	UPROPERTY(BlueprintReadOnly) float LastDamageTime = -100.f;
	UPROPERTY(BlueprintReadOnly) int32 BotKills = 0;
	UPROPERTY(BlueprintReadOnly) float DamageTaken = 0.f;
	UPROPERTY(BlueprintReadOnly) bool bPlayerDied = false;
	void DamagePlayer(float Amount);

	UFUNCTION(BlueprintPure) float GetAccuracy() const { return Shots > 0 ? 100.f * Hits / Shots : 0.f; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY()
	TArray<TObjectPtr<ATrainingTarget>> Targets;

	UPROPERTY()
	TArray<TObjectPtr<class ATrainingBot>> Bots;
	float BotSpawnTimer = 0.f;
	float LastRegenCheck = 0.f;
	void SpawnBot();
	void ClearBots();
	int32 DesiredBots() const;
	void HandleBotKilled(class ATrainingBot* Bot, bool bHeadshot);
	void HandleBotShot(class ATrainingBot* Bot, float Damage);
	void SpawnTargets();
	void ClearTargets();
	void HandleTargetHit(ATrainingTarget* Target, int32 Points);
	void BindInput();
	int32 AppliedKeysVersion = -1;
	void OnStartPressed();
	void OnReloadPressed();
	void OnHelpPressed() { if (!bMenuOpen) bShowHelp = !bShowHelp; }
	void OnMenuAdjustLeft()  { MenuAdjust(-1); }
	void OnMenuAdjustRight() { MenuAdjust(+1); }
	void OnMenuEnter() { if (bMenuOpen) MenuActivate(); }
	bool bPausedByMenu = false;
	TSharedPtr<class FKeyCaptureProcessor> CaptureProc;
	void EndKeyCapture();
	void OnKeyCaptured(const FKey& Key);
	// 거리 표지판/뒷벽 (코드로 생성)
	void BuildRangeDecor();
	// 코드로 합성한 효과음(에셋 불필요). Freq=Hz, Duration=초
	void PlayBeep(float Freq, float Duration, float Volume = 0.5f);

	UPROPERTY()
	TArray<TObjectPtr<UObject>> KeepAlive; // 재생 중인 합성 사운드 보호

	void RunSelfTest();
	void FinishSelfTest();
	void Check(const FString& Name, bool bOk, const FString& Detail = TEXT(""));
	FTimerHandle SelfTestTimer;

	void LoadBest();
	void SaveBest();
	void SpawnPopup(const FVector& Where, int32 Points, bool bHead);
	void SpawnTextPopup(const FVector& Where, const FString& Text, const FColor& Color);

	UPROPERTY()
	TArray<int32> BestByDifficulty = { 0, 0, 0 };

	void OnDifficultyUp()   { if (bMenuOpen) MenuMove(-1); else if (!UGameplayStatics::IsGamePaused(this)) StepDifficulty(+1); }
	void OnDifficultyDown() { if (bMenuOpen) MenuMove(+1); else if (!UGameplayStatics::IsGamePaused(this)) StepDifficulty(-1); }
	void OnEasy()   { SetDifficulty(ERangeDifficulty::Easy); }
	void OnNormal() { SetDifficulty(ERangeDifficulty::Normal); }
	void OnHard()   { SetDifficulty(ERangeDifficulty::Hard); }

	// 난이도에 따른 현재 설정 (SetDifficulty에서 갱신)
	float SpeedMul = 1.f;
	float PopUpMul = 1.f;

	bool bShotHit = false;
	float ReloadEndTime = 0.f;
};
