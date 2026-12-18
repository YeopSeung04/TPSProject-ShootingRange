// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Runtime/Engine/Classes/GameFramework/Character.h"
#include "TPSPlayer.generated.h"

UCLASS()
class TPSPROJECT_API ATPSPlayer : public ACharacter
{
	GENERATED_BODY()

public:
	// Sets default values for this character's properties
	ATPSPlayer();
	
	
protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;
	
	UPROPERTY(VisibleAnywhere)
	class USpringArmComponent* SpringArm;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly)
	class UCameraComponent* Camera;
	UPROPERTY(VisibleAnywhere)
	class UStaticMeshComponent* SniperGunComp;
	
	UPROPERTY(EditDefaultsOnly, Category = Effect)
	class UParticleSystem* BulletEffect;
	UPROPERTY(EditDefaultsOnly, Category = UI)
	TSubclassOf<class UUserWidget> CrosshairUIWidget;
	UPROPERTY()
	class UUserWidget* CrosshairUI;
	UPROPERTY(EditDefaultsOnly, Category = UI)
	TSubclassOf<class UUserWidget> SniperUIWidget;
	UPROPERTY()
	class UUserWidget* SniperUI;
	
	float LeanDirection = 0.f; // 카메라 어깨 방향(-1 왼쪽 / +1 오른쪽)
	
	FTimerHandle ZoomTimerHandle;
	
	FVector SpringArmDefaultPosition;
	FVector TargetSpringArmPosition;
	bool bSpringArmPosSettingEnd;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Zoom)
	float DefaultFOV = 90.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Zoom)
	float ShoulderingFOV = 75.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Zoom)
	float ScopeFOV = 45.0f;
	
	bool bFOVSettingEnd;
	float TargetFOV;
	float ZoomHoldDelay = 0.22f;   // 이보다 짧게 누르면 스코프(탭), 길게 누르면 견착(홀드)
	float ZoomHoldTime;
	
	bool bZoomPressed;
	bool bScopeExitPending = false;   // 스코프 중 우클릭을 눌러 해제 대기
	bool bZoomIn;

	// ===== 슬롯 무기 (PUBG식 어깨 견착) =====
	// 슬롯 0 = 1번 키 = 왼쪽 어깨(SniperGunComp), 슬롯 1 = 2번 키 = 오른쪽 어깨(Gun2Comp)
	enum class EGunPhase : uint8 { Hand, Stowing, Stowed, Drawing };
	EGunPhase Phase[2] = { EGunPhase::Hand, EGunPhase::Stowed };
	FTransform HandRel[2];     // 손 소켓 기준 상대 변환
	FTransform ShoulderRel[2]; // 어깨 부모(본/메시) 기준 상대 변환
	FTransform HandBase[2], ShoulderBase[2];   // 스케일 1 기준 배치 (무기 모델별 보정 전)
	UPROPERTY(EditAnywhere, Category = Holster) float GunFixYaw = 90.f;   // 새 모델(총구 +X)을 기존 배치(총구 +Y)에 맞추는 회전
	FTransform FromLocal[2];   // 애니메이션 시작 시점의 액터 기준 변환
	float AnimT[2] = { 0.f, 0.f };
	int32 ActiveSlot = 0;      // 손에 든 슬롯 (-1 = 없음)
	int32 LastSlot = 0;        // 마지막으로 들었던 슬롯 (X로 다시 꺼낼 때)
	int32 PendingKind = 0;     // 애니메이션 중 눌린 입력 저장 (0 없음, 1 X키, 2 슬롯)
	int32 PendingSlot = -1;
	int32 DrawQueue = -1;      // 해제가 끝나면 이어서 꺼낼 슬롯
	int32 AppliedKeysVersion = -1;
	bool bHolstered = false;   // 손에 총이 없음(해제 중/해제됨/꺼내는 중 포함)

	UPROPERTY(EditAnywhere, Category = Holster) float MoveDuration = 0.75f; // 뽑기/넣기 공통 시간
	UPROPERTY(EditAnywhere, Category = Holster) float StowDuration = 0.75f;
	UPROPERTY(EditAnywhere, Category = Holster) float DrawDuration = 0.75f;
	UPROPERTY(EditAnywhere, Category = Holster) FName ShoulderBone = TEXT("spine_05");
	// 어깨 견착 위치/회전 (캐릭터 기준, 에디터에서 조정 가능)
	UPROPERTY(EditAnywhere, Category = Holster) FVector LeftShoulderLoc = FVector(-18.f, -12.f, 20.f);
	UPROPERTY(EditAnywhere, Category = Holster) FRotator LeftShoulderRot = FRotator(0.f, 0.f, 122.f);
	UPROPERTY(EditAnywhere, Category = Holster) FVector RightShoulderLoc = FVector(-18.f, 12.f, 20.f);
	UPROPERTY(EditAnywhere, Category = Holster) FRotator RightShoulderRot = FRotator(0.f, 0.f, 58.f);

	// 개발용 데모: 1=왼쪽 해제, 2=오른쪽 전환(1→2) 후 대기, 3=해제→꺼내기 반복
	UPROPERTY(EditAnywhere, Category = Holster) int32 DebugHolsterDemo = 0;
	float DemoTime = 0.f;
	int32 DemoStep = 0;

	UPROPERTY(EditDefaultsOnly, Category = Effect)
	class USoundBase* FireSound;

	// 반동: 발사마다 시점이 위로 튄다(플레이어가 마우스로 보정)
	UPROPERTY(EditAnywhere, Category = Recoil)
	float RecoilPitch = 0.5f;
	UPROPERTY(EditAnywhere, Category = Recoil)
	float RecoilYaw = 0.25f;

	// ===== 자세 / 기울이기 / 시점 =====
	enum class EStance : uint8 { Stand, Crouch, Prone };
	EStance Stance = EStance::Stand;
	bool bLeanL = false, bLeanR = false;
	float LeanVel = 0.f;
	float LeanBody = 0.f;
	float LeanAlpha = 0.f;       // -1(왼쪽) ~ +1(오른쪽)
	float StanceAlpha[2] = { 0.f, 0.f }; // [0]=앉기, [1]=엎드리기 시각 보간
	float CamZBlend = 0.f;       // 캡슐 높이 변경 시 카메라 급변 방지
	bool bFirstPerson = false;
	float StandHalfHeight = 88.f;
	float CapsuleRadius = 34.f;
	float StandWalkSpeed = 600.f;
	FRotator MeshBaseRot;
	float ReloadDip = 0.f;
	UPROPERTY(EditAnywhere, Category = Weapon) float MoveSpreadDeg = 0.8f;   // 이동 중 비조준 사격 탄퍼짐(도)
	// ---- 이동 중 관절 애니메이션 (스켈레톤 본을 직접 조작) ----
	// 테스트 카메라: 1 오른쪽 옆, 2 정면, 3 앞-오른쪽 대각선, 4 위, 5 왼쪽 옆. 0이면 평소 카메라
	UPROPERTY(EditAnywhere, Category = Debug) int32 DebugCam = 0;
	UPROPERTY() TObjectPtr<class UCameraComponent> DebugCamComp;
	int32 AppliedDebugCam = 0;
	void UpdateDebugCam();
	UPROPERTY(EditAnywhere, Category = Debug) int32 DebugWalk = 0;   // 개발용: 1 걷기, 2 달리기, 3 무기 해제 후 걷기, 4 해제 후 달리기
	bool bDebugHolstered = false;
	float MoveSpeedFrac = 0.f;   // 걷기 속도 대비 (0~1), 부드럽게 보간
	float MoveLatFrac = 0.f;     // 좌우 이동 성분 (-1 왼쪽 ~ +1 오른쪽)
	UPROPERTY(EditAnywhere, Category = Locomotion) float WalkLean = 3.f;       // 걸을 때 상체 앞 기울임(도)
	UPROPERTY(EditAnywhere, Category = Locomotion) float SprintLean = 11.f;    // 달릴 때 추가 기울임
	UPROPERTY(EditAnywhere, Category = Locomotion) float TwistDeg = 5.f;       // 걸음에 맞춘 상체 비틀기
	UPROPERTY(EditAnywhere, Category = Locomotion) float ArmSwingDeg = 28.f;   // 빈 손일 때 팔 휘두름
	UPROPERTY(EditAnywhere, Category = Locomotion) float BobCm = 2.0f;         // 골반 상하 바운스
	bool bSprintHeld = false;
	bool bSprinting = false;
	float SprintBlend = 0.f;
	UPROPERTY(EditAnywhere, Category = Sprint) float SprintSpeedRatio = 1.3f;
	// 개발용: 총 뽑기/넣기를 단계별로 멈춰 관찰 (2.5초마다 진행도 +0.2)
	UPROPERTY(EditAnywhere, Category = Holster) bool DebugStepGun = false;
	float StepClock[2] = { 0.f, 0.f };
	bool bWasReloading = false;

	// 팔 애니메이션 (ABP_Player의 DefaultSlot에 몽타주로 재생)
	UPROPERTY() class UAnimSequence* EquipAnim = nullptr;
	UPROPERTY() class UAnimSequence* ReloadAnim = nullptr;
	void PlayArmAnim(class UAnimSequence* Seq, float Duration, bool bReverse);
	// 자세 애니메이션 (대기: 총 내린 자세, 앉기: 착지 자세 고정)
	enum class EPose : uint8 { None, Relaxed, RelaxedGun, Crouch };
	EPose CurPose = EPose::None;
	UPROPERTY() class UAnimSequence* IdleAnim = nullptr;
	UPROPERTY() class UAnimSequence* LandAnim = nullptr;
	UPROPERTY() class UAnimMontage* PoseMontage = nullptr;
	UPROPERTY(EditAnywhere, Category = Stance) float CrouchPoseTime = 0.4f; // 착지 애니메이션의 몇 % 지점을 앉기 자세로 쓸지
	void UpdatePose();

	// ===== 팔 IK (총을 뽑고 넣을 때 손이 총을 따라가도록 애니메이션 뒤에 덧씌움) =====
	struct FArmIk { int32 U = INDEX_NONE, L = INDEX_NONE, H = INDEX_NONE; TArray<int32> SubU, SubL; };
	FArmIk ArmIk[2];            // [0]=왼팔 [1]=오른팔
	bool bArmIkReady = false;
	int32 IkSide = 1;
	float IkAlpha = 0.f;
	FVector IkTargetWorld = FVector::ZeroVector;
	void SetupArmIk();
	void OnBonesFinalized();
	void SolveArmIk(TArray<FTransform>& CS, const FArmIk& Arm, const FVector& TargetCS, const FVector* Pole = nullptr);

	// ===== 절차적 자세 (앉기: 골반을 낮추고 다리 IK로 무릎을 굽힘 / 기울이기: 척추를 옆으로 기울임) =====
	FArmIk LegIk[2];            // [0]=왼다리 [1]=오른다리 (U=thigh, L=calf, H=foot)
	int32 BonePelvis = INDEX_NONE, BoneSpine1 = INDEX_NONE, BoneSpine2 = INDEX_NONE;
	TArray<int32> SubPelvis, SubSpine1, SubSpine2;
	bool bBodyIkReady = false;
	UPROPERTY(EditAnywhere, Category = Stance) float CrouchDrop = 38.f;      // 앉을 때 골반이 내려가는 높이(cm)
	UPROPERTY(EditAnywhere, Category = Stance) float CrouchHunch = 16.f;     // 앉을 때 상체 숙임(도)
	UPROPERTY(EditAnywhere, Category = Stance) float LeanSpineAngle = 26.f;  // 기울이기 때 상체 각도(도)
	void ApplyBodyPose(TArray<FTransform>& CS);

	// ---- 맨손 격투: 무기를 해제(X)한 상태에서 좌클릭 = 원/투 콤보 (랜덤 패턴) ----
	void PressPunch();
	void TickPunch(float DeltaTime);
	void StartNextPunch();
	void DoPunchHit();
	void ApplyPunchPose(TArray<FTransform>& CS);
	UPROPERTY(VisibleAnywhere, Category = Debug) bool bPunching = false;
	bool bPunchHitDone = false;
	bool bPunchQueued = false;
	int32 PunchType = 0;            // 0 = 잽(왼손), 1 = 투(오른손)
	UPROPERTY(VisibleAnywhere, Category = Debug) float PunchT = 0.f;             // 0~1 진행
	UPROPERTY(VisibleAnywhere, Category = Debug) int32 DbgPunchCalls = 0;
	UPROPERTY(VisibleAnywhere, Category = Debug) bool bDbgBodyIk = false;
	float PunchDur = 0.3f;
	float LastPunchTime = -100.f;
	UPROPERTY(VisibleAnywhere, Category = Debug) float FightAlpha = 0.f;         // 가드 자세 블렌드
	float PunchP[2] = { 0.f, 0.f }; // 팔별 뻗은 정도 (0 가드 ~ 1 완전히 뻗음)
	TArray<uint8> PunchPattern;
	int32 PunchIdx = 0;
	UPROPERTY(EditAnywhere, Category = Fight) float JabDuration = 0.28f;
	UPROPERTY(EditAnywhere, Category = Fight) float StraightDuration = 0.38f;
	UPROPERTY(EditAnywhere, Category = Fight) float PunchReach = 170.f;
	UPROPERTY(EditAnywhere, Category = Fight) float GuardHoldTime = 1.5f;
	FString DbgText, DbgText2;   // HUD에 표시되는 개발용 상태 문자열
	UPROPERTY(EditAnywhere, Category = Debug) int32 DebugPunch = 0;   // 개발용: 1 무기 해제 후 자동 연타

	UPROPERTY(EditAnywhere, Category = Stance) float LeanAngle = 14.f;
	UPROPERTY(EditAnywhere, Category = Stance) float LeanSide = 38.f;
	UPROPERTY(EditAnywhere, Category = Stance) float CrouchHalfHeight = 55.f;
	UPROPERTY(EditAnywhere, Category = Stance) float ProneHalfHeight = 34.f;
	UPROPERTY(EditAnywhere, Category = Stance) float CrouchSpeedRatio = 0.5f;
	UPROPERTY(EditAnywhere, Category = Stance) float ProneSpeedRatio = 0.22f;
	UPROPERTY(EditAnywhere, Category = Stance) FVector FirstPersonEye = FVector(12.f, 0.f, 62.f);
	// 개발용: 1=앉기, 2=엎드리기, 3=오른쪽 기울이기, 4=1인칭
	UPROPERTY(EditAnywhere, Category = Stance) int32 DebugStance = 0;

public:
	int32 GetDebugPunch() const { return DebugPunch; }
	const FString& GetDbgText() const { return DbgText; }
	const FString& GetDbgText2() const { return DbgText2; }
	virtual void Tick(float DeltaTime) override;
	virtual void Jump() override;

	void PressCrouch();
	void ReleaseCrouch();
	void PressProne();
	void PressView();
	void PressSwap();
	void SprintPressed() { bSprintHeld = true; }
	void SprintReleased() { bSprintHeld = false; }
	void UpdateMoveSpeed(float DeltaTime);
	bool IsSprinting() const { return bSprinting; }
	void LeanLPressed() { bLeanL = true; }
	void LeanLReleased() { bLeanL = false; }
	void LeanRPressed() { bLeanR = true; }
	void LeanRReleased() { bLeanR = false; }
	bool IsFirstPerson() const { return bFirstPerson; }
	void SetStance(EStance NewStance);
	void TickStance(float DeltaTime);
	float ArmLength(float TpsLength) const { return bFirstPerson ? 0.f : TpsLength; }
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;
	
	void Fire();
	void SetLean(float Value);
	void Shouldering();
	void ZoomIn();
	void ZoomOut();
	void ZoomLerp(float Value, const FVector& Pos);
	void UpdateZoom();

	// 입력 (키는 FTrainingInput에서 재설정 가능)
	void PressHolster();
	void PressSlot1() { PressSlot(0); }
	void PressSlot2() { PressSlot(1); }
	void PressSlot(int32 Slot);
	void BindWeaponKeys();

	bool IsHolstered() const { return bHolstered; }

	// ===== 사격 연출: 총구 화염 조명 =====
	UPROPERTY() TObjectPtr<class UPointLightComponent> MuzzleLight;
	float MuzzleFlashT = 0.f;
	FVector GetMuzzleWorld() const;
	TArray<TWeakObjectPtr<class AActor>> BulletHoles;
	void SpawnImpactFx(const FHitResult& Hit);

	// ===== 무기 슬롯 창 / 버리기 / 줍기 / 휠 교체 =====
	bool bHasGun[2] = { true, true };
	bool bInventoryOpen = false;
	bool bCrosshairHidden = false;
	int32 InvHover = -1;
	UPROPERTY(EditAnywhere, Category = Movement) float JumpHeightZ = 380.f;
	UPROPERTY(EditAnywhere, Category = Debug) int32 DebugInv = 0;   // 9: 자동 시연 (창 열기 → 버리기 → 줍기)
	float DebugInvT = 0.f;
	double LastWheelTime = -1.0;
	// ===== 무기 종류 (0 SR 저격총 / 1 DMR 지정사수소총 / 2 AR 돌격소총) =====
	struct FGunStats
	{
		const TCHAR* Name; const TCHAR* Full;
		int32 Mag; float Reload, Interval, Bolt, Damage, RecoilP, RecoilY, Spread, Scale, ScopeFOV;
		bool bAuto, bOverlay;
		const TCHAR* Mesh; FVector Pivot; const TCHAR* Sound;   // 무기별 모델과 쥐는 위치(메시 로컬)
	};
	static const FGunStats& StatsOf(int32 Type);
	int32 WeaponType[2] = { 0, 2 };   // 슬롯별 무기 종류
	int32 AmmoStore[2] = { 5, 30 };   // 손에 들지 않은 동안 보관되는 탄창 잔량
	bool bAutoMode = true;            // AR: 연발/단발
	bool bFireHeld = false;
	double NextFireTime = 0.0;
	bool bWeaponSynced = false;
	const FGunStats& CurStats() const { return StatsOf(WeaponType[ActiveSlot >= 0 ? ActiveSlot : LastSlot]); }
	void SyncWeapon(int32 Slot);      // 손에 든 무기 성능을 매니저(탄창/재장전)에 반영
	void StoreAmmo(int32 Slot);
	void ApplyWeaponVisual(int32 Slot);
	void ToggleFireMode();
	void FireReleased() { bFireHeld = false; }
	void FirePressed() { bFireHeld = true; Fire(); }
	float GetBoltFrac() const;        // 노리쇠 장전 진행 (1 = 완료/해당 없음)
	bool IsAutoFire() const { return CurStats().bAuto && bAutoMode; }
	static class AActor* SpawnGunPickup(class UWorld* World, const FVector& Ground, float Yaw, int32 Type);
	void SetLoadout(int32 TypeSlot1, int32 TypeSlot2);   // 로비에서 고른 무기 2개를 슬롯에 장착
	void ToggleInventory();
	void DropSlot(int32 Slot);
	void TryPickup();
	void CycleWeapon(int32 Dir);
	void WheelUp() { CycleWeapon(-1); }
	void WheelDown() { CycleWeapon(1); }
	class AActor* NearestPickup() const;
	// AR 같은 오버레이 없는 조준경으로 조준 중 (HUD가 가늠자를 그림)
	bool IsSightAiming() const { return bZoomIn && !bZoomPressed && !bHolstered && !CurStats().bOverlay; }
	bool IsZoomed() const { return bZoomIn; }
	float BreathLeft = 1.f;          // 숨 참기 게이지 (1=가득)
	bool bBreathHeld = false;
	bool bBreathLocked = false;      // 숨이 다하면 다 회복될 때까지 못 참음
	float SwayT = 0.f, SwayPrevP = 0.f, SwayPrevY = 0.f;
public:
	float GetBreath() const { return BreathLeft; }
	bool IsBreathHeld() const { return bBreathHeld; }
	void TickScopeSway(float DeltaTime);
	// 과제 영상용 자동 시연: 가장 가까운 봇을 자동 조준/사격하고, 무기 전환/스코프/기울이기/앉기를 시연한다
	UPROPERTY(EditAnywhere, Category = Debug) bool bShowcase = false;
	UPROPERTY(EditAnywhere, Category = Debug) FString FrameDumpDir;   // 비어 있지 않으면 매 프레임 PNG 저장 (30fps 고정)
	void TickShowcase(float DeltaTime);
	float ShowT = 0.f; int32 ShowStep = 0; int32 FrameNo = 0;
public:
	float PendingRecoilPitch = 0.f, PendingRecoilYaw = 0.f;   // 반동을 한 프레임에 튀지 않고 몇 프레임에 걸쳐 적용
	float GetScopeBlend() const;   // 0(비조준) ~ 1(스코프 완료): 확대 진행도에 맞춰 스코프 화면을 서서히 나타냄
	bool IsScopeAiming() const { return bZoomIn && !bZoomPressed && !bHolstered; }
	bool IsInventoryOpen() const { return bInventoryOpen; }
	bool HasGun(int32 S) const { return S >= 0 && S < 2 && bHasGun[S]; }
	int32 GetWeaponType(int32 S) const { return S >= 0 && S < 2 ? WeaponType[S] : 0; }
	int32 GetActiveSlotIdx() const { return (ActiveSlot >= 0 && Phase[ActiveSlot] == EGunPhase::Hand) ? ActiveSlot : -1; }
	void SetInvHover(int32 S) { InvHover = S; }
	bool IsGunAnimating() const;
	class UStaticMeshComponent* GunComp(int32 Slot) const;
	class UStaticMeshComponent* ActiveGun() const;

	// 시점 감도 배율 (PUBG식: 일반/조준/스코프 감도 + 수직 배율 + FOV 보정)
	float GetLookMultiplier(bool bVertical) const;

	UPROPERTY(VisibleAnywhere)
	class UStaticMeshComponent* Gun2Comp;

private:
	void StartStow(int32 Slot);
	void StartDraw(int32 Slot);
	void TickGunAnim(float DeltaTime);
	void SetupShoulderSockets();
	FTransform ShoulderParentWorld() const;
	FTransform StowedLocal(int32 Slot) const;
	FTransform ShoulderWorld(int32 Slot) const;
	FTransform HandWorld(int32 Slot) const;
	void ClearAimState();
	void RunDebugDemo(float DeltaTime);

public:
	UPROPERTY(VisibleAnywhere)
	class UPlayerBaseComp* PlayerMoveComp;
};
