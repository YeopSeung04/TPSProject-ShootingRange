// Fill out your copyright notice in the Description page of Project Settings.

#include "../Public/TPSPlayer.h"

#include "Enemy.h"
#include "DrawDebugHelpers.h"
#include "Components/PointLightComponent.h"
#include "TrainingRangeManager.h"
#include "TrainingBot.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "GameFramework/DamageType.h"
#include "PlayerAnim.h"
#include "PlayerMoveComp.h"
#include "TrainingInputSettings.h"
#include "Components/StaticMeshComponent.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimInstance.h"
#include "ReferenceSkeleton.h"
#include "Engine/SkeletalMesh.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Blueprint/UserWidget.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "Misc/App.h"
#include "GameFramework/WorldSettings.h"
#include "UnrealClient.h"
#include "Engine/GameViewportClient.h"
#include "Runtime/Engine/Classes/Camera/CameraComponent.h"
#include "Runtime/Engine/Classes/GameFramework/SpringArmComponent.h"

// Sets default values
ATPSPlayer::ATPSPlayer()
{
	// Set this character to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = true;
	
	ConstructorHelpers::FObjectFinder<USkeletalMesh> TempMesh(TEXT("'/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple'"));
	
	if (TempMesh.Succeeded())
	{
		GetMesh()->SetSkeletalMesh(TempMesh.Object);
		GetMesh()->SetRelativeLocation(FVector(0.0f, 0.0f, -90.0f));
		GetMesh()->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));
	}
	
	SpringArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("SpringArm"));
	SpringArm->SetupAttachment(RootComponent);
	SpringArm->bUsePawnControlRotation = true;
	SpringArm->TargetArmLength = ArmLength(100.0f);
	SpringArm->SetRelativeLocation(FVector(0.0f, 30.0f, 80.0f));
	
	Camera = CreateDefaultSubobject<UCameraComponent>("Camera");
	Camera->SetupAttachment(SpringArm);
	
	DebugCamComp = CreateDefaultSubobject<UCameraComponent>(TEXT("DebugCam"));
	DebugCamComp->SetupAttachment(RootComponent);
	DebugCamComp->bAutoActivate = false;

	SniperGunComp = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SniperGunMesh"));
	SniperGunComp->SetupAttachment(GetMesh(), FName("HandGrip_R"));
	ConstructorHelpers::FObjectFinder<UStaticMesh> TempGun(TEXT("/Game/SniperGun/sniper11.sniper11"));
	if (TempGun.Succeeded())
	{
		SniperGunComp->SetStaticMesh(TempGun.Object);
		SniperGunComp->SetRelativeLocation(FVector(7.000000,33.000000,-2.000000));
		SniperGunComp->SetRelativeRotation(FRotator(20.000000,-8.000000,10.000000));
		SniperGunComp->SetRelativeScale3D(FVector(0.150000,0.150000,0.150000));
	}

	// 2번 슬롯 무기 (같은 모델) - 오른쪽 어깨
	Gun2Comp = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Gun2Mesh"));
	Gun2Comp->SetupAttachment(GetMesh(), FName("HandGrip_R"));
	if (TempGun.Succeeded())
	{
		Gun2Comp->SetStaticMesh(TempGun.Object);
		Gun2Comp->SetRelativeLocation(FVector(7.000000,33.000000,-2.000000));
		Gun2Comp->SetRelativeRotation(FRotator(20.000000,-8.000000,10.000000));
		Gun2Comp->SetRelativeScale3D(FVector(0.150000,0.150000,0.150000));
	}
	SniperGunComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Gun2Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	{
		static ConstructorHelpers::FObjectFinder<UAnimSequence> TEquip(TEXT("/Game/Characters/Mannequins/Anims/Rifle/MM_Rifle_Equip.MM_Rifle_Equip"));
		static ConstructorHelpers::FObjectFinder<UAnimSequence> TReload(TEXT("/Game/Characters/Mannequins/Anims/Rifle/MM_Rifle_Reload.MM_Rifle_Reload"));
		static ConstructorHelpers::FObjectFinder<UAnimSequence> TIdle(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle.MM_Idle"));
		static ConstructorHelpers::FObjectFinder<UAnimSequence> TLand(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jump/MM_Land.MM_Land"));
		if (TIdle.Succeeded()) IdleAnim = TIdle.Object;
		if (TLand.Succeeded()) LandAnim = TLand.Object;
		if (TEquip.Succeeded()) EquipAnim = TEquip.Object;
		if (TReload.Succeeded()) ReloadAnim = TReload.Object;
	}

	static ConstructorHelpers::FObjectFinder<USoundBase> TempFireSound(TEXT("/Game/SniperGun/Rifle.Rifle"));
	if (TempFireSound.Succeeded())
		FireSound = TempFireSound.Object;

	ConstructorHelpers::FClassFinder<UUserWidget> TempUI(TEXT("/Game/UI/WBP_Crosshair.WBP_Crosshair_C")); // 경로 뒤에 _C
	if (TempUI.Succeeded())
		CrosshairUIWidget = TempUI.Class;
	ConstructorHelpers::FClassFinder<UUserWidget> TempSniperUI(TEXT("/Game/UI/WBP_Sniper.WBP_Sniper_C"));
	if (TempSniperUI.Succeeded())
		SniperUIWidget = TempSniperUI.Class;

	// ConstructorHelpers::FClassFinder<UAnimInstance> TempAnim(TEXT("/Game/Animations/ABP_Player.ABP_Player_C"));
	// if (TempAnim.Succeeded())
	// 	GetMesh()->SetAnimInstanceClass(TempAnim.Class);
	
	AutoPossessPlayer = EAutoReceiveInput::Player0;
	JumpMaxCount = 2;
	
	PlayerMoveComp = CreateDefaultSubobject<UPlayerMoveComp>(TEXT("PlayerMoveComp"));

	MuzzleLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("MuzzleLight"));
	MuzzleLight->SetupAttachment(RootComponent);
	MuzzleLight->SetIntensity(0.f);
	MuzzleLight->SetLightColor(FLinearColor(1.f, 0.7f, 0.3f));
	MuzzleLight->SetAttenuationRadius(700.f);
	MuzzleLight->SetCastShadows(false);
}

// Called when the game starts or when spawned
void ATPSPlayer::BeginPlay()
{
	Super::BeginPlay();
	
	SpringArmDefaultPosition = SpringArm->GetRelativeLocation();
	StandHalfHeight = GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
	CapsuleRadius = GetCapsuleComponent()->GetUnscaledCapsuleRadius();
	StandWalkSpeed = GetCharacterMovement()->MaxWalkSpeed;
	GetCharacterMovement()->JumpZVelocity = JumpHeightZ;
	MeshBaseRot = GetMesh()->GetRelativeRotation();

	FTrainingInput::EnsureLoaded();
	HandRel[0] = SniperGunComp->GetRelativeTransform();
	HandRel[1] = Gun2Comp->GetRelativeTransform();
	SetupShoulderSockets();
	for (int32 i = 0; i < 2; ++i)
	{
		HandBase[i] = HandRel[i]; HandBase[i].SetScale3D(FVector::OneVector); HandBase[i].SetLocation(FVector::ZeroVector);   // 쥐는 위치를 손 소켓에 맞춘다
		ShoulderBase[i] = ShoulderRel[i]; ShoulderBase[i].SetScale3D(FVector::OneVector);
		ApplyWeaponVisual(i);
	}
	SetupArmIk();
	
  	CrosshairUI = CreateWidget(GetWorld(), CrosshairUIWidget);
	CrosshairUI->AddToViewport();
	SniperUI = CreateWidget(GetWorld(), SniperUIWidget);
}

// Called every frame
void ATPSPlayer::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	
	TickGunAnim(DeltaTime);
	if (PendingKind != 0 && !IsGunAnimating())
	{
		const int32 K = PendingKind, S = PendingSlot;
		PendingKind = 0;
		if (K == 1) PressHolster(); else PressSlot(S);
	}
	RunDebugDemo(DeltaTime);
	if (FMath::Abs(PendingRecoilPitch) > 0.001f || FMath::Abs(PendingRecoilYaw) > 0.001f)
	{
		const float K = 1.f - FMath::Exp(-28.f * DeltaTime);   // 약 0.1초에 걸쳐 부드럽게 튀어 오름
		const float dp = PendingRecoilPitch * K, dy = PendingRecoilYaw * K;
		PendingRecoilPitch -= dp; PendingRecoilYaw -= dy;
		AddControllerPitchInput(-dp);
		AddControllerYawInput(dy);
	}
	{
		// 로비/무기 창이 열려 있는 동안 기본 조준점 숨김
		const bool bHide = ATrainingRangeManager::bLobbyActive || bInventoryOpen;
		if (bHide != bCrosshairHidden && CrosshairUI)
		{
			bCrosshairHidden = bHide;
			CrosshairUI->SetVisibility(bHide ? ESlateVisibility::Hidden : ESlateVisibility::SelfHitTestInvisible);
		}
	}
	if (MuzzleFlashT > 0.f)
	{
		MuzzleFlashT -= DeltaTime;
		if (MuzzleFlashT <= 0.f) MuzzleLight->SetIntensity(0.f);
	}
	if (!bWeaponSynced && ActiveSlot >= 0) SyncWeapon(ActiveSlot);
	if (bFireHeld && !bInventoryOpen && !bHolstered && IsAutoFire())
		Fire();
	if (DebugInv == 9)
	{
		const float Prev = DebugInvT; DebugInvT += DeltaTime;
		auto At = [&](float T) { return Prev < T && DebugInvT >= T; };
		if (At(1.f)) ToggleInventory();
		if (At(3.f)) { InvHover = 1; DropSlot(1); }
		if (At(5.f)) ToggleInventory();
		if (At(6.f)) TryPickup();
	}
	TickShowcase(DeltaTime);
	TickScopeSway(DeltaTime);
	TickStance(DeltaTime);
	UpdateMoveSpeed(DeltaTime);
	TickPunch(DeltaTime);
	UpdateDebugCam();
	UpdatePose();

	// 키 설정이 바뀌면 다시 바인딩
	if (AppliedKeysVersion != FTrainingInput::KeysVersion)
		BindWeaponKeys();

	if (bZoomPressed && !bZoomIn)
	{
		ZoomHoldTime += DeltaTime;
		if (ZoomHoldTime >= ZoomHoldDelay)
			bZoomIn = true;
	}
}

// Called to bind functionality to input
void ATPSPlayer::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	
	PlayerMoveComp->SetupPlayerInputBinding(PlayerInputComponent);
	
	BindWeaponKeys();

	PlayerInputComponent->BindAction(TEXT("Fire"), IE_Pressed, this, &ATPSPlayer::FirePressed);
	PlayerInputComponent->BindAction(TEXT("Fire"), IE_Released, this, &ATPSPlayer::FireReleased);
	PlayerInputComponent->BindAction(TEXT("Zoom"), IE_Pressed, this, &ATPSPlayer::ZoomIn);
	PlayerInputComponent->BindAction(TEXT("Zoom"), IE_Released, this, &ATPSPlayer::ZoomOut);
}

void ATPSPlayer::Fire()
{
	if (ATrainingRangeManager::bLobbyActive) return;
	if (bInventoryOpen) return;
	if (bHolstered)
	{
		PressPunch();   // 무기를 해제한 상태의 좌클릭 = 주먹
		return;
	}
	if (bSprinting)   // 달리는 중에는 사격 불가 (PUBG)
		return;
	const FGunStats& GS = CurStats();
	const double NowT = GetWorld()->GetTimeSeconds();
	if (NowT < NextFireTime)   // 연사 간격 / SR 노리쇠 장전 중
		return;

	// 훈련장이 있으면 탄약/재장전 상태를 확인한다. 없으면 제한 없이 발사.
	ATrainingRangeManager* Range = Cast<ATrainingRangeManager>(
		UGameplayStatics::GetActorOfClass(GetWorld(), ATrainingRangeManager::StaticClass()));
	if (Range && !Range->TryConsumeAmmo())
		return;
	NextFireTime = NowT + (GS.Bolt > 0.f ? GS.Bolt : GS.Interval);

	{
		USoundBase* Snd = LoadObject<USoundBase>(nullptr, GS.Sound);
		if (!Snd) Snd = FireSound;
		if (Snd)
			UGameplayStatics::PlaySoundAtLocation(this, Snd, GetActorLocation(), 1.f, FMath::FRandRange(0.96f, 1.04f));
	}

	auto anim = Cast<UPlayerAnim>(GetMesh()->GetAnimInstance());
	if (anim)
	{
		anim->PlayFireAnimation();
	}
	
	FHitResult HitInfo;
	FVector StartLocation = Camera->GetComponentLocation();
	// 이동 중 비조준 사격은 탄이 퍼진다 (견착/스코프/정지 시에는 정확)
	FVector ShotDir = Camera->GetForwardVector();
	if (!bZoomIn && !bZoomPressed)
	{
		const float Speed2D = GetVelocity().Size2D();
		const float Moving = FMath::Clamp(Speed2D / FMath::Max(StandWalkSpeed, 1.f), 0.f, 1.f);
		const float StanceSpread = Stance == EStance::Prone ? 0.35f : (Stance == EStance::Crouch ? 0.6f : 1.f);   // 앉거나 엎드리면 더 정확
		const float Spread = (GS.Spread + (Moving > 0.1f ? MoveSpreadDeg * Moving : 0.f)) * StanceSpread;
		if (Spread > 0.f)
			ShotDir = FMath::VRandCone(ShotDir, FMath::DegreesToRadians(Spread));
	}
	FVector EndLocation = StartLocation + ShotDir * 50000.0f;
	FCollisionQueryParams Params;
	Params.AddIgnoredActor(this);
	
	bool bHit = GetWorld()->LineTraceSingleByChannel(HitInfo, StartLocation, EndLocation, ECC_Visibility, Params);

	// 총구 화염: 짧게 번쩍이는 조명 + 불꽃
	MuzzleFlashT = 0.06f;
	{
		const FVector Mz = GetMuzzleWorld();
		MuzzleLight->SetWorldLocation(Mz);
		MuzzleLight->SetIntensity(GS.Bolt > 0.f ? 90000.f : 45000.f);
		DrawDebugSphere(GetWorld(), Mz, GS.Bolt > 0.f ? 9.f : 6.f, 6, FColor(255, 200, 90), false, 0.04f, 0, 0.f);
	}

	// 반동
	PendingRecoilPitch += GS.RecoilP;
	PendingRecoilYaw += FMath::FRandRange(-GS.RecoilY, GS.RecoilY);

#if !UE_BUILD_SHIPPING
	// 탄도선 + 착탄점 표시 (개발 빌드 전용)
	{
		const FVector Muzzle = GetMuzzleWorld();
		const FVector Impact = bHit ? FVector(HitInfo.Location) : EndLocation;
		DrawDebugLine(GetWorld(), Muzzle, Impact, FColor(255, 230, 120), false, 0.06f, 0, 1.5f);
		if (bHit)
			DrawDebugSphere(GetWorld(), Impact, 5.f, 8, FColor::Red, false, 1.5f, 0, 0.5f);
	}
#endif

	if (bHit)
	{
		SpawnImpactFx(HitInfo);
		if (BulletEffect)
			UGameplayStatics::SpawnEmitterAtLocation(GetWorld(), BulletEffect, HitInfo.Location);

		if (HitInfo.GetComponent() && HitInfo.GetComponent()->IsSimulatingPhysics())
		{
			HitInfo.GetComponent()->AddImpulseAtLocation(Camera->GetForwardVector() * 100000.0f, HitInfo.Location);
		}

		if (AActor* HitActor = HitInfo.GetActor())
		{
			// 훈련 표적 등 일반 데미지를 받는 액터
			UGameplayStatics::ApplyPointDamage(HitActor, GS.Damage, Camera->GetForwardVector(), HitInfo,
			                                   GetController(), this, UDamageType::StaticClass());

			if (auto enemy = Cast<UEnemyFSM>(HitActor->GetComponentByClass(UEnemyFSM::StaticClass())))
			{
				enemy->OnDamageProcess();
			}
		}
	}

	if (Range)
		Range->ResolveShot();
}

void ATPSPlayer::SetLean(float Value)
{
	float newValue = Value ? Value : LeanDirection;
	if (newValue != LeanDirection)
	{
		LeanDirection = newValue;
		SpringArmDefaultPosition.Y *= -1.0f;
		
		if (!bZoomIn)
			ZoomLerp(DefaultFOV, SpringArmDefaultPosition);
		else if (ZoomHoldTime >= ZoomHoldDelay)
			Shouldering();
	}
}

void ATPSPlayer::Shouldering()
{
	FVector springArmPosition = SpringArmDefaultPosition;
	springArmPosition.Y *= 2.0f;
	ZoomLerp(ShoulderingFOV, springArmPosition);
	SpringArm->TargetArmLength = ArmLength(75.0f);
	CrosshairUI->AddToViewport();
	SniperUI->RemoveFromParent();
}

void ATPSPlayer::ZoomIn()
{
	if (ATrainingRangeManager::bLobbyActive) return;
	if (bInventoryOpen)
	{
		if (InvHover >= 0) DropSlot(InvHover);   // 창이 열려 있을 때 우클릭 = 버리기
		return;
	}
	if (bHolstered)
		return;
	if (bZoomIn && !bZoomPressed)
	{
		// 이미 스코프 중: 누르는 순간엔 화면을 바꾸지 않고, 뗄 때 스코프를 해제 (탭이 견착으로 오인되지 않게)
		bScopeExitPending = true;
		return;
	}
	Shouldering();
	bZoomPressed = true;
	ZoomHoldTime = 0.0f;
}

void ATPSPlayer::ZoomOut()
{
	if (bHolstered)
		return; // 해제 중 눌렀다 뗀 경우: 이미 SetHolstered에서 정리됨
	bScopeExitPending = false;
	bZoomPressed = false; bScopeExitPending = false;
	SpringArm->TargetArmLength = ArmLength(100.0f);
	if (bZoomIn)
	{
		bZoomIn = false;
		ZoomLerp(DefaultFOV, SpringArmDefaultPosition);
		CrosshairUI->AddToViewport();
		SniperUI->RemoveFromParent();
	}
	else
	{
		bZoomIn = true;
		ZoomLerp(CurStats().ScopeFOV, SpringArmDefaultPosition);
		CrosshairUI->RemoveFromParent();   // 기본 조준점 대신 무기별 조준경을 HUD가 그린다
		// 스코프/가늠자 화면은 HUD가 직접 그린다 (탄 수 표시가 가려지지 않도록 UMG 위젯은 쓰지 않음)
	}
}

void ATPSPlayer::ZoomLerp(float Value, const FVector& Pos)
{
	GetWorld()->GetTimerManager().ClearTimer(ZoomTimerHandle);
	TargetFOV = Value;
	bFOVSettingEnd = false;
	TargetSpringArmPosition = Pos;
	bSpringArmPosSettingEnd = false;
	GetWorld()->GetTimerManager().SetTimer(ZoomTimerHandle, this, &ATPSPlayer::UpdateZoom, 0.01f, true);
}

void ATPSPlayer::UpdateZoom()
{
	if (!bFOVSettingEnd)
	{
		float CurrentFOV = Camera->FieldOfView;
		if (FMath::IsNearlyEqual(CurrentFOV, TargetFOV, 0.1f))
		{
			bFOVSettingEnd = true;
			Camera->SetFieldOfView(TargetFOV);
		}
		else
			Camera->SetFieldOfView(FMath::Lerp(CurrentFOV, TargetFOV, 0.5f));
	}

	if (!bSpringArmPosSettingEnd)
	{
		FVector CurrentLocation = SpringArm->GetRelativeLocation();
		if (CurrentLocation.Equals(TargetSpringArmPosition, 0.1f))
		{
			bSpringArmPosSettingEnd = true;
			SpringArm->SetRelativeLocation(TargetSpringArmPosition);
		}
		else
			SpringArm->SetRelativeLocation(FMath::Lerp(CurrentLocation, TargetSpringArmPosition, 0.5f));
	}

	if (bFOVSettingEnd && bSpringArmPosSettingEnd)
		GetWorld()->GetTimerManager().ClearTimer(ZoomTimerHandle);
}

// ======================= 슬롯 무기 / 어깨 견착 =======================

UStaticMeshComponent* ATPSPlayer::GunComp(int32 Slot) const
{
	return Slot == 0 ? SniperGunComp : (Slot == 1 ? Gun2Comp : nullptr);
}

UStaticMeshComponent* ATPSPlayer::ActiveGun() const
{
	return ActiveSlot >= 0 ? GunComp(ActiveSlot) : nullptr;
}

bool ATPSPlayer::IsGunAnimating() const
{
	for (int32 i = 0; i < 2; ++i)
		if (Phase[i] == EGunPhase::Stowing || Phase[i] == EGunPhase::Drawing)
			return true;
	return false;
}

FTransform ATPSPlayer::ShoulderParentWorld() const
{
	// 뼈 포즈(애니메이션)에 영향받지 않도록 캡슐(액터) 기준으로 등에 고정
	return GetActorTransform();
}

FTransform ATPSPlayer::StowedLocal(int32 Slot) const
{
	// 등에 멘 총은 몸(메시)의 자세 변화(앉기/엎드리기/기울이기)를 그대로 따라간다
	const FTransform MStand(MeshBaseRot, FVector(0.f, 0.f, -StandHalfHeight), FVector::OneVector);
	return ShoulderRel[Slot] * MStand.Inverse() * GetMesh()->GetRelativeTransform();
}

FTransform ATPSPlayer::ShoulderWorld(int32 Slot) const
{
	return StowedLocal(Slot) * GetActorTransform();
}

FTransform ATPSPlayer::HandWorld(int32 Slot) const
{
	return HandRel[Slot] * GetMesh()->GetSocketTransform(TEXT("HandGrip_R"), RTS_World);
}

void ATPSPlayer::SetupShoulderSockets()
{
	// 스켈레톤에 어깨 소켓이 없으므로, 캐릭터 기준 원하는 위치를 척추 본 기준 상대 변환으로 변환해 둔다
	const FVector GunScale = HandRel[0].GetScale3D() * 0.8f; // 등에 멘 총은 약간 작게 (카메라를 덜 가림)
	const FTransform Desired[2] = {
		FTransform(LeftShoulderRot, LeftShoulderLoc, GunScale) * GetActorTransform(),
		FTransform(RightShoulderRot, RightShoulderLoc, GunScale) * GetActorTransform(),
	};
	const FTransform Parent = ShoulderParentWorld();
	for (int32 i = 0; i < 2; ++i)
		ShoulderRel[i] = Desired[i].GetRelativeTransform(Parent);

	// 시작 상태: 1번 무기는 손, 2번 무기는 오른쪽 어깨
	Phase[0] = EGunPhase::Hand;
	Phase[1] = EGunPhase::Stowed;
	ActiveSlot = 0;
	LastSlot = 0;
	bHolstered = false;

	Gun2Comp->AttachToComponent(GetRootComponent(), FAttachmentTransformRules::KeepWorldTransform);
	Gun2Comp->SetWorldTransform(ShoulderWorld(1));
}

void ATPSPlayer::BindWeaponKeys()
{
	if (!InputComponent) return;
	AppliedKeysVersion = FTrainingInput::KeysVersion;
	InputComponent->KeyBindings.Empty();
	InputComponent->BindKey(FTrainingInput::GetKey(ETrainingAction::Holster), IE_Pressed, this, &ATPSPlayer::PressHolster);
	InputComponent->BindKey(FTrainingInput::GetKey(ETrainingAction::Slot1), IE_Pressed, this, &ATPSPlayer::PressSlot1);
	InputComponent->BindKey(FTrainingInput::GetKey(ETrainingAction::Slot2), IE_Pressed, this, &ATPSPlayer::PressSlot2);
	InputComponent->BindKey(FTrainingInput::GetKey(ETrainingAction::LeanLeft), IE_Pressed, this, &ATPSPlayer::LeanLPressed);
	InputComponent->BindKey(FTrainingInput::GetKey(ETrainingAction::LeanLeft), IE_Released, this, &ATPSPlayer::LeanLReleased);
	InputComponent->BindKey(FTrainingInput::GetKey(ETrainingAction::LeanRight), IE_Pressed, this, &ATPSPlayer::LeanRPressed);
	InputComponent->BindKey(FTrainingInput::GetKey(ETrainingAction::LeanRight), IE_Released, this, &ATPSPlayer::LeanRReleased);
	InputComponent->BindKey(FTrainingInput::GetKey(ETrainingAction::Crouch), IE_Pressed, this, &ATPSPlayer::PressCrouch);
	InputComponent->BindKey(FTrainingInput::GetKey(ETrainingAction::Crouch), IE_Released, this, &ATPSPlayer::ReleaseCrouch);
	InputComponent->BindKey(FTrainingInput::GetKey(ETrainingAction::Prone), IE_Pressed, this, &ATPSPlayer::PressProne);
	InputComponent->BindKey(FTrainingInput::GetKey(ETrainingAction::View), IE_Pressed, this, &ATPSPlayer::PressView);
	InputComponent->BindKey(FTrainingInput::GetKey(ETrainingAction::Swap), IE_Pressed, this, &ATPSPlayer::PressSwap);
	InputComponent->BindKey(FTrainingInput::GetKey(ETrainingAction::Sprint), IE_Pressed, this, &ATPSPlayer::SprintPressed);
	InputComponent->BindKey(FTrainingInput::GetKey(ETrainingAction::Sprint), IE_Released, this, &ATPSPlayer::SprintReleased);
	InputComponent->BindKey(FTrainingInput::GetKey(ETrainingAction::Inventory), IE_Pressed, this, &ATPSPlayer::ToggleInventory);
	InputComponent->BindKey(FTrainingInput::GetKey(ETrainingAction::Pickup), IE_Pressed, this, &ATPSPlayer::TryPickup);
	InputComponent->BindKey(FTrainingInput::GetKey(ETrainingAction::FireMode), IE_Pressed, this, &ATPSPlayer::ToggleFireMode);
	InputComponent->BindKey(EKeys::MouseScrollUp, IE_Pressed, this, &ATPSPlayer::WheelUp);
	InputComponent->BindKey(EKeys::MouseScrollDown, IE_Pressed, this, &ATPSPlayer::WheelDown);
}

void ATPSPlayer::ClearAimState()
{
	bZoomPressed = false; bScopeExitPending = false;
	bZoomIn = false;
	SpringArm->TargetArmLength = ArmLength(100.0f);
	ZoomLerp(DefaultFOV, SpringArmDefaultPosition);
	if (CrosshairUI) CrosshairUI->RemoveFromParent();
	if (SniperUI) SniperUI->RemoveFromParent();
}

void ATPSPlayer::PressHolster()
{
	if (ATrainingRangeManager::bLobbyActive) return;
	// 애니메이션 중 눌린 입력은 마지막 것만 저장했다가 끝나면 바로 실행 (씹히는 느낌 방지)
	if (IsGunAnimating())
	{
		PendingKind = 1;
		return;
	}
	if (ActiveSlot >= 0 && Phase[ActiveSlot] == EGunPhase::Hand)
	{
		DrawQueue = -1;
		StartStow(ActiveSlot);
	}
	else
	{
		const int32 S = bHasGun[LastSlot] ? LastSlot : (bHasGun[1 - LastSlot] ? 1 - LastSlot : -1);
		if (S >= 0) StartDraw(S); // 해제 상태에서 다시 누르면 마지막 무기를 꺼냄
	}
}

void ATPSPlayer::PressSlot(int32 Slot)
{
	if (ATrainingRangeManager::bLobbyActive) return;
	if (Slot < 0 || Slot > 1 || !bHasGun[Slot])
		return;
	if (IsGunAnimating())
	{
		PendingKind = 2;
		PendingSlot = Slot;
		return;
	}
	if (ActiveSlot >= 0 && Phase[ActiveSlot] == EGunPhase::Hand)
	{
		if (ActiveSlot == Slot)
			return;              // 이미 들고 있음
		DrawQueue = Slot;        // 기존 무기를 먼저 해제한 뒤 새 무기 장착
		StartStow(ActiveSlot);
	}
	else
	{
		StartDraw(Slot);
	}
}

void ATPSPlayer::StartStow(int32 Slot)
{
	UStaticMeshComponent* Gun = GunComp(Slot);
	if (!Gun || Phase[Slot] != EGunPhase::Hand)
		return;
	bHolstered = true;
	ClearAimState();
	StoreAmmo(Slot);
	FromLocal[Slot] = Gun->GetComponentTransform().GetRelativeTransform(GetActorTransform());
	Gun->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
	Phase[Slot] = EGunPhase::Stowing;
	AnimT[Slot] = 0.f;
	// 해제 중에는 팔 애니메이션 없음 (총 드는 동작처럼 보이지 않게)
	LastSlot = Slot;
}

void ATPSPlayer::StartDraw(int32 Slot)
{
	UStaticMeshComponent* Gun = GunComp(Slot);
	if (!Gun || Phase[Slot] != EGunPhase::Stowed)
		return;
	bHolstered = true;
	FromLocal[Slot] = Gun->GetComponentTransform().GetRelativeTransform(GetActorTransform());
	Gun->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
	Phase[Slot] = EGunPhase::Drawing;
	AnimT[Slot] = 0.f;
	LastSlot = Slot;
}

void ATPSPlayer::TickGunAnim(float DeltaTime)
{
	if (!IsGunAnimating())
		IkAlpha = 0.f;
	for (int32 i = 0; i < 2; ++i)
	{
		const bool bStow = Phase[i] == EGunPhase::Stowing;
		const bool bDraw = Phase[i] == EGunPhase::Drawing;
		if (!bStow && !bDraw)
			continue;

		UStaticMeshComponent* Gun = GunComp(i);
		const float Dur = FMath::Max(0.05f, MoveDuration);
		if (DebugStepGun)
		{
			StepClock[i] += DeltaTime;
			AnimT[i] = FMath::Min(0.05f + 0.2f * FMath::FloorToFloat(StepClock[i] / 2.5f), 1.f);
		}
		else
			AnimT[i] += DeltaTime / Dur;
		const float A = FMath::Clamp(AnimT[i], 0.f, 1.f);
		
		const FTransform ActorT = GetActorTransform();

		// ===== PUBG 영상 궤적 (캐릭터 기준: X 앞, Y 오른쪽, Z 위) =====
		// 2번(오른쪽): 등에서 손을 어깨 위로 올려 총을 똑바로 위로 뽑은 뒤, 오른쪽 옆으로 내려 앞으로 가져옴
		// 1번(왼쪽): 등에 세로로 멘 총을 왼쪽 아래로 크게 휘둘러 빼낸 뒤 앞으로 가져옴
		// 넣을 때는 같은 궤적을 거꾸로 따라감
		FVector W1, W2;
		float MidRoll;
		if (i == 1) { W1 = FVector(-2.f, 26.f, 92.f); W2 = FVector(20.f, 36.f, 62.f); MidRoll = 90.f; }
		else        { W1 = FVector(-4.f, -44.f, 6.f);  W2 = FVector(16.f, -26.f, 38.f); MidRoll = 195.f; }
		const FTransform StowT = ShoulderWorld(i), HandT = HandWorld(i);
		const float Es = FMath::InterpEaseInOut(0.f, 1.f, A, 1.6f);
		const float u = bStow ? 1.f - Es : Es;      // 0 = 등, 1 = 손
		const FVector B0 = StowT.GetLocation(), B3 = HandT.GetLocation();
		const FVector B1 = ActorT.TransformPosition(W1), B2 = ActorT.TransformPosition(W2);
		const float v = 1.f - u;
		FVector P = v*v*v*B0 + 3.f*v*v*u*B1 + 3.f*v*u*u*B2 + u*u*u*B3;
		const FQuat Qs = StowT.GetRotation(), Qh = HandT.GetRotation();
		const FQuat Qm = ActorT.GetRotation() * FRotator(0.f, 0.f, MidRoll).Quaternion();
		FQuat FinalRot = (u < 0.5f) ? FQuat::Slerp(Qs, Qm, u * 2.f) : FQuat::Slerp(Qm, Qh, (u - 0.5f) * 2.f);
		FinalRot.Normalize();
		if (i == 1)
		{
			// 오른쪽 총: 총구가 위쪽으로 반원을 그리며 어깨를 넘어 앞으로 들어온다.
			// 손에 든 자세에서 총구 축(로컬)을 구하고, 총구 방향을 직접 보간한다 (똑바로 위 → 앞).
			const FVector Fwd = ActorT.GetRotation().GetForwardVector();
			const FVector Up = FVector::UpVector;
			const FVector Right = ActorT.GetRotation().GetRightVector();
			const FVector MuzzleLocal = Qh.UnrotateVector(Fwd);
			const FVector Ms = (Qs * MuzzleLocal).GetSafeNormal();          // 등에 멘 총구 방향
			const FVector Mh = Fwd;                                           // 손에 든 총구 방향
			// 총구 궤적: 등(Ms) → 위로 곧게(뒤로 살짝 젖힘) → 머리 위 → 앞(Mh). 수직면에서의 반원
			const FVector Dtop = (Up * 1.f - Fwd * 0.15f + Right * 0.1f).GetSafeNormal();
			FVector D;
			const float w = FMath::Clamp(u, 0.f, 1.f);
			if (w < 0.4f)      D = FMath::Lerp(Ms, Dtop, FMath::SmoothStep(0.f, 1.f, w / 0.4f));
			else               D = FMath::Lerp(Dtop, Mh, FMath::SmoothStep(0.f, 1.f, (w - 0.4f) / 0.6f));
			// 호가 되도록 보간 결과를 구면 보간(정규화)
			D = D.GetSafeNormal();
			// 총의 롤은 손 자세에서 시작해 최소 회전으로 총구만 향하도록
			const FQuat Arc = FQuat::FindBetweenNormals(Qh * MuzzleLocal, D) * Qh;
			// 등에 멘 자세의 롤(총 몸통의 돌아간 정도)이 손 자세와 달라 시작/끝에서 튀므로, 시작 롤 오차를 서서히 없앤다
			const FQuat Arc0 = FQuat::FindBetweenNormals(Qh * MuzzleLocal, Ms) * Qh;
			const FQuat Corr = Arc0.Inverse() * Qs;
			const float Wc = FMath::SmoothStep(0.f, 0.7f, w);
			FinalRot = Arc * FQuat::Slerp(Corr, FQuat::Identity, Wc);
			FinalRot.Normalize();
		}

		// 손이 총을 따라가도록 IK 목표를 총 위치로 지정 (1번=왼손, 2번=오른손)
		{
			// 뽑기와 넣기는 서로 시간을 뒤집은 동일한 동작이어야 하므로 램프도 대칭
			const float At = bStow ? 1.f - A : A;
			const float Ramp = FMath::SmoothStep(0.f, 0.2f, At) * (1.f - FMath::SmoothStep(0.75f, 1.f, At));
			IkSide = (i == 1) ? 1 : 0;
			IkAlpha = Ramp;
			IkTargetWorld = P;
		}
		Gun->SetWorldLocationAndRotation(P, FinalRot);
		Gun->SetWorldScale3D(FMath::Lerp(StowT.GetScale3D(), HandT.GetScale3D(), u));

		if (A < 1.f)
			continue;

		// ---- 완료: 정확한 위치로 부착 ----
		if (bStow)
		{
			Gun->AttachToComponent(GetRootComponent(), FAttachmentTransformRules::KeepWorldTransform);
			Gun->SetRelativeTransform(StowedLocal(i));
			Phase[i] = EGunPhase::Stowed;
			ActiveSlot = -1;
			if (DrawQueue >= 0)
			{
				const int32 Next = DrawQueue;
				DrawQueue = -1;
				StartDraw(Next);
			}
		}
		else
		{
			Gun->AttachToComponent(GetMesh(), FAttachmentTransformRules::KeepWorldTransform, TEXT("HandGrip_R"));
			Gun->SetRelativeTransform(HandRel[i]);
			Phase[i] = EGunPhase::Hand;
			ActiveSlot = i;
			SyncWeapon(i);
			bHolstered = false;
			if (CrosshairUI) CrosshairUI->AddToViewport();
		}
	}
}

float ATPSPlayer::GetLookMultiplier(bool bVertical) const
{
	FTrainingInput::EnsureLoaded();
	float Sens = FTrainingInput::General;
	if (bZoomIn)
		Sens = FTrainingInput::Scope;       // 스코프(우클릭 짧게)
	else if (bZoomPressed)
		Sens = FTrainingInput::Aim;         // 견착(우클릭 길게)
	float M = FTrainingInput::SensMultiplier(Sens);

	// 확대할수록 같은 마우스 이동에 시점이 덜 움직이도록 FOV 비율로 보정
	if (Camera && DefaultFOV > 1.f)
	{
		const float Cur = FMath::Clamp(Camera->FieldOfView, 5.f, 170.f);
		M *= FMath::Tan(FMath::DegreesToRadians(Cur * 0.5f)) / FMath::Tan(FMath::DegreesToRadians(DefaultFOV * 0.5f));
	}
	return bVertical ? M * FTrainingInput::Vertical : M;
}

void ATPSPlayer::RunDebugDemo(float DeltaTime)
{
	if (DebugHolsterDemo <= 0)
		return;
	DemoTime += DeltaTime;
	auto At = [&](float T, int32 Step) { return DemoStep == Step && DemoTime >= T; };
	if (DebugHolsterDemo == 1)
	{
		if (At(1.0f, 0)) { PressHolster(); DemoStep = 1; }                 // 왼쪽 어깨로 해제
	}
	else if (DebugHolsterDemo == 2)
	{
		if (At(1.0f, 0)) { PressSlot(1); DemoStep = 1; }                  // 1 → 2번 전환 (왼쪽 해제 후 오른쪽에서 꺼냄)
		if (At(3.5f, 1)) { PressHolster(); DemoStep = 2; }                // 오른쪽 어깨로 해제
	}
	else if (DebugHolsterDemo == 4)
	{
		if (At(0.5f, 0)) { PressSlot(1); DemoStep = 1; }                  // 1번 해제 후 2번(오른쪽) 뽑기
	}
	else if (DebugHolsterDemo == 6)
	{
		if (At(0.5f, 0)) { PressSlot(1); DemoStep = 1; }                  // AR 꺼내기
		if (At(3.5f, 1)) { ZoomIn(); ZoomOut(); DemoStep = 2; }           // 탭 = 가늠자 조준
	}
	else if (DebugHolsterDemo == 5)
	{
		if (At(0.5f, 0)) { PressHolster(); DemoStep = 1; }                // 1번(왼쪽) 해제
		if (At(6.5f, 1)) { PressSlot(0); DemoStep = 2; }                  // 1번 다시 뽑기
	}
	else if (DebugHolsterDemo == 3)
	{
		if (At(1.0f, 0)) { PressHolster(); DemoStep = 1; }
		if (At(2.5f, 1)) { PressSlot(0); DemoStep = 2; }
		if (At(4.0f, 2)) { DemoStep = 0; DemoTime = 0.f; }
	}
}


// ======================= 자세 / 기울이기 / 시점 =======================

void ATPSPlayer::Jump()
{
	if (Stance != EStance::Stand)
	{
		SetStance(EStance::Stand); // PUBG처럼 점프 키로 일어서기
		return;
	}
	Super::Jump();
}

void ATPSPlayer::ReleaseCrouch()
{
	// 앉기 유지: 키를 떼면 일어선다 (엎드린 상태는 그대로)
	if (Stance == EStance::Crouch)
		SetStance(EStance::Stand);
}

void ATPSPlayer::PressCrouch()
{
	SetStance(EStance::Crouch);
}

void ATPSPlayer::PressProne()
{
	SetStance(Stance == EStance::Prone ? EStance::Stand : EStance::Prone);
}

void ATPSPlayer::PressSwap()
{
	SetLean(LeanDirection < 0.f ? 1.f : -1.f);
}

void ATPSPlayer::PressView()
{
	bFirstPerson = !bFirstPerson;
	const float Sign = LeanDirection < 0.f ? -1.f : 1.f;
	SpringArmDefaultPosition = bFirstPerson ? FirstPersonEye : FVector(0.f, 30.f * Sign, 80.f);
	bZoomPressed = false; bScopeExitPending = false;
	bZoomIn = false;
	SpringArm->TargetArmLength = ArmLength(100.f);
	SpringArm->bDoCollisionTest = !bFirstPerson;
	ZoomLerp(DefaultFOV, SpringArmDefaultPosition);
	if (CrosshairUI && !bHolstered) CrosshairUI->AddToViewport();
	if (SniperUI) SniperUI->RemoveFromParent();
	// 1인칭: 몸은 숨기고 총만 보인다
	GetMesh()->SetOwnerNoSee(bFirstPerson);
}

void ATPSPlayer::SetStance(EStance NewStance)
{
	if (NewStance == Stance)
		return;
	UCapsuleComponent* Cap = GetCapsuleComponent();
	const float OldH = Cap->GetScaledCapsuleHalfHeight();
	const float NewH = NewStance == EStance::Stand ? StandHalfHeight
	                 : (NewStance == EStance::Crouch ? CrouchHalfHeight : ProneHalfHeight);

	if (NewH > OldH)
	{
		// 일어설 때: 머리 위 공간 확인
		FHitResult Hit;
		FCollisionQueryParams P; P.AddIgnoredActor(this);
		const FVector Loc = GetActorLocation() + FVector(0, 0, NewH - OldH);
		const bool bBlocked = GetWorld()->SweepSingleByChannel(Hit, Loc, Loc + FVector(0, 0, 0.1f), FQuat::Identity, ECC_Pawn,
		                                                    FCollisionShape::MakeCapsule(CapsuleRadius, NewH), P);
		if (bBlocked) return;
	}
	Cap->SetCapsuleSize(CapsuleRadius, NewH, true);
	const float Delta = NewH - OldH;            // 캡슐 중심 이동량 (발 위치 고정)
	AddActorWorldOffset(FVector(0, 0, Delta), false, nullptr, ETeleportType::TeleportPhysics);
	CamZBlend -= Delta;                         // 카메라는 부드럽게 따라가게
	Stance = NewStance;

	const float Ratio = NewStance == EStance::Stand ? 1.f : (NewStance == EStance::Crouch ? CrouchSpeedRatio : ProneSpeedRatio);
	(void)Ratio; // 이동 속도는 UpdateMoveSpeed에서 자세/달리기를 합쳐 계산
}

void ATPSPlayer::TickShowcase(float DeltaTime)
{
	if (!FrameDumpDir.IsEmpty() && GEngine && GEngine->GameViewport)
	{
		// 프레임 저장은 느리므로 게임 시간을 프레임당 정확히 1/30초가 되도록 타임 딜레이션으로 조절
		if (AWorldSettings* WS = GetWorld()->GetWorldSettings())
		{
			const float Dil = FMath::Max(WS->GetEffectiveTimeDilation(), 0.0001f);
			const float Real = DeltaTime / Dil;
			WS->SetTimeDilation(FMath::Clamp((1.f / 30.f) / FMath::Max(Real, 0.0001f), 0.005f, 1.f));
		}
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s/f%05d.png"), *FrameDumpDir, FrameNo++), true, false);
	}
	if (!bShowcase) return;
	ShowT += DeltaTime;
	auto At = [&](float T, int32 Step) { return ShowStep == Step && ShowT >= T; };
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC) return;
	if (At(0.5f, 0)) { PressSlot(1); ShowStep = 1; }                 // AR(연사)
	if (At(14.f, 1)) { LeanRPressed(); ShowStep = 2; }               // 오른쪽 기울이기
	if (At(16.f, 2)) { LeanRReleased(); PressCrouch(); ShowStep = 3; } // 앉기
	if (At(19.f, 3)) { ReleaseCrouch(); PressSlot(0); ShowStep = 4; }   // SR로 전환
	if (At(23.f, 4)) { ZoomIn(); ZoomOut(); ShowStep = 5; }          // 스코프 켜기
	if (At(34.f, 5)) { ZoomIn(); ShowStep = 6; }                     // 스코프 끄기(토글)
	if (At(36.f, 6)) { PressSlot(1); ShowStep = 7; }                 // 다시 AR
	if (At(48.f, 7)) { ShowStep = 8; }
	// 이동: 천천히 좌우로 스트레이프
	AddMovementInput(GetActorRightVector(), FMath::Sin(ShowT * 0.5f) * 0.7f);
	// 자동 조준
	ATrainingBot* Best = nullptr; float BD = 1e12f;
	for (TActorIterator<ATrainingBot> It(GetWorld()); It; ++It)
	{
		if (!It->IsAlive()) continue;
		FHitResult H; FCollisionQueryParams Q; Q.AddIgnoredActor(this);
		const FVector Eye = Camera->GetComponentLocation();
		if (GetWorld()->LineTraceSingleByChannel(H, Eye, It->GetActorLocation(), ECC_Visibility, Q) && H.GetActor() != *It) continue;   // 시야 확보된 봇만
		const float D = FVector::DistSquared(It->GetActorLocation(), GetActorLocation());
		if (D < BD) { BD = D; Best = *It; }
	}
	if (Best)
	{
		const FVector Target = Best->GetActorLocation() + FVector(0.f, 0.f, 45.f);
		const FRotator Want = (Target - Camera->GetComponentLocation()).Rotation();
		const FRotator Cur = PC->GetControlRotation();
		const FRotator New = FMath::RInterpTo(Cur, Want, DeltaTime, 6.f);
		PC->SetControlRotation(New);
		const bool bOnTarget = FMath::Abs(FRotator::NormalizeAxis(Want.Yaw - New.Yaw)) < 4.f && FMath::Abs(FRotator::NormalizeAxis(Want.Pitch - New.Pitch)) < 4.f;
		bFireHeld = bOnTarget;
		if (bOnTarget && !IsAutoFire()) Fire();
	}
	else bFireHeld = false;
	// 탄이 떨어지면 재장전
	if (ATrainingRangeManager* RM = Cast<ATrainingRangeManager>(UGameplayStatics::GetActorOfClass(this, ATrainingRangeManager::StaticClass())))
		if (RM->Ammo <= 0 && !RM->bReloading) RM->StartReload();
}

void ATPSPlayer::TickScopeSway(float DeltaTime)
{
	const bool bScope = IsScopeAiming() && CurStats().bOverlay && !bInventoryOpen && !ATrainingRangeManager::bLobbyActive;
	if (!bScope)
	{
		// 스코프를 벗어나면 남은 흔들림 오프셋 제거 + 숨 회복
		if (SwayPrevP != 0.f || SwayPrevY != 0.f)
		{
			AddControllerPitchInput(SwayPrevP); AddControllerYawInput(-SwayPrevY);
			SwayPrevP = SwayPrevY = 0.f;
		}
		bBreathHeld = false;
		BreathLeft = FMath::Min(1.f, BreathLeft + DeltaTime * 0.5f);
		bBreathLocked = false;
		return;
	}
	// 숨 참기: 달리기 키(Shift) 누르는 동안. 약 4초 유지, 바닥나면 가득 찰 때까지 잠김
	bBreathHeld = bSprintHeld && !bBreathLocked && BreathLeft > 0.f;
	if (bBreathHeld)
	{
		BreathLeft -= DeltaTime / 4.f;
		if (BreathLeft <= 0.f) { BreathLeft = 0.f; bBreathLocked = true; bBreathHeld = false; }
	}
	else
	{
		BreathLeft = FMath::Min(1.f, BreathLeft + DeltaTime / 5.f);
		if (bBreathLocked && BreathLeft >= 0.6f) bBreathLocked = false;
	}
	// 흔들림 진폭(도): 자세/이동/호흡에 따라 달라짐
	const float StanceK = Stance == EStance::Prone ? 0.3f : (Stance == EStance::Crouch ? 0.6f : 1.f);
	const float Move = FMath::Clamp(GetVelocity().Size2D() / FMath::Max(StandWalkSpeed, 1.f), 0.f, 1.f);
	float Amp = 0.07f * StanceK * (1.f + 2.5f * Move) * (bBreathLocked ? 1.8f : 1.f) * (bBreathHeld ? 0.08f : 1.f);
	Amp *= CurStats().ScopeFOV / 30.f;   // 배율이 높을수록 흔들림이 크게 느껴지지 않도록 FOV 비례
	SwayT += DeltaTime;
	const float TP = Amp * (FMath::Sin(SwayT * 1.7f) + 0.5f * FMath::Sin(SwayT * 3.9f + 1.3f));
	const float TY = Amp * (FMath::Sin(SwayT * 1.3f + 0.7f) + 0.5f * FMath::Sin(SwayT * 3.1f));
	AddControllerPitchInput(-(TP - SwayPrevP));
	AddControllerYawInput(TY - SwayPrevY);
	SwayPrevP = TP; SwayPrevY = TY;
}

void ATPSPlayer::TickStance(float DeltaTime)
{
	if (DebugStance > 0)
	{
		const int32 D = DebugStance;
		DebugStance = 0;
		if (D == 1) SetStance(EStance::Crouch);
		else if (D == 2) SetStance(EStance::Prone);
		else if (D == 3) { bLeanR = true; }
		else if (D == 4) { PressView(); }
		else if (D == 5) { bLeanL = true; }
		else if (D == 6) { ZoomIn(); }
		else if (D == 7) { ZoomIn(); ZoomOut(); }
	}

	// 스코프/1인칭에서는 몸을 숨겨 카메라에 머리가 보이지 않게 한다
	const bool bScopeView = bZoomIn && !bZoomPressed; // 우클릭 길게(견착) 중에도 bZoomIn이 true라 구분 필요
	GetMesh()->SetOwnerNoSee(bFirstPerson || bScopeView);
	// 스코프 화면에서는 3D 총(스코프 통 등)이 가장자리에 비치지 않도록 숨김
	if (SniperGunComp) SniperGunComp->SetOwnerNoSee(bScopeView);
	if (Gun2Comp) Gun2Comp->SetOwnerNoSee(bScopeView || bFirstPerson);

	// 시각 보간
	const float TCrouch = Stance == EStance::Crouch ? 1.f : 0.f;
	const float TProne = Stance == EStance::Prone ? 1.f : 0.f;
	StanceAlpha[0] = FMath::FInterpTo(StanceAlpha[0], TCrouch, DeltaTime, 12.f);
	StanceAlpha[1] = FMath::FInterpTo(StanceAlpha[1], TProne, DeltaTime, 9.f);
	CamZBlend = FMath::FInterpTo(CamZBlend, 0.f, DeltaTime, 12.f);

	const float TargetLean = (bLeanR ? 1.f : 0.f) - (bLeanL ? 1.f : 0.f);
	{
		// 임계감쇠 스프링: 출발/멈춤이 부드럽고 목표에 정확히 안착 (반대쪽으로 바로 전환해도 끊김 없음)
		const float K = 150.f;
		const float Dt = FMath::Min(DeltaTime, 0.05f);
		LeanVel += (K * (TargetLean - LeanAlpha) - 2.f * FMath::Sqrt(K) * LeanVel) * Dt;
		LeanAlpha = FMath::Clamp(LeanAlpha + LeanVel * Dt, -1.05f, 1.05f);
		// 몸통은 카메라보다 살짝 늦게 따라와 무게감을 준다
		LeanBody = FMath::FInterpTo(LeanBody, LeanAlpha, DeltaTime, 7.f);
	}

	// ---- 카메라: 기울이기(옆 이동 + 롤) + 자세 높이 ----
	const float ProneCam = -70.f * StanceAlpha[1];
	const float LeanSideNow = LeanAlpha * LeanSide;
	// 앉기: 카메라를 뒤로/위로 빼서 몸 전체(굽힌 무릎 포함)가 보이게 함 (PUBG 3인칭처럼). 견착/스코프/1인칭에서는 제외
	const float WideCam = (bFirstPerson || bZoomIn || bZoomPressed) ? 0.f : StanceAlpha[0];
	SpringArm->SocketOffset = FVector(-110.f * WideCam, LeanSideNow, CamZBlend + ProneCam - 6.f * FMath::Abs(LeanAlpha) + 30.f * WideCam);
	Camera->SetRelativeRotation(FRotator(0.f, 0.f, LeanAlpha * LeanAngle));

	// ---- 메시: 몸통 기울이기 / 앉기(눌러 낮춤) / 엎드리기(눕힘) ----
	USkeletalMeshComponent* M = GetMesh();
	const float H = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	FQuat Rot = FQuat(MeshBaseRot);
	// 눕히기: 머리가 앞(+X)을 향하도록 오른쪽 축 기준 -90도
	Rot = FQuat(FVector::RightVector, FMath::DegreesToRadians(90.f * StanceAlpha[1])) * Rot;
	// 기울이기: 앞 축 기준 롤
	// 앉기: 상체를 살짝 숙임 (늘리거나 누르지 않음)
	M->SetRelativeRotation(Rot);
	FVector Loc(-85.f * StanceAlpha[1], 0.f, -H);
	// 엎드릴 때 몸 두께만큼 띄우기
	Loc.Z += 10.f * StanceAlpha[1];
	// 기울일 때 골반 기준으로 회전하도록 위치 보정
	M->SetRelativeLocation(Loc);
	// 앉기 시각 보정: 서 있는 모델을 눌러 낮은 자세처럼 표현(애니메이션 에셋 없음)
	M->SetRelativeScale3D(FVector::OneVector);

	// 재장전 중 총을 살짝 아래로 내리는 연출은 총 부착 상태에서만
	ATrainingRangeManager* Range = Cast<ATrainingRangeManager>(UGameplayStatics::GetActorOfClass(GetWorld(), ATrainingRangeManager::StaticClass()));
	const bool bReloadNow = Range && Range->bReloading && !bHolstered;
	if (bReloadNow && !bWasReloading)
		PlayArmAnim(ReloadAnim, Range->ReloadTime, false);
	bWasReloading = bReloadNow;
	const float TargetDip = (bReloadNow && !ReloadAnim) ? 1.f : 0.f; // 애니메이션이 있으면 총은 손을 따라간다
	ReloadDip = FMath::FInterpTo(ReloadDip, TargetDip, DeltaTime, 10.f);
	if (UStaticMeshComponent* G = ActiveGun())
	{
		if (Phase[ActiveSlot] == EGunPhase::Hand)
		{
			const float Wob = ReloadDip * (1.f + 0.15f * FMath::Sin(GetWorld()->GetTimeSeconds() * 14.f));
			// 1인칭에서는 총이 화면을 가리지 않도록 작게 + 오른쪽 아래로
			const float Fp = bFirstPerson ? 1.f : 0.f;
			G->SetRelativeTransform(FTransform(HandRel[ActiveSlot].GetRotation() * FQuat(FRotator(-35.f * Wob, 0.f, 25.f * Wob)),
			                                  HandRel[ActiveSlot].GetLocation() + FVector(0.f, -10.f * Wob, -8.f * Wob),
			                                  HandRel[ActiveSlot].GetScale3D() * (1.f - 0.5f * Fp)));
		}
	}

	for (int32 i = 0; i < 2; ++i)
		if (Phase[i] == EGunPhase::Stowed && GunComp(i))
			GunComp(i)->SetRelativeTransform(StowedLocal(i));

	// 엎드리면 몸과 함께 눕혀진 총이 하늘로 솟지 않도록 반대로 회전시켜 앞을 향하게 한다
	if (StanceAlpha[1] > 0.001f)
	{
		const FQuat Counter(GetActorRightVector(), FMath::DegreesToRadians(-90.f * StanceAlpha[1]));
		for (int32 i = 0; i < 2; ++i)
		{
			UStaticMeshComponent* G = GunComp(i);
			if (!G) continue;
			if (Phase[i] != EGunPhase::Hand)
				continue;
			G->SetWorldRotation(Counter * G->GetComponentQuat());
		}
	}

}

void ATPSPlayer::PlayArmAnim(UAnimSequence* Seq, float Duration, bool bReverse)
{
	UAnimInstance* Anim = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
	if (!Seq || !Anim) return;
	CurPose = EPose::None;
	const float Len = Seq->GetPlayLength();
	const float Rate = Len / FMath::Max(0.1f, Duration);
	Anim->PlaySlotAnimationAsDynamicMontage(Seq, TEXT("DefaultSlot"), 0.1f, 0.15f,
		bReverse ? -Rate : Rate, 1, -1.f, bReverse ? Len : 0.f);
}

void ATPSPlayer::UpdatePose()
{
	UAnimInstance* Anim = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
	if (!Anim) return;
	ATrainingRangeManager* Range = Cast<ATrainingRangeManager>(UGameplayStatics::GetActorOfClass(GetWorld(), ATrainingRangeManager::StaticClass()));
	if (Range && Range->bReloading && !bHolstered)
		return; // 재장전 애니메이션이 슬롯을 쓰는 동안은 건드리지 않음

	const bool bAiming = bZoomPressed || bZoomIn;
	EPose Want = EPose::None;
	if (bHolstered || !bAiming) Want = EPose::Relaxed; // 무기 해제/기본 상태는 총을 내린 자세, 조준할 때만 견착
	// 뽑는 중/넣는 중에는 같은 팔 자세(총을 든 자세)를 유지, 넣기가 끝난 뒤에만 맨손 자세
	const bool bGunPose = !bHolstered || IsGunAnimating();
	if (Want == EPose::Relaxed && bGunPose) Want = EPose::RelaxedGun;
	if (Want == CurPose) return;

	if (PoseMontage) Anim->Montage_Stop(0.2f, PoseMontage);
	PoseMontage = nullptr;
	CurPose = Want;
	if (Want == EPose::RelaxedGun && EquipAnim)
		PoseMontage = Anim->PlaySlotAnimationAsDynamicMontage(EquipAnim, TEXT("DefaultSlot"), 0.2f, 0.2f, 0.f, 1, -1.f, EquipAnim->GetPlayLength() - 0.02f); // 총을 든 채 내린 기본 자세
	else if (Want == EPose::Relaxed && IdleAnim)
		PoseMontage = Anim->PlaySlotAnimationAsDynamicMontage(IdleAnim, TEXT("DefaultSlot"), 0.2f, 0.2f, 1.f, 100000, -1.f, 0.f);
	else if (Want == EPose::Crouch && LandAnim)
		PoseMontage = Anim->PlaySlotAnimationAsDynamicMontage(LandAnim, TEXT("DefaultSlot"), 0.2f, 0.2f, 0.f, 1, -1.f, LandAnim->GetPlayLength() * CrouchPoseTime);
}

// ======================= 팔 IK =======================

void ATPSPlayer::SetupArmIk()
{
	USkeletalMeshComponent* M = GetMesh();
	if (!M || !M->GetSkeletalMeshAsset()) return;
	const FReferenceSkeleton& Ref = M->GetSkeletalMeshAsset()->GetRefSkeleton();
	const TCHAR* Names[2][3] = { { TEXT("upperarm_l"), TEXT("lowerarm_l"), TEXT("hand_l") }, { TEXT("upperarm_r"), TEXT("lowerarm_r"), TEXT("hand_r") } };
	bArmIkReady = true;
	for (int32 s = 0; s < 2; ++s)
	{
		ArmIk[s].U = Ref.FindBoneIndex(Names[s][0]);
		ArmIk[s].L = Ref.FindBoneIndex(Names[s][1]);
		ArmIk[s].H = Ref.FindBoneIndex(Names[s][2]);
		if (ArmIk[s].U == INDEX_NONE || ArmIk[s].L == INDEX_NONE || ArmIk[s].H == INDEX_NONE) { bArmIkReady = false; continue; }
		auto IsUnder = [&](int32 Bone, int32 Root)
		{
			for (int32 b = Bone; b != INDEX_NONE; b = Ref.GetParentIndex(b)) if (b == Root) return true;
			return false;
		};
		for (int32 b = 0; b < Ref.GetNum(); ++b)
		{
			if (IsUnder(b, ArmIk[s].U)) ArmIk[s].SubU.Add(b);
			if (IsUnder(b, ArmIk[s].L)) ArmIk[s].SubL.Add(b);
		}
	}
	// 다리/척추 본 (앉기·기울이기용)
	BonePelvis = Ref.FindBoneIndex(TEXT("pelvis"));
	BoneSpine1 = Ref.FindBoneIndex(TEXT("spine_01"));
	BoneSpine2 = Ref.FindBoneIndex(TEXT("spine_02"));
	const TCHAR* LegNames[2][3] = { { TEXT("thigh_l"), TEXT("calf_l"), TEXT("foot_l") }, { TEXT("thigh_r"), TEXT("calf_r"), TEXT("foot_r") } };
	bBodyIkReady = BonePelvis != INDEX_NONE && BoneSpine1 != INDEX_NONE && BoneSpine2 != INDEX_NONE;
	for (int32 l = 0; l < 2; ++l)
	{
		LegIk[l].U = Ref.FindBoneIndex(LegNames[l][0]);
		LegIk[l].L = Ref.FindBoneIndex(LegNames[l][1]);
		LegIk[l].H = Ref.FindBoneIndex(LegNames[l][2]);
		if (LegIk[l].U == INDEX_NONE || LegIk[l].L == INDEX_NONE || LegIk[l].H == INDEX_NONE) { bBodyIkReady = false; continue; }
		for (int32 b = 0; b < Ref.GetNum(); ++b)
		{
			bool bU = false, bL = false;
			for (int32 p = b; p != INDEX_NONE; p = Ref.GetParentIndex(p)) { if (p == LegIk[l].U) bU = true; if (p == LegIk[l].L) bL = true; }
			if (bU) LegIk[l].SubU.Add(b);
			if (bL) LegIk[l].SubL.Add(b);
		}
	}
	if (bBodyIkReady)
	{
		for (int32 b = 0; b < Ref.GetNum(); ++b)
			for (int32 p = b; p != INDEX_NONE; p = Ref.GetParentIndex(p))
			{
				if (p == BonePelvis) SubPelvis.Add(b);
				if (p == BoneSpine1) SubSpine1.Add(b);
				if (p == BoneSpine2) SubSpine2.Add(b);
			}
	}
	if (bArmIkReady || bBodyIkReady)
		M->RegisterOnBoneTransformsFinalizedDelegate(FOnBoneTransformsFinalizedMultiCast::FDelegate::CreateUObject(this, &ATPSPlayer::OnBonesFinalized));
}

void ATPSPlayer::OnBonesFinalized()
{
	USkeletalMeshComponent* M = GetMesh();
	// FinalizeBoneTransform()은 버퍼를 먼저 뒤집은 뒤 이 콜백을 부른다.
	// 따라서 화면에 그려질 포즈는 "Editable"이 아니라 "Read" 버퍼다 (Editable을 고치면 다음 프레임 쓰기용이라 아무 효과가 없음).
	TArray<FTransform>& CS = const_cast<TArray<FTransform>&>(M->GetComponentSpaceTransforms());
	ApplyBodyPose(CS);
	ApplyPunchPose(CS);
	if (!bArmIkReady || IkAlpha < 0.001f) return;
	const FArmIk& Arm = ArmIk[IkSide];
	if (!CS.IsValidIndex(Arm.H)) return;
	const FVector Cur = CS[Arm.H].GetLocation();
	const FVector Want = M->GetComponentTransform().InverseTransformPosition(IkTargetWorld);
	SolveArmIk(CS, Arm, FMath::Lerp(Cur, Want, FMath::Clamp(IkAlpha, 0.f, 1.f)));
}

void ATPSPlayer::SolveArmIk(TArray<FTransform>& CS, const FArmIk& Arm, const FVector& Target, const FVector* Pole)
{
	const FVector A = CS[Arm.U].GetLocation(), B = CS[Arm.L].GetLocation(), C = CS[Arm.H].GetLocation();
	const float L1 = (B - A).Size(), L2 = (C - B).Size();
	if (L1 < 1.f || L2 < 1.f) return;
	FVector ToT = Target - A;
	float D = ToT.Size();
	if (D < 1.f) return;
	const FVector Dir = ToT / D;
	D = FMath::Clamp(D, FMath::Abs(L1 - L2) + 0.5f, L1 + L2 - 0.5f);
	const float X = (L1 * L1 - L2 * L2 + D * D) / (2.f * D);
	const float Hh = FMath::Sqrt(FMath::Max(L1 * L1 - X * X, 0.f));
	FVector Perp = Pole ? (*Pole - Dir * FVector::DotProduct(*Pole, Dir)) : ((B - A) - Dir * FVector::DotProduct(B - A, Dir));   // 폴 벡터(무릎 방향) 또는 현재 팔꿈치 방향 유지
	Perp = Perp.IsNearlyZero() ? FVector::CrossProduct(Dir, FVector::UpVector) : Perp.GetSafeNormal();
	const FVector NewB = A + Dir * X + Perp * Hh;

	auto Rotate = [&](const TArray<int32>& Bones, const FVector& Pivot, const FQuat& Q)
	{
		for (int32 b : Bones)
		{
			FTransform& T = CS[b];
			T.SetLocation(Pivot + Q.RotateVector(T.GetLocation() - Pivot));
			T.SetRotation((Q * T.GetRotation()).GetNormalized());
		}
	};
	const FQuat Q1 = FQuat::FindBetweenNormals((B - A).GetSafeNormal(), (NewB - A).GetSafeNormal());
	Rotate(Arm.SubU, A, Q1);
	const FVector C1 = CS[Arm.H].GetLocation();
	const FVector NewTarget = A + Dir * D;
	const FQuat Q2 = FQuat::FindBetweenNormals((C1 - NewB).GetSafeNormal(), (NewTarget - NewB).GetSafeNormal());
	Rotate(Arm.SubL, NewB, Q2);
}

void ATPSPlayer::ApplyBodyPose(TArray<FTransform>& CS)
{
	if (!bBodyIkReady) return;
	const float Cr = StanceAlpha[0];
	const float Ln = LeanBody;
	const bool bLoco = MoveSpeedFrac > 0.03f && StanceAlpha[1] < 0.2f;
	if (Cr < 0.001f && FMath::Abs(Ln) < 0.001f && !bLoco) return;

	// 걸음 위상: 두 발의 앞뒤 차이로 구한다 (+면 왼발이 앞). 원래 걷기 애니메이션에 정확히 동기화됨
	float StepS = 0.f;
	if (bLoco && CS.IsValidIndex(LegIk[0].H) && CS.IsValidIndex(LegIk[1].H))
		StepS = FMath::Clamp((CS[LegIk[0].H].GetLocation().Y - CS[LegIk[1].H].GetLocation().Y) / 45.f, -1.f, 1.f);

	auto Rotate = [&](const TArray<int32>& Bones, const FVector& Pivot, const FQuat& Q)
	{
		for (int32 b : Bones)
		{
			FTransform& T = CS[b];
			T.SetLocation(Pivot + Q.RotateVector(T.GetLocation() - Pivot));
			T.SetRotation((Q * T.GetRotation()).GetNormalized());
		}
	};

	if (Cr > 0.001f)
	{
		const FVector FootPos[2] = { CS[LegIk[0].H].GetLocation(), CS[LegIk[1].H].GetLocation() };
		// 골반을 아래(약간 뒤)로 내림 → 몸 전체(상체/팔 포함)가 함께 내려감
		for (int32 b : SubPelvis)
			CS[b].AddToTranslation(FVector(0.f, -6.f * Cr, -CrouchDrop * Cr));
		// 상체를 앞으로 숙임 (컴포넌트 공간: +Y 앞, +Z 위)
		Rotate(SubSpine1, CS[BoneSpine1].GetLocation(), FQuat(FVector::XAxisVector, FMath::DegreesToRadians(-CrouchHunch * Cr)));
		// 발은 원래 자리에 두고 다리 IK로 무릎을 앞으로 굽힘
		const FVector KneePole(0.f, 1.f, 0.f);
		for (int32 l = 0; l < 2; ++l)
			SolveArmIk(CS, LegIk[l], FootPos[l], &KneePole);
	}
	if (FMath::Abs(Ln) > 0.001f)
	{
		// 오른쪽 기울이기 = 위쪽이 캐릭터 오른쪽(-X)으로 → +Y 축 회전의 음수
		// 골반을 반대쪽으로 살짝 밀어 무게중심을 유지 (기울이는 쪽 발에 체중)
		for (int32 b : SubPelvis)
			CS[b].AddToTranslation(FVector(5.f * Ln, 0.f, -2.5f * FMath::Abs(Ln)));
		// 허리 → 가슴 순으로 나눠 휘어지게 하고, 머리는 반대로 조금 세워 시선을 유지
		Rotate(SubSpine1, CS[BoneSpine1].GetLocation(), FQuat(FVector::YAxisVector, FMath::DegreesToRadians(-Ln * LeanSpineAngle * 0.35f)));
		Rotate(SubSpine2, CS[BoneSpine2].GetLocation(), FQuat(FVector::YAxisVector, FMath::DegreesToRadians(-Ln * LeanSpineAngle * 0.65f)));
	}

	if (bLoco)
	{
		const bool bAimNow = bZoomPressed || bZoomIn;
		const float Sprint = SprintBlend;
		const float Spd = MoveSpeedFrac;
		const float Steady = bAimNow ? 0.3f : 1.f;                    // 견착/스코프 중에는 상체를 안정적으로
		const float StanceK = 1.f - StanceAlpha[0] * 0.5f;             // 앉으면 움직임 감소

		// 1) 골반 상하 바운스: 발이 벌어질 때(|S| 큼) 낮아지고, 모일 때 높아짐
		const float Bob = -BobCm * (1.f + Sprint) * FMath::Abs(StepS) * Spd * StanceK;
		for (int32 b : SubPelvis)
			CS[b].AddToTranslation(FVector(0.f, 0.f, Bob));

		// 2) 상체 앞 기울임 (속도에 비례, 달릴 때 크게)
		const float Lean = (WalkLean * Spd + SprintLean * Sprint) * Steady;
		Rotate(SubSpine1, CS[BoneSpine1].GetLocation(), FQuat(FVector::XAxisVector, FMath::DegreesToRadians(-Lean)));

		// 3) 옆으로 이동할 때 이동 방향으로 살짝 기울임
		Rotate(SubSpine1, CS[BoneSpine1].GetLocation(), FQuat(FVector::YAxisVector, FMath::DegreesToRadians(-MoveLatFrac * 5.f * Steady)));

		// 4) 걸음에 맞춘 상체 비틀기 (골반 반대 방향으로 어깨가 돌아감)
		const float Twist = TwistDeg * (1.f + Sprint) * Spd * Steady * StepS;
		Rotate(SubSpine2, CS[BoneSpine2].GetLocation(), FQuat(FVector::ZAxisVector, FMath::DegreesToRadians(Twist)));

		// 5) 빈 손(총 해제 중)이면 팔을 걸음 반대 발과 맞춰 휘두르고, 달릴 때는 팔꿈치를 접는다
		const bool bArmsFree = bHolstered && !IsGunAnimating();
		if (bArmsFree && bArmIkReady)
		{
			const float Swing = ArmSwingDeg * (1.f + 0.6f * Sprint) * Spd * (1.f - StanceAlpha[0] * 0.5f);
			const float Bend = (12.f + 55.f * Sprint) * Spd;
			for (int32 side = 0; side < 2; ++side)
			{
				const FArmIk& A = ArmIk[side];
				if (!CS.IsValidIndex(A.U) || !CS.IsValidIndex(A.L)) continue;
				// 왼발이 앞(S>0)이면 오른팔이 앞으로
				const float Dir = (side == 1) ? StepS : -StepS;
				Rotate(A.SubU, CS[A.U].GetLocation(), FQuat(FVector::XAxisVector, FMath::DegreesToRadians(Swing * Dir)));
				const float Fore = Bend * (0.6f + 0.4f * FMath::Clamp(Dir, 0.f, 1.f));
				Rotate(A.SubL, CS[A.L].GetLocation(), FQuat(FVector::XAxisVector, FMath::DegreesToRadians(Fore)));
			}
		}
	}
}

void ATPSPlayer::UpdateMoveSpeed(float DeltaTime)
{
	if (DebugWalk > 0)
	{
		if (DebugWalk >= 3 && !bDebugHolstered && !bHolstered && !IsGunAnimating()) { bDebugHolstered = true; PressHolster(); }
		bSprintHeld = (DebugWalk == 2 || DebugWalk == 4);
		if (DebugWalk < 3 || bHolstered)
			AddMovementInput(GetActorForwardVector(), 1.f);
	}
	// 달리기: Shift를 누른 채 앞으로 이동. 서 있을 때만, 조준/스코프/총 동작 중에는 불가
	const FVector Input = GetLastMovementInputVector();
	const float Fwd = Input.IsNearlyZero() ? 0.f : FVector::DotProduct(Input.GetSafeNormal(), GetActorForwardVector());
	const float CtrlFwd = Input.IsNearlyZero() ? 0.f : FVector::DotProduct(Input.GetSafeNormal(), FRotator(0.f, GetControlRotation().Yaw, 0.f).Vector());
	const bool bWant = bSprintHeld && Stance == EStance::Stand && CtrlFwd > 0.5f && !bZoomPressed && !bZoomIn && !GetCharacterMovement()->IsFalling();
	(void)Fwd;
	if (bSprinting && !bWant) { /* 해제 */ }
	bSprinting = bWant;
	SprintBlend = FMath::FInterpTo(SprintBlend, bSprinting ? 1.f : 0.f, DeltaTime, 6.f);
	const float StanceRatio = Stance == EStance::Stand ? 1.f : (Stance == EStance::Crouch ? CrouchSpeedRatio : ProneSpeedRatio);
	const float Sprint = FMath::Lerp(1.f, SprintSpeedRatio, SprintBlend) * ((bZoomIn || bZoomPressed) ? 0.6f : 1.f);   // 조준 중에는 느리게 이동
	GetCharacterMovement()->MaxWalkSpeed = StandWalkSpeed * StanceRatio * Sprint;
	// 이동 관절 애니메이션 입력값 (속도/좌우 성분)
	{
		const FVector Vel = GetVelocity();
		const float Base = FMath::Max(StandWalkSpeed, 1.f);
		const float Sp = FMath::Clamp(Vel.Size2D() / (Base * StanceRatio), 0.f, 1.f);
		const float Lat = FMath::Clamp(FVector::DotProduct(Vel, GetActorRightVector()) / (Base * StanceRatio), -1.f, 1.f);
		MoveSpeedFrac = FMath::FInterpTo(MoveSpeedFrac, GetCharacterMovement()->IsFalling() ? 0.f : Sp, DeltaTime, 9.f);
		MoveLatFrac = FMath::FInterpTo(MoveLatFrac, Lat, DeltaTime, 9.f);
	}
	// 달리기 시 시야각을 살짝 넓혀 속도감 (줌 전환이 끝난 평상시 시야에서만)
	if (bFOVSettingEnd && !bZoomIn && !bZoomPressed && Camera && (SprintBlend > 0.01f || FMath::Abs(Camera->FieldOfView - DefaultFOV) > 0.05f))
		Camera->SetFieldOfView(DefaultFOV + 9.f * SprintBlend);
}

// ======================= 맨손 격투 (원/투) =======================

void ATPSPlayer::PressPunch()
{
	if (IsGunAnimating())
		return;
	const float Now = GetWorld()->GetTimeSeconds();
	if (bPunching)
		bPunchQueued = true;          // 진행 중이면 다음 펀치를 예약 (연타)
	else
	{
		LastPunchTime = FMath::Max(LastPunchTime, Now - 0.f);
		StartNextPunch();
	}
}

void ATPSPlayer::StartNextPunch()
{
	const float Now = GetWorld()->GetTimeSeconds();
	// 패턴이 끝났거나 한참 쉬었다면 새 랜덤 패턴: 길이 2~4, 앞은 잽 위주, 마지막은 거의 투. 예) 잽·잽·잽·투 / 투·투·투
	if (PunchIdx >= PunchPattern.Num() || Now - LastPunchTime > 1.2f)
	{
		PunchPattern.Reset();
		const int32 Len = FMath::RandRange(2, 4);
		const bool bAllStraight = FMath::FRand() < 0.25f;      // 투·투·투 형태
		for (int32 i = 0; i < Len; ++i)
		{
			const bool bLast = (i == Len - 1);
			uint8 Type = bAllStraight ? 1 : (bLast ? (FMath::FRand() < 0.85f ? 1 : 0) : (FMath::FRand() < 0.7f ? 0 : 1));
			PunchPattern.Add(Type);
		}
		PunchIdx = 0;
	}
	PunchType = PunchPattern[PunchIdx++];
	PunchDur = PunchType == 0 ? JabDuration : StraightDuration;
	PunchT = 0.f;
	bPunching = true;
	bPunchHitDone = false;
	bPunchQueued = false;
	LastPunchTime = Now;
}

void ATPSPlayer::DoPunchHit()
{
	const FVector Start = GetActorLocation() + FVector(0.f, 0.f, 40.f);
	const FVector End = Start + GetActorForwardVector() * (PunchReach * (PunchType == 1 ? 1.05f : 0.9f));
	FHitResult Hit;
	FCollisionQueryParams Params;
	Params.AddIgnoredActor(this);
	if (GetWorld()->SweepSingleByChannel(Hit, Start, End, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(28.f), Params))
	{
		if (AActor* A = Hit.GetActor())
			UGameplayStatics::ApplyPointDamage(A, 1.f, GetActorForwardVector(), Hit, GetController(), this, UDamageType::StaticClass());
	}
}

void ATPSPlayer::TickPunch(float DeltaTime)
{
	const float Now = GetWorld()->GetTimeSeconds();
	const bool bCan = bHolstered && !IsGunAnimating();

	if (DebugPunch > 0 && bCan)
		PressPunch();   // 개발용 자동 연타 (예약은 1개라 연속 재생됨)
	if (DebugPunch > 0 && !bHolstered && !IsGunAnimating() && !bDebugHolstered) { bDebugHolstered = true; PressHolster(); }

	if (!bCan)
	{
		bPunching = false;
		bPunchQueued = false;
		PunchP[0] = PunchP[1] = 0.f;
	}
	else if (bPunching)
	{
		PunchT += DeltaTime / FMath::Max(PunchDur, 0.05f);
		if (!bPunchHitDone && PunchT >= 0.4f)
		{
			bPunchHitDone = true;
			DoPunchHit();
		}
		if (PunchT >= 1.f)
		{
			bPunching = false;
			PunchP[0] = PunchP[1] = 0.f;
			LastPunchTime = Now;
			if (bPunchQueued)
				StartNextPunch();
		}
		else
		{
			// 빠르게 뻗고(0~0.4) 천천히 회수(0.4~1)
			float P;
			if (PunchT < 0.4f)
			{
				const float U = PunchT / 0.4f;
				P = 1.f - FMath::Pow(1.f - U, 3.f);
			}
			else
			{
				const float V = (PunchT - 0.4f) / 0.6f;
				P = 1.f - V * V * (3.f - 2.f * V);
			}
			PunchP[PunchType == 0 ? 0 : 1] = P;
			PunchP[PunchType == 0 ? 1 : 0] = 0.f;
		}
	}

	if (DebugPunch > 0)
		DbgText = FString::Printf(TEXT("holstered=%d gunAnim=%d can=%d punching=%d T=%.2f fight=%.2f bodyIk=%d armIk=%d"),
			bHolstered, IsGunAnimating(), bCan, bPunching, PunchT, FightAlpha, bBodyIkReady, bArmIkReady);
	const bool bFight = bCan && (bPunching || Now - LastPunchTime < GuardHoldTime);
	FightAlpha = FMath::FInterpTo(FightAlpha, bFight ? 1.f : 0.f, DeltaTime, 10.f);
}

void ATPSPlayer::ApplyPunchPose(TArray<FTransform>& CS)
{
	bDbgBodyIk = bBodyIkReady;
	if (FightAlpha < 0.01f || !bArmIkReady || !bBodyIkReady) return;
	++DbgPunchCalls;

	auto Rotate = [&](const TArray<int32>& Bones, const FVector& Pivot, const FQuat& Q)
	{
		for (int32 b : Bones)
		{
			FTransform& T = CS[b];
			T.SetLocation(Pivot + Q.RotateVector(T.GetLocation() - Pivot));
			T.SetRotation((Q * T.GetRotation()).GetNormalized());
		}
	};

	// 상체: 복싱 자세로 살짝 숙이고, 뻗는 순간 어깨를 회전 (투는 크게, 잽은 작게). +Z 회전 = 왼쪽 어깨가 앞으로
	const float TorsoDeg = FightAlpha * (PunchP[1] * -22.f + PunchP[0] * 9.f);
	Rotate(SubSpine1, CS[BoneSpine1].GetLocation(), FQuat(FVector::XAxisVector, FMath::DegreesToRadians(-6.f * FightAlpha - 4.f * (PunchP[0] + PunchP[1]) * FightAlpha)));
	Rotate(SubSpine1, CS[BoneSpine1].GetLocation(), FQuat(FVector::ZAxisVector, FMath::DegreesToRadians(TorsoDeg)));

	for (int32 side = 0; side < 2; ++side)   // 0 = 왼팔(+X쪽), 1 = 오른팔(-X쪽)
	{
		const FArmIk& A = ArmIk[side];
		if (!CS.IsValidIndex(A.U) || !CS.IsValidIndex(A.L) || !CS.IsValidIndex(A.H)) continue;
		const FVector Sh = CS[A.U].GetLocation();
		const float Len = (CS[A.L].GetLocation() - Sh).Size() + (CS[A.H].GetLocation() - CS[A.L].GetLocation()).Size();
		const float In = (side == 0) ? -1.f : 1.f;                       // 몸 중심 방향
		const FVector Guard = Sh + FVector(In * 9.f, 0.62f * Len, 12.f);  // 턱 앞 가드
		const FVector Fist = Sh + FVector(In * (side == 1 ? 6.f : 11.f), 0.98f * Len, -1.f);
		const FVector Want = FMath::Lerp(Guard, Fist, PunchP[side]);
		const FVector Cur = CS[A.H].GetLocation();
		const FVector Target = FMath::Lerp(Cur, Want, FightAlpha);
		const FVector Pole(-In * 0.6f, -0.4f, -1.f);                      // 팔꿈치는 아래/바깥
		SolveArmIk(CS, A, Target, &Pole);
		if (side == 1)
			DbgText2 = FString::Printf(TEXT("calls=%d Sh=(%.0f,%.0f,%.0f) Cur=(%.0f,%.0f,%.0f) Tgt=(%.0f,%.0f,%.0f) newHand=(%.0f,%.0f,%.0f) Len=%.0f"),
				DbgPunchCalls, Sh.X, Sh.Y, Sh.Z, Cur.X, Cur.Y, Cur.Z, Target.X, Target.Y, Target.Z,
				CS[A.H].GetLocation().X, CS[A.H].GetLocation().Y, CS[A.H].GetLocation().Z, Len);
	}
}

void ATPSPlayer::UpdateDebugCam()
{
	if (!DebugCamComp) return;
	if (DebugCam != AppliedDebugCam)
	{
		AppliedDebugCam = DebugCam;
		const bool bOn = DebugCam > 0;
		DebugCamComp->SetActive(bOn);
		if (Camera) Camera->SetActive(!bOn);
		if (APlayerController* PC = Cast<APlayerController>(GetController()))
			PC->SetViewTarget(this);   // 활성 카메라 컴포넌트를 다시 찾게 함
	}
	if (DebugCam <= 0) return;

	const FVector Center = GetActorLocation() + FVector(0.f, 0.f, 20.f);
	const FVector F = GetActorForwardVector(), R = GetActorRightVector();
	FVector Off;
	switch (DebugCam)
	{
	case 1:  Off = R * 280.f; break;
	case 2:  Off = F * 280.f; break;
	case 3:  Off = F * 200.f + R * 200.f; break;
	case 4:  Off = FVector(0.f, 0.f, 320.f) - F * 60.f; break;
	default: Off = -R * 280.f; break;
	}
	Off.Z += (DebugCam == 4) ? 0.f : 30.f;
	FVector Loc = Center + Off, Look = Center;
	if (DebugCam == 6) { Look = Center + F * 3800.f; Loc = Look + FVector(0.f, 0.f, 9500.f); }   // 교전 맵 전체 조감
	if (DebugCam == 7)   // 가장 가까운 봇을 앞에서 비춤 (외형 확인용)
	{
		ATrainingBot* Best = nullptr; float BD = 1e12f;
		for (TActorIterator<ATrainingBot> It(GetWorld()); It; ++It)
		{
			const float D = FVector::DistSquared(It->GetActorLocation(), GetActorLocation());
			if (D < BD) { BD = D; Best = *It; }
		}
		if (Best)
		{
			Look = Best->GetActorLocation() + FVector(0.f, 0.f, 20.f);
			const FVector Dir = (GetActorLocation() - Best->GetActorLocation()).GetSafeNormal2D();
			Loc = Look + Dir * 260.f + FVector(0.f, 0.f, 40.f) + FVector(-Dir.Y, Dir.X, 0.f) * 60.f;
		}
	}
	DebugCamComp->SetWorldLocationAndRotation(Loc, (Look - Loc).Rotation());
}


// ======================= 무기 슬롯 창 / 버리기 / 줍기 =======================

void ATPSPlayer::ToggleInventory()
{
	if (ATrainingRangeManager::bLobbyActive) return;
	bInventoryOpen = !bInventoryOpen;
	InvHover = -1;
	if (CrosshairUI) CrosshairUI->SetVisibility(bInventoryOpen ? ESlateVisibility::Hidden : ESlateVisibility::SelfHitTestInvisible);
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		PC->bShowMouseCursor = bInventoryOpen;
		PC->SetIgnoreLookInput(bInventoryOpen);
	}
	if (bInventoryOpen)
	{
		bZoomPressed = false; bScopeExitPending = false;
		if (bZoomIn) ClearAimState();
	}
}

void ATPSPlayer::DropSlot(int32 Slot)
{
	if (Slot < 0 || Slot > 1 || !bHasGun[Slot] || IsGunAnimating())
		return;
	UStaticMeshComponent* Gun = GunComp(Slot);
	if (!Gun) return;
	if (Phase[Slot] == EGunPhase::Hand)
	{
		ClearAimState();
		ActiveSlot = -1;
		bHolstered = true;
		Phase[Slot] = EGunPhase::Stowed;
		Gun->AttachToComponent(GetRootComponent(), FAttachmentTransformRules::KeepWorldTransform);
	}
	const FVector Loc = GetActorLocation() + GetActorForwardVector() * 110.f;
	FHitResult Hit;
	FVector Ground = Loc - FVector(0.f, 0.f, 400.f);
	if (GetWorld()->LineTraceSingleByChannel(Hit, Loc, Ground, ECC_Visibility))
		Ground = Hit.ImpactPoint;
	SpawnGunPickup(GetWorld(), Ground, GetActorRotation().Yaw, WeaponType[Slot]);
	bHasGun[Slot] = false;
	Gun->SetVisibility(false);
	if (InvHover == Slot) InvHover = -1;
}

AActor* ATPSPlayer::NearestPickup() const
{
	AActor* Best = nullptr;
	float BestD = 250.f * 250.f;
	for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It)
	{
		if (!It->ActorHasTag(TEXT("GunPickup"))) continue;
		const float D = FVector::DistSquared(It->GetActorLocation(), GetActorLocation());
		if (D < BestD) { BestD = D; Best = *It; }
	}
	return Best;
}

void ATPSPlayer::TryPickup()
{
	if (ATrainingRangeManager::bLobbyActive) return;
	AActor* Pick = NearestPickup();
	if (!Pick) return;
	const int32 Slot = !bHasGun[0] ? 0 : (!bHasGun[1] ? 1 : -1);
	if (Slot < 0) return;   // 슬롯이 가득 참
	UStaticMeshComponent* Gun = GunComp(Slot);
	if (!Gun) return;
	int32 Type = 0;
	for (const FName& Tg : Pick->Tags)
		if (Tg.ToString().StartsWith(TEXT("WT"))) Type = FCString::Atoi(*Tg.ToString().Mid(2));
	WeaponType[Slot] = Type;
	AmmoStore[Slot] = StatsOf(Type).Mag;
	bHasGun[Slot] = true;
	Phase[Slot] = EGunPhase::Stowed;
	Gun->AttachToComponent(GetRootComponent(), FAttachmentTransformRules::KeepWorldTransform);
	ApplyWeaponVisual(Slot);
	Gun->SetVisibility(true);
	Pick->Destroy();
}

void ATPSPlayer::CycleWeapon(int32 Dir)
{
	if (ATrainingRangeManager::bLobbyActive) return;
	if (!bHasGun[0] && !bHasGun[1]) return;
	// 휠 한 칸이 이벤트를 여러 번 보내도 한 번만 처리 (2→1→2로 되돌아가는 문제 방지)
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now - LastWheelTime < 0.2) return;
	LastWheelTime = Now;

	// "지금 향하고 있는 무기" = 예약/진행 중인 목표를 우선
	int32 Cur = -1;
	if (PendingKind == 2) Cur = PendingSlot;
	else if (DrawQueue >= 0) Cur = DrawQueue;
	else
		for (int32 i = 0; i < 2; ++i)
			if (Phase[i] == EGunPhase::Hand || Phase[i] == EGunPhase::Drawing) Cur = i;
	int32 Target = -1;
	if (Cur < 0)
		Target = bHasGun[LastSlot] ? LastSlot : (bHasGun[1 - LastSlot] ? 1 - LastSlot : -1);
	else
		Target = bHasGun[1 - Cur] ? 1 - Cur : -1;
	if (Target >= 0 && Target != Cur) PressSlot(Target);
}


// ======================= 무기 종류 (SR / DMR / AR) =======================

const ATPSPlayer::FGunStats& ATPSPlayer::StatsOf(int32 Type)
{
	//   약칭  이름  탄창 재장전 간격 노리쇠 데미지 반동P 반동Y 탄퍼짐 크기 스코프 연발 오버레이 메시 쥐는위치
	static const FGunStats T[3] = {
		{ TEXT("SR"),  TEXT("SNIPER RIFLE"),   5, 3.0f, 0.15f, 1.5f, 3.f, 2.8f, 0.5f, 0.f,   0.178f, 22.f, false, true,  TEXT("/Game/Weapons/guns_imp/SR.SR"),   FVector(100.f, 0.f, -5.f), TEXT("/Game/Weapons/Sounds/snd_imp/SR_Shot.SR_Shot") },
		{ TEXT("DMR"), TEXT("MARKSMAN RIFLE"), 10, 2.4f, 0.34f, 0.f,  2.f, 1.6f, 0.45f, 0.15f, 0.340f, 38.f, false, true,  TEXT("/Game/Weapons/guns_imp/DMR.DMR"), FVector(110.f, 0.f, 19.f), TEXT("/Game/Weapons/Sounds/snd_imp/DMR_Shot.DMR_Shot") },
		{ TEXT("AR"),  TEXT("ASSAULT RIFLE"),  30, 2.1f, 0.09f, 0.f,  1.f, 0.7f, 0.5f, 0.30f, 0.165f, 48.f, true,  false, TEXT("/Game/Weapons/guns_imp/AR.AR"),   FVector(60.f, 0.f, 18.f), TEXT("/Game/Weapons/Sounds/snd_imp/AR_Shot.AR_Shot") },
	};
	return T[FMath::Clamp(Type, 0, 2)];
}

float ATPSPlayer::GetBoltFrac() const
{
	const FGunStats& S = CurStats();
	if (S.Bolt <= 0.f) return 1.f;
	const double Left = NextFireTime - GetWorld()->GetTimeSeconds();
	return Left <= 0.0 ? 1.f : FMath::Clamp(1.f - static_cast<float>(Left) / S.Bolt, 0.f, 1.f);
}

void ATPSPlayer::ToggleFireMode()
{
	if (!CurStats().bAuto) return;
	bAutoMode = !bAutoMode;
}

void ATPSPlayer::StoreAmmo(int32 Slot)
{
	if (Slot < 0 || Slot > 1) return;
	if (ATrainingRangeManager* R = Cast<ATrainingRangeManager>(UGameplayStatics::GetActorOfClass(GetWorld(), ATrainingRangeManager::StaticClass())))
		AmmoStore[Slot] = R->Ammo;
}

void ATPSPlayer::SyncWeapon(int32 Slot)
{
	if (Slot < 0 || Slot > 1) return;
	if (ATrainingRangeManager* R = Cast<ATrainingRangeManager>(UGameplayStatics::GetActorOfClass(GetWorld(), ATrainingRangeManager::StaticClass())))
	{
		const FGunStats& S = StatsOf(WeaponType[Slot]);
		R->ApplyWeapon(S.Mag, S.Reload, FMath::Clamp(AmmoStore[Slot], 0, S.Mag));
		bWeaponSynced = true;
	}
}

void ATPSPlayer::ApplyWeaponVisual(int32 Slot)
{
	UStaticMeshComponent* Gun = GunComp(Slot);
	if (!Gun) return;
	const FGunStats& S = StatsOf(WeaponType[Slot]);
	if (UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, S.Mesh))
		Gun->SetStaticMesh(M);
	// 메시 로컬: 쥐는 위치를 원점으로 → 총구 방향 보정 회전 + 크기 → 기존 손/어깨 배치
	const FQuat Fix = FRotator(0.f, GunFixYaw, 0.f).Quaternion();
	const FTransform Pre(FQuat::Identity, -S.Pivot);
	const FTransform HandPre = Pre * FTransform(Fix, FVector::ZeroVector, FVector(S.Scale));
	const FTransform ShPre = Pre * FTransform(Fix, FVector::ZeroVector, FVector(S.Scale * 0.8f));
	HandRel[Slot] = HandPre * HandBase[Slot];
	ShoulderRel[Slot] = ShPre * ShoulderBase[Slot];
	if (Phase[Slot] == EGunPhase::Hand) Gun->SetRelativeTransform(HandRel[Slot]);
	else if (Phase[Slot] == EGunPhase::Stowed) Gun->SetRelativeTransform(StowedLocal(Slot));
}

AActor* ATPSPlayer::SpawnGunPickup(UWorld* World, const FVector& Ground, float Yaw, int32 Type)
{
	if (!World) return nullptr;
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AStaticMeshActor* Pick = World->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), Ground + FVector(0.f, 0.f, 14.f), FRotator(0.f, Yaw, 0.f), SP);
	if (!Pick) return nullptr;
	Pick->SetMobility(EComponentMobility::Movable);
	UStaticMeshComponent* C = Pick->GetStaticMeshComponent();
	if (UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, StatsOf(Type).Mesh))
		C->SetStaticMesh(M);
	C->SetWorldScale3D(FVector(StatsOf(Type).Scale * 1.2f));
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Pick->Tags.Add(TEXT("GunPickup"));
	Pick->Tags.Add(*FString::Printf(TEXT("WT%d"), Type));
	return Pick;
}

FVector ATPSPlayer::GetMuzzleWorld() const
{
	UStaticMeshComponent* G = ActiveGun();
	if (!G) return GetActorLocation();
	if (const UStaticMesh* M = G->GetStaticMesh())
	{
		const FBox B = M->GetBoundingBox();
		return G->GetComponentTransform().TransformPosition(FVector(B.Max.X, 0.f, (B.Min.Z + B.Max.Z) * 0.5f + 8.f));
	}
	return G->GetComponentLocation();
}

void ATPSPlayer::SpawnImpactFx(const FHitResult& Hit)
{
	AActor* HA = Hit.GetActor();
	const bool bPawnLike = HA && (HA->IsA<APawn>() || HA->ActorHasTag(TEXT("NoHole")));
	// 불꽃 (착탄 지점에서 튀는 점들)
	for (int32 i = 0; i < 7; ++i)
	{
		const FVector Dir = (Hit.ImpactNormal + FMath::VRand() * 0.8f).GetSafeNormal();
		DrawDebugLine(GetWorld(), Hit.ImpactPoint, Hit.ImpactPoint + Dir * FMath::FRandRange(8.f, 26.f), FColor(255, 210, 110), false, 0.12f, 0, 1.2f);
	}
	if (bPawnLike || !HA || HA->IsA<class ATrainingBot>()) return;
	// 총알 자국: 벽/상자에 납작한 어두운 원판을 붙이고 오래된 것부터 지운다
	static UStaticMesh* Cyl = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (!Cyl) return;
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FRotator Rot = FRotationMatrix::MakeFromZ(Hit.ImpactNormal).Rotator();
	if (AStaticMeshActor* H = GetWorld()->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), Hit.ImpactPoint + Hit.ImpactNormal * 0.6f, Rot, SP))
	{
		H->SetMobility(EComponentMobility::Movable);
		UStaticMeshComponent* C = H->GetStaticMeshComponent();
		C->SetStaticMesh(Cyl);
		C->SetWorldScale3D(FVector(0.07f, 0.07f, 0.004f));
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCastShadow(false);
		static UMaterialInterface* HoleBase = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Training/M_TrainingTarget.M_TrainingTarget"));
		if (HoleBase)
		{
			UMaterialInstanceDynamic* MI = UMaterialInstanceDynamic::Create(HoleBase, H);
			MI->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.005f, 0.005f, 0.005f));
			C->SetMaterial(0, MI);
		}
		H->SetLifeSpan(40.f);
		BulletHoles.Add(H);
		if (BulletHoles.Num() > 60)
		{
			if (BulletHoles[0].IsValid()) BulletHoles[0]->Destroy();
			BulletHoles.RemoveAt(0);
		}
	}
}

void ATPSPlayer::SetLoadout(int32 A, int32 B)
{
	const int32 T[2] = { FMath::Clamp(A, 0, 2), FMath::Clamp(B, 0, 2) };
	for (int32 i = 0; i < 2; ++i)
	{
		WeaponType[i] = T[i];
		AmmoStore[i] = StatsOf(T[i]).Mag;
		bHasGun[i] = true;
		if (UStaticMeshComponent* G = GunComp(i)) G->SetVisibility(true);
		ApplyWeaponVisual(i);
	}
	NextFireTime = 0.0;
	if (ActiveSlot >= 0 && Phase[ActiveSlot] == EGunPhase::Hand)
		SyncWeapon(ActiveSlot);
}

float ATPSPlayer::GetScopeBlend() const
{
	if (!Camera) return 0.f;
	const float Span = FMath::Max(1.f, DefaultFOV - CurStats().ScopeFOV);
	return FMath::Clamp((DefaultFOV - Camera->FieldOfView) / Span, 0.f, 1.f);
}
